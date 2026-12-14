#include "alfred/environment.h"
#include "alfred/server_console.h"
#include "alfred/hf_transport.h"
#include "alfred/gpu_manager.h"
#include <httplib.h>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <thread>
#include <regex>
#ifdef _WIN32
#include <winhttp.h>
#endif

namespace alfred {
namespace {
std::vector<std::string> comma(const std::string &value) {
    std::vector<std::string> out;
    std::istringstream input(value);
    for (std::string item; std::getline(input, item, ',');) {
        if (item.empty())
            throw RequestError("Empty list value");
        out.push_back(item);
    }
    return out;
}
std::string model_id(const std::string &filename) {
    const auto stem = std::filesystem::path(filename).stem().string();
    std::string id = "local/";
    for (unsigned char c : stem)
        id += static_cast<char>(
            (c >= 'A' && c <= 'Z')
                ? c - 'A' + 'a'
                : ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-' ? c : '-'));
    return id;
}
int64_t numeric(const std::string &value) {
    int64_t parsed = 0;
    const auto r = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (r.ec != std::errc{} || r.ptr != value.data() + value.size())
        throw RequestError("Invalid numeric command argument");
    return parsed;
}
#ifdef _WIN32
std::wstring wide(const std::string &text) {
    const auto size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                                          static_cast<int>(text.size()), nullptr, 0);
    if (size <= 0 && !text.empty())
        throw RequestError("Invalid UTF-8 connection value");
    std::wstring out(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), out.data(),
                        size);
    return out;
}
struct HttpHandle {
    HINTERNET value;
    explicit HttpHandle(HINTERNET handle) : value(handle) {
        if (!handle)
            throw RequestError("Cannot initialize HTTP client", {}, "connection_error", 503);
    }
    ~HttpHandle() {
        WinHttpCloseHandle(value);
    }
    operator HINTERNET() const {
        return value;
    }
};
#endif
} // namespace
json server_http_request(const std::string &base, const std::string &token, const std::string &method,
                         const std::string &route, const json &body) {
    if (token.empty() || token.find_first_of("\r\n") != std::string::npos)
        throw RequestError("Set ALFRED_API_KEY through a secure environment or OS credential wrapper", {},
                           "missing_api_key", 401);
    static const std::regex origin(R"((https?)://(\[[0-9a-fA-F:]+\]|[a-zA-Z0-9.-]+)(?::([0-9]{1,5}))?/?$)");
    std::smatch parsed;
    if (!std::regex_match(base, parsed, origin))
        throw RequestError("Use a server origin without credentials, query or path", {}, "invalid_base_url");
    auto host = parsed[2].str();
    if (host.starts_with('['))
        host = host.substr(1, host.size() - 2);
    const bool tls = parsed[1] == "https";
    if (!tls && host != "127.0.0.1" && host != "::1" && host != "localhost")
        throw RequestError("Remote administration requires HTTPS", {}, "insecure_connection");
    const int port = parsed[3].matched ? static_cast<int>(numeric(parsed[3])) : tls ? 443 : 80;
    if (port < 1 || port > 65535)
        throw RequestError("Invalid server port");
    const auto payload = body.is_null() ? std::string{} : body.dump();
    std::string content;
    int status = 0;
#ifdef _WIN32
    HttpHandle session(WinHttpOpen(L"AlfredServerConsole/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                   WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    WinHttpSetTimeouts(session, 10000, 10000, 30000, 180000);
    const auto destination = wide(host);
    HttpHandle connection(WinHttpConnect(session, destination.c_str(), static_cast<INTERNET_PORT>(port), 0));
    const auto verb = wide(method), path = wide(route);
    HttpHandle request(WinHttpOpenRequest(connection, verb.c_str(), path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                          WINHTTP_DEFAULT_ACCEPT_TYPES, tls ? WINHTTP_FLAG_SECURE : 0));
    DWORD disabled = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_COOKIES;
    WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled));
    const auto headers = wide("Authorization: Bearer " + token + "\r\nContent-Type: application/json\r\n");
    if (!WinHttpSendRequest(request, headers.c_str(), static_cast<DWORD>(headers.size()),
                            payload.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char *>(payload.data()),
                            static_cast<DWORD>(payload.size()), static_cast<DWORD>(payload.size()), 0) ||
        !WinHttpReceiveResponse(request, nullptr))
        throw RequestError("Cannot reach the configured server", {}, "connection_error", 503);
    DWORD code = 0, length = sizeof(code);
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &code, &length, WINHTTP_NO_HEADER_INDEX))
        throw RequestError("Invalid server response", {}, "connection_error", 502);
    status = static_cast<int>(code);
    char buffer[65536];
    DWORD count = 0;
    bool complete = false;
    while (WinHttpReadData(request, buffer, sizeof(buffer), &count)) {
        if (!count) {
            complete = true;
            break;
        }
        if (content.size() + count > 16 * 1024 * 1024)
            throw RequestError("Server response is too large", {}, "response_too_large", 502);
        content.append(buffer, count);
    }
    if (!complete)
        throw RequestError("Server response was interrupted", {}, "connection_error", 502);
#else
    httplib::Client client(base);
    client.set_follow_location(false);
    client.set_connection_timeout(10);
    client.set_read_timeout(180);
    httplib::Request outgoing;
    outgoing.method = method;
    outgoing.path = route;
    outgoing.headers = {{"Authorization", "Bearer " + token}, {"Content-Type", "application/json"}};
    outgoing.body = payload;
    auto result = client.send(outgoing);
    if (!result)
        throw RequestError("Cannot reach the configured server", {}, "connection_error", 503);
    status = result->status;
    content = result->body;
