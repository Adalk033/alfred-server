#include "alfred/model_manager.h"
#include "alfred/calibration_policy.h"
#include "alfred/calibration_execution.h"
#include "alfred/server_security.h"
#include "alfred/model_profiles.h"
#include "alfred/resource_policy.h"
#include <algorithm>
#include <fstream>
#include <gguf.h>
#include <llama.h>
#include "chat.h"
#include <regex>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace alfred {
namespace {
void valid(bool ok, const char *parameter, const char *message = "Invalid model configuration") {
    if (!ok)
        throw RequestError(message, parameter);
}
bool is_hex(const std::string &value, size_t length) {
    return value.size() == length && value.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
}
bool safe_relative(const std::string &value) {
    if (value.empty() || value.size() > 512 || value.find_first_of("\\:%?#\r\n") != std::string::npos)
        return false;
    auto path = std::filesystem::path(value);
    if (path.is_absolute())
        return false;
    for (const auto &part : path)
        if (part == ".." || part == "." || part.empty())
            return false;
    return true;
}
bool repo_ok(const std::string &repo) {
    return std::regex_match(repo,
                            std::regex(R"([a-zA-Z0-9][a-zA-Z0-9_.-]{0,95}/[a-zA-Z0-9][a-zA-Z0-9_.-]{0,95})"));
}
std::string local_id(const std::string &value) {
    std::string slug;
    for (unsigned char c : value) {
        if (c >= 'A' && c <= 'Z')
            slug += static_cast<char>(c - 'A' + 'a');
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (c == '.' && !slug.empty()))
            slug += static_cast<char>(c);
        else if (!slug.empty() && slug.back() != '-')
            slug += '-';
    }
    while (!slug.empty() && (slug.back() == '-' || slug.back() == '.'))
        slug.pop_back();
    return "local/" + (slug.empty() ? "model" : slug.substr(0, 192));
}
std::string available_id(const std::string &base, const std::string &identity,
                         const std::set<std::string> &reserved) {
    if (!reserved.contains(base)) return base;
    for (unsigned salt = 0;; ++salt) {
        auto candidate = base.substr(0, 180) + "-" + sha256_text(identity + "/" + std::to_string(salt)).substr(0, 16);
        if (!reserved.contains(candidate)) return candidate;
    }
}
void assign_public_identity(json &manifest, std::set<std::string> &reserved) {
    const auto internal = manifest.at("id").get<std::string>();
    const auto stem = std::filesystem::path(manifest.at("filename").get<std::string>()).stem().string();
    const auto metadata = manifest.value("metadata", json::object());
    const auto name = metadata.value("name", std::string{});
    // The filename identifies the distributed quantized variant. Use GGUF
    // metadata for opaque filenames (e.g. digest-named cache entries).
    auto display = stem;
    if (metadata.value("split_count", uint64_t{0}) > 1)
        display = std::regex_replace(display, std::regex("-00001-of-[0-9]{5}$"), "");
    if (stem.empty() || std::regex_match(stem, std::regex("[0-9a-fA-F]{16,}"))) {
        display = name.empty() ? "Model" : name;
        if (metadata.contains("quantization") && metadata["quantization"].is_string())
            display += " " + metadata["quantization"].get<std::string>();
    }
    auto public_id = internal;
    if (std::regex_match(internal, std::regex("local/desktop-[0-9a-f]{24}")))
        public_id = available_id(local_id(display), internal, reserved);
    reserved.insert(public_id);
    manifest["public_id"] = public_id;
    manifest["display_name"] = display;
}
json sanitized(json manifest) {
    manifest["configuration_api"] = 2;
    manifest.erase("path");
    manifest.erase("mtime");
    for (const auto* field : {"capabilities_identity", "capabilities_sha256", "capability_history"})
        manifest.erase(field);
    for (auto &file : manifest["files"]) {
        file.erase("path");
        file.erase("mtime");
    }
    return manifest;
}
int64_t mtime(const std::filesystem::path &path) {
    return std::filesystem::last_write_time(path).time_since_epoch().count();
}
LLMConfig configured(const json &manifest, LLMConfig config, bool cpu_only) {
    config.model_path = manifest.at("path").get<std::string>();
    const auto metadata = manifest.value("metadata", json::object());
    const auto profile = describe_model_profile(metadata);
    const auto modes = profile["sampling_by_mode"];
    auto preferences = manifest.value("defaults", json::object());
    // Legacy null entries have omission semantics too. They must not mask a
    // GGUF/family recommendation when rebuilding an existing registration.
    for (auto entry = preferences.begin(); entry != preferences.end();) {
        if (entry.value().is_null()) entry = preferences.erase(entry);
        else ++entry;
    }
    const bool thinking = preferences.contains("enable_thinking") && preferences["enable_thinking"].is_boolean() &&
        preferences["enable_thinking"].get<bool>();
    const auto mode = profile["family"] == "qwen3.5" ? (thinking ? "thinking" : "non_thinking") : "default";
    auto patch = modes.value(mode, json::object());
    patch.update(metadata.value("sampling_recommendations", json::object()));
    patch.update(preferences);
    patch["model"] = manifest["id"];
    patch["messages"] = json::array({{{"role", "user"}, {"content", ""}}});
    auto parsed = parse_inference_request(patch, config, 8192);
    if (parsed.chat.enable_thinking || !parsed.chat.reasoning_effort.is_null()) {
        // Validate native controls from the already inspected template without
        // allocating model weights. Runtime support is checked again at inference.
        auto native_controls = metadata.value("discovered_controls", json::object());
        for (auto &[name, control] : native_controls.items()) {
            (void)name;
            control["supported"] = control.value("native", false) && control.value("detected", false);
        }
        const auto effort = native_controls.value("reasoning_effort", json::object());
        const json capabilities = {{"controls", native_controls},
            {"default_reasoning_effort", effort.value("default", json(nullptr))}};
        resolve_model_request(parsed, capabilities, metadata, preferences);
    }
    auto resolved = parsed.sampling;
    const auto arch = metadata.value("architecture", "");
    resolved.compact_swa = !resolved.mtp_draft_tokens && (arch == "inkling2" || arch == "inkling2_loop");
    for (const char *field : {"n_ctx", "n_gpu_layers", "n_batch", "n_ubatch", "n_threads"})
        if (manifest.contains("resources") && manifest["resources"].contains(field)) {
            const int value = manifest["resources"][field].get<int>();
            if (std::string_view(field) == "n_ctx")
                resolved.n_ctx = value;
            else if (std::string_view(field) == "n_gpu_layers")
                resolved.n_gpu_layers = value;
            else if (std::string_view(field) == "n_batch")
                resolved.n_batch = value;
            else if (std::string_view(field) == "n_ubatch")
                resolved.n_ubatch = value;
            else
                resolved.n_threads = value;
        }
    const auto resources = manifest.value("resources", json::object());
    resolved.n_threads_batch = resources.value("n_threads_batch", resolved.n_threads_batch);
    resolved.flash_attn = resources.value("flash_attn", resolved.flash_attn);
    resolved.offload_kqv = resources.value("offload_kqv", resolved.offload_kqv);
    resolved.op_offload = resources.value("op_offload", resolved.op_offload);
    resolved.use_mmap = resources.value("use_mmap", resolved.use_mmap);
    resolved.use_mlock = resources.value("use_mlock", resolved.use_mlock);
    resolved.cache_type_k = resources.value("cache_type_k", resolved.cache_type_k);
    resolved.cache_type_v = resources.value("cache_type_v", resolved.cache_type_v);
    resolved.load_profile = resources.value("load_profile", resolved.load_profile);
    if (cpu_only && resolved.n_gpu_layers == -1) resolved.n_gpu_layers = 0;
    valid(resolved.n_ctx <= resolved.context_limit, "n_ctx", "Context exceeds server policy");
    resolved.fit_margin_bytes = resources.value("fit_margin_bytes", resolved.fit_margin_bytes);
    resolved.fit_min_context = resources.value("fit_min_context", resolved.fit_min_context);
    valid(resolved.load_profile != "manual" || (resolved.n_ctx > 0 && resolved.n_gpu_layers >= 0),
          "load_profile", "Auto context/layers require an automatic load profile");
    valid(!cpu_only || resolved.n_gpu_layers == 0, "n_gpu_layers",
          "CPU-only server policy prohibits GPU offload; select zero layers explicitly");
    return resolved;
}
} // namespace
bool safe_model_path(const std::filesystem::path &path, const std::vector<std::filesystem::path> &roots) {
    if (!path.is_absolute())
        return false;
    for (const auto &part : path.relative_path())
        if (part == ".." || part == ".")
            return false;
#ifdef _WIN32
    // Reject UNC/device paths before any filesystem operation can initiate SMB/RPC.
    const auto drive = path.root_name().wstring();
    if (drive.size() != 2 || drive[1] != L':' ||
        !((drive[0] >= L'A' && drive[0] <= L'Z') || (drive[0] >= L'a' && drive[0] <= L'z')))
        return false;
    for (const auto &part : path.relative_path())
        if (part.wstring().find(L':') != std::wstring::npos)
            return false;
#endif
    const auto within = [](std::filesystem::path candidate, std::filesystem::path root) {
        candidate = candidate.lexically_normal().make_preferred();
        root = root.lexically_normal().make_preferred();
#ifdef _WIN32
        const auto value = candidate.wstring(), base = root.wstring();
        if (value.size() <= base.size())
            return false;
        if (CompareStringOrdinal(value.data(), static_cast<int>(base.size()), base.data(),
                                 static_cast<int>(base.size()), TRUE) != CSTR_EQUAL)
            return false;
        return base.back() == L'\\' || value[base.size()] == L'\\';
#else
        const auto value = candidate.string(), base = root.string();
        return value.size() > base.size() && value.starts_with(base) &&
               (base.back() == '/' || value[base.size()] == '/');
#endif
    };
    bool approved = false;
    for (const auto &root : roots)
        if (root.is_absolute() && within(path, root)) {
            approved = true;
            break;
        }
    if (!approved)
        return false;
    std::error_code error;
    auto current = path.root_path();
    // Visit parents before children so a junction cannot be followed before it is rejected.
    for (const auto &part : path.relative_path()) {
        current /= part;
        if (std::filesystem::is_symlink(std::filesystem::symlink_status(current, error)) || error)
            return false;
#ifdef _WIN32
        const auto flags = GetFileAttributesW(current.c_str());
        if (flags == INVALID_FILE_ATTRIBUTES || (flags & FILE_ATTRIBUTE_REPARSE_POINT))
            return false;
#endif
    }
    const auto resolved = std::filesystem::canonical(path, error);
    if (error || !std::filesystem::is_regular_file(resolved, error) || error)
        return false;
    for (const auto &root : roots) {
        const auto base = std::filesystem::weakly_canonical(root.lexically_normal(), error);
        if (error)
            continue;
        if (within(resolved, base))
            return true;
    }
    return false;
}
json inspect_gguf(const std::filesystem::path &path, const std::string &first_architecture) {
    std::ifstream file(path, std::ios::binary);
    uint32_t magic = 0, version = 0;
    uint64_t tensors = 0, keys = 0;
    file.read(reinterpret_cast<char *>(&magic), 4);
    file.read(reinterpret_cast<char *>(&version), 4);
    file.read(reinterpret_cast<char *>(&tensors), 8);
    file.read(reinterpret_cast<char *>(&keys), 8);
    valid(file.good() && magic == 0x46554747 && (version == 2 || version == 3) && tensors > 0 &&
              tensors < 1000000 && keys > 0 && keys < 1000000,
          "path", "Invalid GGUF header");
    const auto length = std::filesystem::file_size(path);
    gguf_init_params params{true, nullptr};
    auto *raw = gguf_init_from_file(path.string().c_str(), params);
    valid(raw != nullptr, "path", "Invalid GGUF metadata");
    std::unique_ptr<gguf_context, decltype(&gguf_free)> gguf(raw, gguf_free);
    const auto data = gguf_get_data_offset(raw);
    valid(data <= length, "path", "Truncated GGUF metadata");
    for (int64_t i = 0; i < gguf_get_n_tensors(raw); ++i) {
        const auto offset = gguf_get_tensor_offset(raw, i), size = gguf_get_tensor_size(raw, i);
        valid(offset <= length - data && size <= length - data - offset, "path",
              "Truncated GGUF tensor data");
    }
    const auto str = [&](const std::string &key) {
        const auto index = gguf_find_key(raw, key.c_str());
        return index >= 0 && gguf_get_kv_type(raw, index) == GGUF_TYPE_STRING
                   ? std::string(gguf_get_val_str(raw, index))
                   : std::string{};
    };
    const auto integer = [&](const std::string &key) -> uint64_t {
        const auto index = gguf_find_key(raw, key.c_str());
        if (index < 0)
            return 0;
        switch (gguf_get_kv_type(raw, index)) {
        case GGUF_TYPE_UINT32:
            return gguf_get_val_u32(raw, index);
        case GGUF_TYPE_UINT16:
            return gguf_get_val_u16(raw, index);
        case GGUF_TYPE_UINT64:
            return gguf_get_val_u64(raw, index);
        default:
            return 0;
        }
    };
    auto arch = str("general.architecture");
    if (gguf_find_key(raw, "general.architecture") < 0 && integer("split.no") > 0 &&
        integer("split.no") < integer("split.count"))
        arch = first_architecture;
    valid(!arch.empty(), "path", "GGUF architecture is missing");
    valid(arch != "dflash", "path", "DFlash is a draft artifact and cannot be imported as a chat model");
    json defaults = json::object();
    for (const auto &[gguf_key, api_key] :
         std::vector<std::pair<std::string, std::string>>{{"temp", "temperature"},
                                                          {"top_p", "top_p"},
                                                          {"top_k", "top_k"},
                                                          {"min_p", "min_p"},
                                                          {"penalty_repeat", "repeat_penalty"}}) {
        const auto index = gguf_find_key(raw, ("general.sampling." + gguf_key).c_str());
        if (index < 0)
            continue;
        const auto type = gguf_get_kv_type(raw, index);
        if (type == GGUF_TYPE_FLOAT32)
            defaults[api_key] = gguf_get_val_f32(raw, index);
        else if (type == GGUF_TYPE_UINT32)
            defaults[api_key] = gguf_get_val_u32(raw, index);
        else if (type == GGUF_TYPE_INT32)
            defaults[api_key] = gguf_get_val_i32(raw, index);
    }
    const auto file_type = integer("general.file_type");
    auto recommendation_warnings = json::array();
    for (auto it = defaults.begin(); it != defaults.end();) {
        try {
            const json probe = {{"model", "local/metadata-validation"},
                {"messages", json::array({{{"role", "user"}, {"content", ""}}})}, {it.key(), it.value()}};
            (void)parse_inference_request(probe, LLMConfig{}, 8192);
            ++it;
        } catch (const RequestError &) {
            recommendation_warnings.push_back(it.key());
            it = defaults.erase(it);
        }
    }
    json selected = json::object();
    for (int64_t i = 0; i < gguf_get_n_kv(raw); ++i) {
        const std::string key = gguf_get_key(raw, i);
        if (!key.starts_with(arch + ".")) continue;
        switch (gguf_get_kv_type(raw, i)) {
        case GGUF_TYPE_UINT32: selected[key] = gguf_get_val_u32(raw, i); break;
        case GGUF_TYPE_INT32: selected[key] = gguf_get_val_i32(raw, i); break;
        case GGUF_TYPE_FLOAT32: selected[key] = gguf_get_val_f32(raw, i); break;
        case GGUF_TYPE_BOOL: selected[key] = gguf_get_val_bool(raw, i); break;
        case GGUF_TYPE_ARRAY:
            if (gguf_get_arr_type(raw, i) == GGUF_TYPE_UINT32 && gguf_get_arr_n(raw, i) <= 8192) {
                auto values = json::array();
                const auto *elements = static_cast<const uint32_t *>(gguf_get_arr_data(raw, i));
                for (size_t j = 0; j < gguf_get_arr_n(raw, i); ++j) values.push_back(elements[j]);
                selected[key] = std::move(values);
            }
            break;
        default: break;
        }
    }
    json special = json::object();
    for (const char *token : {"bos", "eos", "eot", "padding", "separator", "unknown"}) {
        const std::string key = std::string("tokenizer.ggml.") + token + "_token_id";
        special[token] = gguf_find_key(raw, key.c_str()) >= 0 ? json(integer(key)) : json(nullptr);
    }
    json split_tensors = nullptr;
    const auto split_index = gguf_find_key(raw, "split.tensors.count");
    if (split_index >= 0) {
        const auto type = gguf_get_kv_type(raw, split_index);
        if (type == GGUF_TYPE_INT32)
            split_tensors = gguf_get_val_i32(raw, split_index);
        else
            split_tensors = integer("split.tensors.count");
        valid(split_tensors > 0, "path", "Invalid GGUF group tensor count");
    }
    json info = {{"architecture", arch},
            {"name", str("general.name")}, {"basename", str("general.basename")},
            {"size_label", str("general.size_label")}, {"model_type", str("general.type")},
            {"gguf_version", version},
            {"tensor_count", tensors}, {"split_tensor_count", split_tensors},
            {"context_train", integer(arch + ".context_length")},
            {"file_type", gguf_find_key(raw, "general.file_type") >= 0 ? json(file_type) : json(nullptr)},
            {"quantization", gguf_find_key(raw, "general.file_type") >= 0 ? json(llama_ftype_name(static_cast<llama_ftype>(file_type))) : json(nullptr)},
            {"template_sha256", sha256_text(str("tokenizer.chat_template"))},
            {"has_chat_template", !str("tokenizer.chat_template").empty()},
            {"tokenizer", str("tokenizer.ggml.model")}, {"special_tokens", special},
            {"architecture_metadata", selected},
            {"native_context_length", gguf_find_key(raw, (arch + ".context_length").c_str()) >= 0 ? json(integer(arch + ".context_length")) : json(nullptr)},
            {"layers", gguf_find_key(raw, (arch + ".block_count").c_str()) >= 0 ? json(integer(arch + ".block_count")) : json(nullptr)},
            {"has_ssm_state", gguf_find_key(raw, (arch + ".ssm.state_size").c_str()) >= 0},
            {"has_shared_layer_loops", gguf_find_key(raw, (arch + ".loop.count").c_str()) >= 0},
            {"runtime_modalities", json::array({"text"})},
            {"sampling_recommendations", defaults},
            {"sampling_recommendation_warnings", recommendation_warnings},
            {"split_count", integer("split.count")},
            {"split_no", integer("split.no")}};
    info["profile"] = describe_model_profile(info);
    const auto nextn = arch + ".nextn_predict_layers";
    const bool declared = gguf_find_key(raw, nextn.c_str()) >= 0;
    info["speculative_decoding"] = {{"default_mode", "disabled"}, {"runtime_supported", nullptr},
        {"nextn_layers", declared ? json(integer(nextn)) : json(nullptr)},
        {"mtp_status", declared && integer(nextn) > 0 ? "declared" : "unknown"}};
    if (arch == "qwen4exp") {
        json marker = {{"status", "unknown"}, {"sha256", nullptr}};
        const auto id = gguf_find_tensor(raw, "blk.40.indexer.k_norm.weight");
        if (id >= 0 && gguf_get_tensor_type(raw, id) == GGML_TYPE_F32 &&
            gguf_get_tensor_ne(raw, id)[0] == 128 && gguf_get_tensor_size(raw, id) == 512) {
            std::string bytes(512, '\0');
            file.seekg(static_cast<std::streamoff>(data + gguf_get_tensor_offset(raw, id)));
            valid(static_cast<bool>(file.read(bytes.data(), bytes.size())), "path", "Cannot read MTP marker");
            const auto digest = sha256_text(bytes);
            marker["sha256"] = digest;
            if (digest == "871dd0254ed1662b16a25c1c3db349da073d8f11723a8dd15480397c016ade0b")
                marker["status"] = "matches_2026_12_07";
        }
        info["mtp_head_marker"] = std::move(marker);
    }
    info["discovered_controls"] = json::object();
    const auto template_source = str("tokenizer.chat_template");
    if (!template_source.empty()) {
        try {
            const auto templates = common_chat_templates_init(nullptr, template_source);
            auto controls = describe_template_controls(templates.get());
            for (auto &[name, control] : controls.items()) {
                (void)name;
                control["runtime_supported"] = false;
                control["supported"] = false;
                control["runtime_validation"] = "model_not_loaded";
            }
            info["discovered_controls"] = std::move(controls);
        } catch (...) {
            info["template_detection_error"] = "Template controls could not be probed before loading";
        }
    }
    return info;
}
ModelManager::ModelManager(ServerStore &store, LocalInferenceService &inference,
                           std::vector<std::filesystem::path> roots, std::unique_ptr<HfTransport> transport)
    : store_(store), inference_(inference), roots_(std::move(roots)),
      http_(transport ? std::move(transport) : make_hf_transport()) {
    std::filesystem::create_directories(store.directory / "models");
    std::filesystem::create_directories(store.directory / "downloads" / "partial");
    roots_.push_back(store.directory / "models");
    for (const auto &old : store_.documents("import-roots"))
        roots_.push_back(old["path"].get<std::string>());
    for (const auto &root : roots_)
        store_.put_document("import-roots", sha256_text(root.string()), {{"path", root.string()}});
    auto manifests = store_.documents("models");
    std::set<std::string> reserved;
    for (const auto &manifest : manifests) {
        reserved.insert(manifest.at("id").get<std::string>());
        if (manifest.contains("public_id")) reserved.insert(manifest.at("public_id").get<std::string>());
    }
    // Existing IDs are reserved before allocating names so an alias cannot
    // shadow a registration. Persist each result before exposing the catalog.
    for (auto &manifest : manifests) {
        if (!manifest.contains("public_id")) {
            assign_public_identity(manifest, reserved);
            store_.put_document("models", manifest.at("admin_id").get<std::string>(), manifest);
        }
        activate(manifest);
    }
    for (auto job : store_.documents("downloads"))
        if (job["state"] == "downloading" || job["state"] == "queued") {
            job["state"] = "paused";
            job["error_code"] = "interrupted_restart";
            uint64_t bytes = 0;
            const auto folder = store_.directory / "downloads" / "partial" / job["id"].get<std::string>();
            for (size_t i = 0; i < job["files"].size(); ++i) {
                const auto partial = folder / (std::to_string(i) + ".part");
                const auto named =
                    folder / std::filesystem::path(job["files"][i]["filename"].get<std::string>()).filename();
                const auto path = std::filesystem::exists(partial) ? partial : named;
                if (safe_model_path(path, {store_.directory / "downloads" / "partial"})) {
                    const auto count = std::filesystem::file_size(path);
                    job["files"][i]["downloaded"] = count;
                    bytes += count;
                }
            }
            if (!std::filesystem::exists(store_.directory / "models" / job["id"].get<std::string>()))
                job["bytes_downloaded"] = bytes;
            store_.put_document("downloads", job["id"].get<std::string>(), job);
        }
    for (auto run : store_.documents("calibration-runs")) {
        if (run.value("state", "") == "calibrating" || run.value("state", "") == "finalizing") {
            run["state"] = "failed";
            run["reason"] = "interrupted_restart";
            store_.put_document("calibration-runs", run.at("admin_id").get<std::string>(), run);
        }
    }
    worker_ = std::jthread([this] { worker(); });
}
ModelManager::~ModelManager() {
    request_stop();
    if (worker_.joinable())
        worker_.join();
}
LLMConfig ModelManager::baseline_configuration(const json& manifest) const {
    return configured(manifest, inference_.defaults, inference_.cpu_only);
}
json ModelManager::capability_identity(const json& manifest) const {
    if (!inference_.calibration_environment) return nullptr;
    auto environment = inference_.calibration_environment();
    if (!environment.is_object() || !environment.contains("binary_sha256") ||
        !environment["binary_sha256"].is_string() || !is_hex(environment["binary_sha256"].get<std::string>(), 64))
        return nullptr;
    // Request defaults and allocation inputs do not establish template support.
    environment.erase("resources");
    environment.erase("sampling");
    const json identity = {{"environment", environment}, {"weights_sha256", manifest.at("sha256")},
        {"template_sha256", manifest.at("metadata").value("template_sha256", json(nullptr))}};
    return sha256_text(identity.dump());
}
json ModelManager::sanitized_model(json manifest) const {
    auto value = sanitized(std::move(manifest));
    value["capabilities"] = nullptr;
    value["capability_validation"] = "native_allocation_pending";
    try {
        const auto current = inference_.model(value.at("id").get<std::string>()).at("alfred");
        value["capabilities"] = current.at("capabilities");
        value["capability_validation"] = current.at("capability_validation");
    } catch (const RequestError&) {
        // Missing/changed models remain visible, without historical evidence.
    }
    return value;
}
void ModelManager::apply_calibration(LLMConfig& config, const json& manifest, const json& record) const {
    const auto automatic = manifest.at("resources").value("automatic_parameters", std::vector<std::string>{});
    if (config.load_profile != "manual" && (!config.n_ctx || !automatic.empty())) {
        if (record["state"] == "valid") {
            if (!config.n_ctx && (config.load_profile == "auto" || config.load_profile == "performance"))
                config.calibrated_context = record.at("record").at("allocated_context").get<int>();

            const auto& measured = record.at("record");
            config.calibration_evidence = {{"record_fingerprint", sha256_text(measured.dump())},
                {"workload", measured.value("workload", std::string("short_chat"))},
                {"fixture_version", measured.value("fixture_version", std::string("legacy_short_identifier_v1"))},
                {"quality_scope", "verified fixture only; not full-window validation"},
                {"automatic_parameters", automatic}, {"selection_policy_version", 2},
                {"optimization_objective", record.at("optimization_objective")}, {"selection_criterion", record.at("selection_criterion")},
                {"fallback_resources", calibration_policy::resources(config)}, {"selected_resources", json::object()},
                {"selection_state","selected"},{"expected_execution", measured.value("execution_contract",json(nullptr))}};
            const auto inputs = measured.value("resource_inputs", measured.at("allocation").at("effective"));
            json chosen = json::object();
            for (const auto& field : automatic) if (inputs.contains(field)) chosen[field] = inputs.at(field);
            calibration_policy::apply(config, chosen);
            config.calibration_evidence["selected_resources"] = chosen;
        }
    }
}
void ModelManager::activate(const json &manifest) {
    auto paths = roots_;
    auto files = manifest["files"];
    auto check = [files, paths] {
        for (const auto &file : files) {
            const std::filesystem::path path = file["path"].get<std::string>();
            if (!safe_model_path(path, paths) ||
                std::filesystem::file_size(path) != file["size_bytes"].get<uint64_t>() ||
                mtime(path) != file["mtime"].get<int64_t>())
                throw RequestError("Registered model file changed; import it again", "model", "model_changed",
                                   409);
        }
    };
    auto metadata = manifest.value("metadata", json::object());
    const auto current_capability_identity = capability_identity(manifest);
    const auto inspection_identity = current_capability_identity;
    if (metadata.value("profile", json::object()).value("registry_version", 0) < 2 ||
        (metadata.value("architecture", "") == "qwen4exp" && !metadata.contains("mtp_head_marker")) ||
        (!inspection_identity.is_null() && metadata.value("runtime_inspection_identity", json(nullptr)) != inspection_identity)) {
        // Upgrade only descriptive metadata from an unchanged approved file.
        // Persistent sampling/resource choices are preserved byte-for-byte.
        try {
            check();
            const std::filesystem::path path = manifest.at("path").get<std::string>();
            const auto inspected = inspect_gguf(path);
            // Preserve the validated tensor count across all registered shards.
            const auto total = metadata.value("tensor_count", inspected.at("tensor_count"));
            metadata.update(inspected);
            metadata["tensor_count"] = total;
            metadata["runtime_inspection_identity"] = inspection_identity;
            auto upgraded = manifest;
            upgraded["metadata"] = metadata;
            store_.put_document("models", manifest.at("admin_id").get<std::string>(), upgraded);
        } catch (...) {
            // Keep missing/changed models in the catalog so validation can
            // return its existing controlled error when selected.
        }
    }
    metadata["runtime_inspection_current"] = !inspection_identity.is_null() &&
        metadata.value("runtime_inspection_identity", json(nullptr)) == inspection_identity;
    metadata["legacy_default_keys"] = json::array();
    const auto explicit_keys = manifest.value("explicit_default_keys", std::vector<std::string>{});
    const auto stored_defaults = manifest.value("defaults", json::object());
    for (const auto &[key, value] : stored_defaults.items()) {
        (void)value;
        if (std::find(explicit_keys.begin(), explicit_keys.end(), key) == explicit_keys.end())
            metadata["legacy_default_keys"].push_back(key);
    }
    auto effective_manifest = manifest;
    effective_manifest["metadata"] = metadata;
    auto config = configured(effective_manifest, inference_.defaults, inference_.cpu_only);
    const auto record = calibration_for_manifest(effective_manifest);
    apply_calibration(config, effective_manifest, record);
    const auto selected_calibration = config.calibration_evidence.is_object()
        ? record.at("record").value("created_at", json(nullptr)) : json(nullptr);
    const auto automatic = manifest.at("resources").value("automatic_parameters", std::vector<std::string>{});
    if (inference_.calibration_environment) {
        const auto id = manifest.at("admin_id").get<std::string>();
        auto identity = calibration_identity(effective_manifest);
        identity["configured_tunable_resources"] = calibration_policy::resources(config);
        identity["automatic_parameters"] = automatic;
        identity["revision"] = manifest.value("revision", uint64_t{1});
        identity["requested_context"] = config.n_ctx;
        identity["calibration_created_at"] = selected_calibration;
        identity["calibration_record_fingerprint"] = config.calibration_evidence.is_object()
            ? config.calibration_evidence.value("record_fingerprint", json(nullptr)) : json(nullptr);
        identity["planning_policy"] = 2;
        config.placement_identity = sha256_text(identity.dump());
        const auto fingerprint = config.placement_identity;
        config.read_placement_candidate = [store = &store_, id, fingerprint]() -> json {
            try {
                const auto saved = store->document("placement-candidates-v2", id);
                if (saved.is_null()) return nullptr;
                if (!saved.is_object() || saved.value("schema_version", 0) != 2 ||
                    saved.value("identity", "") != fingerprint || !saved.contains("candidate") ||
                    saved.value("checksum", "") != sha256_text(saved.at("candidate").dump()))
                    return {{"invalid", true}};
                return saved.at("candidate");
            } catch (const RequestError& error) {
                if (error.status == 404) return nullptr;
                return {{"invalid", true}};
            } catch (const std::exception&) { return {{"invalid", true}}; }
        };
        config.write_placement_candidate = [store = &store_, id, fingerprint](const json& candidate) {
            if (candidate.is_null()) { store->erase_document("placement-candidates-v2", id); return; }
            store->put_document("placement-candidates-v2", id, {{"schema_version", 2},
                {"identity", fingerprint}, {"candidate", candidate}, {"checksum", sha256_text(candidate.dump())}});
        };
    }
    const auto saved_capabilities = manifest.value("capabilities", json(nullptr));
    const bool compatible_capabilities = !current_capability_identity.is_null() && saved_capabilities.is_object() &&
        manifest.value("capabilities_identity", json(nullptr)) == current_capability_identity &&
        manifest.contains("capabilities_sha256") && manifest["capabilities_sha256"].is_string() &&
        manifest["capabilities_sha256"].get<std::string>() == sha256_text(saved_capabilities.dump());
    RegisteredModel registration{manifest["id"].get<std::string>(), config,
                               compatible_capabilities ? saved_capabilities : json(nullptr),
                               manifest.value("revision", uint64_t{1}), std::move(check),
                               metadata,
                               manifest.value("defaults", json::object()),
                               manifest.value("resources", json::object()),
                               manifest.at("public_id").get<std::string>(),
                               manifest.at("display_name").get<std::string>()};
    // A historical slot is a discovery hint only. Never feed it to the planner.
    if (!config.n_ctx && inference_.calibration_environment) {
        const auto id = manifest.at("admin_id").get<std::string>();
        auto identity = calibration_identity(effective_manifest);
        identity["configured_tunable_resources"] = calibration_policy::resources(config);
        identity["automatic_parameters"] = automatic;
        identity["revision"] = registration.revision;
        identity["profile"] = config.load_profile;
        identity["context_limit"] = config.context_limit;
        const auto fingerprint = sha256_text(identity.dump());
        try {
            const auto saved = store_.document("context-history", id);
            if (saved.is_object() && saved.contains("identity") && saved.at("identity") == fingerprint &&
                saved.contains("slot") && saved.at("slot").is_number_integer() &&
                saved.at("slot") > 0 && saved.at("slot") <= config.context_limit)
                registration.persisted_context = saved.at("slot").get<int>();
        } catch (const RequestError &error) {
            if (error.status != 404) throw;
        }
        registration.observe_context = [store = &store_, id, fingerprint](int slot, const json &plan) {
            if (slot <= 0) return;
            store->put_document("context-history", id, {
                {"identity", fingerprint}, {"slot", slot}, {"observed_at", ServerStore::now()},
                {"effective", plan.value("effective", json(nullptr))},
                {"placement", plan.value("allocated_memory", json(nullptr))}});
        };
    }
    inference_.register_model(std::move(registration));
}
json ModelManager::import_model(const std::filesystem::path &requested, const std::string &id,
                                const json &source, bool managed, const std::function<void()> &tick,
                                const json &expected_files) {
    std::lock_guard lock(mutex_);
    require_no_calibration();
    valid(safe_model_path(requested, roots_), "path",
          "Import path is outside approved roots or traverses a link");
    const auto path = std::filesystem::canonical(requested);
    valid(path.extension() == ".gguf", "path", "Only complete GGUF files may be imported");
    json previous;
    for (const auto &old : store_.documents("models"))
        if (old["path"] == path.string()) {
            if (!id.empty() && old["id"] != id)
                throw RequestError("This file already has a stable model ID", "id", "model_conflict", 409);
            previous = old;
            bool unchanged = true;
            for (const auto &entry : old["files"]) {
                const std::filesystem::path part = entry["path"].get<std::string>();
                if (!safe_model_path(part, roots_) ||
                    std::filesystem::file_size(part) != entry["size_bytes"].get<uint64_t>() ||
                    mtime(part) != entry["mtime"].get<int64_t>()) {
                    unchanged = false;
                    break;
                }
            }
            if (unchanged && expected_files.empty())
                return sanitized_model(old);
        }
    auto metadata = inspect_gguf(path);
    json files = json::array();
    std::vector<std::filesystem::path> parts{path};
    const auto count = metadata["split_count"].get<uint64_t>();
    if (count > 1) {
        valid(count <= 99999 && metadata["split_no"] == 0, "path",
              "Import the first shard of a complete split GGUF");
        std::smatch match;
        const auto filename = path.filename().string();
        valid(std::regex_match(filename, match, std::regex(R"((.*)-00001-of-([0-9]{5})\.gguf)")), "path",
              "Invalid shard name");
        valid(std::stoull(match[2]) == count, "path");
        parts.clear();
        uint64_t group_tensors = 0;
        json declared_tensors = metadata.at("split_tensor_count");
        for (uint64_t i = 1; i <= count; ++i) {
            auto number = std::to_string(i);
            number.insert(0, 5 - number.size(), '0');
            auto part =
                path.parent_path() / (match[1].str() + "-" + number + "-of-" + match[2].str() + ".gguf");
            valid(safe_model_path(part, roots_), "path", "Missing or unsafe GGUF shard");
            auto info = i == 1 ? metadata : inspect_gguf(part, metadata.at("architecture").get<std::string>());
            valid(info["split_count"] == count && info["split_no"] == i - 1 &&
                      info["architecture"] == metadata["architecture"],
                  "path", "GGUF shard identity mismatch");
            const auto &declared = info.at("split_tensor_count");
            if (!declared.is_null()) {
                valid(declared_tensors.is_null() || declared_tensors == declared, "path",
                      "Conflicting GGUF group tensor counts");
                declared_tensors = declared;
            }
            group_tensors += info.at("tensor_count").get<uint64_t>();
            if (i > 1 && info.contains("mtp_head_marker") && !info["mtp_head_marker"]["sha256"].is_null())
                metadata["mtp_head_marker"] = info["mtp_head_marker"];
            parts.push_back(part);
        }
        valid(declared_tensors.is_null() || declared_tensors == group_tensors, "path",
              "Incomplete GGUF group tensor count");
        metadata["tensor_count"] = group_tensors;
    }
    valid(expected_files.empty() || expected_files.size() == parts.size(),
          "files", "Published GGUF group differs from its download manifest");
    uint64_t total = 0;
    std::string identity;
    for (const auto &part : parts) {
        const auto size = std::filesystem::file_size(part);
        const auto before = mtime(part);
        const auto hash = sha256_file(part, tick);
        valid(size == std::filesystem::file_size(part) && before == mtime(part), "path",
              "Model changed during import");
        if (!expected_files.empty()) {
            const auto &expected = expected_files.at(files.size());
            valid(part.filename() == std::filesystem::path(expected.at("filename").get<std::string>()).filename() &&
                  expected.at("size_bytes") == size, "files", "Published GGUF differs from its download manifest");
            if (expected.at("sha256").is_string()) {
                auto digest = expected.at("sha256").get<std::string>();
                std::transform(digest.begin(), digest.end(), digest.begin(),
                               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (hash != digest)
                    throw RequestError("Published GGUF hash mismatch", "files", "hash_mismatch", 422);
            }
        }
        files.push_back({{"path", part.string()},
                         {"filename", part.filename().string()},
                         {"size_bytes", size},
                         {"mtime", before},
                         {"sha256", hash}});
        total += size;
        identity += hash;
    }
    std::set<std::string> reserved;
    for (const auto &old : store_.documents("models")) {
        if (old["path"] == path.string()) continue;
        reserved.insert(old.at("id").get<std::string>());
        reserved.insert(old.at("public_id").get<std::string>());
    }
    const auto model_id = previous.is_object() ? previous["id"].get<std::string>()
                          : id.empty()         ? available_id(local_id(path.stem().string()), identity, reserved)
                                               : id;
    valid(std::regex_match(model_id, std::regex(R"(local/[a-z0-9][a-z0-9._-]{0,191})")), "id");
    if (reserved.contains(model_id))
        throw RequestError("Model ID already exists", "id", "model_conflict", 409);
    auto defaults = metadata["sampling_recommendations"];
    auto warnings = json::array();
    for (auto it = defaults.begin(); it != defaults.end();) {
        json body = {{"model", model_id},
                     {"messages", json::array({{{"role", "user"}, {"content", ""}}})},
                     {it.key(), it.value()}};
        try {
            parse_inference_request(body, inference_.defaults, inference_.output_limit);
            ++it;
        } catch (const RequestError &) {
            warnings.push_back(it.key());
            it = defaults.erase(it);
        }
    }
    json manifest = {
        {"admin_id", "mdl_" + secure_random_hex(8)},
        {"id", model_id},
        {"path", path.string()},
        {"filename", path.filename().string()},
        {"size_bytes", std::filesystem::file_size(path)},
        {"total_size_bytes", total},
        {"mtime", mtime(path)},
        {"files", files},
        {"sha256", parts.size() == 1 ? files[0]["sha256"].get<std::string>() : sha256_text(identity)},
        {"hash_kind", parts.size() == 1 ? "file_sha256" : "ordered_shard_hashes_sha256"},
        {"managed", managed},
        {"source", source},
        {"metadata", metadata},
        {"defaults", json::object()},
        {"explicit_default_keys", json::array()},
        {"default_warnings", warnings},
        {"resources", json::object()},
        {"capabilities", nullptr},
        {"revision", 1},
        {"installed", true}};
    assign_public_identity(manifest, reserved);
    for (const auto &old : store_.documents("models"))
        if (old["path"] == path.string()) {
            manifest["public_id"] = old.at("public_id");
            manifest["display_name"] = old.at("display_name");
            manifest["admin_id"] = old["admin_id"];
            manifest["revision"] = old.value("revision", uint64_t{1}) + 1;
            manifest["defaults"] = old["defaults"];
            manifest["resources"] = old.value("resources", json::object());
            if (old.contains("explicit_default_keys")) manifest["explicit_default_keys"] = old["explicit_default_keys"];
        }
    // Re-importing changed bytes may change native controls. Validate retained
    // preferences before replacing the durable record or active registration.
    (void)configured(manifest, inference_.defaults, inference_.cpu_only);
    store_.put_document("models", manifest["admin_id"].get<std::string>(), manifest);
    activate(manifest);
    return sanitized_model(manifest);
}
json ModelManager::models() {
    std::lock_guard lock(mutex_);
    auto result = json::array();
    const auto status = inference_.status();
    for (const auto &manifest : store_.documents("models")) {
        auto value = sanitized_model(manifest);
        value["loaded"] =
            status["state"] == "processing" ? json(nullptr) : json(status["loaded_model"] == manifest["id"]);
        bool installed = true;
        for (const auto &file : manifest["files"]) {
            const std::filesystem::path path = file["path"].get<std::string>();
            if (!safe_model_path(path, roots_) ||
                std::filesystem::file_size(path) != file["size_bytes"].get<uint64_t>() ||
                mtime(path) != file["mtime"].get<int64_t>()) {
                installed = false;
                break;
            }
        }
        value["context"] = nullptr;
        if (installed) {
            try {
                value["context"] = inference_.model(manifest.at("id").get<std::string>()).at("alfred").at("context");
            } catch (const RequestError &) {
                // A file can disappear between the disk check and registry validation.
            }
        }
        value["installed"] = installed;
        value["disk_state"] = installed ? "validated" : "missing_or_changed";
        result.push_back(value);
    }
    return {{"data", result}, {"runtime", status}};
}
json ModelManager::model(const std::string &id) {
    std::lock_guard lock(mutex_);
    return sanitized_model(store_.document("models", id));
}
json ModelManager::plan(const std::string &id) {
    std::lock_guard lock(mutex_);
    require_no_calibration();
    const auto manifest = store_.document("models", id);
    return inference_.resource_plan(manifest.at("id").get<std::string>());
}
json ModelManager::configuration(const std::string &id) {
    std::lock_guard lock(mutex_);
    const auto manifest = store_.document("models", id);
    json defaults = json::object();
    const auto default_trace = describe_load_configuration(inference_.defaults, json::object(), json::object(), inference_.cpu_only);
    for (const auto& [key, value] : default_trace.items())
        defaults[key] = value.at("configured");
    return {{"admin_id", id}, {"revision", manifest.at("revision")}, {"resources", manifest.at("resources")},
        {"parameters", resource_parameter_schema(inference_.defaults.context_limit, inference_.cpu_only)}, {"defaults", defaults},
        {"configuration", inference_.configuration(manifest.at("id").get<std::string>())},
        {"lifecycle", "next_load"}, {"configuration_api", 2}, {"draft_preview_api", 1},
        {"calibration_selection_api", 1}, {"optimization_objectives", calibration_policy::optimization_objectives},
        {"calibration_execution_api",1},
        {"optimization_objective", manifest.at("resources").value("optimization_objective", std::string("balanced"))}};
}
json ModelManager::preview(const std::string& id, const json& patch) {
    std::lock_guard lock(mutex_);
    require_no_calibration();
    valid(patch.is_object() && patch.size() <= 22, "body");
    const auto saved = store_.document("models", id);
    valid(patch.contains("if_revision") && (patch["if_revision"].is_number_unsigned() ||
        (patch["if_revision"].is_number_integer() && patch["if_revision"].get<int64_t>() >= 0)), "if_revision");
    if (patch["if_revision"] != saved.at("revision"))
        throw RequestError("Model preferences changed", "if_revision", "configuration_conflict", 409);
    const auto candidate = patched_configuration(saved, patch);
    auto config = baseline_configuration(candidate);
    const auto record = calibration_for_manifest(candidate);
    apply_calibration(config, candidate, record);
    auto result = inference_.preview_resource_plan(saved.at("id").get<std::string>(), config);
    result["scope"] = "draft";
    result["saved_revision"] = saved.at("revision");
    result["draft_patch"] = patch;
    result["configuration"] = describe_load_configuration(config, result, candidate.at("resources"), inference_.cpu_only);
    result["preferences_persisted"] = false;
    result["calibration_state"] = record.at("state");
    return result;
}
void ModelManager::remove(const std::string &id, bool physical) {
    std::lock_guard lock(mutex_);
    require_no_calibration();
    const auto manifest = store_.document("models", id);
    if (physical && !manifest.value("managed", false))
        throw RequestError("Imported originals cannot be deleted through this API", {}, "unmanaged_model",
                           403);
    if (physical) {
        const auto registrations = store_.documents("models");
        for (const auto &file : manifest["files"]) {
            const std::filesystem::path path = file["path"].get<std::string>();
            if (std::filesystem::exists(path))
                valid(safe_model_path(path, {store_.directory / "models"}), "path", "Unsafe deletion path");
            for (const auto &other : registrations) {
                if (other.at("admin_id") == id) continue;
                for (const auto &entry : other.at("files")) {
                    const std::filesystem::path referenced = entry.at("path").get<std::string>();
                    if (std::filesystem::exists(path) && std::filesystem::exists(referenced) &&
                        std::filesystem::equivalent(path, referenced))
                        throw RequestError("Another model references this file", "delete_file", "model_file_shared", 409);
                }
            }
        }
    }
    inference_.unregister_model(manifest["id"].get<std::string>());
    if (physical)
        for (const auto &file : manifest["files"]) {
            const std::filesystem::path path = file["path"].get<std::string>();
            if (std::filesystem::exists(path))
                std::filesystem::remove(path);
        }
    store_.erase_document("context-history", id);
    store_.erase_document("placement-candidates-v2", id);
    store_.erase_document("calibrations", id);
    store_.erase_document("calibration-runs", id);
    store_.erase_document("models", id);
}
void ModelManager::load(const std::string &id) {
    std::lock_guard lock(mutex_);
    require_no_calibration();
    auto manifest = store_.document("models", id);
    auto prepared = inference_.prepare({{"model", manifest["id"]},
                                        {"messages", json::array({{{"role", "user"}, {"content", ""}}})},
                                        {"max_completion_tokens", 1}},
                                       "administration");
    const auto capabilities = inference_.model(manifest["id"].get<std::string>())["alfred"]["capabilities"];
    const auto identity = capability_identity(manifest);
    // Preserve bounded historical snapshots without treating them as current.
    if (manifest.value("capabilities", json(nullptr)).is_object() &&
        (manifest["capabilities"] != capabilities || manifest.value("capabilities_identity", json(nullptr)) != identity)) {
        auto history = manifest.value("capability_history", json::array());
        if (!history.is_array()) history = json::array();
        history.push_back({{"identity", manifest.value("capabilities_identity", json(nullptr))},
            {"capabilities", manifest["capabilities"]}});
        while (history.size() > 4) history.erase(history.begin());
        manifest["capability_history"] = std::move(history);
    }
    manifest["capabilities"] = capabilities;
    manifest["capabilities_identity"] = identity;
    manifest["capabilities_sha256"] = sha256_text(capabilities.dump());
    store_.put_document("models", id, manifest);
}
void ModelManager::unload(const std::string &id) {
    std::lock_guard lock(mutex_);
    require_no_calibration();
    auto manifest = store_.document("models", id);
    inference_.unload_model(manifest["id"].get<std::string>());
}
json ModelManager::patched_configuration(json manifest, const json& patch) const {
    // Selecting an automatic profile clears stale placement constraints. A
    // caller can still supply either constraint explicitly in the same patch.
    if (patch.contains("preserve_resource_overrides"))
        valid(patch["preserve_resource_overrides"].is_boolean(), "preserve_resource_overrides");
    if (patch.contains("load_profile") && patch["load_profile"] != "manual" &&
        !patch.value("preserve_resource_overrides", false)) {
        manifest["resources"]["n_ctx"] = 0;
        manifest["resources"]["n_gpu_layers"] = -1;
    }
    auto automatic = manifest["resources"].value("automatic_parameters", std::vector<std::string>{});
    if (patch.contains("automatic_parameters")) {
        valid(patch["automatic_parameters"].is_array() && patch["automatic_parameters"].size() <= 6, "automatic_parameters");
        for (const auto& field : patch["automatic_parameters"]) valid(field.is_string(), "automatic_parameters");
        automatic = patch["automatic_parameters"].get<std::vector<std::string>>();
        std::sort(automatic.begin(), automatic.end());
        valid(std::adjacent_find(automatic.begin(), automatic.end()) == automatic.end(), "automatic_parameters");
        for (const auto& field : automatic) {
            valid(calibration_policy::contains(calibration_policy::resource_fields, field), "automatic_parameters");
            valid(!patch.contains(field) || patch[field].is_null(), "automatic_parameters",
                "A parameter cannot be explicit and automatic in the same update");
        }
        manifest["resources"]["automatic_parameters"] = automatic;
    }
    for (const auto &[name, value] : patch.items()) {
        if (name == "preserve_resource_overrides") continue;
        // Remove only this preference. Zero/-1 remain explicit planner/runtime
        // sentinels, whereas null inherits the server's real configured default.
        static const std::set<std::string> independent = {"n_ctx", "n_gpu_layers", "n_batch", "n_ubatch",
            "n_threads", "n_threads_batch", "cache_type_k", "cache_type_v", "flash_attn",
            "offload_kqv", "op_offload", "use_mmap", "use_mlock", "fit_margin_bytes", "fit_min_context"};
        if (independent.contains(name) && value.is_null()) {
            if (!patch.contains("automatic_parameters")) std::erase(automatic, name);
            manifest["resources"].erase(name);
            if (manifest["resources"].contains("automatic_parameters"))
                manifest["resources"]["automatic_parameters"] = automatic;
            continue;
        }
        if (calibration_policy::contains(calibration_policy::resource_fields, name)) {
            if (!patch.contains("automatic_parameters")) {
                std::erase(automatic, name);
                if (manifest["resources"].contains("automatic_parameters"))
                    manifest["resources"]["automatic_parameters"] = automatic;
            }
            if (value.is_null()) { manifest["resources"].erase(name); continue; }
        }
        if (name == "if_revision") continue;
        if (name == "automatic_parameters") {
            continue;
        } else if (name == "optimization_objective") {
            if (value.is_null()) manifest["resources"].erase(name);
            else {
                valid(value.is_string() && calibration_policy::contains(calibration_policy::optimization_objectives, value.get<std::string>()), name.c_str());
                manifest["resources"][name] = value;
            }
        } else if (name == "calibration_budget") {
            valid(value.is_number_integer() && (value == 96 || value == 192 || value == 256 || value == 512), name.c_str());
            manifest["resources"][name] = value;
        } else if (name == "display_name") {
            valid(value.is_string(), "display_name");
            const auto label = value.get<std::string>();
            valid(label.find_first_not_of(' ') != std::string::npos && label.size() <= 256 &&
                  std::none_of(label.begin(), label.end(), [](unsigned char c) { return c < 32 || c == 127; }),
                  "display_name");
            manifest["display_name"] = label;
        } else if (name == "enable_thinking" || name == "reasoning_effort") {
            if (value.is_null()) {
                manifest["defaults"].erase(name);
                auto keys = manifest.value("explicit_default_keys", std::vector<std::string>{});
                std::erase(keys, name);
                manifest["explicit_default_keys"] = keys;
            } else {
                manifest["defaults"][name] = value;
                auto keys = manifest.value("explicit_default_keys", std::vector<std::string>{});
                if (std::find(keys.begin(), keys.end(), name) == keys.end()) keys.push_back(name);
                manifest["explicit_default_keys"] = keys;
            }
        } else if (name == "n_ctx" || name == "n_gpu_layers" || name == "n_batch" || name == "n_ubatch" ||
            name == "n_threads" || name == "n_threads_batch") {
            valid(value.is_number_integer(), name.c_str());
            const auto n = value.get<int64_t>();
            valid(n >= (name == "n_gpu_layers" ? -1 : 0) && n <= (name == "n_ctx" ? inference_.defaults.context_limit : 8192) && (name != "n_ctx" || n == 0 || n >= 512) &&
                      (name != "n_batch" || n > 0),
                  name.c_str());
            manifest["resources"][name] = value;
        } else if (name == "load_profile") {
            valid(value == "manual" || value == "auto" || value == "performance" || value == "long_context", name.c_str());
            manifest["resources"][name] = value;
        } else if (name == "calibration_workload") {
            valid(value.is_string() && calibration_policy::contains(calibration_policy::workloads, value.get<std::string>()), name.c_str());
            manifest["resources"][name] = value;
        } else if (name == "fit_margin_bytes") {
            valid(value.is_number_integer() && value.get<double>() >= 0 && value.get<double>() <= 1099511627776.0, name.c_str());
            manifest["resources"][name] = value;
        } else if (name == "fit_min_context") {
            valid(value.is_number_integer() && value.get<double>() >= 512 && value.get<double>() <= inference_.defaults.context_limit, name.c_str());
            manifest["resources"][name] = value;
        } else if (name == "flash_attn") {
            valid(value.is_number_integer() && value.get<double>() >= -1 && value.get<double>() <= 1, name.c_str());
            manifest["resources"][name] = value;
        } else if (name == "offload_kqv" || name == "op_offload" || name == "use_mmap" || name == "use_mlock") {
            valid(value.is_boolean(), name.c_str());
            manifest["resources"][name] = value;
        } else if (name == "cache_type_k" || name == "cache_type_v") {
            valid(value.is_string() && (value == "f16" || value == "q8_0" || value == "q4_0"), name.c_str());
            manifest["resources"][name] = value;
        } else {
            static const std::set<std::string> allowed = {
                "temperature",    "top_p",         "top_k", "min_p",
                "repeat_penalty", "repeat_last_n", "seed",  "max_completion_tokens",
                "presence_penalty", "frequency_penalty"};
            valid(allowed.contains(name), name.c_str());
            auto keys = manifest.value("explicit_default_keys", std::vector<std::string>{});
            if (value.is_null()) {
                manifest["defaults"].erase(name);
                std::erase(keys, name);
            } else {
                manifest["defaults"][name] = value;
                if (std::find(keys.begin(), keys.end(), name) == keys.end()) keys.push_back(name);
            }
            manifest["explicit_default_keys"] = keys;
        }
    }
    (void)configured(manifest, inference_.defaults, inference_.cpu_only);
    return manifest;
}
json ModelManager::settings(const std::string &id, const json &patch) {
    std::lock_guard lock(mutex_);
    require_no_calibration();
    valid(patch.is_object(), "body");
    auto manifest = store_.document("models", id);
    if (patch.contains("if_revision")) {
        valid(patch["if_revision"].is_number_unsigned() || (patch["if_revision"].is_number_integer() && patch["if_revision"].get<int64_t>() >= 0), "if_revision");
        if (patch["if_revision"] != manifest.at("revision"))
            throw RequestError("Model preferences changed", "if_revision", "configuration_conflict", 409);
    }
    manifest = patched_configuration(std::move(manifest), patch);
    manifest["revision"] = manifest.value("revision", uint64_t{1}) + 1;
    store_.put_document("models", id, manifest);
    activate(manifest);
    return sanitized_model(manifest);
}
json ModelManager::search(const std::string &query) {
    valid(!query.empty() && query.size() <= 256, "query");
    std::lock_guard lock(network_mutex_);
    auto result =
        http_->get_json("https://huggingface.co/api/models?filter=gguf&search=" + url_encode(query) +
                        "&limit=20&sort=downloads&direction=-1");
    valid(result.is_array(), "catalog", "Unexpected catalog response");
    auto repos = json::array();
    for (const auto &row : result)
        if (row.is_object() && row.contains("id") && row["id"].is_string() &&
            repo_ok(row["id"].get<std::string>()))
            repos.push_back({{"id", row["id"]},
                             {"downloads", row.value("downloads", json(nullptr))},
                             {"likes", row.value("likes", json(nullptr))},
                             {"gated", row.value("gated", json(nullptr))}});
    return {{"data", repos}};
}
json ModelManager::files(const std::string &repo, const std::string &revision) {
    valid(repo_ok(repo), "repo");
    valid(!revision.empty() && revision.size() <= 128 && safe_relative(revision), "revision");
    std::lock_guard lock(network_mutex_);
    const auto metadata = http_->get_json("https://huggingface.co/api/models/" + url_encode(repo, true) +
                                          "/revision/" + url_encode(revision));
    valid(metadata.is_object() && metadata.contains("sha") && metadata["sha"].is_string() &&
              is_hex(metadata["sha"].get<std::string>(), 40),
          "revision", "Catalog did not resolve an immutable revision");
    const auto commit = metadata["sha"].get<std::string>();
    auto entries = http_->get_json("https://huggingface.co/api/models/" + url_encode(repo, true) + "/tree/" +
                                   commit + "?recursive=true&limit=1000");
    valid(entries.is_array(), "catalog");
    auto rows = json::array();
    for (const auto &row : entries)
        if (row.is_object() && row.value("type", json{}) == "file" && row.contains("path") &&
            row["path"].is_string()) {
            auto path = row["path"].get<std::string>();
            if (!safe_relative(path) || !path.ends_with(".gguf"))
                continue;
            json hash = nullptr;
            if (row.contains("lfs") && row["lfs"].is_object() && row["lfs"].contains("oid") &&
                row["lfs"]["oid"].is_string() && is_hex(row["lfs"]["oid"].get<std::string>(), 64))
                hash = row["lfs"]["oid"];
            rows.push_back({{"repo", repo},
                            {"filename", path},
                            {"revision", commit},
                            {"size_bytes", row.value("size", json(nullptr))},
                            {"sha256", hash}});
        }
    const auto card = metadata.value("cardData", json::object());
    const json license = card.is_object() ? card.value("license", json(nullptr)) : json(nullptr);
    return {{"repo", repo},
            {"revision", commit},
            {"license", license},
            {"data", rows},
            {"pagination", "First 1000 entries; select a repository with a bounded GGUF file list"}};
}
} // namespace alfred
