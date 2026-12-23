#include "alfred/model_manager.h"
#include "alfred/calibration_policy.h"
#include "alfred/calibration_environment.h"
#include "alfred/resource_policy.h"
#include "alfred/server_api.h"
#include "alfred/server_security.h"
#include "alfred/server_config.h"
#include "alfred/server_console.h"
#include "alfred/logger.h"
#include "alfred/gpu_manager.h"
#include "build-info.h"
#ifdef ALFRED_NATIVE_TLS
#include "private_listener.h"
#endif
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <charconv>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {
alfred::json executable_digest() {
    try {
#ifdef _WIN32
        std::wstring path(32768, L'\0');
        const auto length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (!length || length >= path.size()) return nullptr;
        path.resize(length);
        return alfred::sha256_file(path);
#endif
    } catch (const std::exception &) {
        // A missing diagnostic must not prevent offline startup.
    }
    return nullptr;
}
std::atomic<bool> stopped{false};
static_assert(std::atomic<bool>::is_always_lock_free);
void on_signal(int) { stopped.store(true, std::memory_order_relaxed); }
void help() {
    std::cout
        << "alfred-server serve [--config absolute.json] [--data-dir absolute] [--host 127.0.0.1] [--port "
           "N]\n"
           "  [--backend cuda|cpu] [--offline|--online] [--import-root absolute] [--model "
           "local/id=absolute.gguf]\n"
           "alfred-server config init|show|validate [--config absolute.json] [--data-dir absolute]\n"
           "alfred-server keys bootstrap|recover [--data-dir absolute]\n"
           "alfred-server status|stop [--url https://trusted-server]\n"
           "alfred-server hardware|doctor|version\n"
           "alfred-server models list|import|load|unload|remove [resource] [--id local/id] [--delete-file]\n"
           "alfred-server models pull --repo owner/repo --file model.gguf [--revision commit] [--id "
           "local/id]\n"
           "alfred-server models calibrate|calibration|cancel-calibration local/id\n"
           "alfred-server keys create --name client [--scopes inference:execute,models:read] [--models "
           "local/id]\n"
           "alfred-server keys list|inspect|rotate|revoke [key-id]\n"
           "Administrative HTTP commands read ALFRED_API_KEY securely from the environment; no key CLI "
           "argument.\n";
}
} // namespace
int main(int argc, char **argv) {
    try {
        std::vector<std::string> arguments;
        for (int i = 1; i < argc; ++i)
            arguments.emplace_back(argv[i]);
        for (const auto &arg : arguments)
            if (arg == "--help" || arg == "-h") {
                help();
                return 0;
            }
        if (arguments.size() == 1 && arguments[0] == "version") {
            std::cout << ALFRED_VERSION << '\n';
            return 0;
        }
        const auto options = alfred::resolve_server_options(arguments);
        const auto &config = options.effective;
        if (options.command != "serve")
            alfred::get_logger()->set_level(spdlog::level::off);
        if (options.command == "version") {
            std::cout << ALFRED_VERSION << '\n';
            return 0;
        }
        if (options.command == "config show") {
            std::cout << config.dump(2) << '\n';
            return 0;
        }
        if (options.command == "config validate") {
            if (!options.config_exists)
                throw alfred::RequestError("Configuration file does not exist", {},
                                           "configuration_unavailable");
            std::cout << R"({"valid":true,"schema_version":1})" << '\n';
            return 0;
        }
        if (options.command == "config init") {
            alfred::ServerDataLock lock(options.directory);
            alfred::save_server_config(options.config_file, config, false);
            std::cout << R"({"created":true,"schema_version":1})" << '\n';
            return 0;
        }
        if (options.command != "serve" && options.command != "keys bootstrap" && options.command != "keys recover") {
            std::cout << alfred::run_server_command(options).dump(2) << '\n';
            return 0;
        }
        alfred::ServerDataLock data_lock(options.directory);
        alfred::ServerStore store(options.directory);
        if (options.command == "keys bootstrap" || options.command == "keys recover") {
            const auto scopes = alfred::json::array({"inference:execute", "models:read", "models:download",
                                                     "models:delete", "models:manage", "system:read",
                                                     "system:manage", "keys:manage", "usage:read", "calibration:manage"});
            if (options.command == "keys recover") {
                std::cerr << "Create a new administrator in " << options.directory
                          << "? Type RECOVER to confirm: ";
                std::string confirmation;
                if (!std::getline(std::cin, confirmation) || confirmation != "RECOVER")
                    throw alfred::RequestError("Recovery cancelled");
                std::cout << store.recover_local_admin({{"name", "recovery administrator"},
                    {"scopes", scopes}, {"rpm", 600}}).dump() << '\n';
                return 0;
            }
            std::cout << store
                             .create_key(
                                 {{"name", "bootstrap administrator"}, {"scopes", scopes}, {"rpm", 600}},
                                 "local-bootstrap", true)
                             .dump()
                      << '\n';
            return 0;
        }
        if (!options.config_exists)
            alfred::save_server_config(options.config_file, config, false);
        store.prune_usage(config["limits"]["usage_retention_days"].get<int>());
        std::filesystem::create_directories(options.directory / "logs");
        alfred::init_logger((options.directory / "logs").string(),
                            config["logging"]["level"].get<std::string>());
        alfred::LocalInferenceService service;
        service.defaults = alfred::server_engine_config(config);
        service.cpu_only = config["backend"] == "cpu";
        if (!service.cpu_only) {
            service.defaults.device_free_bytes = []() -> std::optional<uint64_t> {
                auto &gpu = alfred::GPUManager::instance();
                gpu.refresh();
                const auto snapshot = gpu.memory_snapshot();
                if (snapshot.gpu_available && snapshot.gpu_count == 1) return snapshot.gpu_free_bytes;
                return std::nullopt;
            };
        }
        service.output_limit = config["limits"]["max_output_tokens"];
        service.queue_limit = config["limits"]["queue_size"];
        service.timeout_seconds = config["limits"]["request_timeout_seconds"];
        const auto binary_sha256 = executable_digest();
        // Backend environment is process-scoped and read once by CUDA. Bind
        // measurements to the startup values, without logging arbitrary env text.
        const auto native_environment = alfred::native_environment_fingerprint([](const char* name) -> std::optional<std::string> {
            const auto* value = std::getenv(name);
            return value ? std::optional<std::string>(value) : std::nullopt;
        });
        service.calibration_environment = [&config, binary_sha256, native_environment] {
            static const auto hw = alfred::server_hardware();
            const auto &gpu = hw.at("gpu");
            auto resources = config.at("resources");
            resources.erase("n_ctx");
            return alfred::json{{"server_version", ALFRED_VERSION}, {"llama_commit", llama_commit()},
                {"binary_sha256", binary_sha256}, {"native_environment_sha256", native_environment},
                {"backend", config.at("backend")}, {"logical_processors", hw.at("logical_processors")},
                {"cpu", gpu.value("cpu_name", alfred::json(nullptr))}, {"ram_total_bytes", hw.at("ram_total_bytes")},
                {"gpu", gpu.value("device_name", alfred::json(nullptr))},
                {"driver", gpu.value("driver_version", alfred::json(nullptr))},
                {"compute_capability", gpu.value("cuda_compute_capability", alfred::json(nullptr))},
                {"vram_total_mb", gpu.value("vram_total_mb", alfred::json(nullptr))},
                {"resources", resources}, {"sampling", config.at("sampling")}};
        };
        std::vector<std::filesystem::path> import_roots;
        for (const auto &root : config["import_roots"])
            import_roots.emplace_back(root.get<std::string>());
        for (const auto &model : config["models"])
            import_roots.push_back(std::filesystem::path(model["path"].get<std::string>()).parent_path());
        const bool network =
            config["network"]["huggingface_enabled"].get<bool>() && !config["network"]["offline"].get<bool>();
        alfred::ModelManager manager(store, service, import_roots,
                                     network ? nullptr : alfred::make_offline_transport());
        for (const auto &model : config["models"]) {
            try {
                manager.import_model(model["path"].get<std::string>(), model["id"].get<std::string>());
            } catch (const alfred::RequestError &error) {
                store.audit("model.startup_unavailable", "server", model["id"].get<std::string>());
                alfred::log_warn("Configured model unavailable: " + error.code);
            }
        }
        const alfred::Authorizer authorize = [&store](const httplib::Request &req,
                                                      const std::string &permission) {
            auto user = store.authenticate(req.get_header_value("Authorization"));
            if (!permission.empty() && !user.has(permission)) {
                store.audit("access.denied", user.id, permission);
                throw alfred::RequestError("Permission denied", {}, "insufficient_scope", 403);
            }
            return user;
        };
        const auto launched = std::chrono::steady_clock::now();
        std::atomic<int> idle_timeout{0};
        try {
            idle_timeout =
                store.document("system", "runtime_policy").at("model_idle_timeout_seconds").get<int>();
        } catch (const alfred::RequestError &error) {
            if (error.status != 404)
                throw;
        }
        alfred::LocalProvider local_provider(service);
        alfred::InferenceRouter router;
        router.defaults = service.defaults;
        router.output_limit = service.output_limit;
        router.add(local_provider);
        httplib::Server local;
        const auto tls = config["network"].value("https", alfred::json::object());
        std::unique_ptr<httplib::Server> secure;
#ifdef ALFRED_NATIVE_TLS
        alfred::ListenerCertificate active_certificate;
#endif
        if (tls.value("enabled", false)) {
#ifdef ALFRED_NATIVE_TLS
            secure = alfred::private_listener(tls, options.directory / "tls", &active_certificate);
#else
            throw alfred::RequestError("Native TLS unavailable in this build", {}, "tls_unavailable", 503);
#endif
        }
        std::mutex policy_lock;
        auto pending_tls = tls;
        auto safe = [](auto handler) {
            return [handler](const httplib::Request &req, httplib::Response &res) {
                try {
                    handler(req, res);
                } catch (const alfred::RequestError &error) {
                    res.status = error.status;
                    res.set_content(alfred::inference_error(error).dump(), "application/json");
                }
            };
        };
        auto routes = [&](httplib::Server &http) {
        http.new_task_queue = [workers = static_cast<size_t>(service.queue_limit + 8)] {
            return new httplib::ThreadPool(workers, workers, 64);
        };
        http.set_payload_max_length(4 * 1024 * 1024);
        http.set_read_timeout(30);
        http.set_write_timeout(service.timeout_seconds);
        http.set_pre_routing_handler([&](const httplib::Request &req, httplib::Response &res) {
            const bool chat = req.method == "POST" && req.path == "/v1/chat/completions";
            res.set_header("X-Request-ID", (chat ? "chatcmpl-" : "req-") + alfred::secure_random_hex(16));
            res.set_header("X-Content-Type-Options", "nosniff");
            if (req.path == "/health")
                return httplib::Server::HandlerResponse::Unhandled;
            try {
                const auto user = authorize(req, "");
                store.rate_limit(user);
                return httplib::Server::HandlerResponse::Unhandled;
            } catch (const alfred::RequestError &error) {
                store.audit("access.denied", "unauthenticated",
                            error.status == 429 ? "rate-limit" : "authentication");
                res.status = error.status;
                if (error.status == 429)
                    res.set_header("Retry-After", "60");
                res.set_content(alfred::inference_error(error).dump(), "application/json");
                return httplib::Server::HandlerResponse::Handled;
            }
        });
        http.Get("/health", [](const httplib::Request &, httplib::Response &res) {
            res.set_content(R"({"status":"healthy"})", "application/json");
        });
        http.Get("/ready", [](const httplib::Request &, httplib::Response &res) {
            if (stopped) {
                res.status = 503;
                res.set_content(R"({"status":"stopping"})", "application/json");
            } else
                res.set_content(R"({"status":"ready"})", "application/json");
        });
        http.Get("/api/v1/system/status", safe([&](const httplib::Request &req, httplib::Response &res) {
                     authorize(req, "system:read");
                     auto value = service.status();
                     value["version"] = ALFRED_VERSION;
                     value["source_revision"] = ALFRED_SOURCE_REVISION;
                     value["binary_sha256"] = binary_sha256;
                     value["llama_commit"] = llama_commit();
                     value["scheduler"] = service.scheduler_status();
                     value["calibration_api"] = 3;
                     value["calibration_selection_api"] = 1;
                     value["calibration_execution_api"] = 1;
                     value["optimization_objectives"] = alfred::calibration_policy::optimization_objectives;
                     value["model_configuration_api"] = 2;
                     value["resource_parameters"] = alfred::resource_parameter_schema(config["resources"]["context_limit"].get<int>(), service.cpu_only);
                     value["resource_defaults"] = config["resources"];
                     value["calibration_resources"] = alfred::calibration_policy::resource_fields;
                     value["calibration_thread_limit"] = alfred::calibration_policy::thread_limit();
                     value["backend"] = config["backend"];
                     value["https_enabled"] = bool(secure);
#ifdef ALFRED_NATIVE_TLS
                     value["openssl"] = OpenSSL_version(OPENSSL_VERSION);
                     {
                         std::lock_guard guard(policy_lock);
                         value["private_network"] = {{"active", tls}, {"certificate", active_certificate.status()}, {"next_start", pending_tls},
                             {"restart_required", pending_tls != tls}};
                     }
#endif
                     value["offline"] = config["network"]["offline"];
                     value["uptime_seconds"] =
                         std::chrono::duration<double>(std::chrono::steady_clock::now() - launched).count();
#ifdef _WIN32
                     value["process_id"] = GetCurrentProcessId();
#else
                     value["process_id"] = getpid();
#endif
                     res.set_content(value.dump(), "application/json");
                 }));
        http.Get("/api/v1/system/resources", safe([&](const httplib::Request &req, httplib::Response &res) {
                     authorize(req, "system:read");
                     res.set_content(alfred::server_hardware().dump(), "application/json");
                 }));
        http.Get("/api/v1/system/config", safe([&](const httplib::Request &req, httplib::Response &res) {
                     authorize(req, "system:read");
                     res.set_content(config.dump(), "application/json");
                 }));
        http.Post("/api/v1/system/stop", safe([&](const httplib::Request &req, httplib::Response &res) {
                      auto user = authorize(req, "system:manage");
                      store.audit("system.stop", user.id, "server");
                      res.set_content(R"({"stopping":true})", "application/json");
                      stopped = 1;
                  }));
        http.Get("/api/v1/system/settings", safe([&](const httplib::Request &req, httplib::Response &res) {
                     authorize(req, "system:read");
                     res.set_content(alfred::json{{"model_idle_timeout_seconds", idle_timeout.load()}}.dump(),
                                     "application/json");
                 }));
        http.Patch(
            "/api/v1/system/settings", safe([&](const httplib::Request &req, httplib::Response &res) {
                auto user = authorize(req, "system:manage");
                auto body = alfred::parse_server_json(req.body);
                if (!body.is_object() || body.size() != 1 || !body.contains("model_idle_timeout_seconds") ||
                    !body["model_idle_timeout_seconds"].is_number_integer())
                    throw alfred::RequestError("Expected model_idle_timeout_seconds integer", "body");
                const auto seconds = body["model_idle_timeout_seconds"].get<int64_t>();
                if (seconds < 0 || seconds > 86400)
                    throw alfred::RequestError("Idle timeout outside 0..86400", "model_idle_timeout_seconds");
                store.put_document("system", "runtime_policy", body);
                idle_timeout = int(seconds);
                store.audit("system.policy", user.id, "idle_timeout");
                res.set_content(body.dump(), "application/json");
            }));
        alfred::register_inference_endpoints(http, router, authorize, store);
        http.Post("/api/v1/tokenize", safe([&](const httplib::Request &req, httplib::Response &res) {
                      const auto user = authorize(req, "inference:execute");
                      auto body = alfred::parse_server_json(req.body);
                      if (!body.is_object() || !body.contains("model") || !body["model"].is_string())
                          throw alfred::RequestError("Model is required", "model");
                      body["model"] = service.canonical_id(body["model"].get<std::string>());
                      if (!user.allows(body["model"].get<std::string>()))
                          throw alfred::RequestError("Model is not permitted", "model", "model_not_allowed",
                                                     403);
                      res.set_content(service.token_budget(body).dump(), "application/json");
                  }));
        http.Post(
            "/api/v1/models/estimate", safe([&](const httplib::Request &req, httplib::Response &res) {
                auto user = authorize(req, "system:read");
                auto body = alfred::parse_server_json(req.body);
                if (!body.is_object())
                    throw alfred::RequestError("Expected object", "body");
                for (const auto &[name, value] : body.items())
                    if (name != "model_id" && name != "model_size_bytes" && name != "n_ctx")
                        throw alfred::RequestError("Unsupported parameter", name);
                uint64_t size = 0;
                int context = 4096;
                if (body.contains("model_id") && !body["model_id"].is_null()) {
                    if (body["model_id"].is_string())
                        body["model_id"] = service.canonical_id(body["model_id"].get<std::string>());
                    if (!body["model_id"].is_string() || !user.allows(body["model_id"].get<std::string>()))
                        throw alfred::RequestError("Model not permitted", "model_id", "model_not_allowed",
                                                   403);
                    const auto installed = manager.models();
                    for (const auto &model : installed["data"])
                        if (model["id"] == body["model_id"])
                            size = model["total_size_bytes"].get<uint64_t>();
                    if (!size)
                        throw alfred::RequestError("Model not found", "model_id", "model_not_found", 404);
                }
                if (body.contains("model_size_bytes") && !body["model_size_bytes"].is_null()) {
                    if (!body["model_size_bytes"].is_number_integer() ||
                        body["model_size_bytes"].get<int64_t>() < 1 ||
                        body["model_size_bytes"].get<int64_t>() > 16LL * 1024 * 1024 * 1024 * 1024)
                        throw alfred::RequestError("Invalid model size", "model_size_bytes");
                    size = body["model_size_bytes"].get<uint64_t>();
                }
                if (body.contains("n_ctx") && !body["n_ctx"].is_null()) {
                    if (!body["n_ctx"].is_number_integer() || body["n_ctx"].get<int64_t>() < 512 ||
                        body["n_ctx"].get<int64_t>() > service.defaults.context_limit)
                        throw alfred::RequestError("Invalid context", "n_ctx");
                    context = body["n_ctx"].get<int>();
                }
                auto &gpu = alfred::GPUManager::instance();
                gpu.refresh();
                const auto memory = gpu.memory_snapshot();
                const auto estimate = alfred::estimate_model_fit(memory, size, context);
                const alfred::json fit = {
                    {"assessment", estimate.assessment},
                    {"mode", estimate.mode},
                    {"estimated_memory_bytes", estimate.estimated_memory_bytes
                                                   ? alfred::json(*estimate.estimated_memory_bytes)
                                                   : alfred::json(nullptr)},
                    {"reason_codes", estimate.reasons}};
                auto hardware = alfred::server_hardware();
                alfred::json plan = nullptr;
                alfred::json recommendation = nullptr;
                if (body.contains("model_id") && !body["model_id"].is_null()) {
                    authorize(req, "models:manage");
                    plan = service.resource_plan(body["model_id"].get<std::string>(),
                        body.contains("n_ctx") && !body["n_ctx"].is_null()
                            ? std::optional<int>(context) : std::nullopt);
                    if (plan.value("status", std::string{}) == "estimated_fit")
                        recommendation = plan.value("effective", alfred::json(nullptr));
                }
                res.set_content(alfred::json{{"estimate", fit},
                                             {"resource_plan", plan},
                                             {"hardware", hardware},
                                             {"recommendation", recommendation}}
                                    .dump(),
                                "application/json");
            }));
        http.Get("/api/v1/usage", safe([&](const httplib::Request &req, httplib::Response &res) {
                     auto principal = authorize(req, "usage:read");
                     auto key_id = req.has_param("key_id") ? req.get_param_value("key_id") : principal.id;
                     if ((key_id != principal.id || req.get_param_value("view") == "all") &&
                         !principal.has("keys:manage"))
                         throw alfred::RequestError("Usage is restricted to this key", {},
                                                    "insufficient_scope", 403);
                     if (req.get_param_value("view") == "all")
                         key_id.clear();
                     auto integer = [&](const char *name, int64_t initial) {
                         if (!req.has_param(name))
                             return initial;
                         const auto value = req.get_param_value(name);
                         int64_t parsed = 0;
                         auto [end, error] =
                             std::from_chars(value.data(), value.data() + value.size(), parsed);
                         if (error != std::errc{} || end != value.data() + value.size())
                             throw alfred::RequestError("Invalid usage filter", name);
                         return parsed;
                     };
                     const auto limit = integer("limit", 100);
                     if (limit < 1 || limit > 1000)
                         throw alfred::RequestError("Invalid usage limit", "limit");
                     store.prune_usage(config["limits"]["usage_retention_days"].get<int>());
                     res.set_content(store
                                         .usage(key_id, integer("from", 0),
                                                integer("to", alfred::ServerStore::now()), int(limit))
                                         .dump(),
                                     "application/json");
                 }));
        alfred::register_key_endpoints(http, store, authorize);
        alfred::register_model_endpoints(http, manager, authorize);
        http.set_error_handler([](const httplib::Request &, httplib::Response &res) {
            if (res.body.empty())
                res.set_content(alfred::inference_error(
                                    alfred::RequestError("Request failed", {}, "http_error", res.status))
                                    .dump(),
                                "application/json");
        });
        http.set_exception_handler([](const httplib::Request &, httplib::Response &res, std::exception_ptr) {
            res.status = 500;
            res.set_content(alfred::inference_error(
                                alfred::RequestError("Internal server error", {}, "internal_error", 500))
                                .dump(),
                            "application/json");
        });
        };
        routes(local);
#ifdef ALFRED_NATIVE_TLS
        local.Patch("/api/v1/system/private-network", safe([&](const httplib::Request &req, httplib::Response &res) {
            const auto user = authorize(req, "system:manage");
            if (req.has_header("Forwarded") || req.has_header("X-Forwarded-For") ||
                req.has_header("X-Forwarded-Proto"))
                throw alfred::RequestError("Direct local administration required", {}, "local_only", 403);
            const auto body = alfred::parse_server_json(req.body);
            if (!body.is_object() || !body.contains("enabled") ||
                (body["enabled"] == false && body.size() != 1))
                throw alfred::RequestError("Expected a complete HTTPS policy", "enabled");
            std::lock_guard guard(policy_lock);
            if (!options.config_exists || std::filesystem::file_size(options.config_file) > 1024 * 1024)
                throw alfred::RequestError("Configuration unavailable", {}, "configuration_unavailable", 409);
            std::ifstream input(options.config_file, std::ios::binary);
            std::string contents((std::istreambuf_iterator<char>(input)), {});
            input.close();
            auto file = alfred::parse_server_json(contents);
            if (file["network"].value("https", alfred::json::object()) != pending_tls)
                throw alfred::RequestError("Network configuration changed", {}, "configuration_changed", 409);
            file["network"]["https"] = body;
            alfred::validate_server_config(file);
            if (body.at("enabled") == true)
                alfred::private_listener(body, options.directory / "tls");
            store.audit("network.request", user.id, body.at("enabled") == true ? "enable" : "disable");
            alfred::save_server_config(options.config_file, file, true);
            pending_tls = body;
            res.set_content(alfred::json{{"restart_required", pending_tls != tls}}.dump(), "application/json");
        }));
#endif
        if (secure) routes(*secure);
        std::signal(SIGINT, on_signal);
        std::signal(SIGTERM, on_signal);
        const auto host = config["host"].get<std::string>();
        const int port = config["port"].get<int>();
        if (!local.bind_to_port(host, port))
            throw alfred::RequestError("Could not bind listener", {}, "listener_unavailable", 503);
        alfred::log_info("Alfred Server listening on loopback port " + std::to_string(port));
        std::jthread listener;
        if (secure) {
            if (!secure->bind_to_port(tls.at("host").get<std::string>(), tls.at("port").get<int>()))
                throw alfred::RequestError("Could not bind HTTPS", {}, "tls_bind_failed", 503);
            listener = std::jthread([&] {
                if (!secure->listen_after_bind()) stopped = 1;
            });
            secure->wait_until_ready();
        }
        std::jthread monitor([&](std::stop_token cancellation) {
            while (!stopped && !cancellation.stop_requested()) {
                service.unload_if_idle(idle_timeout.load());
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            const auto before = std::chrono::steady_clock::now();
            alfred::log_info("Shutdown requested, scheduler=" + service.scheduler_status().dump());
            service.request_stop();
            manager.request_stop();
            local.stop();
            if (secure) secure->stop();
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - before);
            alfred::log_info("Listener stop requested in " + std::to_string(elapsed.count()) + " ms");
        });
        local.listen_after_bind();
        stopped = 1;
        monitor.join();
        if (listener.joinable()) listener.join();
        service.unload();
        alfred::log_info("Inference engine released");
        return 0;
    } catch (const alfred::RequestError &error) {
        std::cerr << error.code << ": " << error.what();
        if (!error.param.empty())
            std::cerr << " (" << error.param << ")";
        std::cerr << '\n';
        return error.status == 401 || error.status == 403 ? 3 : error.status == 400 ? 2 : 1;
    } catch (const std::exception &) {
        std::cerr << "Server operation failed; check configuration, permissions and local dependencies.\n";
        return 1;
    }
}