#endif
    auto value = json::parse(content, nullptr, false);
    if (value.is_discarded())
        throw RequestError("Server did not return JSON", {}, "invalid_response", 502);
    if (status < 200 || status >= 300) {
        const auto error = value.value("error", json::object());
        throw RequestError(
            error.is_object() ? error.value("message", std::string("Server request failed"))
                              : "Server request failed",
            {}, error.is_object() ? error.value("code", std::string("http_error")) : "http_error", status);
    }
    return value;
}
json server_hardware() {
    auto &gpu = GPUManager::instance();
    // detect() caches availability and memory together. Resource queries must
    // not advertise the pre-load VRAM snapshot after allocation or unload.
    gpu.refresh();
    const auto memory = gpu.memory_snapshot();
    return {{"logical_processors", std::thread::hardware_concurrency()},
            {"engine", engine_capabilities()},
            {"gpu", json::parse(gpu.status_json())},
            {"ram_total_bytes", memory.ram_total_bytes ? json(*memory.ram_total_bytes) : json(nullptr)},
            {"ram_available_bytes",
             memory.ram_available_bytes ? json(*memory.ram_available_bytes) : json(nullptr)}};
}
json run_server_command(const ServerOptions &options) {
    const auto &args = options.arguments;
    const auto get = [&](const std::string &name, const std::string &initial = std::string{}) {
        auto found = args.find(name);
        return found == args.end() ? initial : found->second;
    };
    if (options.command == "hardware")
        return server_hardware();
    if (options.command == "doctor") {
        auto result = server_hardware();
        result["configuration_valid"] = true;
        result["configuration_exists"] = options.config_exists;
        result["data_directory_exists"] = std::filesystem::is_directory(options.directory);
        result["backend_requested"] = options.effective["backend"];
        result["network_diagnostics_performed"] = false;
        result["models_configured"] = options.effective["models"].size();
        return result;
    }
    auto default_url =
        std::string("http://") +
        (options.effective["host"] == "::1" ? "[::1]" : options.effective["host"].get<std::string>()) + ":" +
        std::to_string(options.effective["port"].get<int>());
    const auto base = get("--url", alfred::environment_value("ALFRED_SERVER_URL").value_or(default_url));
    const auto key = alfred::environment_value("ALFRED_API_KEY").value_or("");
    auto request = [&](const std::string &route, const json &body = json(nullptr),
                       const std::string &method = std::string("GET")) {
        return server_http_request(base, key, method, route, body);
    };
    const auto positional = [&] {
        if (options.positional.size() != 1)
            throw RequestError("Exactly one resource argument is required");
        return options.positional[0];
    };
    const auto admin_model = [&] {
        const auto id = positional();
        const auto listed = request("/api/v1/models");
        for (const auto &model : listed["data"])
            if (model["id"] == id || model.value("public_id", std::string{}) == id || model["admin_id"] == id)
                return model["admin_id"].get<std::string>();
        throw RequestError("Model not found", {}, "not_found", 404);
    };
    const auto &command = options.command;
    if (command == "status")
        return request("/api/v1/system/status");
    if (command == "stop")
        return request("/api/v1/system/stop", json::object(), "POST");
    if (command == "models list")
        return request("/api/v1/models");
    if (command == "models import") {
        const auto path = positional();
        return request("/api/v1/models/import", {{"id", get("--id", model_id(path))}, {"path", path}},
                       "POST");
    }
    if (command == "models pull") {
        if (get("--repo").empty() || get("--file").empty())
            throw RequestError("models pull requires --repo and --file");
        return request("/api/v1/models/download",
                       {{"id", get("--id", model_id(get("--file")))},
                        {"repo", get("--repo")},
                        {"filename", get("--file")},
                        {"revision", get("--revision", "main")}},
                       "POST");
    }
    if (command == "models load" || command == "models unload")
        return request("/api/v1/models/" + admin_model() + "/" +
                           (command == "models load" ? "load" : "unload"),
                       json::object(), "POST");
    if (command == "models calibration" || command == "models calibrate" || command == "models cancel-calibration") {
        const auto route = "/api/v1/models/" + admin_model() + "/calibration";
        if (command == "models calibration") return request(route);
        return request(route + (command == "models calibrate" ? "/run" : "/cancel"), json::object(), "POST");
    }
    if (command == "models remove")
        return request("/api/v1/models/" + admin_model() +
                           (args.contains("--delete-file") ? "?delete_file=true" : ""),
                       nullptr, "DELETE");
    if (command == "keys list")
        return request("/api/v1/keys");
    if (command == "keys inspect")
        return request("/api/v1/keys/" + url_encode(positional()));
    if (command == "keys rotate" || command == "keys revoke")
        return request("/api/v1/keys/" + url_encode(positional()) + "/" +
                           (command == "keys rotate" ? "rotate" : "revoke"),
                       json::object(), "POST");
    if (command == "keys create") {
        if (get("--name").empty())
            throw RequestError("keys create requires --name");
        json body = {{"name", get("--name")},
                     {"scopes", comma(get("--scopes", "inference:execute,models:read"))},
                     {"allowed_models", comma(get("--models", "*"))}};
        for (const auto &[flag, field] :
             std::vector<std::pair<std::string, std::string>>{{"--expires-at", "expires_at"},
                                                              {"--rpm", "rpm"},
                                                              {"--concurrency", "concurrency"},
                                                              {"--tokens-per-day", "tokens_per_day"}})
            if (args.contains(flag))
                body[field] = numeric(get(flag));
        return request("/api/v1/keys", body, "POST");
    }
    throw RequestError("Unknown server command", {}, "invalid_command");
}
} // namespace alfred
