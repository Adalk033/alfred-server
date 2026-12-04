#pragma once
#include "alfred/llm_engine.h"

namespace alfred {
inline json measured_duration(double value) { return value < 0 ? json(nullptr) : json(value); }
// Prompt usage includes cached tokens; prompt_n counts confirmed decode batches
// in the final prefill attempt and is null after an indeterminate partial abort.
// prompt_eval_work_n additionally includes discarded retry work, when known.
// Decode begins after prefill and includes the first sampling operation,
// subsequent decode steps, parsing and callbacks.
inline json inference_timings(const LLMResult &result) {
    const auto evaluated = result.tokens_prompt_evaluated;
    return {{"prompt_n", evaluated ? json(*evaluated) : json(nullptr)},
            {"prompt_eval_work_n", result.tokens_prompt_evaluation_work
                ? json(*result.tokens_prompt_evaluation_work) : json(nullptr)},
            {"prompt_evaluation_complete", result.prompt_evaluation_complete},
            {"prompt_n_method", evaluated ? "successful_llama_decode_batches_last_attempt"
                                          : "unknown_partial_runtime_evaluation"},
            {"cached_n", result.tokens_reused},
            {"prefix_candidate_n", result.tokens_prefix_candidate},
            {"prefix_attempted_n", result.tokens_prefix_attempted},
            {"prefix_cache_status", result.prefix_cache_status},
            {"prefix_cache_scope_changed", result.prefix_cache_scope_changed},
            {"prompt_ms", measured_duration(result.prefill_time_ms)},
            {"prompt_per_second", evaluated && result.prefill_time_ms > 0
                ? json(*evaluated * 1000.0 / result.prefill_time_ms) : json(nullptr)},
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
