#pragma once
#include "alfred/llm_engine.h"
#include <algorithm>
#include <thread>
#include <tuple>

namespace alfred::calibration_policy {
inline constexpr int measurement_schema = 7;
inline unsigned thread_limit() { return std::max(1u, std::thread::hardware_concurrency()); }
inline const std::vector<std::string> resource_fields = {"n_batch", "n_ubatch", "cache_type_k", "cache_type_v", "n_threads", "n_threads_batch"};
inline const std::vector<std::string> optimization_objectives = {"balanced", "max_context", "low_latency",
    "generation_throughput", "prompt_throughput", "low_memory", "conservative_quality"};
inline const std::vector<std::string> workloads = {"short_chat", "document_retrieval", "code", "structured_output",
    "long_chat", "long_document_retrieval", "code_analysis", "reasoning", "tool_roundtrip"};
inline bool contains(const std::vector<std::string>& values, const std::string& key) {
    return std::find(values.begin(), values.end(), key) != values.end();
}
inline bool tool_roundtrip_arguments(const std::vector<ToolCall>& calls, const json& expected) {
    return calls.size()==1 && calls.front().name=="lookup_parcel" && !calls.front().id.empty() &&
        calls.front().arguments==expected;
}
inline json resources(const LLMConfig& c) {
    return {{"n_batch", c.n_batch}, {"n_ubatch", c.n_ubatch},
        {"cache_type_k", c.cache_type_k}, {"cache_type_v", c.cache_type_v},
        {"n_threads", c.n_threads}, {"n_threads_batch", c.n_threads_batch}};
}
inline void apply(LLMConfig& c, const json& values) {
    c.n_batch = values.value("n_batch", c.n_batch);
    c.n_ubatch = values.value("n_ubatch", c.n_ubatch);
    c.cache_type_k = values.value("cache_type_k", c.cache_type_k);
    c.cache_type_v = values.value("cache_type_v", c.cache_type_v);
    c.n_threads = values.value("n_threads", c.n_threads);
    c.n_threads_batch = values.value("n_threads_batch", c.n_threads_batch);
}
inline std::string fixture_version(const std::string& task, int budget) {
    if (task == "tool_roundtrip") return "public_tool_roundtrip_v1_total_budget_" + std::to_string(budget);
    if (task == "long_chat") return "public_long_chat_v4_budget_" + std::to_string(budget);
    if (budget == 96 && (task == "short_chat" || task == "document_retrieval" || task == "code" || task == "structured_output"))
        return "public_" + task + "_v2";
    return "public_" + task + "_v3_budget_" + std::to_string(budget);
}
// Compare separate host/device requirements; never treat them as one capacity.
inline double bytes(const json& record, const std::string& kind) {
    double result = 0;
    for (const auto& row : record.at("allocation").value("allocated_memory", json::array()))
        if ((kind == "device") == (row.value("kind", "") == "device"))
            for (const auto* field : {"model_bytes", "context_bytes", "compute_bytes"}) result += row.value(field, 0.0);
    return result;
}
inline bool dominates(const json& a, const json& b) {
    if (a.at("identity") != b.at("identity") ||
        a.value("quality", "") != "exact_match" || b.value("quality", "") != "exact_match" ||
        a.value("validation_status", "") != "held_out_pass" || b.value("validation_status", "") != "held_out_pass" ||
        a.value("workload", "short_chat") != b.value("workload", "short_chat") ||
        a.value("fixture_version", "legacy") != b.value("fixture_version", "legacy") ||
        a.value("generation_budget", 96) != b.value("generation_budget", 96)) return false;
    const std::vector<std::pair<double,double>> lower = {
        {a.at("latency_ms_median"), b.at("latency_ms_median")},
        {a.value("ttft_ms_median", 1e30), b.value("ttft_ms_median", 1e30)},
        {bytes(a,"device"), bytes(b,"device")}, {bytes(a,"host"), bytes(b,"host")}};
    bool strict = a.at("allocated_context") > b.at("allocated_context") ||
        a.at("decode_tps_median") > b.at("decode_tps_median") ||
        a.value("prefill_tps_median",0.0) > b.value("prefill_tps_median",0.0);
    if (a.at("allocated_context") < b.at("allocated_context") ||
        a.at("decode_tps_median") < b.at("decode_tps_median") ||
        a.value("prefill_tps_median",0.0) < b.value("prefill_tps_median",0.0)) return false;
    for (const auto& [x,y] : lower) { if (x > y) return false; strict = strict || x < y; }
    return strict;
}
inline bool conservative_resources(const json& inputs, const std::vector<std::string>& automatic) {
    for (const auto* field : {"cache_type_k", "cache_type_v"})
        if (contains(automatic, field) && inputs.value(field, json(nullptr)) != "f16") return false;
    return true; // Explicit KV remains a user constraint, including explicit quantization.
}
inline std::string selection_criterion(const std::string& objective, const std::string& profile, bool prompt_task) {
    if (objective == "max_context" || (objective == "balanced" && profile == "long_context")) return "largest measured allocated context; latency and separate memory tie-breaks";
    if (objective == "generation_throughput" || (objective == "balanced" && profile == "performance")) return "highest median task decode rate";
    if (objective == "prompt_throughput") return "highest median task prefill rate; TTFT tie-break";
    if (objective == "low_latency") return "lowest median task server latency; TTFT tie-break";
    if (objective == "low_memory") return "lowest device allocation, then host allocation and latency; domains remain separate";
    if (objective == "balanced" && prompt_task) return "lowest median task TTFT";
    return "lowest device allocation within 5% of the fastest compatible latency; then host bytes and latency";
}
// Inputs are the quality-gated Pareto frontier of one task/budget/identity.
// The 5% interval is anchored to the global fastest candidate, not to the last
// record visited: otherwise chained near-ties can select arbitrarily slow rows.
inline json select(const json& frontier, const std::string& objective, const std::string& profile, bool prompt_task) {
    if (frontier.empty()) return nullptr;
    const bool context_first = objective == "max_context" || (objective == "balanced" && profile == "long_context");
    const bool decode_first = objective == "generation_throughput" || (objective == "balanced" && profile == "performance");
    int largest = 0;
    for (const auto& row : frontier) largest = std::max(largest, row.at("allocated_context").get<int>());
    double fastest = 1e300;
    for (const auto& row : frontier)
        if (!context_first || row.at("allocated_context") == largest)
            fastest = std::min(fastest, row.at("latency_ms_median").get<double>());
    json chosen = nullptr;
    using Score = std::tuple<double,double,double,double,std::string>;
    Score best;
    for (const auto& row : frontier) {
        if (context_first && row.at("allocated_context") != largest) continue;
        const double latency = row.at("latency_ms_median"), ttft = row.value("ttft_ms_median", 1e300);
        const double device = bytes(row,"device"), host = bytes(row,"host");
        const auto tie = row.value("resource_inputs", json::object()).dump() + row.dump();
        Score score;
        if (objective == "low_memory") score = {device,host,latency,ttft,tie};
        else if (decode_first) score = {-row.at("decode_tps_median").get<double>(),latency,device,host,tie};
        else if (objective == "prompt_throughput") score = {-row.value("prefill_tps_median",0.0),ttft,latency,device,tie};
        else if (objective == "low_latency") score = {latency,ttft,device,host,tie};
        else if (objective == "balanced" && prompt_task && !context_first) score = {ttft,latency,device,host,tie};
        else {
            if (latency > fastest * 1.05) continue;
            score = {device,host,latency,ttft,tie};
        }
        if (chosen.is_null() || score < best) { best = std::move(score); chosen = row; }
    }
    return chosen;
}
} // namespace alfred::calibration_policy
