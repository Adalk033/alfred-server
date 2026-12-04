// Opt-in integration test: existing local GGUF only. No profile, DB or network.
#include "alfred/inference_request.h"
#include "alfred/inference_metrics.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
using namespace alfred;
static void check(bool ok, const char *message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}
static void cache_evidence(const char *name, const LLMResult &result) {
    check(result.tokens_prefix_candidate >= result.tokens_prefix_attempted &&
              result.tokens_prefix_attempted >= result.tokens_reused && result.tokens_reused >= 0 &&
              result.tokens_prefix_candidate <= result.tokens_prompt,
          "prefix candidates/attempts/reuse are inconsistent");
    check((result.tokens_reused > 0) == (result.prefix_cache_status == "reused"),
          "candidate prefix reported as actual reuse");
    const auto timings = inference_timings(result);
    if (result.prompt_evaluation_complete) {
        check(!timings["prompt_n"].is_null() &&
                  timings["prompt_n"].get<int>() + timings["cached_n"].get<int>() == result.tokens_prompt,
              "completed prefill evaluated and cached prompt counts differ");
    }
    check(timings["prefix_cache_status"] == result.prefix_cache_status &&
              timings["prefix_candidate_n"] == result.tokens_prefix_candidate,
          "prefix metrics not serialized");
    std::cout << json{{"case", name}, {"cache", timings},
                      {"end", generation_end_name(result.termination.end)}}.dump() << '\n';
}
int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) {
        std::cerr << "Usage: test_engine_contract <existing.gguf> [cpu|cuda]\n";
        return 2;
    }
    {
        LLMResult unknown;
        unknown.tokens_prompt = 1000;
        unknown.prefill_time_ms = 2;
        const auto timings = inference_timings(unknown);
        check(timings["prompt_n"].is_null() && timings["prompt_per_second"].is_null() &&
                  timings["prompt_eval_work_n"].is_null() && !timings["prompt_evaluation_complete"].get<bool>(),
              "unknown partial runtime work fabricated token counts or throughput");
    }
#ifdef _WIN32
    _putenv_s("ALFRED_INFERENCE_DIAGNOSTICS", "1");
#else
    setenv("ALFRED_INFERENCE_DIAGNOSTICS", "1", 1);
