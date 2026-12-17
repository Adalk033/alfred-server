#include "alfred/environment.h"
#include "alfred/response_schema.h"
#include "alfred/llm_engine.h"
#include "alfred/stop_sequence.h"
#include "alfred/string_utils.h"
#include "alfred/model_profiles.h"

#include "chat.h"
#include "log.h"

#include <chrono>
#include <cstdlib>
#include <thread>

namespace alfred {
namespace {

common_chat_msg native_message(const ChatMessage& message) {
    common_chat_msg converted;
    converted.role = message.role;
    converted.content = message.content;
    converted.reasoning_content = message.reasoning_content;
    converted.tool_call_id = message.tool_call_id;
    converted.tool_name = message.tool_name;
    for (const auto& call : message.tool_calls) {
        converted.tool_calls.push_back({call.name, call.arguments.dump(), call.id});
    }
    return converted;
}

std::string completion_prompt(const ChatRequest& request, size_t begin) {
    std::string text = request.system + "\n\n";
    for (size_t i = begin; i < request.history.size(); ++i) {
        const auto& message = request.history[i];
        text += (message.role == "assistant" ? "Assistant: " : "User: ") + message.content + "\n";
    }
    for (const auto& message : request.turn) text += "User: " + message.content + "\n";
    return text + "Assistant:";
}

} // namespace

struct LLMEngine::ChatTemplateState {
    common_chat_templates_ptr templates;
    json capabilities;
    std::string minimum_effort;
};

LLMEngine::ChatTemplateState& LLMEngine::chat_template() {
    if (chat_template_) return *chat_template_;

    // Upstream template and parser diagnostics can include conversation text.
    static std::once_flag logging;
    std::call_once(logging, [] { common_log_set_verbosity_thold(-1); });

    auto result = std::make_shared<ChatTemplateState>();
    const auto metadata = [&](const char* key) {
        char value[128]{};
        if (llama_model_meta_val_str(model_, key, value, sizeof(value)) < 0) return std::string{};
        return std::string(value);
    };
    const auto* vocab = llama_model_get_vocab(model_);
    const bool has_template = llama_model_chat_template(model_, nullptr) != nullptr;
    const bool has_tool_template = llama_model_chat_template(model_, "tool_use") != nullptr;
    auto& info = result->capabilities;
    info = {{"architecture", metadata("general.architecture")},
            {"tokenizer", metadata("tokenizer.ggml.model")},
            {"has_chat_template", has_template || has_tool_template},
            {"tool_template", has_tool_template},
            {"tool_calls", false}, {"system_role", false},
            {"reasoning", "unavailable"},
            {"bos_token", llama_vocab_bos(vocab)}, {"eos_token", llama_vocab_eos(vocab)},
            {"eot_token", llama_vocab_eot(vocab)}, {"eog_tokens", json::array()},
            {"prompt_format", has_template ? "unsupported_template" : "completion"}};
    info["model_profile"] = describe_model_profile({{"architecture", metadata("general.architecture")},
        {"name", metadata("general.name")}, {"basename", metadata("general.basename")}});
    for (int32_t token = 0; token < llama_vocab_n_tokens(vocab); ++token) {
        if (llama_vocab_is_eog(vocab, token)) info["eog_tokens"].push_back(token);
    }
    for (const char* setting : {"temp", "top_p", "top_k", "min_p", "penalty_repeat"}) {
        const auto value = metadata((std::string("general.sampling.") + setting).c_str());
        if (!value.empty()) info["sampling_defaults"][setting] = value;
    }
    if (has_template) {
        try {
            auto templates = common_chat_templates_init(model_, "");
            if (common_chat_templates_was_explicit(templates.get())) {
                const auto caps = common_chat_templates_get_caps(templates.get());
                common_chat_templates_inputs probe;
                probe.reasoning_format = COMMON_REASONING_FORMAT_AUTO;
                probe.messages.push_back(native_message({"user", "Hello."}));
                auto applied = common_chat_templates_apply(templates.get(), probe);
                const auto levels = caps.value("reasoning_effort_levels", std::vector<std::string>{});
                if (!levels.empty()) result->minimum_effort = levels.front();
                info["tool_calls"] = caps.value("supports_tools", false) && caps.value("supports_tool_calls", false);
                info["system_role"] = caps.value("supports_system_role", false);
                info["parser"] = common_chat_format_name(applied.format);
                info["reasoning"] = !result->minimum_effort.empty() ? "effort"
                    : common_chat_templates_support_enable_thinking(templates.get()) ? "toggle"
                    : applied.supports_thinking ? "always_on" : "unavailable";
                info["prompt_format"] = "gguf_jinja";
                info["controls"] = describe_template_controls(templates.get());
                info["default_reasoning_effort"] = info["controls"]["reasoning_effort"]["default"];
                if (info["default_reasoning_effort"].is_string())
                    result->minimum_effort = info["default_reasoning_effort"].get<std::string>();
                info["reasoning_effort_levels"] = info["controls"]["reasoning_effort"]["values"];
                // Effort and thinking toggles are independent mechanisms.
                if (!result->minimum_effort.empty()) info["reasoning"] = "effort";
                else if (info["controls"]["enable_thinking"]["supported"] == true) info["reasoning"] = "toggle";
                else info["reasoning"] = applied.supports_thinking ? "always_on" : "unavailable";
                result->templates = std::move(templates);
            }
        } catch (const std::exception&) {
            // Publish capability status without including user content or parser internals.
        }
    }
    chat_template_ = std::move(result);
    return *chat_template_;
}

json LLMEngine::chat_capabilities() {
    std::unique_lock lock(state_mutex_, std::try_to_lock);
    if (!lock || !model_) return nullptr;
    return chat_template().capabilities;
}

std::vector<int32_t> LLMEngine::tokenize_chat_parts(const common_chat_session& session) {
    const auto* vocab = llama_model_get_vocab(model_);
    std::vector<int32_t> ids;
    for (const auto& part : session.prompt().parts) {
        auto fragment = tokenize(part.text, false, !part.is_input());
        ids.insert(ids.end(), fragment.begin(), fragment.end());
    }
    if (llama_vocab_get_add_bos(vocab) && (ids.empty() || ids.front() != llama_vocab_bos(vocab))) {
        ids.insert(ids.begin(), llama_vocab_bos(vocab));
    }
    if (llama_vocab_get_add_eos(vocab) && (ids.empty() || ids.back() != llama_vocab_eos(vocab))) {
        ids.push_back(llama_vocab_eos(vocab));
    }
    return ids;
}

common_chat_session LLMEngine::prepare_chat(const ChatRequest& request, size_t begin) {
    auto& state = chat_template();
    common_chat_templates_inputs inputs;
    if (!request.response_schema.is_null()) inputs.json_schema = request.response_schema.dump();
    inputs.reasoning_format = COMMON_REASONING_FORMAT_AUTO;
    inputs.enable_thinking = request.enable_thinking.value_or(request.thinking_enabled);
    if (!request.reasoning_effort.is_null()) {
        inputs.chat_template_kwargs["reasoning_effort"] = request.reasoning_effort.dump();
    } else if (!inputs.enable_thinking && !state.minimum_effort.empty()) {
        inputs.chat_template_kwargs["reasoning_effort"] = json(state.minimum_effort).dump();
    }
    if (!request.system.empty()) inputs.messages.push_back(native_message({"system", request.system}));
    for (size_t i = begin; i < request.history.size(); ++i) {
        inputs.messages.push_back(native_message(request.history[i]));
    }
    for (const auto& message : request.turn) inputs.messages.push_back(native_message(message));
    for (const auto& tool : request.tools) {
        inputs.tools.push_back({tool.name, tool.description, tool.input_schema.dump()});
    }
    inputs.parallel_tool_calls = request.parallel_tool_calls && request.tools.size() > 1;
    inputs.tool_choice = common_chat_tool_choice_parse_oaicompat(common_json::parse(request.tool_choice.dump()), inputs.tools);
    common_chat_session session(state.templates.get(), llama_model_get_vocab(model_), inputs);
    if (!request.response_schema.is_null() && session.grammar().empty())
        throw std::invalid_argument("Template does not provide a response grammar");
    return session;
}

int LLMEngine::count_chat_tokens(const ChatRequest& request) {
    std::lock_guard lock(state_mutex_);
    if (!model_) return -1;
    try {
        if (chat_template().templates) return static_cast<int>(tokenize_chat_parts(prepare_chat(request, 0)).size());
        return static_cast<int>(tokenize(completion_prompt(request, 0)).size());
    } catch (const std::exception&) {
        return -1;
    }
}

ChatResult LLMEngine::generate_chat(const ChatRequest& request, const TokenCallback& callback,
                                    const std::atomic<bool>* cancel, const std::function<bool()>& consumer_alive) {
    ChatResult result;
    std::unique_lock lock(state_mutex_, std::defer_lock);
    auto stopped = [&] {
        if (cancel && cancel->load()) result.inference.termination.end = GenerationEnd::cancelled;
        else if (consumer_alive && !consumer_alive()) result.inference.termination.end = GenerationEnd::interrupted;
        else return false;
        result.inference.success = false;
        return true;
    };
    while (!lock.try_lock()) {
        if (stopped()) return result;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (stopped()) return result;
    if (!model_) {
        result.inference.success = false;
        result.inference.termination.end = GenerationEnd::model_unavailable;
        result.inference.error_code = "model_unavailable";
        return result;
    }

    // Sampling is scoped to this call, including every early return/exception.
    struct RestoreConfig {
        LLMConfig& target;
        LLMConfig saved;
        ~RestoreConfig() { target = std::move(saved); }
    } restore{config_, config_};
    if (request.sampling) apply_sampling_config(*request.sampling);
    const bool cache_scope_changed = request.cache_scope != last_cache_scope_;
    if (cache_scope_changed) {
        clear_context_memory();
        last_cache_scope_ = request.cache_scope;
    }
    result.inference.prefix_cache_scope_changed = cache_scope_changed;

    auto& state = chat_template();
    const auto started = std::chrono::steady_clock::now();
    const auto mode = state.capabilities.value("prompt_format", std::string{});
    auto fail = [&](const char* code) {
        result.inference.success = false;
        result.inference.error_code = code;
        result.inference.termination.prompt_format = mode;
        result.inference.resource_metrics = resource_plan_;
        return result;
    };
    if (!request.tools.empty() && (!state.templates || !state.capabilities.value("tool_calls", false))) {
        return fail("tool_protocol_unavailable");
    }
    std::optional<common_chat_session> session;
    std::vector<int32_t> ids;
    const size_t pairs = request.history.size() / 2;
    const auto render = [&](size_t skip) {
        if (state.templates) {
            session.emplace(prepare_chat(request, skip * 2));
            ids = tokenize_chat_parts(*session);
        } else {
            ids = tokenize(completion_prompt(request, skip * 2));
        }
    };

    try {
        render(0);
        const int budget = context_length() - config_.max_tokens;
        const auto fits = [&] { return static_cast<int64_t>(ids.size()) <= budget; };
        if (!fits() && pairs != 0 && request.truncate_history) {
            size_t lo = 1, hi = pairs;
            while (lo < hi) {
                if (stopped()) {
                    result.inference.resource_metrics = resource_plan_;
                    return result;
                }
                const size_t mid = lo + (hi - lo) / 2;
                render(mid);
                if (fits()) hi = mid;
                else lo = mid + 1;
            }
            render(lo);
        }
    } catch (const std::exception&) {
        return fail("chat_template_error");
    }

    json diagnostics;
    if (environment_value("ALFRED_INFERENCE_DIAGNOSTICS") == "1") {
        std::string preview;
        if (session) {
            for (const auto& part : session->prompt().parts) {
                preview += part.is_input() ? "[redacted]" : part.text;
                if (preview.size() >= 4096) break;
            }
            preview.resize(std::min<size_t>(preview.size(), 4096));
        }
        diagnostics = {{"prompt_preview", preview}, {"model", state.capabilities}, {"input_tokens", ids.size()},
                       {"context", context_length()}, {"max_tokens", config_.max_tokens},
                       {"temperature", config_.temperature}, {"top_k", config_.top_k}, {"top_p", config_.top_p},
                       {"min_p", config_.min_p}, {"repeat_penalty", config_.repeat_penalty}, {"seed", config_.seed}};
    }
    const double tokenize_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started).count();

    Utf8StreamBuffer utf8;
    std::string sent;
    auto emit = [&](const std::string& content) {
        if (!content.starts_with(sent) || content.size() == sent.size()) return true;
        const auto delta = utf8.append(std::string_view(content).substr(sent.size()));
        sent = content;
        return !callback || delta.empty() || callback(delta);
    };
    common_chat_input pending;
    common_chat_input parse_buffer;
    std::string raw;
    auto stops = request.stops;
    if (session) {
        const auto& native = session->additional_stops();
        stops.insert(stops.end(), native.begin(), native.end());
    }
    const auto tick = std::chrono::milliseconds(28);
    auto last_parse = std::chrono::steady_clock::now();
    const auto feed = [&](common_chat_input chunk, bool force) {
        parse_buffer.append(chunk);
        const auto now = std::chrono::steady_clock::now();
        if (!force && parse_buffer.size() < 256 && now - last_parse < tick) return true;
        last_parse = now;
        if (parse_buffer.empty()) return true;
        auto batch = std::move(parse_buffer);
        parse_buffer = {};
        try {
            return emit(session->feed(batch).content);
        } catch (const std::exception&) {
            return true; // a partial parse can fail before a control block is complete
        }
    };
    const auto on_piece = [&](int32_t token, const std::string& piece) -> std::optional<GenerationEnd> {
        if (!session) {
            pending.append(piece, token);
            const auto match = scan_stop_sequence(pending.text, stops);
            raw += pending.text.substr(0, match.visible);
            pending = pending.substr(match.visible);
            if (!emit(raw)) return GenerationEnd::interrupted;
            if (match.stopped) { pending = {}; return GenerationEnd::stop_sequence; }
            return std::nullopt;
        }
        pending.append(piece, token);
        const auto match = scan_stop_sequence(pending.text, stops);
        auto available = pending.substr(0, match.visible);
        if (!feed(std::move(available), match.stopped)) return GenerationEnd::interrupted;
        pending = pending.substr(match.visible);
        if (match.stopped) {
            pending = {};
            return GenerationEnd::stop_sequence;
        }
        return std::nullopt;
    };
    result.inference = generate_tokens(std::move(ids), on_piece, cancel, request.enforce_output_reserve,
                                       consumer_alive, session ? &*session : nullptr);
    result.inference.prefix_cache_scope_changed = cache_scope_changed;
    result.inference.termination.prompt_format = mode;
    result.inference.tokenize_time_ms = tokenize_ms;
    result.inference.termination.diagnostics = std::move(diagnostics);
    if (session && result.inference.success) {
        try {
            parse_buffer.append(pending);
            const auto& message = generation_finished(result.inference.termination.end)
                ? session->finish(parse_buffer) : session->feed(parse_buffer);
            result.reasoning = message.reasoning_content;
            result.inference.text = request.trim_output ? trim(message.content) : message.content;
            if (generation_finished(result.inference.termination.end)) {
                for (const auto& call : message.tool_calls) {
                    auto arguments = json::parse(call.arguments, nullptr, false);
                    result.tool_calls.push_back({call.id, call.name, std::move(arguments)});
                }
            }
            const bool emitted = emit(message.content);
            const auto tail = utf8.append({}, true);
            if (!emitted || (callback && !tail.empty() && !callback(tail))) {
                result.inference.termination.end = GenerationEnd::interrupted;
                result.inference.success = false;
                result.tool_calls.clear();
            }
        } catch (const std::exception&) {
            if (generation_finished(result.inference.termination.end)) {
                result.inference.success = false;
                result.inference.error_code = "chat_output_error";
            }
            result.inference.text = trim(sent);
        }
    } else {
        if (!session && generation_finished(result.inference.termination.end)) {
            raw += pending.text;
            if (!emit(raw)) { result.inference.success = false; result.inference.termination.end = GenerationEnd::interrupted; }
        }
        if (!session && result.inference.success && callback) {
            const auto tail = utf8.append({}, true);
            if (!tail.empty() && !callback(tail)) {
                result.inference.termination.end = GenerationEnd::interrupted;
                result.inference.success = false;
            }
        }
        const auto& text = session ? sent : raw;
        result.inference.text = request.trim_output ? trim(text) : text;
    }
    if (!request.response_schema.is_null() && result.inference.success &&
        generation_finished(result.inference.termination.end)) {
        auto value = json::parse(result.inference.text, nullptr, false);
        if (value.is_discarded() || !response_matches(request.response_schema, value)) {
            result.inference.success = false;
            result.inference.error_code = "invalid_structured_output";
        }
    }
    // Final parsing or delivery can fail after generate_tokens retained the sequence.
    if (!result.inference.success && (!last_tokens_.empty() || checkpoint_tokens_)) {
        clear_context_memory();
        result.inference.resource_metrics = resource_plan_;
    }
    return result;
}

} // namespace alfred
