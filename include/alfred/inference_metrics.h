#pragma once
#include "alfred/llm_engine.h"

namespace alfred {
inline json measured_duration(double value) { return value < 0 ? json(nullptr) : json(value); }
// Prompt count includes cached tokens; the throughput denominator includes only
// the tokens actually evaluated. Decode begins after prefill and includes the
// first sampling operation, subsequent decode steps, parsing and callbacks.
inline json inference_timings(const LLMResult &result) {
    const int evaluated = result.tokens_prompt - result.tokens_reused;
    return {{"prompt_n", evaluated},
            {"prompt_ms", measured_duration(result.prefill_time_ms)},
            {"prompt_per_second", result.prefill_time_ms > 0
                ? json(evaluated * 1000.0 / result.prefill_time_ms) : json(nullptr)},
            {"predicted_n", result.tokens_generated},
            {"predicted_ms", measured_duration(result.decode_time_ms)},
            {"predicted_per_second", result.decode_time_ms > 0
                ? json(result.decode_tokens_per_second) : json(nullptr)},
            {"tokenize_ms", measured_duration(result.tokenize_time_ms)},
            {"first_token_ms", measured_duration(result.first_token_time_ms)},
            {"first_visible_ms", measured_duration(result.first_visible_time_ms)},
            {"reasoning_tokens", nullptr},
            {"visible_tokens", nullptr}};
}
} // namespace alfred
