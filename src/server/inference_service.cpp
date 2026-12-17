#include "alfred/inference_service.h"
#include "alfred/usage_accounting.h"
#include "alfred/server_security.h"
#include "alfred/model_profiles.h"
#include "alfred/inference_metrics.h"
#include "alfred/logger.h"
#include <ctime>
#include <random>
#include <thread>

namespace alfred {
std::shared_lock<std::shared_mutex> LocalInferenceService::ordinary_access() {
    if (calibration_owner_ == this) return {};
    std::shared_lock lock(administrative_, std::try_to_lock);
    if (!lock) throw RequestError("Administrative calibration owns the engine", {}, "calibration_busy", 409);
    return lock;
}
LocalInferenceService::CalibrationLease::CalibrationLease(LocalInferenceService& service, LLMConfig config)
    : service_(service), lock_(service.administrative_, std::try_to_lock) {
    if (!lock_.owns_lock()) throw RequestError("Calibration requires an idle engine and queue", {}, "engine_busy", 409);
    calibration_owner_ = &service_;
    try {
        service_.unload();
        service_.calibration_config_ = std::move(config);
        service_.calibrating_ = true;
    } catch (...) { calibration_owner_ = nullptr; throw; }
}
LocalInferenceService::CalibrationLease::~CalibrationLease() {
    try { service_.unload(); } catch (...) { service_.request_stop(); }
    service_.calibration_config_.reset();
    service_.calibrating_ = false;
    calibration_owner_ = nullptr;
}
namespace {
struct RequestDiagnostic {
    std::string model;
    std::string credential_id;
    const char *stage = "authorization";
};
// Closed, bounded diagnostic payload: never include exception text or request data.
void rejected_request(const std::string &id, const RequestError &error,
                      const char *endpoint, const char *method, const char *stage, double elapsed_ms,
                      const RequestDiagnostic &diagnostic = {}) {
    auto bounded = [](const std::string &value) {
        std::string out;
        for (unsigned char ch : value.substr(0, 96))
            out += (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                   (ch >= '0' && ch <= '9') || ch == '_' || ch == '.' || ch == '-' ? char(ch) : '_';
        return out;
    };
    // Unknown property names may themselves contain private text. Keep only known schema segments.
    static const std::set<std::string> fields = {"body","model","messages","role","content","reasoning_content",
        "tool_calls","tool_call_id","name","id","type","function","arguments","tools","description",
        "parameters","strict","tool_choice","parallel_tool_calls","stream","stream_options","include_usage",
        "reasoning_effort","enable_thinking","chat_template_kwargs","max_tokens","max_completion_tokens",
        "temperature","top_p","top_k","min_p","repeat_penalty","repeat_last_n","frequency_penalty",
        "presence_penalty","seed","stop","n","response_format","json_schema","schema"};
    std::string parameter;
    for (size_t begin = 0; begin < error.param.size();) {
        const auto end = error.param.find('.', begin);
        const auto part = error.param.substr(begin, end == std::string::npos ? end : end - begin);
        if (!parameter.empty()) parameter += '.';
        parameter += fields.contains(part) ? part : "<unknown>";
        if (end == std::string::npos || parameter.size() >= 96) break;
        begin = end + 1;
    }
    json event = {{"event", "request_rejected"}, {"request_id", bounded(id)},
        {"timestamp", static_cast<int64_t>(std::time(nullptr))}, {"endpoint", endpoint}, {"method", method},
        {"http_status", error.status}, {"code", bounded(error.code)}, {"param", parameter},
        {"stage", stage}, {"duration_ms", elapsed_ms}};
    if (!diagnostic.model.empty()) event["model"] = diagnostic.model.substr(0,256);
    if (!diagnostic.credential_id.empty()) event["credential_id"] = bounded(diagnostic.credential_id);
    log_warn(event.dump(-1, ' ', false, json::error_handler_t::replace));
}
json public_model(const RegisteredModel &model, int output_limit) {
    auto capabilities = model.capabilities;
    auto discovered = model.metadata.value("discovered_controls", json::object());
    const auto publish_defaults = [&](json &controls) {
        if (!controls.is_object()) return;
        for (const char *name : {"enable_thinking", "reasoning_effort"}) {
            if (!controls.contains(name) || !controls[name].is_object()) continue;
            auto &control = controls[name];
            // Administrative load caches public capabilities. Preserve the
            // runtime policy default so clearing a preference restores it.
            if (!control.contains("server_default"))
                control["server_default"] = control.value("default", json(nullptr));
            control["default"] = control["server_default"];
            control["default_source"] = "server_default";
            if (model.persistent_defaults.contains(name) && !model.persistent_defaults[name].is_null()) {
                control["default"] = model.persistent_defaults[name];
                control["default_source"] = "model_preferences";
            }
        }
    };
    publish_defaults(discovered);
    if (capabilities.is_object() && capabilities.contains("controls")) {
        publish_defaults(capabilities["controls"]);
        if (capabilities["controls"].contains("reasoning_effort"))
            capabilities["default_reasoning_effort"] = capabilities["controls"]["reasoning_effort"]["default"];
    }
    const auto &id = model.public_id.empty() ? model.id : model.public_id;
    json result = {{"id", id},
            {"display_name", model.display_name.empty() ? id : model.display_name},
            {"object", "model"},
            {"created", 0},
            {"owned_by", "local"},
            {"alfred",
             {{"provider", "local"},
              {"internal_id", model.id},
              {"aliases", id == model.id ? json::array() : json::array({model.id})},
              {"capabilities", capabilities},
              {"capability_validation", capabilities.is_object() ? "current_runtime_snapshot" : "native_allocation_pending"},
              {"profile", describe_model_profile(model.metadata)},
              {"metadata", {{"architecture", model.metadata.value("architecture", json(nullptr))},
                            {"inspection_current", model.metadata.value("runtime_inspection_current", false)},
                            {"native_context_length", model.metadata.value("native_context_length", json(nullptr))},
                            {"discovered_controls", discovered}}},
              {"defaults",
               {{"temperature", model.config.temperature},
                {"top_p", model.config.top_p},
                {"top_k", model.config.top_k},
                {"min_p", model.config.min_p},
                {"repeat_penalty", model.config.repeat_penalty},
                {"repeat_last_n", model.config.repeat_last_n},
                {"max_tokens", model.config.max_tokens},
                {"seed", model.config.seed < 0 ? json(nullptr) : json(model.config.seed)}}},
              {"configured_resources",
               {{"n_ctx", model.config.n_ctx},
                {"n_batch", model.config.n_batch},
                {"n_ubatch", model.config.n_ubatch},
                {"n_gpu_layers", model.config.n_gpu_layers}}}}}};
    const auto &cfg = model.config;
    auto &resources = result["alfred"]["configured_resources"];
    resources["load_profile"] = cfg.load_profile;
    resources["context_limit"] = cfg.context_limit;
    resources["op_offload"] = cfg.op_offload;
    auto &sources = result["alfred"]["resource_sources"];
    for (const char *key : {"load_profile", "n_ctx", "n_gpu_layers", "n_batch", "n_ubatch", "op_offload"})
        sources[key] = model.resource_preferences.contains(key) ? "model" : "server";
    const bool live = model.effective_context.is_number_integer() && model.effective_context > 0;
    const auto native = model.metadata.value("native_context_length", json(nullptr));
    const int history = model.previous_context > 0 ? model.previous_context :
        model.persisted_context > 0 ? model.persisted_context : cfg.calibrated_context;
    const char *source = live ? "allocated" : cfg.n_ctx ? "configured" :
        model.previous_context > 0 ? "previous_allocation" : model.persisted_context > 0 ? "persisted_allocation" :
        history > 0 ? "calibration" : "auto_floor";
    int window = live ? model.effective_context.get<int>() : std::min(cfg.context_limit,
        cfg.n_ctx > 0 ? cfg.n_ctx : history > 0 ? history : cfg.fit_min_context);
    if (!live && native.is_number_integer() && native > 0 && native < window) window = native.get<int>();
    const auto &plan = model.context_plan;
    const auto field = [&](const char *key) -> json {
        return plan.is_object() ? plan.value(key, json(nullptr)) : json(nullptr);
    };
    // Unloaded windows are conservative discovery hints, never verified allocations.
    const int output = std::min(output_limit, std::max(1, window - 1));
    // Clients that reserve output before rendering need room for input too.
    // Keep the absolute limit separate from the recommended reservation.
    const int recommended = std::min({output, cfg.max_tokens, std::max(1, window / 2)});
    result["context_length"] = window;
    result["meta"] = {{"n_ctx", window}};
    result["max_output_tokens"] = output;
    result["alfred"]["context"] = {
        {"source", source}, {"advertised", window},
        {"previously_allocated", history > 0 ? json(history) : json(nullptr)},
        {"recommended_output", recommended}, {"input_with_recommended_output", window - recommended},
        {"max_output", output}, {"default_output", std::min(cfg.max_tokens, output)},
        {"input_with_max_output", std::max(0, window - output)},
        {"configured", cfg.n_ctx ? json(cfg.n_ctx) : json(nullptr)},
        {"native", native}, {"administrative_limit", cfg.context_limit},
        {"effective", model.effective_context}, {"recommended", field("recommended_context_length")},
        {"estimated_max", field("largest_estimated_candidate_length")},
        {"validated_max", field("validated_max_context_length")},
        {"input_with_default_output", std::max(0, window - std::min(cfg.max_tokens,output))},
        {"output_limit", output_limit}};
    return result;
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
    if ((!request.chat.parallel_tool_calls && result.tool_calls.size() > 1) ||
        (request.chat.tool_choice == "none" && !result.tool_calls.empty()))
        throw RequestError("Model violated tool choice", {}, "invalid_tool_call", 502);
    if (!generation_truncated(result.inference.termination.end) && result.tool_calls.empty() &&
        (request.chat.tool_choice == "required" || request.chat.tool_choice.is_object()))
        throw RequestError("Model did not produce the required tool call", {}, "invalid_tool_call", 502);
    size_t index = 0;
    for (const auto &call : result.tool_calls) {
        if (!validate_tool_call(call, request.chat.tools))
            throw RequestError("Model returned an invalid tool call", {}, "invalid_tool_call", 500);
        if (request.chat.tool_choice.is_object() &&
            call.name != request.chat.tool_choice.at("function").at("name").get<std::string>())
            throw RequestError("Model returned a different tool", {}, "invalid_tool_call", 502);
        calls.push_back({{"id", "call_" + id + "_" + std::to_string(index++)},
                         {"type", "function"},
                         {"function", {{"name", call.name}, {"arguments", call.arguments.dump()}}}});
    }
    return calls;
}
} // namespace
void LocalInferenceService::register_model(RegisteredModel model) {
    auto administrative = ordinary_access();
    std::lock_guard lock(registry_mutex_);
    ++registry_epoch_;
    registry_.insert_or_assign(model.id, std::move(model));
}
std::string LocalInferenceService::canonical_id(const std::string &id) const {
    std::lock_guard lock(registry_mutex_);
    for (const auto &[key, model] : registry_) {
        if (model.public_id == id)
            return key;
    }
    return id;
}
json LocalInferenceService::models() const {
    std::lock_guard lock(registry_mutex_);
    auto rows = json::array();
    for (const auto &[id, m] : registry_) {
        (void)id;
        try {
            if (m.validate)
                m.validate();
        } catch (...) {
            continue;
        }
        rows.push_back(public_model(m, output_limit));
    }
    return {{"object", "list"}, {"data", rows}};
}
json LocalInferenceService::model(const std::string &id) const {
    std::lock_guard lock(registry_mutex_);
    auto found = registry_.find(id);
    if (found == registry_.end())
        throw RequestError("Model not found", "model", "model_not_found", 404);
    try {
        if (found->second.validate)
            found->second.validate();
    } catch (...) {
        throw RequestError("Registered model files are unavailable", "model", "model_unavailable", 503);
    }
    return public_model(found->second, output_limit);
}
LocalInferenceService::Prepared::Prepared(LocalInferenceService &owner,
                                          std::unique_ptr<InferenceScheduler::Lease> admission,
                                          std::unique_lock<std::timed_mutex> lease, InferenceRequest input,
                                          std::chrono::steady_clock::time_point began)
    : ProviderExecution(std::move(input)), service(owner), slot(std::move(admission)), lock(std::move(lease)),
      started(began) {}
ChatResult LocalInferenceService::Prepared::run(const TokenCallback &callback,
                                                const std::function<bool()> &alive) {
    const auto deadline = started + std::chrono::seconds(service.timeout_seconds);
    auto active = [&] {
        return !service.stopping_.load() && std::chrono::steady_clock::now() < deadline &&
               (!alive || alive());
    };
    if (!active())
        throw RequestError("Request timed out", {}, "request_timeout", 504);
    const auto generation_started = std::chrono::steady_clock::now();
    double first_visible_ms = -1;
    auto result = service.engine_.generate_chat(request.chat, [&](const std::string &content) {
        if (content.find_first_not_of(" \t\r\n") != std::string::npos && first_visible_ms < 0)
            first_visible_ms = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - generation_started).count();
        return !callback || callback(content);
    }, &service.stopping_, active);
    const auto ended = std::chrono::steady_clock::now();
    result.inference.first_visible_time_ms = first_visible_ms;
    result.inference.resource_metrics = service.engine_.resource_plan();
    result.inference.server_metrics = preparation_metrics;
    result.inference.server_metrics.erase("configuration");
    result.inference.server_metrics["generation_ms"] =
        std::chrono::duration<double, std::milli>(ended - generation_started).count();
    result.inference.server_metrics["server_latency_ms"] =
        std::chrono::duration<double, std::milli>(ended - started).count();
    result.inference.server_metrics["first_visible_from_admission_ms"] = first_visible_ms < 0
        ? json(nullptr) : json(std::chrono::duration<double, std::milli>(generation_started - started).count() + first_visible_ms);
    result.inference.server_metrics["resource_plan"] = result.inference.resource_metrics;
    service.last_activity_ = std::chrono::steady_clock::now();
    if (std::chrono::steady_clock::now() >= deadline)
        throw RequestError("Request timed out", {}, "request_timeout", 504);
    return result;
}
std::shared_ptr<LocalInferenceService::Prepared>
LocalInferenceService::prepare(const json &body, const std::string &scope,
                               const std::function<bool()> &alive) {
    return prepare_request(parse_inference_request(body, defaults, output_limit), scope, alive);
}
std::shared_ptr<LocalInferenceService::Prepared>
LocalInferenceService::prepare_request(InferenceRequest request, const std::string &scope,
                                       const std::function<bool()> &alive) {
    auto administrative = ordinary_access();
    const auto began = std::chrono::steady_clock::now();
    if (stopping_.load())
        throw RequestError("Server is stopping", {}, "server_stopping", 503);
    // Schema and size validation precede queue admission and model allocation.
    RegisteredModel model;
    {
        std::lock_guard lock(registry_mutex_);
        auto found = registry_.find(request.model);
        if (found == registry_.end())
            throw RequestError("Model not found", "model", "model_not_found", 404);
        model = found->second;
    }
    const auto deadline = began + std::chrono::seconds(timeout_seconds);
    auto active = [&] { return !stopping_.load() && (!alive || alive()); };
    auto slot = scheduler_.acquire(queue_limit, deadline, active);
    std::unique_lock<std::timed_mutex> lease(execution_, std::defer_lock);
    while (!lease.try_lock_for(std::chrono::milliseconds(20))) {
        if (stopping_.load())
            throw RequestError("Server is stopping", {}, "server_stopping", 503);
        if (alive && !alive())
            throw RequestError("Client disconnected", {}, "cancelled", 499);
        if (std::chrono::steady_clock::now() >= deadline)
            throw RequestError("Queue wait timed out", {}, "request_timeout", 504);
    }
    const auto admitted = std::chrono::steady_clock::now();
    // Settings may have changed while waiting. A request starts from the current
    // registered revision at admission; it must not reload or republish a stale
    // snapshot captured before the queue.
    {
        std::lock_guard lock(registry_mutex_);
        auto found = registry_.find(request.model);
        if (found == registry_.end())
            throw RequestError("Model not found", "model", "model_not_found", 404);
        model = found->second;
    }
    if (calibration_owner_ == this && calibration_config_) {
        model.config = *calibration_config_;
        model.revision = UINT64_MAX; // Never publish experimental allocation/history into the registry.
        model.observe_context = {};
        model.resource_preferences["automatic_parameters"] = json::array();
    }
    // Preserve explicit request values and fill omitted sampling only after
    // taking the current registered revision under exclusive execution.
#define DEFAULT_FIELD(field, key)                                                                            \
    if (!request.explicit_sampling.contains(key))                                                            \
    request.sampling.field = model.config.field
    DEFAULT_FIELD(temperature, "temperature");
    DEFAULT_FIELD(top_p, "top_p");
    DEFAULT_FIELD(top_k, "top_k");
    DEFAULT_FIELD(min_p, "min_p");
    DEFAULT_FIELD(repeat_penalty, "repeat_penalty");
    DEFAULT_FIELD(presence_penalty, "presence_penalty");
    DEFAULT_FIELD(frequency_penalty, "frequency_penalty");
    DEFAULT_FIELD(repeat_last_n, "repeat_last_n");
    DEFAULT_FIELD(seed, "seed");
    if (!request.explicit_output_parameter())
        request.sampling.max_tokens = std::min(model.config.max_tokens, output_limit);
#undef DEFAULT_FIELD
    request.chat.sampling = request.sampling;
    if (model.validate)
        model.validate();
    const auto loading = std::chrono::steady_clock::now();
    const double queue_ms = std::chrono::duration<double, std::milli>(admitted - began).count();
    double model_load_ms = 0;
    if (loaded_ != model.id || loaded_revision_ != model.revision) {
        std::atomic<bool> cancelled{false};
        std::jthread watchdog([&](std::stop_token token) {
            while (!token.stop_requested()) {
                if (!active() || std::chrono::steady_clock::now() >= deadline) {
                    cancelled.store(true);
                    return;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        });
        clear_loaded_context();
        const bool loaded = engine_.load_model(model.config, &cancelled);
        watchdog.request_stop();
        watchdog.join();
        model_load_ms =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - loading).count();
        if (!loaded) {
            loaded_.clear();
            if (cancelled.load())
                throw RequestError("Request cancelled during model loading", {}, "request_cancelled", 503);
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
        // A settings update may also arrive during a load. Publish capabilities
        // only for the revision actually loaded; never overwrite newer settings.
        std::lock_guard registry(registry_mutex_);
        auto current = registry_.find(model.id);
        if (current != registry_.end() && current->second.revision == model.revision) {
            current->second.capabilities = model.capabilities;
            current->second.context_plan = engine_.resource_plan();
            auto &registered = current->second;
            registered.effective_context = registered.context_plan.value("effective_context_per_slot", json(nullptr));
            if (registered.observe_context && registered.effective_context.is_number_integer()) {
                try {
                    registered.observe_context(registered.effective_context.get<int>(), registered.context_plan);
                } catch (const std::exception &) {
                    // Discovery history is optional. Keep a successful load usable.
                    registered.context_plan["history_write_failed"] = true;
                }
            }
        }
    }
    const auto caps = engine_.chat_capabilities();
    resolve_model_request(request, caps, model.metadata, model.persistent_defaults);
    const auto plan = engine_.resource_plan();
    request.configuration_trace.update(describe_load_configuration(
        model.config, plan, model.resource_preferences, cpu_only));
    if (!request.explicit_output_parameter() && model.config.max_tokens > output_limit) {
        auto &trace = request.configuration_trace["max_completion_tokens"];
        trace["source"] = "administrator_limit";
        trace["reason"] = "Model output default exceeds the server output limit";
        trace["configured_default"] = model.config.max_tokens;
        trace["administrative_constraint"] = {{"maximum", output_limit}};
        trace["modification_reason"] = "Model output default was capped by administrator policy";
    }
    request.configuration_trace["max_completion_tokens"]["administrative_constraint"] = {{"maximum", output_limit}};
    request.chat.sampling = request.sampling;
    if (!request.chat.response_schema.is_null() && caps.value("prompt_format", "") != "gguf_jinja")
        throw RequestError("A native chat template is required for structured output", "response_format", "unsupported_capability");
    if (!request.chat.tools.empty() && !caps.value("tool_calls", false))
        throw RequestError("Model does not support tools", "tools", "unsupported_capability");
    for (const auto &message : request.chat.turn)
        if (message.role == "system" && !caps.value("system_role", false))
            throw RequestError("Model does not support system messages", "messages",
                               "unsupported_capability");
    request.chat.cache_scope = scope + "/" + model.id;
    const auto budget_started = std::chrono::steady_clock::now();
    const int count = engine_.count_chat_tokens(request.chat);
    const auto budget_ended = std::chrono::steady_clock::now();
    if (count < 0)
        throw RequestError("Model template could not render messages", "messages", "chat_template_error");
    const int available = engine_.context_length() - count;
    if (available <= 0)
        throw RequestError("Rendered messages leave no output tokens in the effective context", "messages",
                           "context_length_exceeded");
    const int reserve = request.output_reserve(available);
    if (reserve > available)
        throw RequestError("Requested output exceeds the " + std::to_string(available) +
                               " tokens available after rendering the prompt", request.explicit_output_parameter(),
                           "context_length_exceeded");
    if (reserve < request.sampling.max_tokens) {
        auto &trace = request.configuration_trace["max_completion_tokens"];
        trace["before_context_limit"] = request.sampling.max_tokens;
        trace["effective"] = reserve;
        trace["source"] = "effective_context";
        trace["modification_reason"] = "Default output reserve was capped by the remaining sequence context";
        request.sampling.max_tokens = reserve;
        request.chat.sampling = request.sampling;
    }
    auto prepared =
        std::make_shared<Prepared>(*this, std::move(slot), std::move(lease), std::move(request), began);
    prepared->prompt_tokens = count;
    last_activity_ = std::chrono::steady_clock::now();
    prepared->preparation_metrics = {
        {"configuration", prepared->request.configuration_trace},
        {"queue_ms", queue_ms},
        {"model_load_ms", model_load_ms},
        {"resource_planning_ms", model_load_ms > 0 ? plan.value("planning_time_ms", json(nullptr)) : json(0.0)},
        {"token_budget_ms", std::chrono::duration<double, std::milli>(budget_ended - budget_started).count()},
        {"preparation_ms",
         std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - admitted).count()}};
    prepared->administrative_slot = std::move(administrative);
    return prepared;
}
void LocalInferenceService::clear_loaded_context() {
    std::lock_guard lock(registry_mutex_);
    const auto found = registry_.find(loaded_);
    if (found != registry_.end()) {
        auto &model = found->second;
        if (model.revision == loaded_revision_ && model.effective_context.is_number_integer())
            model.previous_context = model.effective_context.get<int>();
        model.effective_context = nullptr;
        found->second.context_plan = nullptr;
    }
}
void LocalInferenceService::unload() {
    auto administrative = ordinary_access();
    std::lock_guard lock(execution_);
    clear_loaded_context();
    engine_.unload_model();
    loaded_.clear();
}
void LocalInferenceService::unload_if_idle(int seconds) {
    std::shared_lock administrative(administrative_, std::try_to_lock);
    if (!administrative) return;
    std::unique_lock lock(execution_, std::try_to_lock);
    if (!lock || loaded_.empty()) return;
    const auto idle = std::chrono::steady_clock::now() - last_activity_;
    if (seconds > 0 && idle >= std::chrono::seconds(seconds)) {
        clear_loaded_context();
        engine_.unload_model();
        loaded_.clear();
    } else if (idle >= std::chrono::minutes(5)) {
        engine_.discard_prefix();
    }
}
void LocalInferenceService::unload_model(const std::string &id) {
    auto administrative = ordinary_access();
    std::lock_guard lock(execution_);
    if (loaded_ == id) {
        clear_loaded_context();
        engine_.unload_model();
        loaded_.clear();
    }
}
void LocalInferenceService::unregister_model(const std::string &id) {
    auto administrative = ordinary_access();
    std::lock_guard execution(execution_);
    std::lock_guard registry(registry_mutex_);
    ++registry_epoch_;
    registry_.erase(id);
    if (loaded_ == id) {
        engine_.unload_model();
        loaded_.clear();
    }
}
json LocalInferenceService::status() {
    if (calibrating_) return {{"state", "calibrating"}, {"loaded_model", nullptr}};
    std::unique_lock lock(execution_, std::try_to_lock);
    if (!lock)
        return {{"state", "processing"}, {"loaded_model", nullptr}};
    return {{"state", loaded_.empty() ? "idle" : "loaded"},
            {"loaded_revision", loaded_revision_},
            {"loaded_model", loaded_.empty() ? json(nullptr) : json(loaded_)},
            {"resource_plan", engine_.resource_plan()}};
}
json LocalInferenceService::configuration(const std::string &id) {
    RegisteredModel model;
    {
        std::lock_guard registry(registry_mutex_);
        const auto found = registry_.find(id);
        if (found == registry_.end()) throw RequestError("Model not found", "model", "model_not_found", 404);
        model = found->second;
    }
    const auto state = status();
    const auto plan = state.value("state", "") == "loaded" && state.value("loaded_model", json(nullptr)) == id &&
        state.value("loaded_revision", uint64_t{}) == model.revision
        ? state.value("resource_plan", json::object()) : json::object();
    return describe_load_configuration(model.config, plan, model.resource_preferences, cpu_only);
}
json LocalInferenceService::resource_plan(const std::string &id, std::optional<int> context) {
    auto administrative = ordinary_access();
    RegisteredModel model;
    {
        std::lock_guard registry(registry_mutex_);
        const auto found = registry_.find(id);
        if (found == registry_.end())
            throw RequestError("Model not found", "model", "model_not_found", 404);
        model = found->second;
    }
    std::unique_lock lease(execution_, std::try_to_lock);
    uint64_t epoch;
    if (!lease)
        throw RequestError("Resource planning requires an idle engine", {}, "engine_busy", 409);
    {
        std::lock_guard registry(registry_mutex_);
        const auto found = registry_.find(id);
        if (found == registry_.end())
            throw RequestError("Model not found", "model", "model_not_found", 404);
        model = found->second;
        epoch = registry_epoch_;
    }
    if (model.validate) model.validate();
    if (loaded_ == id && loaded_revision_ == model.revision &&
        (!context || *context == model.config.n_ctx)) {
        auto plan = engine_.resource_plan();
        auto preferences = model.resource_preferences;
        if (context) preferences["n_ctx"] = *context;
        plan["configuration"] = describe_load_configuration(model.config, plan, preferences, cpu_only);
        if (context) {
            plan["configuration"]["n_ctx"]["source"] = "administrative_plan_query";
            plan["configuration"]["n_ctx"]["requested_scope"] = "ephemeral_plan_query";
        }
        return plan;
    }
    if (!loaded_.empty())
        throw RequestError("Unload the current model before estimating available memory", {}, "engine_busy", 409);
    if (context) model.config.n_ctx = *context;
    const auto age = std::chrono::steady_clock::now() - estimated_at_;
    const bool hit = epoch == estimate_epoch_ && estimate_id_ == id && estimate_context_ == model.config.n_ctx &&
        age < std::chrono::seconds(15) && recent_estimate_fits(model.config, last_estimate_);
    auto plan = hit ? last_estimate_ : plan_model_resources(model.config);
    if (!hit) {
        estimate_epoch_ = epoch;
        estimate_context_ = model.config.n_ctx;
        estimate_id_ = id;
        last_estimate_ = plan;
        estimated_at_ = std::chrono::steady_clock::now();
    }
    plan["estimate_cache"] = {{"hit",hit},{"age_ms",hit ? std::chrono::duration_cast<std::chrono::milliseconds>(age).count() : 0},
        {"advisory_only",true}};
    auto preferences = model.resource_preferences;
    if (context) preferences["n_ctx"] = *context;
    plan["configuration"] = describe_load_configuration(model.config, plan, preferences, cpu_only);
    if (context) {
        plan["configuration"]["n_ctx"]["source"] = "administrative_plan_query";
        plan["configuration"]["n_ctx"]["requested_scope"] = "ephemeral_plan_query";
    }
    return plan;
}
json LocalInferenceService::preview_resource_plan(const std::string &id, LLMConfig config) {
    auto administrative = ordinary_access();
    std::unique_lock lease(execution_, std::try_to_lock);
    if (!lease || !loaded_.empty())
        throw RequestError("Draft planning requires an idle, unloaded engine", {}, "engine_busy", 409);
    {
        std::lock_guard registry(registry_mutex_);
        const auto found = registry_.find(id);
        if (found == registry_.end())
            throw RequestError("Model not found", "model", "model_not_found", 404);
        if (found->second.validate) found->second.validate();
    }
    // A private no_alloc graph, without placement persistence or estimate cache.
    config.read_placement_candidate = {};
    config.write_placement_candidate = {};
    config.placement_cache_enabled = false;
    return plan_model_resources(config);
}
json LocalInferenceService::token_budget(const json &body) {
    auto administrative = ordinary_access();
    auto request = parse_inference_request(body, defaults, output_limit);
    RegisteredModel model;
    {
        std::lock_guard registry(registry_mutex_);
        auto found = registry_.find(request.model);
        if (found == registry_.end())
            throw RequestError("Model not found", "model", "model_not_found", 404);
        model = found->second;
    }
    std::unique_lock lease(execution_, std::try_to_lock);
    if (!lease || stopping_.load())
        return {{"available", false}};
    {
        std::lock_guard registry(registry_mutex_);
        const auto found = registry_.find(request.model);
        if (found == registry_.end())
            throw RequestError("Model not found", "model", "model_not_found", 404);
        model = found->second;
    }
    if (loaded_ != model.id || loaded_revision_ != model.revision)
        return {{"available", false}};
    if (model.validate)
        model.validate();
    if (!request.explicit_output_parameter())
        request.sampling.max_tokens = std::min(model.config.max_tokens, output_limit);
    resolve_model_request(request, engine_.chat_capabilities(), model.metadata, model.persistent_defaults);
    const int count = engine_.count_chat_tokens(request.chat);
    if (count < 0)
        throw RequestError("Could not render template", "messages", "chat_template_error");
    const int reserve = request.output_reserve(engine_.context_length() - count);
    return {{"available", true},
            {"prompt_tokens", count},
            {"context_tokens", engine_.context_length()},
            {"output_reserve", reserve},
            {"context_advice", request.context_advice(model.config, count, engine_.context_length())}};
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
    const auto calls = tool_calls(result, request, id);
    json message = {{"role", "assistant"}, {"content", result.inference.text}};
    if (!result.reasoning.empty())
        message["reasoning_content"] = result.reasoning;
    if (!result.tool_calls.empty()) {
        message["tool_calls"] = calls;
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
            {"usage", usage(result)},
            {"timings", inference_timings(result.inference)},
            {"alfred", {{"configuration", request.configuration_trace},
                        {"telemetry", result.inference.server_metrics}}}};
}
void register_inference_endpoints(httplib::Server &http, InferenceRouter &service,
                                  const Authorizer &authorize, ServerStore &store) {
    auto safe = [](auto handler) {
        return [handler](const httplib::Request &req, httplib::Response &res) {
            const auto began = std::chrono::steady_clock::now();
            RequestDiagnostic diagnostic;
            try {
                handler(req, res, diagnostic);
            } catch (const RequestError &error) {
                rejected_request(res.get_header_value("X-Request-ID"), error,
                    req.method == "POST" ? "/v1/chat/completions" : "/v1/models",
                    req.method == "POST" ? "POST" : "GET", diagnostic.stage,
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count(), diagnostic);
                res.status = error.status;
                res.set_content(inference_error(error).dump(), "application/json");
            } catch (...) {
                rejected_request(res.get_header_value("X-Request-ID"), RequestError("Internal server error", {}, "internal_error", 500),
                    req.method == "POST" ? "/v1/chat/completions" : "/v1/models",
                    req.method == "POST" ? "POST" : "GET", diagnostic.stage,
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count(), diagnostic);
                res.status = 500;
                res.set_content(
                    inference_error(RequestError("Internal server error", {}, "internal_error", 500)).dump(),
                    "application/json");
            }
        };
    };
    http.Get("/v1/models", safe([&service, authorize](const httplib::Request &req, httplib::Response &res, RequestDiagnostic &) {
                 auto principal = authorize(req, "models:read");
                 auto result = service.models();
                 auto rows = json::array();
                 for (const auto &model : result["data"]) {
                     const auto id = model.at("id").get<std::string>();
                     const auto canonical = model.value("alfred", json::object()).value("internal_id", id);
                     if (principal.allows(canonical)) rows.push_back(model);
                 }
                 result["data"] = rows;
                 res.set_content(result.dump(), "application/json");
             }));
    http.Get(R"(/v1/models/(.+))",
             safe([&service, authorize](const httplib::Request &req, httplib::Response &res, RequestDiagnostic &) {
                 auto principal = authorize(req, "models:read");
                 const auto id = service.canonical_id(req.matches[1].str());
                 if (!principal.allows(id))
                     throw RequestError("Model not found", "model", "model_not_found", 404);
                 res.set_content(service.model(id).dump(), "application/json");
             }));
    http.Post(
        "/v1/chat/completions",
        safe([&service, &store, authorize](const httplib::Request &req, httplib::Response &res, RequestDiagnostic &diagnostic) {
            auto principal = authorize(req, "inference:execute");
            diagnostic.credential_id = principal.id;
            diagnostic.stage = "body_validation";
            if (req.body.size() > 4 * 1024 * 1024)
                throw RequestError("Request body too large", {}, "payload_too_large", 413);
            auto body = parse_server_json(req.body);
            const auto id = res.get_header_value("X-Request-ID");
            const int64_t created = static_cast<int64_t>(std::time(nullptr));
            if (!body.is_object() || !body.contains("model") || !body["model"].is_string())
                throw RequestError("Model is required", "model");
            const auto requested_id = body["model"].get<std::string>();
            const auto model_id = service.canonical_id(requested_id);
            if (!principal.allows(model_id))
                throw RequestError("Model is not permitted for this key", "model", "model_not_allowed", 403);
            body["model"] = model_id;
            service.model(model_id);
            diagnostic.model = model_id;
            diagnostic.stage = "preparation";
            auto accounting = std::make_shared<UsageAccounting>(store, principal, id, model_id);
            std::shared_ptr<ProviderExecution> prepared;
            try {
                prepared =
                    service.prepare(body, principal.id, [&req] { return !req.is_connection_closed(); });
                prepared->request.model = requested_id;
                accounting->reserve(*prepared);
            } catch (const RequestError &error) {
                accounting->fail(error.code);
                throw;
            }
            if (!prepared->request.stream) {
                diagnostic.stage = "generation";
                auto result = accounting->run(*prepared, {}, [&req] { return !req.is_connection_closed(); });
                res.set_content(completion_result(result, prepared->request, id, created).dump(),
                                "application/json");
                return;
            }
            res.set_header("Cache-Control", "no-cache");
            res.set_header("X-Accel-Buffering", "no");
            const auto stream_began = std::chrono::steady_clock::now();
            res.set_chunked_content_provider("text/event-stream", [prepared, accounting, id, stream_began, diagnostic,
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
                    const auto result = accounting->run(
                        *prepared,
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
                    auto final_chunk = chunk(json::object(), finish_reason(result));
                    final_chunk["timings"] = inference_timings(result.inference);
                    final_chunk["alfred"] = {{"configuration", prepared->request.configuration_trace},
                                             {"telemetry", result.inference.server_metrics}};
                    if (!send(final_chunk))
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
                    rejected_request(id, error, "/v1/chat/completions", "POST", "sse_generation",
                        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - stream_began).count(), diagnostic);
                    if (alive())
                        send(inference_error(error));
                    sink.done();
                    return false;
                } catch (...) {
                    rejected_request(id, RequestError("Inference failed", {}, "internal_error", 500),
                        "/v1/chat/completions", "POST", "sse_generation",
                        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - stream_began).count(), diagnostic);
                    if (alive())
                        send(inference_error(RequestError("Inference failed", {}, "internal_error", 500)));
                    sink.done();
                    return false;
                }
            });
        }));
}
} // namespace alfred
