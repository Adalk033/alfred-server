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
    bool coupled_off = false;
    if (toggle && !accepted.empty()) {
        try {
            if (render(false, "off") == off) {
                try { (void)render(true, "off"); } catch (...) { coupled_off = true; }
            }
        } catch (...) {}
    }
    if (coupled_off) accepted.push_back("off");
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
    // Harmony interpolates arbitrary strings into the system header. Rendering
    // alone therefore cannot establish the GPT-OSS effort vocabulary.
    const bool harmony = on.starts_with("<|start|>system<|message|>") &&
        on.find("# Valid channels: analysis, commentary, final.") != std::string::npos &&
        on.find("Reasoning: medium\n") != std::string::npos;
    if (harmony) {
        accepted = json::array();
        for (const char *level : {"low", "medium", "high"}) {
            try {
                if (render(true, level).find(std::string("Reasoning: ") + level + "\n") != std::string::npos)
                    accepted.push_back(level);
            } catch (...) {}
        }
        coupled_off = false;
    }
    json native_default = nullptr;
    for (const auto &level : accepted) {
        try { if (render(true, level) == on) { native_default = level; break; } } catch (...) {}
    }
    bool numeric = false;
    if (!harmony && !accepted.empty()) {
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
    effort["default"] = coupled_off ? json("off") : accepted.empty() ? json(nullptr) : accepted.front();
    effort["off_requires_disabled_thinking"] = coupled_off;
    effort["native_default"] = native_default;
    if (numeric) { effort["minimum"] = 0.0; effort["maximum"] = 0.99; }
    effort["restrictions"].push_back("Effort does not guarantee a fixed number of reasoning tokens");
    if (harmony)
        effort["restrictions"].push_back("GPT-OSS Harmony supports low, medium and high only");
    else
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
    json profile = {{"registry_version", 2}, {"family", "unknown"}, {"variant", nullptr},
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
        if (arch == "qwen4exp") profile["family"] = "qwen4";
        else if (arch == "gpt-oss") profile["family"] = "gpt-oss";
        else if (arch == "gemma4") profile["family"] = "gemma4";
        else if (arch == "llama" && name == "Mistral-7B-Instruct-v0.3") profile["family"] = "mistral";
        else if (arch == "llama" && name == "Llama-3.2-3B-Instruct") profile["family"] = "llama3.2";
        if (profile["family"] != "unknown" && !name.empty() && name != "Hf") profile["variant"] = name;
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
    const bool coupled_effort = controls.value("reasoning_effort", json::object()).value("off_requires_disabled_thinking", false)
                                && !request.chat.reasoning_effort.is_null();
    if (coupled_effort) {
        const bool enabled = request.chat.reasoning_effort != "off";
        if (request.chat.enable_thinking && *request.chat.enable_thinking != enabled)
            throw RequestError("Thinking and effort controls conflict", "reasoning_effort");
        request.chat.thinking_enabled = enabled;
    }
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
        if (persistent.contains(key) && !persistent[key].is_null()) {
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
        const auto recommendation = model.contains(key) ? model[key] : family.value(key, json(nullptr));
        request.configuration_trace[key] = {{"requested", explicit_value ? before[key] : json(nullptr)},
            {"recommended", recommendation},
            {"effective", value}, {"source", sources[key]}, {"lifecycle", "request"},
            {"administrative_constraint", nullptr},
            {"reload_required", false}, {"context_recreation_required", false},
            {"supported", true}, {"runtime_supported", true},
            {"verification", "validated_sampler_input"},
            {"reason", "Highest-priority non-null value under the request schema"},
            {"modification_reason", nullptr}};
    }
    request.configuration_trace["reasoning_mode"] = mode;
    const bool toggle_supported = controls.value("enable_thinking", json::object()).value("supported", false);
    request.configuration_trace["enable_thinking"] = {{"requested", requested_thinking ? json(*requested_thinking) : json(nullptr)},
        {"recommended", nullptr},
        {"effective", toggle_supported ? json(thinking) : json(nullptr)},
        {"source", toggle_supported ? (requested_thinking ? "request" : preferred_thinking ? "model_preferences" : coupled_effort ? "reasoning_effort" : "legacy_default") : "unavailable"},
        {"supported", toggle_supported}, {"runtime_supported", toggle_supported},
        {"administrative_constraint", nullptr}, {"reload_required", false},
        {"context_recreation_required", false}, {"lifecycle", "request"},
        {"verification", toggle_supported ? "template_render_verified" : "unavailable"},
        {"reason", toggle_supported ? "Native template control" : "No independently verified thinking toggle"},
        {"modification_reason", nullptr}};
    const auto effort_control = controls.value("reasoning_effort", json::object());
    const auto default_effort = thinking ? effort_control.value("native_default", json(nullptr)) :
        caps.value("default_reasoning_effort", json(nullptr));
    request.configuration_trace["reasoning_effort"] = {{"requested", requested_effort},
        {"recommended", nullptr},
        {"effective", request.chat.reasoning_effort.is_null() ? default_effort : request.chat.reasoning_effort},
        {"source", !requested_effort.is_null() ? "request" : preferred_effort ? "model_preferences" : "legacy_default"},
        {"administrative_constraint", nullptr},
        {"supported", effort_control.value("supported", false)},
        {"runtime_supported", effort_control.value("supported", false)},
        {"verification", effort_control.value("supported", false) ? "template_render_verified" : "unavailable"},
        {"reason", "Template effort controls are not independent token budgets"},
        {"modification_reason", nullptr}, {"context_recreation_required", false},
        {"reload_required", false}, {"lifecycle", "request"}};
    request.chat.sampling = request.sampling;
}

json describe_load_configuration(const LLMConfig &config, const json &plan,
                                 const json &preferences, bool cpu_only) {
    json configured = {{"n_ctx", config.n_ctx}, {"n_gpu_layers", config.n_gpu_layers},
        {"n_batch", config.n_batch}, {"n_ubatch", config.n_ubatch},
        {"n_threads", config.n_threads}, {"n_threads_batch", config.n_threads_batch},
        {"flash_attn", config.flash_attn}, {"cache_type_k", config.cache_type_k},
        {"cache_type_v", config.cache_type_v}, {"parallel_slots", 1},
        {"use_mmap", config.use_mmap}, {"use_mlock", config.use_mlock},
        {"offload_kqv", config.offload_kqv}, {"op_offload", config.op_offload}, {"load_profile", config.load_profile},
        {"fit_margin_bytes", config.fit_margin_bytes}, {"fit_min_context", config.fit_min_context}};
    if (plan.is_object() && plan.contains("calibration_fallback_resources"))
        configured.update(plan.at("calibration_fallback_resources"));
    const auto planned = plan.is_object() ? plan.value("effective", json::object()) : json::object();
    const bool allocated = plan.is_object() && plan.value("allocation_verified", false);
    const auto status = plan.is_object() ? plan.value("status", std::string{}) : std::string{};
    const bool measured_fit = status == "estimated_fit" || allocated;
    json trace = json::object();
    for (const auto &[key, value] : configured.items()) {
        const bool stored = preferences.is_object() && preferences.contains(key);
        const bool automatic = (key == "n_ctx" && config.n_ctx == 0) ||
            (key == "n_gpu_layers" && config.n_gpu_layers == -1) ||
            (key == "n_ubatch" && config.n_ubatch == 0) ||
            (key == "n_threads" && config.n_threads == 0) ||
            (key == "n_threads_batch" && config.n_threads_batch == 0) ||
            (key == "flash_attn" && config.flash_attn == -1);
        const auto candidate = key == "parallel_slots" ? (plan.is_object() ? plan.value("parallel_slots", json(1)) : json(1)) :
            planned.value(key, key == "load_profile" || key == "fit_margin_bytes" || key == "fit_min_context"
                ? value : json(nullptr));
        const bool getter = key == "n_ctx" || key == "n_batch" || key == "n_ubatch" ||
            key == "n_threads" || key == "n_threads_batch" || key == "parallel_slots";
        // llama.cpp uses -2 for full placement under the Performance policy.
        // Preserve that native input in the plan, but do not offer a value that
        // Alfred's public settings schema cannot accept as a recommendation.
        const bool native_gpu_sentinel = key == "n_gpu_layers" &&
            candidate.is_number_integer() && candidate.get<int64_t>() < -1;
        const bool context_exceeds_explicit_range = key == "n_ctx" &&
            candidate.is_number_integer() && candidate.get<int64_t>() > plan.value("administrative_context_limit", 131072);
        const auto recommendation = measured_fit && automatic && key != "flash_attn" &&
            !native_gpu_sentinel && !context_exceeds_explicit_range
            ? candidate : json(nullptr);
        auto effective_value = allocated ? candidate : json(nullptr);
        std::string verification = allocated ? (getter ? "runtime_getter" : "runtime_input_only") :
            measured_fit ? "no_alloc_graph_only" : "unverified";
        std::string reason = automatic ? "Explicit automatic sentinel resolved by runtime policy and current resources" :
            "Configured value retained; load controls cannot be overridden by a completion request";
        if (key == "parallel_slots") reason = "The scheduler supports one active local inference sequence";
        if (key == "flash_attn") {
            effective_value = allocated ? plan.value("flash_attention_active", json(nullptr)) : json(nullptr);
            verification = effective_value.is_null() ? "unknown_no_public_getter" : "runtime_observed";
            reason = "Requested Flash Attention mode is an input; active kernel state has no public getter";
        } else if (key == "use_mlock") {
            reason = "Requested memory locking mode; successful load does not verify OS page-lock residency";
        } else if (key == "op_offload") {
            reason = "Per-context host-operation offload permission; runtime input, not observed placement of every kernel";
        } else if (key == "n_gpu_layers") {
            reason += "; placement input is not an exact count of resident GPU layers";
            if (native_gpu_sentinel)
                reason += "; native placement sentinel is not accepted by Alfred settings; select load_profile=" +
                    config.load_profile + " and n_gpu_layers=-1 to reproduce this policy";
        } else if (context_exceeds_explicit_range) {
            reason += "; automatic allocation exceeds the explicit settings range; keep n_ctx=0 and load_profile=" +
                config.load_profile + " to reproduce this policy";
        }
        const bool reload = key == "n_gpu_layers" || key == "use_mmap" || key == "use_mlock" ||
            key == "load_profile" || key == "fit_margin_bytes" || key == "fit_min_context";
        const bool recreate = !reload && key != "load_profile" && key != "fit_margin_bytes" && key != "fit_min_context";
        trace[key] = {{"requested", stored ? preferences[key] : json(nullptr)},
            {"requested_scope", "model_resource_preference"}, {"configured", value},
            {"recommended", recommendation},
            {"recommendation_source", automatic ? "runtime_policy_not_benchmark" : "unavailable"},
            {"planned", candidate}, {"effective", effective_value},
            {"source", key == "parallel_slots" ? "runtime_constraint" : stored ? "model_preferences" : "server_defaults"},
            {"selection_source", automatic ? "runtime_policy" : "configured_value"},
            {"administrative_constraint", key == "parallel_slots" ? json{{"maximum", 1}} :
                key == "n_gpu_layers" && cpu_only ? json{{"maximum", 0}, {"policy", "cpu_only"}} : json(nullptr)},
            {"reason", reason},
            {"modification_reason", !candidate.is_null() && candidate != value ?
                json(automatic ? "Automatic value resolved" : "Runtime normalized the configured value") : json(nullptr)},
            {"supported", measured_fit ? json(true) : json(nullptr)},
            {"runtime_supported", measured_fit ? json(true) : json(nullptr)},
            {"verification", verification}, {"reload_required", reload},
            {"context_recreation_required", recreate}, {"lifecycle", "load"}};
        const auto opted = preferences.value("automatic_parameters", std::vector<std::string>{});
        if (std::find(opted.begin(), opted.end(), key) != opted.end()) {
            const auto evidence = plan.is_object() ? plan.value("calibration_evidence",config.calibration_evidence) : config.calibration_evidence;
            const auto chosen = evidence.is_object() ? evidence.value("selected_resources", json::object()) : json::object();
            const auto execution = evidence.is_object() ? evidence.value("execution_verification",json::object()) : json::object();
            const bool unverified = allocated && evidence.is_object() &&
                (!execution.is_object() || execution.value("matches_measurement",json(nullptr)) != true);
            const bool measured = chosen.contains(key) && !unverified;
            trace[key]["automatic_requested"] = true;
            trace[key]["selection_source"] = measured ? "measured_calibration" : "configured_fallback";
            trace[key]["recommendation_source"] = measured ? "quality_gated_held_out_calibration" : "unavailable";
            trace[key]["recommended"] = measured ? chosen[key] : json(nullptr);
            trace[key]["reason"] = config.load_profile == "manual" ? "Manual profile retains the configured value" : measured ? "Joint measured selection for the administrator-selected workload and budget" :
                "No compatible quality-gated calibration; retaining the configured fallback";
            if (unverified && chosen.contains(key)) {
                trace[key]["selection_source"] = "calibration_candidate_unverified";
                trace[key]["reason"] = "Historical candidate supplied inputs, but the allocated execution is not verified against its measurement";
            } else if (evidence.is_object() && evidence.value("selection_state", "") == "configured_fallback") {
                trace[key]["reason"] = "Measured execution could not be revalidated; retaining the configured numeric fallback";
            }
            if (evidence.is_object()) trace[key]["fallback"] = evidence.value("fallback_resources", json::object()).value(key,json(nullptr));
        }
        if (!measured_fit && plan.is_object() && plan.contains("reason"))
            trace[key]["rejection_reason"] = plan["reason"];
    }
    return trace;
}
} // namespace alfred
