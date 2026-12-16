#include "alfred/model_manager.h"
#include "alfred/server_security.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <fstream>
#include <ggml.h>
#include <gguf.h>
#include <iostream>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#include <winioctl.h>
#endif

using namespace alfred;
static void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}
template <class F> static void rejected(F work, int status = 400) {
    try {
        work();
    } catch (const RequestError &e) {
        check(e.status == status, "wrong rejection status");
        return;
    }
    throw std::runtime_error("unsafe operation accepted");
}
static void fixture(const std::filesystem::path &path, int shard = -1,
                    const std::string &architecture = "llama", const std::string &name = {},
                    const std::string &chat_template = {}) {
    ggml_init_params params{4 * 1024 * 1024, nullptr, false};
    auto *tensors = ggml_init(params);
    check(tensors != nullptr, "fixture ggml init");
    auto *tensor = ggml_new_tensor_1d(tensors, GGML_TYPE_F32, 524288);
    ggml_set_name(tensor, "fixture.weight");
    std::memset(tensor->data, 0, ggml_nbytes(tensor));
    auto *gguf = gguf_init_empty();
    if (!architecture.empty()) gguf_set_val_str(gguf, "general.architecture", architecture.c_str());
    gguf_set_val_u32(gguf, (architecture + ".context_length").c_str(), 4096);
    if (!name.empty()) gguf_set_val_str(gguf, "general.name", name.c_str());
    if (!chat_template.empty()) gguf_set_val_str(gguf, "tokenizer.chat_template", chat_template.c_str());
    if (architecture == "llama") {
        gguf_set_val_f32(gguf, "general.sampling.temp", 0.4f);
        gguf_set_val_u32(gguf, "general.sampling.top_k", 0);
        gguf_set_val_f32(gguf, "general.sampling.top_p", 1.5f); // invalid metadata recommendation
    }
    if (shard >= 0) {
        gguf_set_val_i32(gguf, "split.tensors.count", 2);
        gguf_set_val_u16(gguf, "split.count", 2);
        gguf_set_val_u16(gguf, "split.no", static_cast<uint16_t>(shard));
    }
    gguf_add_tensor(gguf, tensor);
    check(gguf_write_to_file(gguf, path.string().c_str(), false), "fixture GGUF write");
    gguf_free(gguf);
    ggml_free(tensors);
}
static bool junction(const std::filesystem::path &path, const std::filesystem::path &target) {
#ifdef _WIN32
    std::filesystem::create_directory(path);
    const auto handle = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "open junction fixture");
    const auto print = target.wstring(), substitute = L"\\??\\" + print;
    const size_t names = (substitute.size() + print.size() + 2) * sizeof(wchar_t);
    std::vector<unsigned char> buffer(16 + names, 0);
    *reinterpret_cast<ULONG *>(buffer.data()) = IO_REPARSE_TAG_MOUNT_POINT;
    auto *words = reinterpret_cast<USHORT *>(buffer.data() + 4);
    words[0] = static_cast<USHORT>(8 + names);
    words[2] = 0;
    words[3] = static_cast<USHORT>(substitute.size() * sizeof(wchar_t));
    words[4] = static_cast<USHORT>((substitute.size() + 1) * sizeof(wchar_t));
    words[5] = static_cast<USHORT>(print.size() * sizeof(wchar_t));
    std::memcpy(buffer.data() + 16, substitute.c_str(), (substitute.size() + 1) * sizeof(wchar_t));
    std::memcpy(buffer.data() + 16 + words[4], print.c_str(), (print.size() + 1) * sizeof(wchar_t));
    DWORD written = 0;
    const bool result =
        DeviceIoControl(handle, FSCTL_SET_REPARSE_POINT, buffer.data(), static_cast<DWORD>(buffer.size()),
                        nullptr, 0, &written, nullptr) != 0;
    const auto error = GetLastError();
    CloseHandle(handle);
    if (!result)
        throw std::system_error(static_cast<int>(error), std::system_category(), "set junction fixture");
    return true;
#else
    std::error_code error;
    std::filesystem::create_directory_symlink(target, path, error);
    return !error;
#endif
}
class LoopbackHf final : public HfTransport {
    httplib::Server server_;
    std::thread thread_;
    int port_ = 0;
    std::mutex mutex_;
    std::string blob_, filename_ = "fixture.gguf";
    bool interrupt_ = false, corrupt_ = false, ignore_range_ = false, mismatch_ = false;
    uint64_t reported_ = 0;

