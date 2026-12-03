#include "alfred/model_manager.h"
#include "alfred/server_api.h"
#include "alfred/server_security.h"
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <thread>

namespace {
volatile std::sig_atomic_t stopped = 0;
void on_signal(int) {
    stopped = 1;
}
} // namespace
int main(int argc, char **argv) {
    try {
        alfred::LocalInferenceService service;
        service.defaults.n_ctx = 4096;
        service.defaults.n_gpu_layers = 99;
        service.defaults.n_batch = 512;
        service.defaults.n_ubatch = 256;
        service.defaults.max_tokens = 512;
        int port = 8080;
        std::string host = "127.0.0.1", command = "serve";
        std::vector<std::string> models;
        std::vector<std::filesystem::path> import_roots;
        const char *configured = std::getenv("ALFRED_SERVER_DATA_DIR");
        std::filesystem::path directory = configured ? configured : "";
        if (directory.empty()) {
#ifdef _WIN32
            const char *local = std::getenv("LOCALAPPDATA");
            if (!local)
                throw std::runtime_error("Set ALFRED_SERVER_DATA_DIR");
            directory = std::filesystem::path(local) / "AlfredServer";
#else
            const char *user = std::getenv("HOME");
            if (!user)
                throw std::runtime_error("Set ALFRED_SERVER_DATA_DIR");
            directory = std::filesystem::path(user) / ".alfred-server";
#endif
        }
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "serve")
                continue;
            if (arg == "keys" && i + 1 < argc) {
                command = "keys " + std::string(argv[++i]);
                continue;
            }
            if (arg == "version") {
                std::cout << ALFRED_VERSION << '\n';
                return 0;
            }
            if (arg == "--help") {
                std::cout
                    << "alfred-server serve [--data-dir absolute] [--port N] [--backend cuda|cpu] [--model "
                       "local/id=absolute.gguf]\nalfred-server keys bootstrap [--data-dir absolute]\n";
                return 0;
            }
            if (i + 1 >= argc)
                throw std::runtime_error("Missing argument");
            std::string value = argv[++i];
            if (arg == "--port")
                port = std::stoi(value);
            else if (arg == "--host")
                host = value;
            else if (arg == "--data-dir")
                directory = value;
            else if (arg == "--backend") {
                if (value != "cuda" && value != "cpu")
                    throw std::runtime_error("Invalid backend");
                service.defaults.n_gpu_layers = value == "cpu" ? 0 : 99;
            } else if (arg == "--model")
                models.push_back(value);
            else if (arg == "--import-root") {
                if (!std::filesystem::path(value).is_absolute() || !std::filesystem::is_directory(value))
                    throw std::runtime_error("Import root must be an existing absolute directory");
                import_roots.push_back(value);
            } else
                throw std::runtime_error("Unknown option");
        }
        if (host != "127.0.0.1" && host != "::1")
            throw std::runtime_error(
                "Only loopback is enabled; remote access requires a trusted TLS terminator on this machine");
        if (port < 1 || port > 65535)
            throw std::runtime_error("Invalid port");
        alfred::ServerDataLock data_lock(directory);
        alfred::ServerStore store(directory);
        if (command == "keys bootstrap") {
            const auto scopes = alfred::json::array({"inference:execute", "models:read", "models:download",
                                                     "models:delete", "models:manage", "system:read",
                                                     "system:manage", "keys:manage", "usage:read"});
            auto result =
                store.create_key({{"name", "bootstrap administrator"}, {"scopes", scopes}, {"rpm", 600}},
                                 "local-bootstrap", true);
            std::cout << result.dump() << '\n';
            return 0;
        }
        if (command != "serve")
            throw std::runtime_error("Unknown command");
        for (const auto &value : models) {
            const auto split = value.find('=');
            if (split == std::string::npos)
                throw std::runtime_error("Use --model local/id=absolute.gguf");
            const std::filesystem::path path = value.substr(split + 1);
            if (!path.is_absolute() || !value.starts_with("local/"))
                throw std::runtime_error("A local model ID and absolute path are required");
            import_roots.push_back(path.parent_path());
        }
        alfred::ModelManager manager(store, service, import_roots);
        for (const auto &value : models) {
            const auto split = value.find('=');
            manager.import_model(value.substr(split + 1), value.substr(0, split));
        }
        httplib::Server http;
        http.set_payload_max_length(4 * 1024 * 1024);
        http.set_read_timeout(30);
        http.set_write_timeout(120);
        const alfred::Authorizer authorize = [&store](const httplib::Request &req,
                                                      const std::string &permission) {
            auto user = store.authenticate(req.get_header_value("Authorization"));
            if (!permission.empty() && !user.has(permission)) {
                store.audit("access.denied", user.id, permission);
                throw alfred::RequestError("Permission denied", {}, "insufficient_scope", 403);
            }
            return user;
        };
        http.set_pre_routing_handler([&](const httplib::Request &req, httplib::Response &res) {
            res.set_header("X-Request-ID", "req-" + alfred::secure_random_hex(12));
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
            res.set_content(R"({"status":"ready"})", "application/json");
        });
        alfred::register_inference_endpoints(http, service, authorize);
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
        std::signal(SIGINT, on_signal);
        std::signal(SIGTERM, on_signal);
        if (!http.bind_to_port(host, port))
            throw std::runtime_error("Could not bind listener");
        std::cout << "Alfred Server listening on loopback port " << port << std::endl;
        std::thread monitor([&] {
            while (!stopped)
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            http.stop();
        });
        http.listen_after_bind();
        stopped = 1;
        monitor.join();
        service.unload();
        return 0;
    } catch (const alfred::RequestError &error) {
        std::cerr << error.code << ": " << error.what() << '\n';
        return 1;
    } catch (const std::exception &) {
        std::cerr << "Server operation failed; check configuration, permissions and local dependencies.\n";
        return 1;
    }
}
