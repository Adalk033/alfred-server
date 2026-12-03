#include "alfred/inference_service.h"
#include <ctime>
#include <random>
#include <thread>

namespace alfred {
namespace {
json public_model(const RegisteredModel &model) {
    return {{"id", model.id},
            {"object", "model"},
            {"created", 0},
            {"owned_by", "local"},
            {"alfred", {{"provider", "local"}, {"capabilities", model.capabilities}}}};
}
std::string request_id() {
    static std::atomic<uint64_t> seq{0};
    static const auto startup = std::to_string(std::random_device{}());
    return "chatcmpl-" + startup + "-" + std::to_string(++seq);
}
std::string finish_reason(const ChatResult &result) {
    return !result.tool_calls.empty()                               ? "tool_calls"
           : generation_truncated(result.inference.termination.end) ? "length"
                                                                    : "stop";
}
json usage(const ChatResult &result) {
    const auto &r = result.inference;
    return {{"prompt_tokens", r.tokens_prompt},
            {"completion_tokens", r.tokens_generated},
            {"total_tokens", r.tokens_prompt + r.tokens_generated},
            {"prompt_tokens_details", {{"cached_tokens", r.tokens_reused}}}};
}
void check_result(const ChatResult &result) {
    if (!result.inference.success)
        throw RequestError("Inference did not complete", {},
                           result.inference.error_code.empty()
                               ? generation_end_name(result.inference.termination.end)
                               : result.inference.error_code,
                           500);
}
json tool_calls(const ChatResult &result, const InferenceRequest &request, const std::string &id) {
    auto calls = json::array();
    size_t index = 0;
    for (const auto &call : result.tool_calls) {
        if (!validate_tool_call(call, request.chat.tools))
            throw RequestError("Model returned an invalid tool call", {}, "invalid_tool_call", 500);
        calls.push_back({{"id", call.id.empty() ? "call_" + id + "_" + std::to_string(index++) : call.id},
                         {"type", "function"},
                         {"function", {{"name", call.name}, {"arguments", call.arguments.dump()}}}});
    }
    return calls;
}
} // namespace
void LocalInferenceService::register_model(RegisteredModel model) {
    std::lock_guard lock(registry_mutex_);
    registry_.insert_or_assign(model.id, std::move(model));
}
json LocalInferenceService::models() const {
    std::lock_guard lock(registry_mutex_);
    auto rows = json::array();
    for (const auto &[id, m] : registry_) {
        (void)id;
        try{if(m.validate)m.validate();}catch(...){continue;}
        rows.push_back(public_model(m));
    }
    return {{"object", "list"}, {"data", rows}};
}
json LocalInferenceService::model(const std::string &id) const {
    std::lock_guard lock(registry_mutex_);
    auto found = registry_.find(id);
    if (found == registry_.end())
        throw RequestError("Model not found", "model", "model_not_found", 404);
    try{if(found->second.validate)found->second.validate();}catch(...){throw RequestError("Registered model files are unavailable","model","model_unavailable",503);}
    return public_model(found->second);
}
LocalInferenceService::Prepared::Prepared(LocalInferenceService &owner,
                                          std::unique_lock<std::timed_mutex> lease, InferenceRequest input)
    : service(owner), lock(std::move(lease)), request(std::move(input)),
      started(std::chrono::steady_clock::now()) {}
ChatResult LocalInferenceService::Prepared::run(const TokenCallback &callback,
                                                const std::function<bool()> &alive) {
    const auto deadline = started + std::chrono::seconds(service.timeout_seconds);
    auto active = [&] {
        return !service.stopping_.load() && std::chrono::steady_clock::now() < deadline &&
               (!alive || alive());
    };
    if (!active())
        throw RequestError("Request timed out", {}, "request_timeout", 504);
    auto result = service.engine_.generate_chat(request.chat, callback, &service.stopping_, active);
    if (std::chrono::steady_clock::now() >= deadline)
        throw RequestError("Request timed out", {}, "request_timeout", 504);
    return result;
}
std::shared_ptr<LocalInferenceService::Prepared>
LocalInferenceService::prepare(const json &body, const std::string &scope,
                               const std::function<bool()> &alive) {
    if (stopping_.load())
        throw RequestError("Server is stopping", {}, "server_stopping", 503);
    // Schema and size validation precede queue admission and model allocation.
    auto request = parse_inference_request(body, defaults, output_limit);
    RegisteredModel model;
    {
        std::lock_guard lock(registry_mutex_);
        auto found = registry_.find(request.model);
        if (found == registry_.end())
            throw RequestError("Model not found", "model", "model_not_found", 404);
        model = found->second;
    }
    request = parse_inference_request(body, model.config, output_limit);
    if (queued_.fetch_add(1) >= queue_limit) {
        queued_.fetch_sub(1);
        throw RequestError("Local inference queue is full", {}, "server_busy", 429);
    }
    struct QueueGuard {
        std::atomic<int> &count;
        ~QueueGuard() {
            --count;
        }
    } guard{queued_};
    std::unique_lock<std::timed_mutex> lease(execution_, std::defer_lock);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout_seconds);
    while (!lease.try_lock_for(std::chrono::milliseconds(20))) {
        if (stopping_.load())
            throw RequestError("Server is stopping", {}, "server_stopping", 503);
        if (alive && !alive())
            throw RequestError("Client disconnected", {}, "cancelled", 499);
        if (std::chrono::steady_clock::now() >= deadline)
            throw RequestError("Queue wait timed out", {}, "request_timeout", 504);
    }
    if (model.validate)
        model.validate();
    if (loaded_ != model.id || loaded_revision_ != model.revision) {
        if (!engine_.load_model(model.config, &stopping_)) {
            loaded_.clear();
            throw RequestError("Model could not be loaded", "model", "model_load_failed", 503);
        }
        loaded_ = model.id;
        loaded_revision_ = model.revision;
        auto info = engine_.try_runtime_info();
        if (model.config.n_gpu_layers > 0 && info && info->mode == "cpu") {
            engine_.unload_model();
            loaded_.clear();
            throw RequestError("CUDA requested but unavailable", {}, "backend_unavailable", 503);
        }
        model.capabilities = engine_.chat_capabilities();
        register_model(model);
    }
    const auto caps = engine_.chat_capabilities();
    if (!request.chat.tools.empty() && !caps.value("tool_calls", false))
        throw RequestError("Model does not support tools", "tools", "unsupported_capability");
    for (const auto &message : request.chat.turn)
        if (message.role == "system" && !caps.value("system_role", false))
            throw RequestError("Model does not support system messages", "messages",
                               "unsupported_capability");
    request.chat.cache_scope = scope + "/" + model.id;
    const int count = engine_.count_chat_tokens(request.chat);
    if (count < 0)
        throw RequestError("Model template could not render messages", "messages", "chat_template_error");
    if (static_cast<int64_t>(count) + request.sampling.max_tokens > engine_.context_length())
        throw RequestError("Messages plus output reserve exceed context capacity", "messages",
                           "context_length_exceeded");
    return std::make_shared<Prepared>(*this, std::move(lease), std::move(request));
}
void LocalInferenceService::unload() {
    std::lock_guard lock(execution_);
    engine_.unload_model();
    loaded_.clear();
}
void LocalInferenceService::unload_model(const std::string &id) {
    std::lock_guard lock(execution_);
    if (loaded_ == id) {
        engine_.unload_model();
        loaded_.clear();
    }
}
void LocalInferenceService::unregister_model(const std::string &id) {
    std::lock_guard execution(execution_);
    std::lock_guard registry(registry_mutex_);
    registry_.erase(id);
    if (loaded_ == id) {
        engine_.unload_model();
        loaded_.clear();
    }
}
json LocalInferenceService::status() {
    std::unique_lock lock(execution_, std::try_to_lock);
    if (!lock)
        return {{"state", "processing"}, {"loaded_model", nullptr}};
    return {{"state", loaded_.empty() ? "idle" : "loaded"},
            {"loaded_model", loaded_.empty() ? json(nullptr) : json(loaded_)}};
}
json inference_error(const RequestError &error) {
    return {{"error",
             {{"message", error.what()},
              {"type", error.status == 401   ? "authentication_error"
                       : error.status == 403 ? "permission_error"
                       : error.status >= 500 ? "server_error"
                                             : "invalid_request_error"},
              {"code", error.code},
              {"param", error.param.empty() ? json(nullptr) : json(error.param)}}}};
}
json completion_result(const ChatResult &result, const InferenceRequest &request, const std::string &id,
                       int64_t created) {
    check_result(result);
    json message = {{"role", "assistant"}, {"content", result.inference.text}};
    if (!result.reasoning.empty())
        message["reasoning_content"] = result.reasoning;
    if (!result.tool_calls.empty()) {
        message["tool_calls"] = tool_calls(result, request, id);
        if (result.inference.text.empty())
            message["content"] = nullptr;
    }
    return {{"id", id},
            {"object", "chat.completion"},
            {"created", created},
            {"model", request.model},
            {"choices", json::array({{{"index", 0},
                                      {"message", message},
                                      {"finish_reason", finish_reason(result)},
                                      {"logprobs", nullptr}}})},
            {"usage", usage(result)}};
}
void register_inference_endpoints(httplib::Server &http, LocalInferenceService &service,
                                  const Authorizer &authorize) {
    auto safe = [](auto handler) {
        return [handler](const httplib::Request &req, httplib::Response &res) {
            try {
                handler(req, res);
            } catch (const RequestError &error) {
                res.status = error.status;
                res.set_content(inference_error(error).dump(), "application/json");
            } catch (...) {
                res.status = 500;
                res.set_content(
                    inference_error(RequestError("Internal server error", {}, "internal_error", 500)).dump(),
                    "application/json");
            }
        };
    };
    http.Get("/v1/models", safe([&service, authorize](const httplib::Request &req, httplib::Response &res) {
                 auto principal = authorize(req, "models:read");
                 auto result = service.models();
                 auto rows = json::array();
                 for (const auto &model : result["data"])
                     if (principal.allows(model["id"].get<std::string>()))
                         rows.push_back(model);
                 result["data"] = rows;
                 res.set_content(result.dump(), "application/json");
             }));
    http.Get(R"(/v1/models/(.+))",
             safe([&service, authorize](const httplib::Request &req, httplib::Response &res) {
                 auto principal = authorize(req, "models:read");
                 const auto id = req.matches[1].str();
                 if (!principal.allows(id))
                     throw RequestError("Model not found", "model", "model_not_found", 404);
                 res.set_content(service.model(id).dump(), "application/json");
             }));
    http.Post(
        "/v1/chat/completions",
        safe([&service, authorize](const httplib::Request &req, httplib::Response &res) {
            auto principal = authorize(req, "inference:execute");
            if (req.body.size() > 4 * 1024 * 1024)
                throw RequestError("Request body too large", {}, "payload_too_large", 413);
            const auto body = parse_server_json(req.body);
            const auto id = request_id();
            const int64_t created = static_cast<int64_t>(std::time(nullptr));
            res.set_header("X-Request-ID", id);
            if (body.is_object() && body.contains("model") && body["model"].is_string() &&
                !principal.allows(body["model"].get<std::string>()))
                throw RequestError("Model is not permitted for this key", "model", "model_not_allowed", 403);
            auto prepared =
                service.prepare(body, principal.id, [&req] { return !req.is_connection_closed(); });
            if (!prepared->request.stream) {
                auto result = prepared->run({}, [&req] { return !req.is_connection_closed(); });
                res.set_content(completion_result(result, prepared->request, id, created).dump(),
                                "application/json");
                return;
            }
            res.set_header("Cache-Control", "no-cache");
            res.set_header("X-Accel-Buffering", "no");
            res.set_chunked_content_provider("text/event-stream", [prepared, id,
                                                                   created](size_t, httplib::DataSink &sink) {
                bool connected = true;
                const auto alive = [&] { return connected && (!sink.is_writable || sink.is_writable()); };
                const auto send = [&](const json &value) {
                    auto frame = "data: " + value.dump() + "\n\n";
                    connected = alive() && sink.write(frame.data(), frame.size());
                    return connected;
                };
                const auto chunk = [&](const json &delta, const json &finish) {
                    json value = {{"id", id},
                                  {"object", "chat.completion.chunk"},
                                  {"created", created},
                                  {"model", prepared->request.model},
                                  {"choices", json::array({{{"index", 0},
                                                            {"delta", delta},
                                                            {"finish_reason", finish},
                                                            {"logprobs", nullptr}}})}};
                    if (prepared->request.include_usage)
                        value["usage"] = nullptr;
                    return value;
                };
                try {
                    if (!send(chunk({{"role", "assistant"}, {"content", ""}}, nullptr)))
                        return false;
                    const auto result = prepared->run(
                        [&](const std::string &content) {
                            return send(chunk({{"content", content}}, nullptr));
                        },
                        alive);
                    if (!alive())
                        return false;
                    check_result(result);
                    if (!result.reasoning.empty() &&
                        !send(chunk({{"reasoning_content", result.reasoning}}, nullptr)))
                        return false;
                    auto calls = tool_calls(result, prepared->request, id);
                    for (size_t i = 0; i < calls.size(); ++i) {
                        calls[i]["index"] = i;
                        if (!send(chunk({{"tool_calls", json::array({calls[i]})}}, nullptr)))
                            return false;
                    }
                    if (!send(chunk(json::object(), finish_reason(result))))
                        return false;
                    if (prepared->request.include_usage && !send({{"id", id},
                                                                  {"object", "chat.completion.chunk"},
                                                                  {"created", created},
                                                                  {"model", prepared->request.model},
                                                                  {"choices", json::array()},
                                                                  {"usage", usage(result)}}))
                        return false;
                    constexpr std::string_view done = "data: [DONE]\n\n";
                    if (!sink.write(done.data(), done.size()))
                        return false;
                    sink.done();
                    return true;
                } catch (const RequestError &error) {
                    if (alive())
                        send(inference_error(error));
                    sink.done();
                    return false;
                } catch (...) {
                    if (alive())
                        send(inference_error(RequestError("Inference failed", {}, "internal_error", 500)));
                    sink.done();
                    return false;
                }
            });
        }));
}
} // namespace alfred
