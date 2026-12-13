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

// A checkpoint is reusable only at a committed boundary. Comparing next
// positions alone cannot detect stale recurrent state after trimming.
struct DraftBoundary {
    int64_t target_next, draft_next;
    uint64_t target_digest, draft_digest;
    uint64_t scope, model_pair;
    bool matches(const DraftBoundary &expected) const {
        return target_next >= 0 && target_next == draft_next &&
            target_next == expected.target_next && draft_next == expected.draft_next &&
            scope == expected.scope && model_pair == expected.model_pair &&
            target_digest == expected.target_digest && draft_digest == expected.draft_digest;
    }
};

struct DraftTraceRow {
    int64_t position;
    int32_t token;
};

inline bool valid_dflash_batch(const std::vector<DraftTraceRow> &rows, int64_t start,
                               int32_t anchor, int32_t vocab, int block, int remaining,
                               int capacity, int64_t context) {
    const int limit = dflash_proposal_budget(block, remaining, capacity);
    if (!limit || rows.size() < 2 || rows.size() - 1 > size_t(limit) ||
        start < 0 || context <= start || rows.size() > uint64_t(context - start) ||
        rows.front().token != anchor) return false;
    for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].position != start + int64_t(i) ||
            rows[i].token < 0 || rows[i].token >= vocab) return false;
    }
    return true;
}

// Exclude shared target weights from auxiliary_bytes. Subtract each charge
// only after checking it, including the workspace needed for restoration.
inline bool draft_memory_fits(uint64_t available, uint64_t reserve, uint64_t target_bytes,
                              uint64_t auxiliary_bytes, uint64_t rollback_bytes) {
    for (auto charge : {reserve, target_bytes, auxiliary_bytes, rollback_bytes}) {
        if (charge > available) return false;
        available -= charge;
    }
    return true;
}
}
