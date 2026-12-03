#pragma once
#include "alfred/inference_request.h"
#include <filesystem>
#include <map>

namespace alfred {
struct ServerOptions {
    std::string command = "serve";
    std::vector<std::string> positional;
    std::map<std::string, std::string> arguments;
    json effective;
    json file_config;
    std::filesystem::path directory;
    std::filesystem::path config_file;
    bool config_exists = false;
};
using EnvironmentReader = std::function<std::optional<std::string>(const std::string &)>;
json default_server_config(const std::filesystem::path &directory);
json validate_server_config(const json &input);
ServerOptions resolve_server_options(const std::vector<std::string> &arguments,
                                     const EnvironmentReader &environment = {});
void save_server_config(const std::filesystem::path &path, const json &config, bool replace);
LLMConfig server_engine_config(const json &config);
} // namespace alfred
