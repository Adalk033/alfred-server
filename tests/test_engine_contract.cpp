// Opt-in integration test: existing local GGUF only. No profile, DB or network.
#include "alfred/inference_request.h"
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
int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) {
        std::cerr << "Usage: test_engine_contract <existing.gguf> [cpu|cuda]\n";
        return 2;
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
    std::cout << json{{"case", "neutral"},
                      {"tokens_prompt", prompt},
                      {"tokens_generated", result.inference.tokens_generated},
                      {"end", generation_end_name(result.inference.termination.end)},
                      {"text", result.inference.text}}
                     .dump()
              << '\n';
    auto warm = engine.generate_chat(request.chat);
    check(warm.inference.success, "warm generation failed");
    request.chat.cache_scope = "key-B";
    auto isolated = engine.generate_chat(request.chat);
    check(isolated.inference.success && isolated.inference.tokens_reused == 0, "cross-key KV reuse");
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
    engine.unload_model();
    check(!engine.is_loaded(), "unload failed");
}
