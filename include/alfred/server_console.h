#pragma once
#include "alfred/server_config.h"
namespace alfred {
json server_http_request(const std::string &base, const std::string &token, const std::string &method,
                         const std::string &route, const json &body = nullptr);
json run_server_command(const ServerOptions &options);
json server_hardware();
} // namespace alfred
