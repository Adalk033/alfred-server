#include "alfred/inference_request.h"
#include "alfred/response_schema.h"
#include <algorithm>
#include <cmath>
#include <regex>
#include <set>

namespace alfred {
json parse_server_json(const std::string &body) {
    if (body.size() > 4 * 1024 * 1024)
        throw RequestError("Request body too large", {}, "payload_too_large", 413);
    auto result = json::parse(
        body,
        [](int depth, json::parse_event_t, json &) {
            if (depth > 64)
                throw RequestError("JSON nesting limit exceeded", "body");
            return true;
        },
        false);
    if (result.is_discarded())
        throw RequestError("Invalid JSON", "body");
    return result;
}
namespace {
void require(bool ok, const std::string &name, const char *message = "Invalid or unsupported value") {
    if (!ok)
        throw RequestError(message, name);
}
bool name_ok(const std::string &name) { return std::regex_match(name, std::regex("[a-zA-Z0-9_-]{1,64}")); }
std::string text(const json &value, const std::string &field, size_t max = 1024 * 1024) {
    require(value.is_string(), field, "Text content must be a string");
    auto result = value.get<std::string>();
    require(result.size() <= max, field, "Text is too large");
    return result;
}
void fields(const json &object, const std::set<std::string> &allowed, const std::string &prefix = {}) {
    for (const auto &[name, value] : object.items()) {
        (void)value;
        require(allowed.contains(name), prefix + name, "Unsupported parameter");
    }
}
} // namespace
const char *InferenceRequest::explicit_output_parameter() const {
    for (const auto *key : {"max_tokens", "max_completion_tokens"})
        if (explicit_sampling.contains(key))
            return key;
    return nullptr;
}

int InferenceRequest::output_reserve(int available_tokens) const {
    if (explicit_output_parameter())
        return sampling.max_tokens;
    return std::clamp(available_tokens, 0, sampling.max_tokens);
}

json InferenceRequest::context_advice(const LLMConfig &config, int prompt, int allocated) const {
    // The output limit includes reasoning. Do not reserve it twice.
    const int64_t required = int64_t(prompt) + sampling.max_tokens;
    const bool fixed = config.n_ctx > 0 || config.load_profile == "manual";
    const bool balanced = !fixed && config.load_profile == "auto";
    // Advisory for a future cold load only. A smaller allocation mid-turn
    // would discard the current prefix and change future request capacity.
    const int64_t growth = balanced ? std::max<int64_t>(sampling.max_tokens, prompt / 2) : 0;
    const int64_t target = std::max<int64_t>(config.fit_min_context, required + growth);
    const int64_t aligned = std::min<int64_t>(config.context_limit, ((target + 255) / 256) * 256);
    const int64_t preferred = fixed || config.load_profile == "long_context" ? allocated :
        std::min<int64_t>(aligned, allocated);
    return {{"profile", config.load_profile}, {"required_tokens", required},
            {"generation_including_reasoning", sampling.max_tokens}, {"growth_target_tokens", growth},
            {"fits_full_budget", required <= allocated},
            {"next_load_candidate", required <= allocated ? json(preferred) : json(nullptr)},
            {"action", required <= allocated ? "keep_live_context" :
                explicit_output_parameter() || prompt >= allocated ? "request_exceeds_context" : "default_output_capped"},
            {"evidence", "rendered_token_count_only"}};
}

InferenceRequest parse_inference_request(const json &body, const LLMConfig &defaults, int output_limit) {
    require(body.is_object(), "body", "Expected a JSON object");
    fields(body, {"model", "messages", "temperature", "top_p", "top_k", "min_p", "repeat_penalty",
                  "repeat_last_n", "seed", "max_tokens", "max_completion_tokens", "stream", "stream_options",
                  "stop", "tools", "tool_choice", "parallel_tool_calls", "n", "presence_penalty",
                  "frequency_penalty", "response_format", "enable_thinking", "reasoning_effort", "chat_template_kwargs"});
    InferenceRequest result;
    require(body.contains("model"), "model", "Model is required");
    result.model = text(body.at("model"), "model", 256);
    require(!result.model.empty(), "model");
    result.sampling = defaults;
    result.chat.enforce_output_reserve = true;
    result.chat.truncate_history = false;
    result.chat.trim_output = false;
    auto number = [&](const char *key, double initial, double low, double high, bool integer) {
        if (!body.contains(key) || body[key].is_null())
            return initial;
        const auto &value = body[key];
        result.explicit_sampling.insert(key);
        if (!value.is_number() || (integer && !value.is_number_integer()))
            throw RequestError(std::string(key) + (integer ? " must be an integer" : " must be a number"), key);
        const double n = value.get<double>();
        if (!std::isfinite(n) || n < low || n > high)
            throw RequestError(std::string(key) + " must be between " + json(low).dump() + " and " +
                                   json(high).dump(), key);
        return n;
    };
    auto boolean = [&](const char *key, bool initial) {
        if (!body.contains(key) || body[key].is_null())
            return initial;
        require(body[key].is_boolean(), key);
        return body[key].get<bool>();
    };
    require(!(body.contains("max_tokens") && body.contains("max_completion_tokens")), "max_completion_tokens",
            "Use only one token limit field");
    const char *limit = body.contains("max_tokens") ? "max_tokens" : "max_completion_tokens";
    if (body.contains(limit) && body[limit].is_number_integer() && body[limit].get<double>() > output_limit)
        throw RequestError(std::string(limit) + " exceeds the configured output limit of " +
                               std::to_string(output_limit) + " tokens", limit, "output_limit_exceeded");
    result.sampling.max_tokens = static_cast<int>(number(limit, std::min(defaults.max_tokens, output_limit), 1, output_limit, true));
    require(result.sampling.max_tokens <= output_limit && result.sampling.max_tokens > 0, limit,
            "Default output limit exceeds server limit");
    result.sampling.temperature =
        static_cast<float>(number("temperature", defaults.temperature, 0, 2, false));
    result.sampling.top_p = static_cast<float>(number("top_p", defaults.top_p, 0, 1, false));
    result.sampling.top_k = static_cast<int>(number("top_k", defaults.top_k, 0, 100000, true));
    result.sampling.min_p = static_cast<float>(number("min_p", defaults.min_p, 0, 1, false));
    result.sampling.repeat_penalty =
        static_cast<float>(number("repeat_penalty", defaults.repeat_penalty, 0.5, 2, false));
    result.sampling.repeat_last_n =
        static_cast<int>(number("repeat_last_n", defaults.repeat_last_n, -1, 131072, true));
    result.sampling.seed = static_cast<int>(number("seed", defaults.seed, 0, 2147483647, true));
    result.sampling.presence_penalty = static_cast<float>(number("presence_penalty", defaults.presence_penalty, -2, 2, false));
    result.sampling.frequency_penalty = static_cast<float>(number("frequency_penalty", defaults.frequency_penalty, -2, 2, false));
    auto reasoning = [&](const json &settings, const std::string &prefix) {
        if (settings.contains("enable_thinking") && !settings["enable_thinking"].is_null()) {
            require(settings["enable_thinking"].is_boolean(), prefix + "enable_thinking");
            const bool enabled = settings["enable_thinking"].get<bool>();
            require(!result.chat.enable_thinking || *result.chat.enable_thinking == enabled,
                    prefix + "enable_thinking", "Conflicting thinking controls");
            result.chat.enable_thinking = enabled;
        }
        if (settings.contains("reasoning_effort") && !settings["reasoning_effort"].is_null()) {
            const auto &effort = settings["reasoning_effort"];
            require((effort.is_string() && !effort.get<std::string>().empty() && effort.get<std::string>().size() <= 32) ||
                        (effort.is_number() && std::isfinite(effort.get<double>()) && effort.get<double>() >= 0 && effort.get<double>() <= 1),
                    prefix + "reasoning_effort");
            require(result.chat.reasoning_effort.is_null() || result.chat.reasoning_effort == effort,
                    prefix + "reasoning_effort", "Conflicting reasoning effort controls");
            result.chat.reasoning_effort = effort;
        }
    };
    reasoning(body, "");
    if (body.contains("chat_template_kwargs") && !body["chat_template_kwargs"].is_null()) {
        const auto &kwargs = body["chat_template_kwargs"];
        require(kwargs.is_object(), "chat_template_kwargs");
        fields(kwargs, {"enable_thinking", "reasoning_effort"}, "chat_template_kwargs.");
        reasoning(kwargs, "chat_template_kwargs.");
    }
    result.stream = boolean("stream", false);
    result.chat.parallel_tool_calls = boolean("parallel_tool_calls", true);
    if (body.contains("n") && !body["n"].is_null())
        require(body["n"].is_number_integer() && body["n"] == 1, "n", "Only n=1 is supported");
    if (body.contains("stream_options") && !body["stream_options"].is_null()) {
        const auto &options = body["stream_options"];
        require(options.is_object(), "stream_options");
        fields(options, {"include_usage"}, "stream_options.");
        if (options.contains("include_usage")) {
            require(options["include_usage"].is_boolean(), "stream_options.include_usage");
            result.include_usage = options["include_usage"].get<bool>();
        }
        require(result.stream, "stream_options", "stream_options requires stream=true");
    }
    if (body.contains("stop") && !body["stop"].is_null()) {
        const auto stops = body["stop"].is_string() ? json::array({body["stop"]}) : body["stop"];
        require(stops.is_array() && !stops.empty() && stops.size() <= 4, "stop");
        for (const auto &v : stops) {
            auto s = text(v, "stop", 256);
            require(!s.empty(), "stop");
            result.chat.stops.push_back(std::move(s));
        }
    }
    std::set<std::string> tools;
    if (body.contains("tools") && !body["tools"].is_null()) {
        require(body["tools"].is_array() && body["tools"].size() <= 128, "tools");
        for (const auto &tool : body["tools"]) {
            require(tool.is_object() && tool.value("type", json{}) == "function" && tool.contains("function"),
                    "tools");
            fields(tool, {"type", "function"}, "tools.");
            const auto &f = tool["function"];
            require(f.is_object() && f.contains("name"), "tools.function");
            fields(f, {"name", "description", "parameters", "strict"}, "tools.function.");
            auto name = text(f["name"], "tools.function.name", 64);
            require(name_ok(name) && tools.insert(name).second, "tools.function.name");
            require(!f.contains("strict") || f["strict"].is_null() || f["strict"] == false,
                    "tools.function.strict", "Strict JSON Schema is not supported");
            json schema = f.value("parameters", json{{"type", "object"}, {"properties", json::object()}});
            require(schema.is_object(), "tools.function.parameters");
            result.chat.tools.push_back(
                {name,
                 f.contains("description") ? text(f["description"], "tools.function.description", 16384) : "",
                 schema});
        }
    }
    if (body.contains("tool_choice") && !body["tool_choice"].is_null()) {
        const auto &choice = body["tool_choice"];
        if (choice.is_string())
            require(choice == "auto" || choice == "none" || choice == "required", "tool_choice");
        else {
            require(choice.is_object() && choice.value("type", json{}) == "function" &&
                        choice.contains("function"),
                    "tool_choice");
            fields(choice, {"type", "function"}, "tool_choice.");
            const auto &f = choice["function"];
            require(f.is_object() && f.contains("name") && f["name"].is_string(), "tool_choice.function");
            fields(f, {"name"}, "tool_choice.function.");
            require(tools.contains(f["name"].get<std::string>()), "tool_choice.function.name");
        }
        require(!result.chat.tools.empty() || choice == "none" || choice == "auto", "tool_choice");
        result.chat.tool_choice = choice;
        if (choice == "none")
            result.chat.tools.clear();
    }
    require(body.contains("messages") && body["messages"].is_array() && !body["messages"].empty() &&
                body["messages"].size() <= 2048,
            "messages");
    std::set<std::string> pending, seen;
    for (const auto &m : body["messages"]) {
        require(m.is_object() && m.contains("role") && m["role"].is_string(), "messages.role");
        fields(m, {"role", "content", "reasoning_content", "reasoning", "tool_calls", "tool_call_id", "name"}, "messages.");
        ChatMessage message;
        message.role = m["role"].get<std::string>();
        require(message.role == "user" || message.role == "system" || message.role == "developer" ||
                    message.role == "assistant" || message.role == "tool",
                "messages.role");
        if (message.role == "developer")
            message.role = "system"; // documented normalization for GGUF system-role support
        bool reasoning_seen = false;
        for (const char* field : {"reasoning_content", "reasoning"}) {
            if (!m.contains(field)) continue;
            const std::string parameter = std::string("messages.") + field;
            require(message.role == "assistant", parameter);
            if (m[field].is_null()) continue;
            const auto value = text(m[field], parameter);
            require(!reasoning_seen || message.reasoning_content == value, parameter,
                    "Conflicting reasoning history aliases");
            message.reasoning_content = value;
            reasoning_seen = true;
        }
        if (m.contains("content") && !m["content"].is_null())
            message.content = text(m["content"], "messages.content");
        else
            require(message.role == "assistant" && m.contains("tool_calls"), "messages.content");
        if (message.role == "tool") {
            require(m.contains("tool_call_id") && m["tool_call_id"].is_string(), "messages.tool_call_id");
            message.tool_call_id = m["tool_call_id"].get<std::string>();
            require(pending.erase(message.tool_call_id) == 1, "messages.tool_call_id",
                    "Tool result must match one pending call");
        } else
            require(pending.empty(), "messages", "Every tool call requires a result before the next message");
        if (m.contains("name"))
            message.tool_name = text(m["name"], "messages.name", 64);
        if (m.contains("tool_calls")) {
            require(message.role == "assistant" && m["tool_calls"].is_array() && !m["tool_calls"].empty() &&
                        m["tool_calls"].size() <= 128,
                    "messages.tool_calls");
            for (const auto &call : m["tool_calls"]) {
                require(call.is_object() && call.value("type", json{}) == "function" && call.contains("id") &&
                            call.contains("function"),
                        "messages.tool_calls");
                fields(call, {"id", "type", "function"}, "messages.tool_calls.");
                const auto id = text(call["id"], "messages.tool_calls.id", 128);
                const auto &f = call["function"];
                require(!id.empty() && seen.insert(id).second && f.is_object() && f.contains("name") &&
                            f.contains("arguments"),
                        "messages.tool_calls");
                fields(f, {"name", "arguments"}, "messages.tool_calls.function.");
                const auto name = text(f["name"], "messages.tool_calls.function.name", 64);
                require(name_ok(name), "messages.tool_calls.function.name");
                const auto args = text(f["arguments"], "messages.tool_calls.function.arguments");
                auto parsed = json::parse(args, nullptr, false);
                require(parsed.is_object(), "messages.tool_calls.function.arguments",
                        "Arguments must encode a JSON object");
                message.tool_calls.push_back({id, name, std::move(parsed)});
                pending.insert(id);
            }
        }
        if (m.contains("tool_call_id"))
            require(message.role == "tool", "messages.tool_call_id");
        result.chat.turn.push_back(std::move(message));
    }
    require(pending.empty(), "messages", "Tool results are required for pending calls");
    if (body.contains("response_format") && !body["response_format"].is_null()) {
        const auto &format = body["response_format"];
        require(format.is_object() && format.contains("type"), "response_format");
        const auto &type = format.at("type");
        if (type == "text" || type == "json_object") {
            fields(format, {"type"}, "response_format.");
            if (type == "json_object") result.chat.response_schema = {{"type","object"}};
        } else {
            require(type == "json_schema", "response_format.type");
            fields(format, {"type","json_schema"}, "response_format.");
            require(format.contains("json_schema") && format["json_schema"].is_object(), "response_format.json_schema");
            const auto &spec = format["json_schema"];
            fields(spec, {"name","strict","schema"}, "response_format.json_schema.");
            require(spec.contains("name") && spec["name"].is_string() && name_ok(spec["name"].get<std::string>()),
                    "response_format.json_schema.name");
            require(spec.contains("strict") && spec["strict"] == true && spec.contains("schema"),
                    "response_format.json_schema", "A strict schema is required");
            const auto &schema = spec["schema"];
            require(schema.dump().size() <= 8192, "response_format", "Schema exceeds 8192 bytes");
            int remaining = 64;
            validate_response_schema(schema, 0, remaining);
            require(schema["type"] == "object" || schema["type"] == "array", "response_format",
                    "Root schema must be an object or array");
            result.chat.response_schema = schema;
        }
        if (!result.chat.response_schema.is_null())
            require(!result.stream && result.chat.tools.empty() && result.chat.stops.empty(), "response_format",
                    "Structured output cannot be combined with streaming, tools or custom stops");
    }
    result.chat.sampling = result.sampling;
    return result;
}
} // namespace alfred
