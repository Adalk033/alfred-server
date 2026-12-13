#pragma once
#include "alfred/llm_engine.h"
#include <stdexcept>
#include <set>

namespace alfred {
class RequestError : public std::runtime_error {
  public:
    int status;
    std::string code;
    std::string param;
    RequestError(std::string message, std::string parameter = {}, std::string error_code = "invalid_request",
                 int http = 400)
        : std::runtime_error(std::move(message)), status(http), code(std::move(error_code)),
          param(std::move(parameter)) {}
};
struct InferenceRequest {
    std::string model;
    ChatRequest chat;
    LLMConfig sampling;
    std::set<std::string> explicit_sampling;
    json configuration_trace = json::object();
    bool stream = false;
    bool include_usage = false;
    const char *explicit_output_parameter() const;
    int output_reserve(int available_tokens) const;
    json context_advice(const LLMConfig &config, int prompt, int allocated) const;
};
InferenceRequest parse_inference_request(const json &body, const LLMConfig &defaults, int output_limit);
json parse_server_json(const std::string &body);
} // namespace alfred
