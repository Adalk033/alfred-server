#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace alfred {
// Never infer these guarantees from a file name or an architecture alone.
struct DraftReadiness {
    bool post_ple_rows = false;
    bool positions_and_anchor_verified = false;
    bool paired_rollback_verified = false;
    bool cancellation_verified = false;
    bool shared_budget_verified = false;
    std::vector<std::string> missing() const {
        std::vector<std::string> result;
        if (!post_ple_rows) result.emplace_back("post_ple_attention_input");
        if (!positions_and_anchor_verified) result.emplace_back("position_and_anchor_trace");
        if (!paired_rollback_verified) result.emplace_back("paired_state_rollback");
        if (!cancellation_verified) result.emplace_back("cancel_and_replay");
        if (!shared_budget_verified) result.emplace_back("joint_memory_fit");
        return result;
    }
};

inline int dflash_proposal_budget(int block_size, int remaining, int batch_capacity) {
    // Both the draft block and target verification batch include one anchor.
    if (block_size <= 1 || remaining <= 1 || batch_capacity <= 1) return 0;
    return std::min({block_size, remaining, batch_capacity}) - 1;
}
}