  public:
    std::atomic<int> ranges{0};
    std::atomic<int> requests{0};
    explicit LoopbackHf(std::string blob) : blob_(std::move(blob)) {
        server_.Get("/metadata", [](const httplib::Request &, httplib::Response &res) {
            res.set_content(
                json{{"sha", std::string(40, 'a')}, {"cardData", {{"license", "test-fixture"}}}}.dump(),
                "application/json");
        });
        server_.Get("/tree", [this](const httplib::Request &, httplib::Response &res) {
            std::lock_guard lock(mutex_);
            res.set_content(json::array({{{"type", "file"},
                                          {"path", filename_},
                                          {"size", reported_ ? reported_ : blob_.size()},
                                          {"lfs", {{"oid", sha256_text(blob_)}}}}})
                                .dump(),
                            "application/json");
        });
        server_.Get("/blob", [this](const httplib::Request &req, httplib::Response &res) {
            std::string bytes;
            bool interrupt, ignore, mismatch;
            {
                std::lock_guard lock(mutex_);
                bytes = blob_;
                interrupt = interrupt_;
                interrupt_ = false;
                ignore = ignore_range_;
                mismatch = mismatch_;
                if (corrupt_)
                    bytes.back() ^= 1;
            }
            uint64_t start = 0;
            const auto range = req.get_header_value("Range");
            if (!range.empty()) {
                ++ranges;
                if (!ignore)
                    start = std::stoull(range.substr(6));
            }
            res.status = start ? 206 : 200;
            res.set_header("ETag", mismatch ? "\"fixture-v2\"" : "\"fixture-v1\"");
            res.set_header("Accept-Ranges", "bytes");
            // httplib slices a 206 fixed-length provider and sets Content-Range.
            const auto length = bytes.size();
            res.set_content_provider(
                length, "application/octet-stream",
                [bytes = std::move(bytes), interrupt](size_t offset, size_t length, httplib::DataSink &sink) {
                    if (interrupt && offset >= 65536)
                        return false;
                    const auto count = std::min<size_t>(32768, length);
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    return sink.write(bytes.data() + offset, count);
                });
        });
        port_ = server_.bind_to_any_port("127.0.0.1");
        check(port_ > 0, "fixture HTTP bind");
        thread_ = std::thread([this] { server_.listen_after_bind(); });
        for (int i = 0; i < 100 && !server_.is_running(); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    ~LoopbackHf() override {
        server_.stop();
        if (thread_.joinable())
            thread_.join();
    }
    void mode(const std::string &filename, bool interrupt = false, bool corrupt = false, bool ignore = false,
              bool mismatch = false, uint64_t reported = 0) {
        std::lock_guard lock(mutex_);
        filename_ = filename;
        interrupt_ = interrupt;
        corrupt_ = corrupt;
        ignore_range_ = ignore;
        mismatch_ = mismatch;
        reported_ = reported;
    }
    void get(const std::string &url, uint64_t offset, const std::string &etag, const HeadersCallback &headers,
             const DataCallback &receive) override {
        ++requests;
        check(trusted_hf_url(url), "untrusted fixture origin");
        httplib::Client client("127.0.0.1", port_);
        client.set_read_timeout(5);
        client.set_connection_timeout(3);
        const auto path = url.find("/api/models/") != std::string::npos
                              ? (url.find("/tree/") != std::string::npos ? "/tree" : "/metadata")
                              : "/blob";
        httplib::Headers request;
        if (offset) {
            request.emplace("Range", "bytes=" + std::to_string(offset) + "-");
            request.emplace("If-Range", etag);
        }
        auto response = client.Get(
            path, request,
            [&](const httplib::Response &value) {
                HttpHeaders meta;
                for (const char *name : {"etag", "content-length", "content-range", "accept-ranges"})
                    meta[name] = value.get_header_value(name);
                return headers(value.status, meta);
            },
            receive);
        if (!response)
            throw RequestError("Fixture connection interrupted", {}, "network_error", 502);
    }
};
static json wait(ModelManager &manager, const std::string &id, const std::string &state) {
    for (int i = 0; i < 1000; ++i) {
        auto job = manager.download_job(id);
        if (job["state"] == state)
            return job;
        if ((job["state"] == "failed" || job["state"] == "cancelled") && state != "failed" &&
            state != "cancelled")
            throw std::runtime_error("job failed: " + job.dump());
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    throw std::runtime_error("job timeout");
}
int main(int argc, char **argv) {
    try {
        check(argc == 3 || (argc == 4 && std::string(argv[3]) == "--junction"), "test data root and upstream template directory required");
        const auto root = std::filesystem::absolute(argv[1]) / secure_random_hex(6);
        const auto imports = root / "imports";
        std::filesystem::create_directories(imports);
        fixture(imports / "fixture.gguf");
        std::ifstream input(imports / "fixture.gguf", std::ios::binary);
        std::string blob((std::istreambuf_iterator<char>(input)), {});
        auto transport = std::make_unique<LoopbackHf>(blob);
        auto *remote = transport.get();
        check(trusted_hf_url("https://huggingface.co/owner/repo/resolve/abc/file.gguf") &&
                  trusted_hf_url("https://cas-bridge.xethub.hf.co/path?signature=123"),
              "valid HF origin rejected");
        check(public_network_address("1.1.1.1") && public_network_address("2606:4700:4700::1111"),
              "public address rejected");
        for (const char *address :
             {"127.0.0.1", "10.0.0.1", "169.254.169.254", "172.16.0.1", "192.168.1.1", "100.100.100.200",
              "168.63.129.16", "198.18.0.1", "::1", "fc00::1", "fe80::1", "::ffff:127.0.0.1"})
            check(!public_network_address(address), "private or metadata IP accepted");
        for (const char *url :
             {"http://huggingface.co/file", "https://127.0.0.1/file", "https://169.254.169.254/file",
              "https://huggingface.co.evil.test/file", "https://user@huggingface.co/file",
              "https://huggingface.co:443/file", "file:///etc/passwd"})
            check(!trusted_hf_url(url), "unsafe origin allowed");
        ServerStore store(root / "server");
        const std::string legacy_id = "local/desktop-0123456789abcdef01234567";
        std::string catalog_id, catalog_admin_id;
        std::string interrupted_id;
        {
            LocalInferenceService catalog;
            catalog.output_limit = 8192;
            RegisteredModel m;
            m.id = "history";
            m.config.n_ctx = 0;
            m.config.load_profile = "auto";
            m.config.fit_min_context = 4096;
            m.config.calibrated_context = 86528;
            catalog.register_model(m);
            auto row = catalog.model(m.id);
            check(row["context_length"] == 86528 && row["max_output_tokens"] == 8192 &&
                  row["alfred"]["context"]["source"] == "calibration" &&
                  row["alfred"]["context"]["effective"].is_null() &&
                  row["alfred"]["context"]["validated_max"].is_null(), "Calibration discovery failed");
            m.persisted_context = 49152;
            catalog.register_model(m);
            check(catalog.model(m.id)["alfred"]["context"]["source"] == "persisted_allocation" &&
                  catalog.model(m.id)["context_length"] == 49152, "Persisted context not preferred");
            m.previous_context = 32768;
            catalog.register_model(m);
            check(catalog.model(m.id)["context_length"] == 32768, "Session history not preferred");
            m.metadata["native_context_length"] = 30000;
            catalog.register_model(m);
            check(catalog.model(m.id)["context_length"] == 30000, "Native clamp failed");
            m.config.context_limit = 16384;
            catalog.register_model(m);
            check(catalog.model(m.id)["context_length"] == 16384, "Administrative clamp failed");
            m.config.n_ctx = 4096;
            catalog.register_model(m);
            check(catalog.model(m.id)["max_output_tokens"] == 4095, "Explicit context ignored");
        }
        LocalInferenceService inference;
        inference.defaults.n_gpu_layers = 0;
        inference.cpu_only = true;
        {
            ModelManager manager(store, inference, {imports}, std::move(transport));
            check(!safe_model_path(std::filesystem::path("\\\\127.0.0.1\\never-contacted\\model.gguf"),
                                   {imports}),
                  "UNC path reached filesystem validation");
            check(!safe_model_path(imports / ".." / "outside.gguf", {imports}),
                  "traversal was normalized into an access");
            fixture(imports / "draft.gguf", -1, "dflash");
            rejected([&] { manager.import_model(imports / "draft.gguf", "local/draft"); });
            auto imported = manager.import_model(imports / "fixture.gguf", "local/fixture");
            const auto original_hash = sha256_file(imports / "fixture.gguf");
            check(imported["sha256"] == original_hash && !imported.contains("path"), "import metadata");
            check(imported["defaults"].empty() && imported["explicit_default_keys"].empty(),
                  "GGUF recommendations mislabeled as manual preferences");
            check(imported["metadata"]["sampling_recommendations"]["top_k"] == 0 &&
                      !imported["metadata"]["sampling_recommendations"].contains("top_p"),
                  "GGUF zero recommendation lost or invalid recommendation accepted");
            check(manager.import_model(imports / "fixture.gguf", "local/fixture")["admin_id"] ==
                      imported["admin_id"],
                  "import not idempotent");
            rejected([&] { manager.import_model(imports / "fixture.gguf", "local/other"); }, 409);
            rejected([&] { manager.remove(imported["admin_id"].get<std::string>(), true); }, 403);
            check(sha256_file(imports / "fixture.gguf") == original_hash, "original modified");
            const auto admin_id = imported["admin_id"].get<std::string>();
            const auto preferences = manager.settings(admin_id, {{"temperature", 0}, {"seed", 0}});
            check(preferences["defaults"]["temperature"] == 0 && preferences["defaults"]["seed"] == 0 &&
                      preferences["explicit_default_keys"].size() == 2,
                  "Manual zero sampling provenance lost");
            const auto cleared_sampling = manager.settings(admin_id, {{"temperature", nullptr}});
            check(!cleared_sampling["defaults"].contains("temperature") &&
                      cleared_sampling["defaults"]["seed"] == 0 &&
                      cleared_sampling["explicit_default_keys"] == json::array({"seed"}),
                  "Null sampling preference blocked inheritance or removed an explicit zero");
            check(!manager.model(admin_id)["defaults"].contains("temperature"),
                  "Null sampling clear was not persisted");
            auto resources = manager.settings(admin_id, {{"n_threads_batch", 2}, {"flash_attn", 0},
                {"cache_type_k", "q8_0"}, {"offload_kqv", false}, {"use_mmap", true}});
            check(resources["resources"]["n_threads_batch"] == 2 && resources["resources"]["cache_type_k"] == "q8_0",
                  "advanced resource policy not persisted");
            rejected([&] { manager.settings(admin_id, {{"flash_attn", 2}}); });
            rejected([&] { manager.settings(admin_id, {{"flash_attn", int64_t{4294967296}}}); });
            rejected([&] { manager.settings(admin_id, {{"cache_type_k", "unknown"}}); });
            rejected([&] { manager.settings(admin_id, {{"offload_kqv", 1}}); });
            rejected([&] { manager.settings(admin_id, {{"n_gpu_layers", 1}}); });
            check(!manager.model(admin_id)["resources"].contains("n_gpu_layers"),
                  "Rejected GPU override changed persistent CPU policy");
            manager.settings(admin_id, {{"load_profile","manual"},{"n_ctx",16384},{"n_gpu_layers",0}});
            const auto reset = manager.settings(admin_id, {{"load_profile","auto"}});
            check(reset["resources"]["n_ctx"] == 0 && reset["resources"]["n_gpu_layers"] == -1,
                  "Profile reset left old manual constraints");
            rejected([&] { manager.settings(admin_id, {{"n_ctx",196608}}); });
            auto hybrid = manager.settings(admin_id, {{"load_profile","auto"},{"preserve_resource_overrides",true},
                {"n_ctx",98304},{"n_gpu_layers",0},{"n_batch",512},{"n_ubatch",256}});
            const auto batch_revision = hybrid["revision"];
            hybrid = manager.settings(admin_id, {{"load_profile","long_context"},{"preserve_resource_overrides",true}, {"if_revision",batch_revision}});
            check(hybrid["resources"]["n_ctx"]==98304 && hybrid["resources"]["n_ubatch"]==256,"Hybrid profile erased independent preferences");
            hybrid = manager.settings(admin_id, {{"n_ctx",nullptr},{"flash_attn",nullptr},{"offload_kqv",nullptr}});
            check(!hybrid["resources"].contains("n_ctx") && hybrid["resources"]["n_batch"]==512 && hybrid["resources"]["n_ubatch"]==256,"Individual inheritance changed another field");
            const auto unchanged = manager.model(admin_id);
            rejected([&] { manager.settings(admin_id, {{"if_revision",batch_revision},{"n_batch",1024}}); },409);
            check(manager.model(admin_id)==unchanged,"Stale edit changed preferences");
            const auto snapshot=manager.configuration(admin_id);
            check(snapshot["parameters"].size()==15 && snapshot["configuration"]["n_ctx"]["effective"].is_null(),"Read-only configuration fabricated allocation");
            manager.settings(admin_id, {{"op_offload",false}});
            check(manager.configuration(admin_id)["configuration"]["op_offload"]["configured"]==false,"Per-context operation offload was not resolved");
            rejected([&] { manager.settings(admin_id, {{"op_offload",1}}); });
            manager.settings(admin_id, {{"op_offload",nullptr}});
            hybrid=manager.settings(admin_id, {{"n_ctx",0},{"automatic_parameters",json::array({"n_batch","n_threads"})}});
            hybrid=manager.settings(admin_id, {{"n_batch",256}});
            check(hybrid["resources"]["automatic_parameters"]==json::array({"n_threads"}),"One explicit value disabled unrelated automatic selection");
            const auto template_text = [&](const char *filename) {
                std::ifstream file(std::filesystem::path(argv[2]) / filename, std::ios::binary);
                check(static_cast<bool>(file), "Missing native template fixture");
                return std::string(std::istreambuf_iterator<char>(file), {});
            };
            const auto has_explicit = [](const json &manifest, const std::string &key) {
                const auto keys = manifest.at("explicit_default_keys").get<std::vector<std::string>>();
                return std::find(keys.begin(), keys.end(), key) != keys.end();
            };
            fixture(imports / "qwen-preferences.gguf", -1, "qwen35", "Qwen3.5-9B",
                    template_text("Qwen3.5-4B.jinja"));
            const auto qwen_preferences = manager.import_model(imports / "qwen-preferences.gguf", "local/qwen-preferences");
            const auto qwen_id = qwen_preferences.at("admin_id").get<std::string>();
            check(qwen_preferences["metadata"]["discovered_controls"]["enable_thinking"]["detected"] == true &&
                      qwen_preferences["metadata"]["discovered_controls"]["enable_thinking"]["supported"] == false,
                  "Preload controls must be detected without claiming runtime support");
            auto thinking_preferences = manager.settings(qwen_id, {{"enable_thinking", true}});
            check(thinking_preferences["defaults"]["enable_thinking"] == true && has_explicit(thinking_preferences, "enable_thinking"),
                  "Native thinking preference not persisted");
            auto qwen_defaults = inference.model("local/qwen-preferences")["alfred"]["defaults"];
            check(qwen_defaults["temperature"] == 1.0f && qwen_defaults["top_p"].get<double>() > 0.94,
                  "Persistent thinking did not select thinking sampling profile");
            thinking_preferences = manager.settings(qwen_id, {{"enable_thinking", false}, {"temperature", 0}});
            qwen_defaults = inference.model("local/qwen-preferences")["alfred"]["defaults"];
            check(thinking_preferences["defaults"]["enable_thinking"] == false &&
                      qwen_defaults["temperature"] == 0 && qwen_defaults["top_p"].get<double>() < 0.81,
                  "False thinking or explicit sampling preference lost");
            rejected([&] { manager.settings(qwen_id, {{"reasoning_effort", "high"}}); });
            rejected([&] { manager.settings(qwen_id, {{"enable_thinking", 0}}); });
            rejected([&] { manager.settings(qwen_id, {{"enable_thinking", "true"}}); });
            check(manager.model(qwen_id)["defaults"] == thinking_preferences["defaults"],
                  "Rejected native control changed stored preferences");
            auto cleared = manager.settings(qwen_id, {{"enable_thinking", nullptr}});
            check(!cleared["defaults"].contains("enable_thinking") && !has_explicit(cleared, "enable_thinking") &&
                      cleared["defaults"]["temperature"] == 0,
                  "Null did not remove only the thinking preference and its provenance");
            auto retained_qwen = manager.settings(qwen_id, {{"enable_thinking", true}, {"n_ctx", 8192}});
            fixture(imports / "qwen-preferences.gguf", -1, "inkling2_loop", "Inkling-2-Mini",
                    template_text("thinkingmachines-Inkling-2-Small.jinja"));
            rejected([&] { manager.import_model(imports / "qwen-preferences.gguf", "local/qwen-preferences"); });
            check(manager.model(qwen_id) == retained_qwen,
                  "Incompatible re-import replaced the stored model or preferences");
            manager.remove(qwen_id, false);

            fixture(imports / "inkling-preferences.gguf", -1, "inkling2_loop", "Inkling-2-Mini",
                    template_text("thinkingmachines-Inkling-2-Small.jinja"));
            const auto inkling_preferences = manager.import_model(imports / "inkling-preferences.gguf", "local/inkling-preferences");
            const auto inkling_id = inkling_preferences.at("admin_id").get<std::string>();
            auto effort_preferences = manager.settings(inkling_id, {{"reasoning_effort", "high"}});
            check(effort_preferences["defaults"]["reasoning_effort"] == "high" && has_explicit(effort_preferences, "reasoning_effort"),
                  "Native effort preference not persisted");
            effort_preferences = manager.settings(inkling_id, {{"reasoning_effort", 0}});
            check(effort_preferences["defaults"]["reasoning_effort"] == 0, "Numeric zero effort preference lost");
            rejected([&] { manager.settings(inkling_id, {{"reasoning_effort", 1}}); });
            rejected([&] { manager.settings(inkling_id, {{"reasoning_effort", "invalid"}}); });
            rejected([&] { manager.settings(inkling_id, {{"reasoning_effort", false}}); });
            rejected([&] { manager.settings(inkling_id, {{"enable_thinking", false}}); });
            check(manager.model(inkling_id)["defaults"] == effort_preferences["defaults"],
                  "Rejected effort altered persistent preference");
            cleared = manager.settings(inkling_id, {{"reasoning_effort", nullptr}});
            check(!cleared["defaults"].contains("reasoning_effort") && !has_explicit(cleared, "reasoning_effort"),
                  "Null did not remove effort preference and provenance");
            const auto retained_inkling = manager.settings(inkling_id, {{"n_ctx", 4096}, {"temperature", 0.6}});
            { std::ofstream changed(imports / "inkling-preferences.gguf", std::ios::binary | std::ios::app); changed.put('\0'); }
            const auto reimported_inkling = manager.import_model(imports / "inkling-preferences.gguf", "local/inkling-preferences");
            check(reimported_inkling["resources"] == retained_inkling["resources"] &&
                      reimported_inkling["defaults"] == retained_inkling["defaults"] &&
                      reimported_inkling["explicit_default_keys"] == retained_inkling["explicit_default_keys"],
                  "Compatible re-import reset explicit resources or sampling preferences");
            check(inference.status()["loaded_model"].is_null(), "Native preference validation loaded fixture weights");
            manager.remove(inkling_id, false);
            const auto outside = root / "outside.gguf";
            fixture(outside);
            rejected([&] { manager.import_model(outside, "local/outside"); });
            if (argc == 4) {
                const auto escaped = root / "escaped";
                std::filesystem::create_directory(escaped);
                fixture(escaped / "outside.gguf");
                check(junction(imports / "escape-link", escaped), "cannot create junction security fixture");
                rejected([&] {
                    manager.import_model(imports / "escape-link" / "outside.gguf", "local/junction-escape");
                });
                return 0;
            }
            std::ofstream(imports / "bad.gguf", std::ios::binary) << "invalid";
            rejected([&] { manager.import_model(imports / "bad.gguf", "local/bad"); });
            {
                std::ofstream truncated(imports / "truncated.gguf", std::ios::binary);
                truncated.write(blob.data(), static_cast<std::streamsize>(blob.size() - 32));
            }
            rejected([&] { manager.import_model(imports / "truncated.gguf", "local/truncated"); });
            fixture(imports / "split-00001-of-00002.gguf", 0);
            rejected([&] { manager.import_model(imports / "split-00001-of-00002.gguf", "local/split"); });
            fixture(imports / "split-00002-of-00002.gguf", 1, "mistral");
            rejected([&] { manager.import_model(imports / "split-00001-of-00002.gguf", "local/split"); });
            fixture(imports / "split-00002-of-00002.gguf", 1, "");
            auto split = manager.import_model(imports / "split-00001-of-00002.gguf", "local/split");
            check(split["files"].size() == 2, "complete split import");
            auto request = [](const std::string &name) {
                return json{{"repo", "fixture/repo"}, {"filename", name + ".gguf"}, {"id", "local/" + name}};
            };
            remote->mode("resume.gguf", true);
            auto job = manager.download(request("resume"), "key-A");
            auto id = job["id"].get<std::string>();
            wait(manager, id, "failed");
            check(manager.models()["data"].size() == 2, "partial model published");
            manager.control(id, "resume");
            wait(manager, id, "completed");
            check(remote->ranges > 0, "resume did not issue Range");
            auto installed = manager.download_job(id);
            manager.remove(installed["admin_model_id"].get<std::string>(), false);
            auto reused = manager.download(request("resume"), "key-A");
            check(reused["id"] == id && reused["reused_download"] == true,
                  "unregistered download was copied");
            installed = wait(manager, id, "completed");
            // The publication directory survives an interrupted registration.
            // A same-size edit must not acquire the original verified identity.
            manager.remove(installed["admin_model_id"].get<std::string>(), false);
            const auto published = store.directory / "models" / id / "resume.gguf";
            const auto end = std::filesystem::file_size(published) - 1;
            std::fstream changed(published, std::ios::binary | std::ios::in | std::ios::out);
            changed.seekg(end);
            const char original = static_cast<char>(changed.get());
            changed.seekp(end);
            changed.put(original ^ 1);
            changed.close();
            manager.download(request("resume"), "key-A");
            check(wait(manager, id, "failed")["error_code"] == "hash_mismatch", "changed publication registered");
            changed.open(published, std::ios::binary | std::ios::in | std::ios::out);
            changed.seekp(end);
            changed.put(original);
            changed.close();
            manager.control(id, "resume");
            installed = wait(manager, id, "completed");
            manager.remove(installed["admin_model_id"].get<std::string>(), true);
            auto fresh = manager.download(request("resume"), "key-A");
            check(fresh["id"] != id, "deleted download cannot be fetched again");
            wait(manager, fresh["id"].get<std::string>(), "completed");
            remote->mode("ignored-range.gguf", true);
            job = manager.download(request("ignored-range"), "key-A");
            id = job["id"].get<std::string>();
            wait(manager, id, "failed");
            remote->mode("ignored-range.gguf", false, false, true);
            manager.control(id, "resume");
            auto done = wait(manager, id, "completed");
            check(done.contains("resume_note"), "ignored Range not documented");
            remote->mode("corrupt.gguf", false, true);
            job = manager.download(request("corrupt"), "key-A");
            auto corrupt = wait(manager, job["id"].get<std::string>(), "failed");
            check(corrupt["error_code"] == "hash_mismatch", "corruption accepted");
            remote->mode("pause.gguf");
            job = manager.download(request("pause"), "key-A");
            id = job["id"].get<std::string>();
            wait(manager, id, "downloading");
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
            manager.control(id, "pause");
            wait(manager, id, "paused");
            check(!manager.download_job(id).contains("admin_model_id"), "paused partial registered");
            manager.control(id, "resume");
            wait(manager, id, "completed");
            remote->mode("cancel.gguf");
            job = manager.download(request("cancel"), "key-A");
            id = job["id"].get<std::string>();
            manager.control(id, "cancel");
            wait(manager, id, "cancelled");
            check(!std::filesystem::exists(store.directory / "downloads" / "partial" / id),
                  "cancelled partial not cleaned");
            remote->mode("duplicate.gguf");
            job = manager.download(request("duplicate"), "key-A");
            id = job["id"].get<std::string>();
            check(manager.download(request("duplicate"), "key-A")["id"] == id, "duplicate transfer created");
            rejected(
                [&] {
                    auto another = request("duplicate");
                    another["id"] = "local/another";
                    manager.download(another, "key-B");
                },
                409);
            manager.control(id, "cancel");
            wait(manager, id, "cancelled");
            const auto free = std::filesystem::space(store.directory / "models").available;
            // Simulate a different transfer without writing a large fixture.
            store.put_document("downloads", "dl_reserved", {{"id", "dl_reserved"}, {"state", "downloading"},
                {"repo", "fixture/other"}, {"total_bytes", free}, {"bytes_downloaded", free / 4}});
            remote->mode("aggregate.gguf", false, false, false, false, free / 2);
            rejected([&] { manager.download(request("aggregate"), "key-A"); }, 507);
            store.erase_document("downloads", "dl_reserved");
            remote->mode("space.gguf", false, false, false, false, free + 2 * 1024 * 1024);
            rejected([&] { manager.download(request("space"), "key-A"); }, 507);
            manager.remove(imported["admin_id"].get<std::string>(), false);
            check(std::filesystem::exists(imports / "fixture.gguf"), "unregister deleted original");
            fixture(imports / "Example-Q4.gguf");
            const auto legacy = manager.import_model(imports / "Example-Q4.gguf", legacy_id);
            catalog_id = legacy.at("public_id").get<std::string>();
            catalog_admin_id = legacy.at("admin_id").get<std::string>();
            check(catalog_id == "local/example-q4" && inference.canonical_id(catalog_id) == legacy_id,
                  "Legacy ID did not gain a readable public identity");
            const auto row = inference.model(legacy_id);
            check(row["id"] == catalog_id && row["display_name"] == "Example-Q4" &&
                  row["alfred"]["aliases"] == json::array({legacy_id}) && row["meta"]["n_ctx"] == row["context_length"] &&
                  row["alfred"]["context"]["effective"].is_null() && row["context_length"] > 0, "Unloaded catalog identity or context is incorrect");
            auto key = store.create_key({{"name", "Scoped"}, {"scopes", json::array({"models:read"})},
                {"allowed_models", json::array({catalog_id})}}, "fixture", true);
            const auto principal = store.authenticate("Bearer " + key.at("key").get<std::string>());
            check(principal.allows(legacy_id) && !principal.allows("local/split"), "Alias ACL was not bound to identity");
            manager.settings(catalog_admin_id, {{"display_name", "Custom label"}});
            check(inference.model(legacy_id)["display_name"] == "Custom label" &&
                  inference.model(legacy_id)["id"] == catalog_id, "Renaming changed identity");
            fixture(imports / "Example_Q4.gguf");
            rejected([&] { manager.import_model(imports / "Example_Q4.gguf", catalog_id); }, 409);
            const auto collision = manager.import_model(imports / "Example_Q4.gguf", "local/desktop-9876543210abcdef01234567");
            check(collision["public_id"] != catalog_id &&
                  collision["public_id"].get<std::string>().starts_with(catalog_id + "-"),
                  "Colliding model variants were not distinguished");
            auto pre_migration = store.document("models", collision["admin_id"].get<std::string>());
            pre_migration.erase("public_id");
            pre_migration.erase("display_name");
            store.put_document("models", collision["admin_id"].get<std::string>(), pre_migration);
            remote->mode("restart.gguf");
            job = manager.download(request("restart"), "key-A");
            interrupted_id = job["id"].get<std::string>();
            wait(manager, interrupted_id, "downloading");
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        {
            LocalInferenceService independent;
            independent.defaults.n_gpu_layers = 0;
            auto transport = std::make_unique<LoopbackHf>(blob);
            auto *restarted = transport.get();
            restarted->mode("restart.gguf");
            ModelManager manager(store, independent, {}, std::move(transport));
            check(independent.canonical_id(catalog_id) == legacy_id &&
                  independent.model(legacy_id)["display_name"] == "Custom label" &&
                  manager.model(catalog_admin_id)["public_id"] == catalog_id,
                  "Restart lost public alias or custom display name");
            const auto migrated = independent.model("local/desktop-9876543210abcdef01234567");
            check(migrated["id"].get<std::string>().starts_with(catalog_id + "-") &&
                  migrated["display_name"] == "Example_Q4", "Older record did not migrate on restart");
            check(manager.models()["data"].size() >= 4, "registry lost on restart");
            check(manager.download_job(interrupted_id)["state"] == "paused" && restarted->requests == 0,
                  "restart made an implicit network call");
            manager.control(interrupted_id, "resume");
            wait(manager, interrupted_id, "completed");
            check(restarted->ranges > 0, "restart lost safe resume identity");
        }
        std::cout << "model imports, shards, HTTP interruption/resume, integrity, cancellation and "
                     "persistence passed\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
