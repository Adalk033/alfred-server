#pragma once

#include "common.h"
#include "speculative.h"
#include <algorithm>
#include <chrono>

namespace alfred {
// A verifier batch contains the last sampled token followed by the proposals.
// Only the ordinary target sampler decides which tokens reach the caller.
class MtpSession {
    using Clock = std::chrono::steady_clock;
    llama_context *target_, *draft_;
    int depth_;
    common_params_speculative params_;
    common_speculative_ptr spec_;
    llama_tokens candidates_;
    int row_ = -1;
    int proposed_ = 0, accepted_ = 0, iterations_ = 0;
    double draft_ms_ = 0, verify_ms_ = 0;

    bool trim(llama_context *context, int position) {
        return llama_memory_seq_rm(llama_get_memory(context), 0, position, -1);
    }
public:
    MtpSession(llama_context *target, llama_context *draft, int depth)
        : target_(target), draft_(draft), depth_(depth) {
        params_.types = {COMMON_SPECULATIVE_TYPE_DRAFT_MTP};
        params_.draft.ctx_tgt = target;
        params_.draft.ctx_dft = draft;
        params_.draft.n_max = depth;
        spec_.reset(common_speculative_init(params_, 1));
        if (!spec_) throw std::runtime_error("MTP initialization failed");
    }
    int logits_row() const { return row_; }
    bool prefill(const llama_batch &input) {
        common_batch batch(target_);
        for (int i = 0; i < input.n_tokens; ++i)
            batch.add(input.token[i], input.pos[i], 0, input.logits[i] != 0);
        return llama_process(target_, LLAMA_PROCESS_TYPE_DECODE, batch.get()) == 0 &&
            common_speculative_process(spec_.get(), batch);
    }
    void begin(const llama_tokens &prompt) { common_speculative_begin(spec_.get(), 0, prompt); }

    bool advance(llama_tokens &tokens, llama_token sampled, int remaining) {
        const int pos = static_cast<int>(tokens.size());
        if (row_ >= 0) {
            if (row_ < static_cast<int>(candidates_.size()) && sampled == candidates_[row_]) {
                ++accepted_;
                ++row_;
                tokens.push_back(sampled);
                return true;
            }
            common_speculative_accept(spec_.get(), 0, static_cast<uint16_t>(row_));
            if (!trim(target_, pos) || !trim(draft_, pos)) return false;
        }
        candidates_.clear();
        const int limit = std::min(depth_, remaining - 1);
        if (limit > 0) {
            const auto start = Clock::now();
            common_speculative_get_draft_params(spec_.get(), 0) =
                {true, limit, pos, sampled, &tokens, &candidates_};
            common_speculative_draft(spec_.get());
            draft_ms_ += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
            ++iterations_;
            if (candidates_.size() > static_cast<size_t>(limit) || !trim(draft_, pos)) return false;
            proposed_ += static_cast<int>(candidates_.size());
        }
        const auto start = Clock::now();
        common_batch batch(target_);
        batch.add(sampled, pos, 0, true);
        for (size_t j = 0; j < candidates_.size(); ++j)
            batch.add(candidates_[j], pos + 1 + static_cast<int>(j), 0, true);
        if (llama_process(target_, LLAMA_PROCESS_TYPE_DECODE, batch.get()) != 0 ||
            !common_speculative_process(spec_.get(), batch)) return false;
        verify_ms_ += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        tokens.push_back(sampled);
        row_ = 0;
        return true;
    }
    json metrics() const {
        return {{"draft_tokens_generated", proposed_}, {"draft_tokens_accepted", accepted_},
            {"draft_tokens_unused", proposed_ - accepted_}, {"draft_iterations", iterations_},
            {"draft_acceptance_rate", proposed_ ? json(double(accepted_) / proposed_) : json(nullptr)},
            {"draft_time_ms", draft_ms_}, {"verification_time_ms", verify_ms_}};
    }
};
}
