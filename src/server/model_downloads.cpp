#include "alfred/model_manager.h"
#include "alfred/server_security.h"
#include <algorithm>
#include <fstream>
#include <regex>

namespace alfred {
namespace {
void require(bool ok, const char *parameter, const char *message = "Invalid download request") {
    if (!ok)
        throw RequestError(message, parameter);
}
std::filesystem::path part_file(const std::filesystem::path &folder, const json &entry, size_t index) {
    const auto partial = folder / (std::to_string(index) + ".part");
    return std::filesystem::exists(partial) ? partial
           : std::filesystem::exists(folder /
                                     std::filesystem::path(entry["filename"].get<std::string>()).filename())
               ? folder / std::filesystem::path(entry["filename"].get<std::string>()).filename()
               : partial;
}
uint64_t remaining_bytes(const json &job) {
    const auto total = job.at("total_bytes").get<uint64_t>();
    return total - std::min(total, job.value("bytes_downloaded", uint64_t{0}));
}
void check_storage(const std::filesystem::path &directory, uint64_t remaining) {
    const auto available = std::filesystem::space(directory).available;
    const auto required = remaining + 1024 * 1024;
    if (available < required)
        throw RequestError("Insufficient storage: required " + std::to_string(required) +
                           " bytes, available " + std::to_string(available) + " bytes",
                           {}, "insufficient_storage", 507);
}
// Admission and publication run under the manager lock. Paused jobs
// release their reservation and must acquire it again before resuming.
void reserve_storage(ServerStore &store, uint64_t remaining) {
    for (const auto &other : store.documents("downloads"))
        if (other.at("state") == "queued" || other.at("state") == "downloading")
            remaining += remaining_bytes(other);
    check_storage(store.directory / "models", remaining);
    check_storage(store.directory / "downloads", remaining);
}
} // namespace
json ModelManager::download(const json &input, const std::string &owner) {
    require(input.is_object(), "body");
    for (const auto &[name, value] : input.items()) {
        (void)value;
        require(name == "repo" || name == "filename" || name == "revision" || name == "id", name.c_str(),
                "Only Hugging Face immutable downloads are supported");
    }
    for (const char *field : {"repo", "filename", "id"})
        require(input.contains(field) && input[field].is_string(), field);
    const auto repo = input["repo"].get<std::string>(), filename = input["filename"].get<std::string>(),
               model_id = input["id"].get<std::string>();
    require(std::regex_match(model_id, std::regex(R"(local/[a-z0-9][a-z0-9._-]{0,191})")), "id");
    if (input.contains("revision"))
        require(input["revision"].is_string(), "revision");
    auto catalog = files(repo, input.value("revision", std::string("main")));
    auto selected = json::array();
    for (const auto &file : catalog["data"])
        if (file["filename"] == filename)
            selected.push_back(file);
    require(selected.size() == 1, "filename", "GGUF file not found at the selected revision");
    std::smatch split;
    if (std::regex_match(filename, split, std::regex(R"((.*)-([0-9]{5})-of-([0-9]{5})\.gguf)"))) {
        require(split[2] == "00001", "filename", "Select the first GGUF shard");
        const auto count = std::stoull(split[3]);
        require(count > 1 && count <= 1000, "filename", "Invalid shard group");
        selected.clear();
        for (uint64_t i = 1; i <= count; ++i) {
            auto number = std::to_string(i);
            number.insert(0, 5 - number.size(), '0');
            const auto name = split[1].str() + "-" + number + "-of-" + split[3].str() + ".gguf";
            bool found = false;
            for (const auto &file : catalog["data"])
                if (file["filename"] == name) {
                    selected.push_back(file);
                    found = true;
                    break;
                }
            require(found, "filename", "Incomplete GGUF shard group in catalog");
        }
    }
    uint64_t total = 0;
    for (auto &file : selected) {
        require(file["size_bytes"].is_number_unsigned() || file["size_bytes"].is_number_integer(),
                "size_bytes");
        const auto size = file["size_bytes"].get<int64_t>();
        require(size >= 24 && size <= 1024LL * 1024 * 1024 * 1024, "size_bytes");
        total += static_cast<uint64_t>(size);
        file["etag"] = "";
        file["downloaded"] = 0;
    }
    std::lock_guard lock(mutex_);
    require_no_calibration();
    for (const auto &m : store_.documents("models"))
        if (m["id"] == model_id)
            throw RequestError("Model is already installed", "id", "model_conflict", 409);
    size_t pending = 0;
    for (const auto &old : store_.documents("downloads")) {
        if (old["repo"] == repo && old["revision"] == catalog["revision"] && old["filename"] == filename) {
            if (old["state"] == "cancelled" &&
                !std::filesystem::exists(store_.directory / "models" / old["id"].get<std::string>()))
                continue;
            if (old["state"] == "completed" || old["state"] == "cancelled") {
                const auto folder = store_.directory / "models" / old["id"].get<std::string>();
                bool intact = true;
                for (const auto &file : old["files"]) {
                    const auto path =
                        folder / std::filesystem::path(file["filename"].get<std::string>()).filename();
                    if (!safe_model_path(path, {store_.directory / "models"}) ||
                        std::filesystem::file_size(path) != file["size_bytes"].get<uint64_t>()) {
                        intact = false;
                        break;
                    }
                }
                if (!intact)
                    continue;
                if (old["model_id"] == model_id && old["owner"] == owner) {
                    auto restored = old;
                    restored["state"] = "queued";
                    restored["reused_download"] = true;
                    restored.erase("admin_model_id");
                    actions_[old["id"].get<std::string>()] = 0;
                    store_.put_document("downloads", old["id"].get<std::string>(), restored);
                    changed_.notify_all();
                    return restored;
                }
            }
            if (old["model_id"] == model_id && old["owner"] == owner && old["state"] != "failed")
                return old;
            throw RequestError("A download for this artifact already exists; inspect or resume its job", {},
                               "download_conflict", 409);
        }
        if (old["state"] == "queued" || old["state"] == "downloading" || old["state"] == "paused")
            ++pending;
    }
    if (pending >= 32)
        throw RequestError("Download queue is full", {}, "download_queue_full", 429);
    reserve_storage(store_, total);
    const auto id = "dl_" + secure_random_hex(8);
    json job = {{"id", id},
                {"model_id", model_id},
                {"owner", owner},
                {"repo", repo},
                {"revision", catalog["revision"]},
                {"filename", filename},
                {"license", catalog["license"]},
                {"files", selected},
                {"state", "queued"},
                {"bytes_downloaded", 0},
                {"total_bytes", total},
                {"bytes_per_second", nullptr},
                {"created_at", ServerStore::now()},
                {"error_code", nullptr}};
    store_.put_document("downloads", id, job);
    changed_.notify_all();
    return job;
}
json ModelManager::downloads() {
    return {{"data", store_.documents("downloads")}};
}
json ModelManager::download_job(const std::string &id) {
    return store_.document("downloads", id);
}
json ModelManager::control(const std::string &id, const std::string &action) {
    std::lock_guard lock(mutex_);
    require_no_calibration();
    auto job = store_.document("downloads", id);
    require(action == "pause" || action == "resume" || action == "cancel", "action");
    const auto state = job["state"].get<std::string>();
    if (state == "completed" || state == "cancelled")
        throw RequestError("Download is terminal", {}, "download_terminal", 409);
    if (state == "downloading" && std::filesystem::exists(store_.directory / "models" / id))
        throw RequestError("Download publication is committing", {}, "download_committing", 409);
    if (action == "resume") {
        require(state == "paused" || state == "failed", "action",
                "Only paused or failed downloads can resume");
        reserve_storage(store_, remaining_bytes(job));
        actions_[id] = 0;
        job["state"] = "queued";
        job["error_code"] = nullptr;
        job.erase("error_message");
        job.erase("error_param");
        store_.put_document("downloads", id, job);
        changed_.notify_all();
        return job;
    }
    actions_[id] = action == "pause" ? 1 : 2;
    if (state != "downloading") {
        job["state"] = action == "pause" ? "paused" : "cancelled";
        if (action == "cancel") {
            const auto folder = store_.directory / "downloads" / "partial" / id;
            for (size_t i = 0; i < job["files"].size(); ++i) {
                const auto path = part_file(folder, job["files"][i], i);
                if (std::filesystem::exists(path)) {
                    require(safe_model_path(path, {store_.directory / "downloads" / "partial"}), "path",
                            "Unsafe partial path");
                    std::filesystem::remove(path);
                }
            }
            if (std::filesystem::exists(folder) && std::filesystem::is_empty(folder))
                std::filesystem::remove(folder);
            job["bytes_downloaded"] = 0;
        }
        store_.put_document("downloads", id, job);
    }
    return job;
}
void ModelManager::worker() {
    while (true) {
        json job;
        {
            std::unique_lock lock(mutex_);
            if (stopping_)
                return;
            if (!calibrating_model_.empty()) {
                changed_.wait_for(lock, std::chrono::milliseconds(500));
                continue;
            }
            for (const auto &candidate : store_.documents("downloads"))
                if (candidate["state"] == "queued") {
                    job = candidate;
                    break;
                }
            if (job.is_null()) {
                changed_.wait_for(lock, std::chrono::milliseconds(500));
                continue;
            }
            job["state"] = "downloading";
            store_.put_document("downloads", job["id"].get<std::string>(), job);
        }
        try {
            transfer(job);
        } catch (const RequestError &error) {
            std::lock_guard lock(mutex_);
            const auto id = job["id"].get<std::string>();
            auto stored = store_.document("downloads", id);
            stored["state"] = stopping_ || actions_[id] == 1 ? "paused" : "failed";
            stored["error_code"] = stopping_           ? "server_stopped"
                                   : actions_[id] != 0 ? json(nullptr)
                                                       : json(error.code);
            stored["error_message"] = actions_[id] == 0 ? json(error.what()) : json(nullptr);
            stored["error_param"] = error.param;
            stored["bytes_per_second"] = nullptr;
            uint64_t bytes = 0;
            const auto folder = store_.directory / "downloads" / "partial" / id;
            for (size_t i = 0; i < stored["files"].size(); ++i) {
                const auto path = part_file(folder, stored["files"][i], i);
                if (std::filesystem::is_regular_file(path)) {
                    const auto count = std::filesystem::file_size(path);
                    stored["files"][i]["downloaded"] = count;
                    bytes += count;
                }
            }
            stored["bytes_downloaded"] = bytes;
            store_.put_document("downloads", id, stored);
            if (actions_[id] == 2) {
                actions_[id] = 0;
                stored["state"] = "failed";
                store_.put_document("downloads", id, stored);
                try {
                    control(id, "cancel");
                } catch (...) {
                }
            }
        } catch (...) {
            std::lock_guard lock(mutex_);
            auto stored = store_.document("downloads", job["id"].get<std::string>());
            stored["state"] = stopping_ ? "paused" : "failed";
            stored["error_code"] = "download_failed";
            store_.put_document("downloads", job["id"].get<std::string>(), stored);
        }
    }
}
void ModelManager::transfer(json job) {
    const auto id = job["id"].get<std::string>();
    const auto folder = store_.directory / "downloads" / "partial" / id;
    const auto destination = store_.directory / "models" / id;
    const auto check_action = [&] {
        std::lock_guard lock(mutex_);
        if (stopping_ || actions_[id] != 0)
            throw RequestError("Transfer interrupted", {}, "transfer_interrupted", 409);
    };
    auto persist = [&] { store_.put_document("downloads", id, job); };
    if (!std::filesystem::exists(destination)) {
        std::filesystem::create_directories(folder);
        uint64_t completed = 0;
        std::string architecture;
        for (size_t i = 0; i < job["files"].size(); ++i) {
            check_action();
            auto &entry = job["files"][i];
            const auto expected = entry["size_bytes"].get<uint64_t>();
            const auto path = part_file(folder, entry, i);
            uint64_t offset = std::filesystem::exists(path) ? std::filesystem::file_size(path) : 0;
            if (offset) {
                require(safe_model_path(path, {store_.directory / "downloads" / "partial"}), "path",
                        "Unsafe partial path");
                require(offset <= expected, "path", "Partial file exceeds expected size");
            }
            const auto old_etag = entry.value("etag", std::string{});
            if (offset && offset < expected && (old_etag.empty() || old_etag.starts_with("W/"))) {
                std::ofstream reset(path, std::ios::binary | std::ios::trunc);
                require(reset.good(), "path");
                offset = 0;
                job["resume_note"] = "Restarted because no strong origin identity was available";
            }
            check_storage(folder, expected - offset);
            if (offset < expected) {
                job["phase"] = "downloading";
                persist();
                std::ofstream file;
                uint64_t written = offset;
                bool headers_seen = false;
                auto last_save = std::chrono::steady_clock::now();
                const auto started = last_save;
                const auto initial = offset;
                const auto url = "https://huggingface.co/" +
                                 url_encode(job["repo"].get<std::string>(), true) + "/resolve/" +
                                 job["revision"].get<std::string>() + "/" +
                                 url_encode(entry["filename"].get<std::string>(), true);
                http_->get(
                    url, offset, old_etag,
                    [&](int status, const HttpHeaders &headers) {
                        check_action();
                        if (status != 200 && status != 206)
                            throw RequestError("Download origin rejected request", {}, "download_http_error",
                                               502);
                        const auto etag = headers.contains("etag") ? headers.at("etag") : "";
                        require(etag.size() <= 512 && etag.find_first_of("\r\n") == std::string::npos, "etag",
                                "Invalid origin identity");
                        if (status == 206) {
                            const auto range =
                                headers.contains("content-range") ? headers.at("content-range") : "";
                            std::smatch match;
                            require(offset > 0 &&
                                        std::regex_match(range, match,
                                                         std::regex(R"(bytes ([0-9]+)-([0-9]+)/([0-9]+))")) &&
                                        std::stoull(match[1]) == offset &&
                                        std::stoull(match[2]) + 1 == expected &&
                                        std::stoull(match[3]) == expected && etag == old_etag,
                                    "range", "Range identity mismatch");
                        } else if (offset) {
                            offset = 0;
                            written = 0;
                            job["resume_note"] = "Origin ignored Range; partial restarted";
                        }
                        if (headers.contains("content-length") && !headers.at("content-length").empty()) {
                            const auto length = headers.at("content-length");
                            require(length.find_first_not_of("0123456789") == std::string::npos &&
                                        std::stoull(length) == expected - offset,
                                    "content-length", "Origin size mismatch");
                        }
                        file.open(path, std::ios::binary | (offset ? std::ios::app : std::ios::trunc));
                        if (!file)
                            throw RequestError("Cannot write partial model", {}, "storage_error", 507);
                        entry["etag"] = etag;
                        headers_seen = true;
                        persist();
                        return true;
                    },
                    [&](const char *bytes, size_t count) {
                        check_action();
                        require(headers_seen && count <= expected - written, "size_bytes",
                                "Origin exceeded expected size");
                        file.write(bytes, static_cast<std::streamsize>(count));
                        if (!file)
                            throw RequestError("Model write failed", {}, "storage_error", 507);
                        written += count;
                        entry["downloaded"] = written;
                        job["bytes_downloaded"] = completed + written;
                        const auto now = std::chrono::steady_clock::now();
                        const auto seconds = std::chrono::duration<double>(now - started).count();
                        job["bytes_per_second"] =
                            seconds > 0
                                ? static_cast<double>(written >= initial ? written - initial : written) /
                                      seconds
                                : 0;
                        if (now - last_save >= std::chrono::milliseconds(250)) {
                            file.flush();
                            check_storage(folder, expected - written);
                            persist();
                            last_save = now;
                        }
                        return true;
                    });
                file.close();
                require(headers_seen && written == expected, "size_bytes",
                        "Download ended before expected size");
            }
            job["phase"] = "verifying";
            job["bytes_per_second"] = nullptr;
            persist();
            if (entry.contains("sha256") && !entry["sha256"].is_null()) {
                const auto digest = sha256_file(path, check_action);
                auto expected_hash = entry["sha256"].get<std::string>();
                std::transform(expected_hash.begin(), expected_hash.end(), expected_hash.begin(),
                               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (digest != expected_hash) {
                    std::filesystem::remove(path);
                    entry["downloaded"] = 0;
                    entry["etag"] = "";
                    persist();
                    throw RequestError("Downloaded model hash mismatch", {}, "hash_mismatch", 422);
                }
            }
            const auto info = inspect_gguf(path, architecture);
            if (job["files"].size() > 1) {
                require(info["split_count"] == job["files"].size() && info["split_no"] == i, "filename",
                        "GGUF shard identity mismatch");
                if (i == 0)
                    architecture = info["architecture"].get<std::string>();
                else
                    require(info["architecture"] == architecture, "filename",
                            "GGUF shard architecture mismatch");
            } else
                require(info["split_count"].get<uint64_t>() <= 1, "filename", "Incomplete GGUF shard group");
            completed += expected;
            job["bytes_downloaded"] = completed;
            entry["downloaded"] = expected;
            persist();
        }
        check_action();
        job["phase"] = "finalizing";
        persist();
        for (size_t i = 0; i < job["files"].size(); ++i) {
            const auto path = part_file(folder, job["files"][i], i);
            const auto target =
                folder / std::filesystem::path(job["files"][i]["filename"].get<std::string>()).filename();
            if (path != target)
                std::filesystem::rename(path, target);
        }
        {
            std::lock_guard lock(mutex_);
            check_action();
            check_storage(destination.parent_path(), 0);
            std::filesystem::rename(folder, destination);
        }
    }
    const bool upstream_hash = std::all_of(job["files"].begin(), job["files"].end(),
                                           [](const json &file) { return !file["sha256"].is_null(); });
    const auto first =
        destination / std::filesystem::path(job["files"][0]["filename"].get<std::string>()).filename();
    job["phase"] = "registering";
    persist();
    auto installed = import_model(first, job["model_id"].get<std::string>(),
                                  {{"kind", "HuggingFace"},
                                   {"repo", job["repo"]},
                                   {"revision", job["revision"]},
                                   {"license", job["license"]},
                                   {"upstream_hash_available", upstream_hash}},
                                  true, check_action, job["files"]);
    job.erase("phase");
    job["state"] = "completed";
    job["bytes_downloaded"] = job["total_bytes"];
    job["bytes_per_second"] = nullptr;
    job["admin_model_id"] = installed["admin_id"];
    job["error_code"] = nullptr;
    job.erase("error_message");
    job.erase("error_param");
    persist();
}
} // namespace alfred