#endif
    LLMConfig config;
    config.model_path = argv[1];
    config.n_ctx = 2048;
    config.n_gpu_layers = argc == 3 && std::string(argv[2]) == "cpu" ? 0 : 99;
    config.n_batch = 512;
    config.n_ubatch = 256;
    config.max_tokens = 256;
    config.seed = 1234;
    config.temperature = 0;
    LLMEngine engine;
    check(engine.load_model(config), "model load failed");
    const json body = {
        {"model", "local/test"},
        {"messages", json::array({{{"role", "user"}, {"content", "Reply with one word: ready."}}})},
        {"seed", 0},
        {"temperature", 0},
        {"max_completion_tokens", 256}};
    auto request = parse_inference_request(body, config, 512);
    request.chat.cache_scope = "key-A";
    const int prompt = engine.count_chat_tokens(request.chat);
    check(prompt > 0, "tokenization failed");
    auto result = engine.generate_chat(request.chat);
    check(result.inference.success, "neutral generation failed");
    check(result.inference.tokens_prompt == prompt, "render/count differs");
    check(result.inference.termination.diagnostics["seed"] == 0, "seed=0 lost");
    check(result.inference.tokens_reused == 0, "fresh scope reused KV");
    check(result.inference.prefix_cache_scope_changed && result.inference.tokens_prefix_candidate == 0,
          "fresh scope retained candidates");
    cache_evidence("fresh_scope", result.inference);
    std::cout << json{{"case", "neutral"},
                      {"tokens_prompt", prompt},
                      {"tokens_generated", result.inference.tokens_generated},
                      {"end", generation_end_name(result.inference.termination.end)},
                      {"text", result.inference.text}}
                     .dump()
              << '\n';
    auto warm = engine.generate_chat(request.chat);
    check(warm.inference.success, "warm generation failed");
    check(!warm.inference.prefix_cache_scope_changed && warm.inference.tokens_prefix_candidate == prompt,
          "identical request lost its token-matching candidate");
    cache_evidence("identical_request", warm.inference);
    request.chat.cache_scope = "key-B";
    auto isolated = engine.generate_chat(request.chat);
    check(isolated.inference.success && isolated.inference.tokens_reused == 0, "cross-key KV reuse");
    check(isolated.inference.prefix_cache_scope_changed && isolated.inference.tokens_prefix_candidate == 0,
          "cross-key candidate retained");
    cache_evidence("different_scope", isolated.inference);
    request.chat.sampling.reset();
    request.chat.cache_scope = "legacy";
    auto restored = engine.generate_chat(request.chat);
    check(restored.inference.termination.diagnostics["seed"] == 1234, "persistent sampler changed");
    request.chat.sampling = request.sampling;
    request.chat.cache_scope = "key-A";
    request.chat.turn[0].content = std::string(40000, 'x');
    auto overflow = engine.generate_chat(request.chat);
    check(!overflow.inference.success && overflow.inference.termination.end == GenerationEnd::context_limit,
          "overflow silently truncated");
    std::atomic<bool> cancel{true};
    auto cancelled = engine.generate_chat(request.chat, {}, &cancel);
    check(!cancelled.inference.success && cancelled.inference.termination.end == GenerationEnd::cancelled,
          "cancel ignored");
    std::cout << json{{"case", "isolation"},
                      {"warm_reused", warm.inference.tokens_reused},
                      {"other_key_reused", isolated.inference.tokens_reused},
                      {"restored_seed", restored.inference.termination.diagnostics["seed"]},
                      {"overflow", "rejected"},
                      {"cancel", "pass"}}
                     .dump()
              << '\n';
    // Bounded continuations exercise cache decisions without interpreting HTTP
    // success or a sampled token as a quality certificate. Every change is
    // checked against the engine's own rendered token count.
    auto bounded = parse_inference_request(body, config, 512).chat;
    bounded.cache_scope = "cache-contract";
    bounded.sampling->max_tokens = 1;
    bounded.system = "Follow the latest user request.";
    bounded.turn[0].content = "Record: identifier cedar-127, value 43. Reply with one word: ready.";
    const auto run_chat = [&](const char *name, const ChatRequest &chat) {
        auto observed = engine.generate_chat(chat);
        check(observed.inference.success, "bounded cache fixture failed");
        check(observed.inference.tokens_prompt == engine.count_chat_tokens(chat),
              "cache fixture render/count differs");
        cache_evidence(name, observed.inference);
        return observed;
    };
    auto recovered = run_chat("after_overflow_and_precancel", bounded);
    auto identical = run_chat("bounded_identical", bounded);
    check(identical.inference.tokens_prefix_candidate == recovered.inference.tokens_prompt,
          "identical bounded prompt not recognized");
    auto sampled = bounded;
    sampled.sampling->seed = 7;
    sampled.sampling->temperature = 0.3f;
    auto sampling_changed = run_chat("sampling_changed", sampled);
    check(sampling_changed.inference.tokens_prefix_candidate == identical.inference.tokens_prompt &&
              !sampling_changed.inference.prefix_cache_scope_changed,
          "sampling change altered prompt identity or scope");
    auto appended = bounded;
    appended.history = bounded.turn;
    appended.history.push_back({"assistant", "ready"});
    appended.turn[0].content = "What value was in that record?";
    run_chat("conversation_appended", appended);
    auto modified = appended;
    modified.history[0].content = "Record: identifier maple-782, value 91. Reply with one word: ready.";
    auto changed_history = run_chat("earlier_message_modified", modified);
    check(changed_history.inference.tokens_prefix_candidate < changed_history.inference.tokens_prompt,
          "modified history retained an identical prompt candidate");
    auto system_changed = modified;
    system_changed.system = "Answer tersely using the supplied record.";
    auto changed_system = run_chat("system_changed", system_changed);
    check(changed_system.inference.tokens_prefix_candidate < changed_system.inference.tokens_prompt,
          "modified system retained an identical prompt candidate");
    const auto caps = engine.chat_capabilities();
    if (caps.contains("controls") && caps["controls"].contains("enable_thinking") &&
        caps["controls"]["enable_thinking"].value("supported", false)) {
        auto reasoning_changed = system_changed;
        reasoning_changed.enable_thinking = true;
        run_chat("thinking_changed", reasoning_changed);
    } else if (caps.contains("reasoning_effort_levels") && !caps["reasoning_effort_levels"].empty()) {
        auto reasoning_changed = system_changed;
        reasoning_changed.reasoning_effort = caps["reasoning_effort_levels"].back();
        run_chat("reasoning_effort_changed", reasoning_changed);
    }
    // A render failure without invalidation preserves the retained context.
    // The same error after an authorization-scope change must expose an empty
    // retained state, rather than the previous request's usage snapshot.
    auto invalid_render = bounded;
    invalid_render.tool_choice = {{"type", "unsupported_engine_fixture"}};
    const auto retained_before_error = engine.resource_plan();
    auto render_error = engine.generate_chat(invalid_render);
    check(!render_error.inference.success && render_error.inference.error_code == "chat_template_error" &&
              retained_before_error["used_context_tokens"].get<int>() > 0 &&
              engine.resource_plan()["used_context_tokens"] == retained_before_error["used_context_tokens"] &&
              engine.resource_plan()["available_context_tokens"] == retained_before_error["available_context_tokens"],
          "render rejection changed retained context without clearing it");
    invalid_render.cache_scope = "render-error-new-scope";
    auto scoped_render_error = engine.generate_chat(invalid_render);
    check(!scoped_render_error.inference.success &&
              scoped_render_error.inference.error_code == "chat_template_error" &&
              engine.resource_plan()["used_context_tokens"] == 0 &&
              engine.resource_plan()["available_context_tokens"] == config.n_ctx &&
              scoped_render_error.inference.resource_metrics["used_context_tokens"] == 0,
          "scope clear followed by render error retained an old context snapshot");
    run_chat("after_scoped_render_error", bounded);

    std::atomic<bool> cancel_during{false};
    auto cancel_request = bounded;
    cancel_request.sampling->max_tokens = 32;
    auto interrupted = engine.generate_chat(cancel_request, [&](const std::string &) {
        cancel_during.store(true);
        return true;
    }, &cancel_during);
    // Some models produce no visible content in this short budget. Record that
    // case without claiming a cancellation occurred; raw decode below ensures
    // cancellation is always exercised at a token callback.
    cache_evidence("chat_cancel_attempt", interrupted.inference);
    engine.set_max_tokens(8);
    cancel_during.store(false);
    auto raw_cancel = engine.generate_streaming("Write a numbered list of ten colors.", [&](const std::string &) {
        cancel_during.store(true);
        return true;
    }, &cancel_during);
    check(!raw_cancel.success && raw_cancel.termination.end == GenerationEnd::cancelled,
          "cancellation after a generated token ignored");
    check(engine.resource_plan()["used_context_tokens"] == 0 &&
              engine.resource_plan()["available_context_tokens"] == config.n_ctx,
          "cancelled decode retained an old context snapshot after clearing memory");
    cache_evidence("cancel_after_token", raw_cancel);
    run_chat("after_active_cancel", bounded);

    auto prefill_cancel_request = bounded;
    prefill_cancel_request.cache_scope = "prefill-cancel-contract";
    prefill_cancel_request.turn[0].content.clear();
    while (engine.count_chat_tokens(prefill_cancel_request) <= config.n_batch * 2)
        prefill_cancel_request.turn[0].content += "Public record: cedar maple amber value 43.\n";
    check(engine.count_chat_tokens(prefill_cancel_request) + 1 < config.n_ctx,
          "prefill cancellation fixture exceeds its context");
    int alive_checks = 0;
    // generate_chat admission, generate_tokens entry and first batch boundary
    // are the first three polls. Disconnect at the next boundary, after one
    // confirmed batch, without relying on wall time or hardware speed.
    auto prefill_cancelled = engine.generate_chat(prefill_cancel_request, {}, nullptr,
        [&] { return ++alive_checks <= 3; });
    check(!prefill_cancelled.inference.success &&
              prefill_cancelled.inference.termination.end == GenerationEnd::interrupted &&
              !prefill_cancelled.inference.prompt_evaluation_complete &&
              prefill_cancelled.inference.tokens_prompt_evaluated == config.n_batch &&
              prefill_cancelled.inference.tokens_prompt_evaluation_work == config.n_batch &&
              prefill_cancelled.inference.tokens_prompt > config.n_batch,
          "cancelled prefill reported full prompt as evaluated");
    check(engine.resource_plan()["used_context_tokens"] == 0 &&
              engine.resource_plan()["available_context_tokens"] == config.n_ctx &&
              prefill_cancelled.inference.resource_metrics["used_context_tokens"] == 0 &&
              prefill_cancelled.inference.resource_metrics["available_context_tokens"] == config.n_ctx,
          "cancelled prefill retained an old context snapshot after clearing memory");
    cache_evidence("cancel_during_prefill_after_batch", prefill_cancelled.inference);
    run_chat("after_prefill_cancel", bounded);

    // A raw append preserves an already-decoded prefix when the tokenizer does
    // not merge the boundary. Recurrent rollback failures remain visible.
    engine.set_max_tokens(1);
    std::string prefix;
    for (int i = 0; i < 8; ++i) prefix += "Record cedar has value forty three.\n";
    auto prefix_first = engine.generate(prefix + "\n");
    check(prefix_first.success, "raw prefix generation failed");
    auto prefix_append = engine.generate(prefix + "\nAdditional record maple has value ninety one.\n");
    check(prefix_append.success && prefix_append.tokens_prefix_candidate > 0,
          "raw appended prefix not recognized");
    if (prefix_append.tokens_prefix_candidate == prefix_first.tokens_prompt)
        check(prefix_append.tokens_reused == prefix_append.tokens_prefix_attempted,
              "append requiring no rollback failed to reuse its retained state");
    cache_evidence("raw_prefix_appended", prefix_append);
    engine.unload_model();
    check(!engine.is_loaded(), "unload failed");
}
