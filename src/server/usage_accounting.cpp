#include "alfred/usage_accounting.h"
#include "alfred/inference_metrics.h"
namespace alfred {
namespace {
json measured(double value) { return value < 0 ? json(nullptr) : json(value); }
} // namespace
UsageAccounting::UsageAccounting(ServerStore &store, const Principal &principal, std::string id,
                                 const std::string &model)
    : store_(store), id_(std::move(id)),
      minute_limit_(principal.metadata.value("tokens_per_minute", int64_t{})),
      month_limit_(principal.metadata.value("tokens_per_month", int64_t{})),
      request_limit_(principal.metadata.value("tokens_per_request", int64_t{})),
      output_limit_(principal.metadata.value("max_generation_tokens", int64_t{})) {
    store_.begin_usage(principal, id_, model);
}
UsageAccounting::~UsageAccounting() {
    if (!settled_)
        try {
            fail("interrupted_or_disconnected");
        } catch (...) {
        }
}
void UsageAccounting::reserve(const ProviderExecution &execution) {
    if (!execution.prompt_tokens)
        throw RequestError("Exact local prompt usage is unavailable", {}, "usage_unavailable", 503);
    preparation_ = execution.preparation_metrics;
    const auto generated = execution.request.sampling.max_tokens;
    const auto total = int64_t(*execution.prompt_tokens) + generated;
    if (output_limit_ > 0 && generated > output_limit_)
        throw RequestError("Generation budget exceeds key limit", "max_tokens", "generation_limit_exceeded", 429);
    if (request_limit_ > 0 && total > request_limit_)
        throw RequestError("Prompt and generation budget exceed key limit", {}, "request_token_limit_exceeded", 429);
    store_.reserve_usage(id_, total, minute_limit_, month_limit_);
    reserved_ = true;
}
void UsageAccounting::finish(const ChatResult &result) {
    if (settled_)
        return;
    const auto &inference = result.inference;
    json metrics = preparation_;
    metrics.update(inference.server_metrics);
    metrics.update(
        {{"timings", inference_timings(inference)},
         {"resource_plan", inference.resource_metrics},
         {"first_visible_ms", measured(inference.first_visible_time_ms)},
         {"prefill_tokens_per_second", inference.prefill_time_ms > 0 && inference.tokens_prompt_evaluated
            ? json(*inference.tokens_prompt_evaluated * 1000.0 / inference.prefill_time_ms)
            : json(nullptr)},
         {"prompt_tokens", inference.tokens_prompt},
         {"completion_tokens", inference.tokens_generated},
         {"total_tokens", inference.tokens_prompt + inference.tokens_generated},
         {"cached_prompt_tokens", inference.tokens_reused},
         {"processed_prompt_tokens", inference.tokens_prompt_evaluated
            ? json(*inference.tokens_prompt_evaluated) : json(nullptr)},
         {"prompt_evaluation_work_tokens", inference.tokens_prompt_evaluation_work
            ? json(*inference.tokens_prompt_evaluation_work) : json(nullptr)},
         {"prompt_evaluation_complete", inference.prompt_evaluation_complete},
         {"tokenize_ms", measured(inference.tokenize_time_ms)},
         {"prefill_ms", measured(inference.prefill_time_ms)},
         {"decode_ms", measured(inference.decode_time_ms)},
         {"engine_ttft_ms", measured(inference.first_token_time_ms)},
         {"decode_tokens_per_second", inference.decode_tokens_per_second},
         {"duration_ms",
          std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began_).count()},
         {"finish_reason", generation_end_name(inference.termination.end)},
         {"usage_status", inference.success ? "complete" : "partial"}});
    store_.finish_usage(id_, inference.success ? "completed" : "failed", metrics,
                        int64_t(inference.tokens_prompt) + inference.tokens_generated);
    settled_ = true;
}
void UsageAccounting::fail(const std::string &code) {
    if (settled_)
        return;
    auto metrics = preparation_;
    metrics.update(
        {{"error_code", code},
         {"usage_status", started_ && reserved_ ? "unknown" : "not_started"},
         {"prompt_tokens", nullptr},
         {"completion_tokens", nullptr},
         {"total_tokens", nullptr},
         {"duration_ms",
          std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began_).count()}});
    store_.finish_usage(id_, "failed", metrics,
                        started_ && reserved_ ? std::nullopt : std::optional<int64_t>(0));
    settled_ = true;
}
ChatResult UsageAccounting::run(ProviderExecution &execution, const TokenCallback &callback,
                                const std::function<bool()> &alive) {
    started_ = true;
    try {
        auto result = execution.run(callback, alive);
        finish(result);
        return result;
    } catch (const RequestError &error) {
        fail(error.code);
        throw;
    } catch (...) {
        fail("internal_error");
        throw;
    }
}
} // namespace alfred
