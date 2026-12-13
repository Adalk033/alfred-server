#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace alfred {
// Draft only. Rows address the immutable full head, never the verifier sampler.
class DraftProjection {
    std::vector<int32_t> rows_;
public:
    static std::optional<DraftProjection> build(int32_t vocabulary, int32_t prefix,
            size_t limit, const std::vector<int32_t>& required) {
        if (prefix < 1 || prefix >= vocabulary || size_t(prefix) > limit) return {};
        DraftProjection result;
        auto &rows = result.rows_;
        rows.reserve(std::min(limit, size_t(vocabulary)));
        for (int32_t i = 0; i < prefix; ++i) rows.push_back(i);
        for (auto id : required) {
            if (id < 0 || id >= vocabulary) return {};
            if (id < prefix) continue;
            auto at = std::lower_bound(rows.begin() + prefix, rows.end(), id);
            if (at != rows.end() && *at == id) continue;
            if (rows.size() == limit) return {};
            rows.insert(at, id);
        }
        if (rows.size() == size_t(vocabulary)) return {};
        return result;
    }
    const std::vector<int32_t>& rows() const { return rows_; }
    std::optional<int32_t> original_id(size_t index) const {
        if (index >= rows_.size()) return {};
        return rows_[index];
    }
};
}
