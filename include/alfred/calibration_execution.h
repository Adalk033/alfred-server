#pragma once
#include "alfred/tool_protocol.h"
#include <algorithm>
#include <cmath>

namespace alfred::calibration_execution {
// Static execution identity, never free-memory snapshots, timings, tokens,
// runtime pointers or private prefix/checkpoint contents. FA remains an input.
inline json contract(const json& plan, bool allow_estimate = false) {
    try {
        const bool allocated = plan.value("allocation_verified", false);
        if (!allocated && (!allow_estimate || plan.value("status", "") != "estimated_fit")) return nullptr;
        auto effective = plan.at("effective");
        if (!effective.is_object()) return nullptr;
        if (!allocated) {
            effective["parallel_slots"] = plan.at("parallel_slots");
            effective["mtp_draft_tokens"] = plan.at("mtp_draft_tokens_requested");
        }
        for (const auto* name : {"n_ctx","n_gpu_layers","n_batch","n_ubatch","n_threads","n_threads_batch",
                 "cache_type_k","cache_type_v","flash_attn","offload_kqv","op_offload","use_mmap","use_mlock",
                 "parallel_slots","mtp_draft_tokens"})
            if (!effective.contains(name) || effective[name].is_null()) return nullptr;
        const auto& rows = plan.at(allocated ? "allocated_memory" : "estimated_memory");
        if (!rows.is_array() || rows.empty()) return nullptr;
        json memory = json::array();
        for (const auto& row : rows) {
            if (!row.at("kind").is_string() || !row.at("name").is_string()) return nullptr;
            json normalized = {{"kind",row.at("kind")},{"name",row.at("name")}};
            for (const auto* name : {"model_bytes","context_bytes","compute_bytes"}) {
                if (!(row.at(name).is_number_unsigned() || (row.at(name).is_number_integer() && row.at(name).get<int64_t>() >= 0))) return nullptr;
                normalized[name] = row.at(name);
            }
            memory.push_back(std::move(normalized));
        }
        std::sort(memory.begin(), memory.end(), [](const json& a, const json& b) { return a.dump() < b.dump(); });
        const auto& split = plan.at("tensor_split");
        if (!split.is_array() || split.empty() || split.size() > 1024) return nullptr;
        for (const auto& value : split)
            if (!value.is_number() || !std::isfinite(value.get<double>()) || value.get<double>() < 0 || value.get<double>() > 4096) return nullptr;
        const auto& overrides = plan.at("tensor_placement_overrides");
        if (!overrides.is_array()) return nullptr;
        for (const auto& row : overrides)
            if (!row.at("pattern").is_string() || !row.at("buffer").is_string()) return nullptr;
        return {{"version",1},{"effective",std::move(effective)},{"memory",std::move(memory)},
            {"tensor_split",split},{"tensor_placement_overrides",overrides},
            {"checkpoint_budget_bytes",plan.at("checkpoint_budget_bytes")}};
    } catch (const json::exception&) { return nullptr; }
}
inline bool same(const json& a, const json& b) {
    const auto expected = contract(a), observed = contract(b);
    return expected.is_object() && observed.is_object() && expected == observed;
}
inline void annotate(json& plan) {
    if (!plan.value("calibration_evidence", json(nullptr)).is_object()) return;
    auto& evidence = plan["calibration_evidence"];
    const auto expected = evidence.value("expected_execution", json(nullptr));
    const auto observed = contract(plan, true);
    const bool actual = plan.value("allocation_verified", false);
    const bool available = expected.is_object() && observed.is_object();
    const bool matches = available && expected == observed;
    evidence["execution_verification"] = {{"version",1},
        {"state", !available ? "unavailable" : actual ? (matches ? "matched" : "changed") : (matches ? "estimated_match" : "estimated_changed")},
        {"matches_measurement", actual && available ? json(matches) : json(nullptr)},
        {"estimated_matches_measurement", !actual && available ? json(matches) : json(nullptr)},
        {"scope","Static execution identity only; not new request quality, timing, full-window or active FA validation"}};
    if (actual && !matches && evidence.value("selection_state", "selected") == "selected")
        evidence["selection_state"] = "applied_unverified";
}
} // namespace alfred::calibration_execution
