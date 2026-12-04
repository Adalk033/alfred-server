#include "alfred/model_profiles.h"
#include "chat.h"
#include <algorithm>
#include <cmath>

namespace alfred {
json describe_template_controls(const common_chat_templates *templates) {
    if (!templates) return json::object();
    common_chat_templates_inputs probe;
    probe.messages.push_back({"user", "Hello."});
    probe.reasoning_format = COMMON_REASONING_FORMAT_AUTO;
    const auto render = [&](bool enabled, const json &effort = nullptr) {
        auto input = probe;
        input.enable_thinking = enabled;
        if (!effort.is_null()) input.chat_template_kwargs["reasoning_effort"] = effort.dump();
        return common_chat_templates_apply(templates, input).prompt.str();
    };
    const auto off = render(false), on = render(true);
    const auto caps = common_chat_templates_get_caps(templates);
    const auto levels = caps.value("reasoning_effort_levels", std::vector<std::string>{});
    // The upstream supports_enable_thinking helper only reports a reasoning
    // parser. A genuine switch must also change the rendered template.
    const bool toggle = common_chat_templates_support_enable_thinking(templates) && off != on;
    json accepted = json::array();
    for (const auto &level : levels) {
        try { (void)render(true, level); accepted.push_back(level); } catch (...) {}
    }
    // Native capability probing deduplicates aliases (Inkling max/xhigh).
    // Add an alias only when it demonstrably selects a detected non-default
    // rendering; merely accepting an ignored kwarg is insufficient evidence.
    for (const char *alias : {"none", "minimal", "low", "medium", "high", "xhigh", "max"}) {
        if (std::find(levels.begin(), levels.end(), alias) != levels.end() || levels.empty()) continue;
        try {
            const auto candidate = render(true, alias);
            if (candidate == on) continue;
            for (const auto &level : levels) {
                if (candidate == render(true, level)) { accepted.push_back(alias); break; }
            }
        } catch (...) {}
    }
    json native_default = nullptr;
    for (const auto &level : accepted) {
        try { if (render(true, level) == on) { native_default = level; break; } } catch (...) {}
    }
    bool numeric = false;
    if (!accepted.empty()) {
        try {
            const auto low = render(true, 0.2), middle = render(true, 0.35);
            bool rejects_low = false, rejects_high = false;
            try { (void)render(true, -0.01); } catch (...) { rejects_low = true; }
            try { (void)render(true, 1.0); } catch (...) { rejects_high = true; }
            (void)render(true, 0.0); (void)render(true, 0.99);
            numeric = low != middle && middle.find("0.35") != std::string::npos && rejects_low && rejects_high;
        } catch (...) {}
    }
    auto control = [](bool supported, const char *type) {
        return json{{"supported", supported}, {"type", type}, {"native", supported},
            {"detected", supported}, {"runtime_supported", supported},
            {"validation", supported ? "template_render_verified" : "unavailable"},
            {"inference_validation", "pending"}, {"source", "gguf_chat_template_and_llama_common_probe"},
            {"reload_required", false}, {"lifecycle", "request"},
            {"dependencies", json::array({"gguf_jinja"})}, {"restrictions", json::array()}};
    };
    auto thinking = control(toggle, "boolean");
    thinking["values"] = json::array({false, true});
    thinking["default"] = toggle ? json(false) : json(nullptr); // preserve the established API default when supported
    if (!toggle) thinking["reason"] = "Template does not implement an independent thinking toggle";
    auto effort = control(!accepted.empty(), numeric ? "enum_or_number" : "enum");
    effort["values"] = accepted;
    effort["numeric_supported"] = numeric;
    effort["default"] = accepted.empty() ? json(nullptr) : accepted.front();
    effort["native_default"] = native_default;
    if (numeric) { effort["minimum"] = 0.0; effort["maximum"] = 0.99; }
    effort["restrictions"].push_back("Effort does not guarantee a fixed number of reasoning tokens");
    effort["restrictions"].push_back("The none level does not prove a hard reasoning-off switch");
    auto budget = control(false, "integer");
    budget["reason"] = "No reasoning-token budget mechanism implemented in this runtime";
    return {{"enable_thinking", thinking}, {"reasoning_effort", effort}, {"reasoning_budget", budget}};
}
json describe_model_profile(const json &metadata) {
    const auto arch = metadata.value("architecture", std::string{});
    const auto name = metadata.value("name", std::string{});
    const auto basename = metadata.value("basename", std::string{});
    const bool inkling = (arch == "inkling2" || arch == "inkling2_loop") &&
        (name == "Inkling-2-Mini" || basename == "Inkling-2-Mini");
    const bool qwen = arch == "qwen35" &&
        (name == "Qwen3.5-9B" || basename == "Qwen3.5-9B");
    json profile = {{"registry_version", 1}, {"family", "unknown"}, {"variant", nullptr},
        {"validation", "unvalidated"}, {"source_revision", "retrieved-2026-12-03"},
        {"sampling_by_mode", json::object()}, {"limitations", json::array()},
        {"required_capabilities", json::array({"gguf_jinja"})}};
    if (inkling) {
        profile["family"] = "inkling2";
        profile["variant"] = "mini";
        profile["source"] = "https://huggingface.co/thinkingmachines/Inkling-2-Mini";
        // Embedded GGUF recommendations remain more specific than this family
        // recommendation. Effort is a prompt control, not a token quota.
        profile["sampling_by_mode"]["default"] = {{"temperature", 1.0}, {"top_p", 1.0},
            {"top_k", 0}, {"min_p", 0.0}, {"repeat_penalty", 1.0}};
        profile["limitations"].push_back("Effort none does not guarantee absence of reasoning tokens");
        profile["limitations"].push_back("Quantized GGUF quality must be measured independently");
    } else if (qwen) {
        profile["family"] = "qwen3.5";
        profile["variant"] = "9b";
        profile["source"] = "https://huggingface.co/Qwen/Qwen3.5-9B";
        profile["sampling_by_mode"]["thinking"] = {{"temperature", 1.0}, {"top_p", 0.95},
            {"top_k", 20}, {"min_p", 0.0}, {"presence_penalty", 1.5}, {"repeat_penalty", 1.0}};
        profile["sampling_by_mode"]["non_thinking"] = {{"temperature", 0.7}, {"top_p", 0.8},
            {"top_k", 20}, {"min_p", 0.0}, {"presence_penalty", 1.5}, {"repeat_penalty", 1.0}};
        profile["limitations"].push_back("General-task sampling; task-specific quality is not certified");
        profile["limitations"].push_back("Native vision is unavailable through this text-only runtime");
    } else {
        profile["source"] = "general_defaults";
        profile["limitations"].push_back("No validated model-specific profile; using general defaults");
    }
    if (inkling || qwen) profile["validation"] = "manufacturer_recommendation";
    return profile;
}
json sampling_values(const LLMConfig &c) {
    return {{"temperature", c.temperature}, {"top_p", c.top_p}, {"top_k", c.top_k},
        {"min_p", c.min_p}, {"repeat_penalty", c.repeat_penalty}, {"repeat_last_n", c.repeat_last_n},
        {"presence_penalty", c.presence_penalty}, {"frequency_penalty", c.frequency_penalty},
        {"seed", c.seed < 0 ? json(nullptr) : json(c.seed)}, {"max_completion_tokens", c.max_tokens}};
}
void resolve_model_request(InferenceRequest &request, const json &caps, const json &metadata,
                           const json &persistent) {
    // Capture the client's original choices before filling omitted controls.
    // An explicit false/zero is a value, while null retains omission semantics.
    const auto requested_thinking = request.chat.enable_thinking;
    const auto requested_effort = request.chat.reasoning_effort;
    bool preferred_thinking = false, preferred_effort = false;
    if (!requested_thinking && persistent.contains("enable_thinking") && !persistent["enable_thinking"].is_null()) {
        if (!persistent["enable_thinking"].is_boolean())
            throw RequestError("Stored thinking preference must be a boolean", "enable_thinking");
        request.chat.enable_thinking = persistent["enable_thinking"].get<bool>();
        preferred_thinking = true;
    }
    if (requested_effort.is_null() && persistent.contains("reasoning_effort") && !persistent["reasoning_effort"].is_null()) {
        request.chat.reasoning_effort = persistent["reasoning_effort"];
        preferred_effort = true;
    }
    const auto controls = caps.value("controls", json::object());
    if (request.chat.enable_thinking && !controls.value("enable_thinking", json::object()).value("supported", false))
        throw RequestError("This model has no verified thinking toggle; inspect model capabilities",
                           "enable_thinking", "unsupported_capability");
    if (!request.chat.reasoning_effort.is_null()) {
        const auto effort = controls.value("reasoning_effort", json::object());
        if (!effort.value("supported", false))
            throw RequestError("This model does not support reasoning_effort", "reasoning_effort", "unsupported_capability");
        if (request.chat.reasoning_effort.is_string()) {
            const auto levels = effort.value("values", std::vector<std::string>{});
            const auto selected = request.chat.reasoning_effort.get<std::string>();
            if (std::find(levels.begin(), levels.end(), selected) == levels.end())
                throw RequestError("Unsupported reasoning effort level; inspect model capabilities", "reasoning_effort");
        } else if (!request.chat.reasoning_effort.is_number() || !effort.value("numeric_supported", false)) {
            throw RequestError("Numeric effort is unavailable for this model", "reasoning_effort", "unsupported_capability");
        } else {
            const auto value = request.chat.reasoning_effort.get<double>();
            if (!std::isfinite(value) || value < effort.value("minimum", 0.0) || value > effort.value("maximum", 0.0))
                throw RequestError("Numeric effort is outside this model's range", "reasoning_effort");
        }
    }
    const auto profile = describe_model_profile(metadata);
    const bool thinking = request.chat.enable_thinking.value_or(request.chat.thinking_enabled);
    const auto mode = profile["family"] == "qwen3.5" ? (thinking ? "thinking" : "non_thinking") : "default";
    const auto modes = profile["sampling_by_mode"];
    const auto family = modes.value(mode, json::object());
    const auto model = metadata.value("sampling_recommendations", json::object());
    const auto before = sampling_values(request.sampling);
    json patch = json::object();
    json sources = json::object();
    for (const auto &[key, value] : before.items()) {
        const bool explicit_value = request.explicit_sampling.contains(key) ||
            (key == "max_completion_tokens" && request.explicit_sampling.contains("max_tokens"));
        if (explicit_value) { sources[key] = "request"; continue; }
        if (persistent.contains(key)) {
            const auto legacy = metadata.value("legacy_default_keys", std::vector<std::string>{});
            sources[key] = std::find(legacy.begin(), legacy.end(), key) == legacy.end()
                ? "model_preferences" : "legacy_model_defaults";
            continue;
        }
        if (model.contains(key)) { patch[key] = model[key]; sources[key] = "gguf_metadata"; }
        else if (family.contains(key)) { patch[key] = family[key]; sources[key] = "family_profile"; }
        else sources[key] = "server_defaults";
    }
    // Reuse the same bounded schema as HTTP; no global mutation and explicit 0
    // is preserved. Output reserve was already capped by the administrator.
    if (!patch.empty()) {
        patch["model"] = request.model;
        patch["messages"] = json::array({{{"role", "user"}, {"content", ""}}});
        request.sampling = parse_inference_request(patch, request.sampling, request.sampling.max_tokens).sampling;
    }
    const auto effective = sampling_values(request.sampling);
    for (const auto &[key, value] : effective.items()) {
        const bool explicit_value = sources.value(key, std::string{}) == "request";
        request.configuration_trace[key] = {{"requested", explicit_value ? before[key] : json(nullptr)},
            {"effective", value}, {"source", sources[key]}, {"lifecycle", "request"},
            {"reload_required", false}, {"supported", true}, {"reason", nullptr}};
    }
    request.configuration_trace["reasoning_mode"] = mode;
    const bool toggle_supported = controls.value("enable_thinking", json::object()).value("supported", false);
    request.configuration_trace["enable_thinking"] = {{"requested", requested_thinking ? json(*requested_thinking) : json(nullptr)},
        {"effective", toggle_supported ? json(thinking) : json(nullptr)},
        {"source", toggle_supported ? (requested_thinking ? "request" : preferred_thinking ? "model_preferences" : "legacy_default") : "unavailable"},
        {"supported", toggle_supported}, {"reload_required", false}, {"lifecycle", "request"}};
    const auto effort_control = controls.value("reasoning_effort", json::object());
    const auto default_effort = thinking ? effort_control.value("native_default", json(nullptr)) :
        caps.value("default_reasoning_effort", json(nullptr));
    request.configuration_trace["reasoning_effort"] = {{"requested", requested_effort},
        {"effective", request.chat.reasoning_effort.is_null() ? default_effort : request.chat.reasoning_effort},
        {"source", !requested_effort.is_null() ? "request" : preferred_effort ? "model_preferences" : "legacy_default"},
        {"reload_required", false}, {"lifecycle", "request"}};
    request.chat.sampling = request.sampling;
}
} // namespace alfred
