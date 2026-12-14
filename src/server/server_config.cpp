#include "alfred/environment.h"
#include "alfred/server_config.h"
#include "alfred/server_security.h"
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <set>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace alfred {
namespace {
bool private_ip(const json &value) {
    if (!value.is_string()) return false;
    const auto &ip = value.get_ref<const std::string &>();
    if (ip == "127.0.0.1") return true; // isolated HTTPS testing
    int octets[4]{};
    const char *cursor = ip.data(), *end = cursor + ip.size();
    for (int i = 0; i < 4; ++i) {
        auto [next, error] = std::from_chars(cursor, end, octets[i]);
        if (error != std::errc{} || *cursor == '-' || octets[i] > 255 ||
            (*cursor == '0' && next - cursor > 1)) return false;
        if (i < 3 && (next == end || *next++ != '.')) return false;
        cursor = next;
    }
    return cursor == end && (octets[0] == 10 || (octets[0] == 192 && octets[1] == 168) ||
        (octets[0] == 172 && octets[1] >= 16 && octets[1] <= 31));
}
void overlay(json &target, const json &input) {
    if (!input.is_object()) {
        target = input;
        return;
    }
    for (const auto &[key, value] : input.items()) {
        if (value.is_object() && target.contains(key) && target[key].is_object())
            overlay(target[key], value);
        else
            target[key] = value;
    }
}
// Preserve pre-profile files, including partially specified legacy resources.
void overlay_file(json &config, const json &stored) {
    if (stored.contains("resources") && stored["resources"].is_object()) {
        const auto &r = stored["resources"];
        if (!r.contains("load_profile") && (r.contains("n_ctx") || r.contains("n_gpu_layers"))) {
            config["resources"].update({{"load_profile", "manual"}, {"n_ctx", 4096}, {"n_gpu_layers", 99}});
        }
    }
    overlay(config, stored);
}
void valid(bool ok, const std::string &name, const char *message = "Invalid server configuration") {
    if (!ok)
        throw RequestError(message, name, "invalid_configuration");
}
int integer(const std::string &value, const std::string &name) {
    int parsed = 0;
    const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
    valid(result.ec == std::errc{} && result.ptr == value.data() + value.size(), name);
    return parsed;
}
bool boolean(const std::string &value, const std::string &name) {
    valid(value == "true" || value == "false" || value == "1" || value == "0", name);
    return value == "true" || value == "1";
}
void unknown(const json &input, const std::set<std::string> &allowed, const std::string &prefix = {}) {
    valid(input.is_object(), prefix);
    for (const auto &[key, value] : input.items()) {
        (void)value;
        valid(allowed.contains(key), prefix + key, "Unsupported configuration field");
    }
}
int number(const json &input, const char *key, int low, int high, const std::string &prefix) {
    valid(input.contains(key) && input[key].is_number_integer(), prefix + key);
    const auto value = input[key].get<double>();
    valid(value >= low && value <= high, prefix + key);
    return input[key].get<int>();
}
} // namespace
json default_server_config(const std::filesystem::path &directory) {
    return {{"schema_version", 1},
            {"data_dir", directory.string()},
            {"host", "127.0.0.1"},
            {"port", 8080},
            {"backend", "cuda"},
            {"import_roots", json::array()},
            {"models", json::array()},
            {"resources",
             {{"n_ctx", 0},
              {"n_gpu_layers", -1},
              {"load_profile", "auto"},
              {"context_limit", 131072},
              {"n_batch", 512},
              {"n_ubatch", 256},
              {"n_threads", 0},
              {"n_threads_batch", 0},
              {"cache_type_k", "f16"},
              {"cache_type_v", "f16"},
              {"flash_attn", -1},
              {"offload_kqv", true}}},
            {"sampling",
             {{"temperature", 0.7},
              {"top_p", 0.9},
              {"top_k", 40},
              {"min_p", 0.05},
              {"repeat_penalty", 1.1},
              {"repeat_last_n", 64},
              {"max_completion_tokens", 512},
              {"seed", nullptr}}},
            {"limits",
             {{"max_output_tokens", 8192},
              {"queue_size", 8},
              {"request_timeout_seconds", 120},
              {"usage_retention_days", 30}}},
            {"network", {{"offline", false}, {"huggingface_enabled", true}}},
            {"logging", {{"level", "info"}}}};
}
json validate_server_config(const json &input) {
    unknown(input, {"schema_version", "data_dir", "host", "port", "backend", "import_roots", "models",
                    "resources", "sampling", "limits", "network", "logging"});
    valid(input.contains("schema_version") && input["schema_version"].is_number_integer() &&
              input["schema_version"] == 1,
          "schema_version");
    valid(input.contains("data_dir") && input["data_dir"].is_string() &&
              std::filesystem::path(input["data_dir"].get<std::string>()).is_absolute(),
          "data_dir");
    auto config = default_server_config(input["data_dir"].get<std::string>());
    overlay_file(config, input);
    valid(config["host"].is_string() && (config["host"] == "127.0.0.1" || config["host"] == "::1"), "host",
          "Remote access requires a trusted TLS terminator with a loopback listener");
    number(config, "port", 1, 65535, "");
    valid(config["backend"] == "cuda" || config["backend"] == "cpu", "backend");
    valid(config["import_roots"].is_array() && config["import_roots"].size() <= 128, "import_roots");
    for (const auto &root : config["import_roots"])
        valid(root.is_string() && std::filesystem::path(root.get<std::string>()).is_absolute(),
              "import_roots");
    valid(config["models"].is_array() && config["models"].size() <= 256, "models");
    for (const auto &model : config["models"]) {
        unknown(model, {"id", "path"}, "models.");
        valid(model.contains("id") && model["id"].is_string() &&
                  model["id"].get<std::string>().starts_with("local/") && model.contains("path") &&
                  model["path"].is_string() &&
                  std::filesystem::path(model["path"].get<std::string>()).is_absolute(),
              "models");
    }
    const auto &r = config["resources"];
    unknown(r,
            {"context_limit", "n_ctx", "n_gpu_layers", "n_batch", "n_ubatch", "n_threads", "n_threads_batch", "cache_type_k",
             "cache_type_v", "flash_attn", "offload_kqv", "load_profile", "fit_margin_bytes", "fit_min_context",
             "use_mmap", "use_mlock", "prefix_checkpoint_mib", "mtp_draft_tokens"},
            "resources.");
    const auto profile = r.value("load_profile", json("manual"));
    valid(profile == "manual" || profile == "auto" || profile == "performance" || profile == "long_context", "resources.load_profile");
    const int ceiling = number(r, "context_limit", 512, 1048576, "resources.");
    const int context = number(r, "n_ctx", 0, ceiling, "resources.");
    valid(context >= 512 || (context == 0 && profile != "manual"), "resources.n_ctx", "Auto context requires an automatic load_profile");
    const int layers = number(r, "n_gpu_layers", -1, 8192, "resources.");
    valid(layers >= 0 || profile != "manual", "resources.n_gpu_layers", "Auto GPU placement requires an automatic load_profile");
    if (r.contains("fit_margin_bytes"))
        valid(r["fit_margin_bytes"].is_number_integer() && r["fit_margin_bytes"].get<double>() >= 0 &&
              r["fit_margin_bytes"].get<double>() <= 1099511627776.0, "resources.fit_margin_bytes");
    if (r.contains("fit_min_context"))
        number(r, "fit_min_context", 512, ceiling, "resources.");
    if (r.contains("prefix_checkpoint_mib"))
        number(r, "prefix_checkpoint_mib", 0, 256, "resources.");
    if (r.contains("mtp_draft_tokens"))
        number(r, "mtp_draft_tokens", 0, 4, "resources.");
    for (const char *field : {"use_mmap", "use_mlock"})
        if (r.contains(field)) valid(r[field].is_boolean(), std::string("resources.") + field);
    number(r, "n_batch", 1, 8192, "resources.");
    number(r, "n_ubatch", 0, 8192, "resources.");
    // Recurrent split_equal requires strictly more space than the depth + 1 rollback tail.
    if (const int depth = r.value("mtp_draft_tokens", 0)) {
        valid(r["n_batch"] >= depth + 2, "resources.n_batch");
        valid(r["n_ubatch"] == 0 || r["n_ubatch"] >= depth + 2, "resources.n_ubatch");
    }
    number(r, "n_threads", 0, 256, "resources.");
    number(r, "n_threads_batch", 0, 256, "resources.");
    number(r, "flash_attn", -1, 1, "resources.");
    valid(r["offload_kqv"].is_boolean(), "resources.offload_kqv");
    for (const char *key : {"cache_type_k", "cache_type_v"})
        valid(r[key] == "f16" || r[key] == "q8_0" || r[key] == "q4_0" || r[key] == "q5_0" ||
                  r[key] == "q5_1" || r[key] == "q4_1",
              std::string("resources.") + key);
    const auto &limits = config["limits"];
    unknown(limits, {"max_output_tokens", "queue_size", "request_timeout_seconds", "usage_retention_days"},
            "limits.");
    number(limits, "max_output_tokens", 1, 131071, "limits.");
    number(limits, "queue_size", 1, 128, "limits.");
    number(limits, "request_timeout_seconds", 1, 3600, "limits.");
    number(limits, "usage_retention_days", 1, 3650, "limits.");
    unknown(config["network"], {"offline", "huggingface_enabled", "https"}, "network.");
    if (config["network"].contains("https")) {
        const auto &tls = config["network"]["https"];
        unknown(tls, {"enabled", "host", "port", "allowed_clients"}, "network.https.");
        valid(tls.contains("enabled") && tls["enabled"].is_boolean(), "network.https.enabled");
        if (tls["enabled"] == true) {
            valid(tls.contains("host") && private_ip(tls["host"]), "network.https.host");
            number(tls, "port", 1, 65535, "network.https.");
            valid(tls.contains("allowed_clients") && tls["allowed_clients"].is_array() &&
                  !tls["allowed_clients"].empty() && tls["allowed_clients"].size() <= 64,
                  "network.https.allowed_clients");
            for (const auto &client : tls["allowed_clients"])
                valid(private_ip(client) && ((client == "127.0.0.1") == (tls["host"] == "127.0.0.1")),
                      "network.https.allowed_clients");
        }
    }
    for (const char *key : {"offline", "huggingface_enabled"})
        valid(config["network"][key].is_boolean(), std::string("network.") + key);
    unknown(config["logging"], {"level"}, "logging.");
    const auto level = config["logging"].value("level", json{});
    valid(level == "info" || level == "warn" || level == "error" || level == "debug", "logging.level");
    unknown(config["sampling"],
            {"temperature", "top_p", "top_k", "min_p", "repeat_penalty", "repeat_last_n", "presence_penalty", "frequency_penalty",
             "max_completion_tokens", "seed"},
            "sampling.");
    LLMConfig initial;
    initial.max_tokens = 512;
    auto body = config["sampling"];
    body["model"] = "local/config-validation";
    body["messages"] = json::array({{{"role", "user"}, {"content", ""}}});
    const auto sampling =
        parse_inference_request(body, initial, limits["max_output_tokens"].get<int>()).sampling;
    valid(context == 0 || sampling.max_tokens < context, "sampling.max_completion_tokens",
          "Output default must leave room for messages");
    return config;
}
ServerOptions resolve_server_options(const std::vector<std::string> &argv,
                                     const EnvironmentReader &supplied) {
    const auto env =
        supplied ? supplied : EnvironmentReader([](const std::string &key) -> std::optional<std::string> {
            return environment_value(key.c_str());
        });
    ServerOptions options;
    const std::set<std::string> value_flags = {
        "--config", "--data-dir",   "--host", "--port",        "--backend",       "--model", "--import-root",
        "--url",    "--id",         "--repo", "--file",        "--revision",      "--name",  "--scopes",
        "--models", "--expires-at", "--rpm",  "--concurrency", "--tokens-per-day"};
    std::vector<std::string> imports, roots;
    json overrides = json::object();
    bool named = false;
    for (size_t i = 0; i < argv.size(); ++i) {
        const auto &arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            options.command = "help";
            return options;
        }
        if (arg == "--offline" || arg == "--online") {
            overrides["network"]["offline"] = arg == "--offline";
            continue;
        }
        if (arg == "--delete-file") {
            options.arguments[arg] = "true";
            continue;
        }
        if (arg.starts_with("--")) {
            valid(value_flags.contains(arg), arg, "Unknown command option");
            valid(i + 1 < argv.size() && !argv[i + 1].starts_with("--"), arg, "Missing option value");
            auto value = argv[++i];
            options.arguments[arg] = value;
            if (arg == "--model")
                imports.push_back(value);
            if (arg == "--import-root")
                roots.push_back(value);
            continue;
        }
        if (!named) {
            options.command = arg;
            named = true;
            if (arg == "keys" || arg == "models" || arg == "config") {
                valid(i + 1 < argv.size(), arg, "Subcommand required");
                options.command += " " + argv[++i];
            }
        } else
            options.positional.push_back(arg);
    }
    const std::set<std::string> commands = {
        "serve",       "config init",  "config show",   "config validate", "keys bootstrap", "keys recover", "keys create",
        "keys list",   "keys inspect", "keys rotate",   "keys revoke",     "models list",    "models import",
        "models pull", "models load",  "models unload", "models remove",   "hardware",       "doctor",
        "status",      "stop",         "version", "models calibrate", "models calibration", "models cancel-calibration"};
    valid(commands.contains(options.command), "command", "Unknown server command");
    const bool resource = options.command == "keys inspect" || options.command == "keys rotate" ||
                          options.command == "keys revoke" || options.command == "models import" ||
                          options.command == "models load" || options.command == "models unload" ||
                          options.command == "models remove" || options.command == "models calibrate" ||
                          options.command == "models calibration" || options.command == "models cancel-calibration";
    valid(options.positional.size() == (resource ? 1u : 0u), "command",
          "Unexpected or missing resource argument");
    const auto root_env = env("ALFRED_SERVER_DATA_DIR");
    if (options.arguments.contains("--data-dir"))
        options.directory = options.arguments["--data-dir"];
    else if (root_env) {
        valid(!root_env->empty(), "ALFRED_SERVER_DATA_DIR");
        options.directory = *root_env;
    } else {
#ifdef _WIN32
        const auto base = env("LOCALAPPDATA");
        valid(base.has_value() && !base->empty(), "LOCALAPPDATA");
        options.directory = std::filesystem::path(*base) / "AlfredServer";
#else
        const auto base = env("HOME");
        valid(base.has_value() && !base->empty(), "HOME");
        options.directory = std::filesystem::path(*base) / ".alfred-server";
#endif
    }
    valid(options.directory.is_absolute(), "data_dir");
    const auto config_env = env("ALFRED_SERVER_CONFIG");
    options.config_file = options.arguments.contains("--config")
                              ? std::filesystem::path(options.arguments["--config"])
                          : config_env ? std::filesystem::path(*config_env)
                                       : options.directory / "server.json";
    valid(options.config_file.is_absolute(), "config");
    options.config_exists = std::filesystem::exists(options.config_file);
    auto config = default_server_config(options.directory);
    if (options.config_exists) {
        valid(std::filesystem::is_regular_file(options.config_file) &&
                  std::filesystem::file_size(options.config_file) <= 1024 * 1024,
              "config", "Configuration must be a regular file of at most 1 MiB");
        std::ifstream file(options.config_file, std::ios::binary);
        if (!file)
            throw RequestError("Cannot read server configuration", {}, "configuration_unavailable");
        std::string text((std::istreambuf_iterator<char>(file)), {});
        valid(text.size() <= 1024 * 1024, "config", "Configuration file is too large");
        auto stored = parse_server_json(text);
        valid(stored.is_object() && stored.contains("schema_version") && stored["schema_version"] == 1,
              "schema_version");
        overlay_file(config, stored);
    } else if ((options.arguments.contains("--config") || config_env) && options.command != "config init")
        throw RequestError("Configuration file does not exist", {}, "configuration_unavailable");
    if (options.arguments.contains("--data-dir") || root_env)
        config["data_dir"] = options.directory.string();
    options.file_config = config;
    for (const auto &[name, field] :
         std::vector<std::pair<std::string, std::string>>{{"ALFRED_SERVER_HOST", "host"},
                                                          {"ALFRED_SERVER_PORT", "port"},
                                                          {"ALFRED_SERVER_BACKEND", "backend"}})
        if (const auto value = env(name)) {
            valid(!value->empty(), name);
            config[field] = field == "port" ? json(integer(*value, name)) : json(*value);
        }
    if (const auto offline = env("ALFRED_SERVER_OFFLINE"))
        config["network"]["offline"] = boolean(*offline, "ALFRED_SERVER_OFFLINE");
    for (const auto &[flag, field] : std::vector<std::pair<std::string, std::string>>{
             {"--host", "host"}, {"--port", "port"}, {"--backend", "backend"}})
        if (options.arguments.contains(flag))
            config[field] = field == "port" ? json(integer(options.arguments[flag], flag))
                                            : json(options.arguments[flag]);
    for (const auto &root : roots)
        config["import_roots"].push_back(root);
    for (const auto &model : imports) {
        const auto split = model.find('=');
        valid(split != std::string::npos, "--model", "Use local/id=absolute.gguf");
        config["models"].push_back({{"id", model.substr(0, split)}, {"path", model.substr(split + 1)}});
    }
    overlay(config, overrides);
    if (config["models"].is_array()) {
        std::map<std::string, std::string> seen;
        auto unique = json::array();
        for (const auto &model : config["models"]) {
            if (model.is_object() && model.contains("id") && model["id"].is_string() &&
                model.contains("path") && model["path"].is_string()) {
                const auto id = model["id"].get<std::string>(), path = model["path"].get<std::string>();
                const auto found = seen.find(id);
                if (found != seen.end()) {
                    valid(found->second == path, "models.id", "Model ID has conflicting configured paths");
                    continue;
                }
                seen.emplace(id, path);
            }
            unique.push_back(model);
        }
        config["models"] = std::move(unique);
    }
    options.effective = validate_server_config(config);
    options.directory = options.effective["data_dir"].get<std::string>();
    return options;
}
void save_server_config(const std::filesystem::path &path, const json &input, bool replace) {
    const auto config = validate_server_config(input);
    if (!replace && std::filesystem::exists(path))
        throw RequestError("Configuration already exists", {}, "configuration_exists", 409);
    if (!std::filesystem::is_directory(path.parent_path()))
        throw RequestError("Configuration directory does not exist", {}, "configuration_unavailable");
    const auto temporary = path.parent_path() / (".config-" + secure_random_hex(8) + ".tmp");
    try {
        {
            std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
            if (!file)
                throw std::runtime_error("Cannot write configuration");
            file << config.dump(2) << '\n';
            file.flush();
            if (!file)
                throw std::runtime_error("Cannot flush configuration");
        }
#ifdef _WIN32
        if (!MoveFileExW(temporary.c_str(), path.c_str(),
                         MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0)))
            throw std::runtime_error("Cannot publish configuration");
#else
        if (!replace && std::filesystem::exists(path))
            throw std::runtime_error("Configuration already exists");
        std::filesystem::rename(temporary, path);
#endif
    } catch (...) {
        std::error_code error;
        std::filesystem::remove(temporary, error);
        throw;
    }
}
LLMConfig server_engine_config(const json &config) {
    auto body = config["sampling"];
    body["model"] = "local/config";
    body["messages"] = json::array({{{"role", "user"}, {"content", ""}}});
    LLMConfig initial;
    initial.max_tokens = 512;
    auto result =
        parse_inference_request(body, initial, config["limits"]["max_output_tokens"].get<int>()).sampling;
    const auto &resources = config["resources"];
    result.n_ctx = resources["n_ctx"];
    result.context_limit = resources.value("context_limit", 131072);
    result.n_gpu_layers = config["backend"] == "cpu" ? 0 : resources["n_gpu_layers"].get<int>();
    result.configured_gpu_layers = result.n_gpu_layers;
    result.load_profile = resources.value("load_profile", std::string("manual"));
    result.fit_margin_bytes = resources.value("fit_margin_bytes", result.fit_margin_bytes);
    result.fit_min_context = resources.value("fit_min_context", result.fit_min_context);
    result.prefix_checkpoint_mib = resources.value("prefix_checkpoint_mib", 0);
    result.mtp_draft_tokens = resources.value("mtp_draft_tokens", 0);
    result.use_mmap = resources.value("use_mmap", result.use_mmap);
    result.use_mlock = resources.value("use_mlock", result.use_mlock);
    result.n_batch = resources["n_batch"];
    result.n_ubatch = resources["n_ubatch"];
    result.n_threads = resources["n_threads"];
    result.n_threads_batch = resources["n_threads_batch"];
    result.cache_type_k = resources["cache_type_k"].get<std::string>();
    result.cache_type_v = resources["cache_type_v"].get<std::string>();
    result.flash_attn = resources["flash_attn"];
    result.offload_kqv = resources["offload_kqv"];
    return result;
}
} // namespace alfred
