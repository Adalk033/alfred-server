#include "alfred/model_manager.h"
#include "alfred/inference_metrics.h"
#include "alfred/server_security.h"
#include "alfred/usage_accounting.h"
#include <algorithm>

namespace alfred {
namespace {
json optional_record(ServerStore &store, const char *kind, const std::string &id) {
    try {
        return store.document(kind, id);
    } catch (const RequestError &error) {
        if (error.status != 404) throw;
        return nullptr;
    }
}
}

json ModelManager::calibration_identity(const json &manifest) const {
    auto resources = manifest.value("resources", json::object());
    resources.erase("n_ctx");
    return {{"schema", 2}, {"policy", 2}, {"model_id", manifest.at("id")},
            {"weights_sha256", manifest.at("sha256")}, {"hash_kind", manifest.at("hash_kind")},
            {"architecture", manifest.at("metadata").at("architecture")},
            {"quantization", manifest.at("metadata").value("quantization", json(nullptr))},
            {"template", manifest.at("metadata").value("template_sha256", json(nullptr))},
            {"resources", resources}, {"defaults", manifest.at("defaults")},
            {"environment", inference_.calibration_environment ? inference_.calibration_environment() : json(nullptr)}};
}

json ModelManager::calibration(const std::string &id) {
    std::lock_guard lock(mutex_);
    const auto manifest = store_.document("models", id);
    const auto registry = optional_record(store_, "calibrations", id);
    const auto run = optional_record(store_, "calibration-runs", id);
    json selected = nullptr;
    const bool throughput = manifest.at("resources").value("load_profile", inference_.defaults.load_profile)
                            == "performance";
    std::string state = "uncalibrated";
    if (!registry.is_null()) {
        state = "stale";
        const auto identity = calibration_identity(manifest);
        const auto context = manifest.at("resources").value("n_ctx", inference_.defaults.n_ctx);
        for (const auto &candidate : registry.at("records")) {
            if (candidate.at("identity") != identity || candidate.value("measurement_schema", 0) != 3 ||
                candidate.value("verified_repetitions", 0) < 5 ||
                candidate.value("quality", "") != "exact_match" ||
                candidate.at("allocated_context").get<int>() > inference_.defaults.context_limit) continue;
            if (context && candidate.at("allocated_context") != context) continue;
            if (candidate.value("objective", "") != "short_text_generation" ||
                !candidate.contains("latency_ms_median") || !candidate["latency_ms_median"].is_number() ||
                candidate["latency_ms_median"] <= 0) continue;
            if (selected.is_null() ||
                (!throughput && candidate["latency_ms_median"] < selected["latency_ms_median"]) ||
                ((throughput || candidate["latency_ms_median"] == selected["latency_ms_median"]) &&
                 candidate.at("decode_tps_median") > selected.at("decode_tps_median")))
                selected = candidate;
        }
        if (!selected.is_null()) state = "valid";
    }
    return {{"state", state}, {"record", selected}, {"last_run", run},
            {"selection_criterion", throughput ? "highest median short-text decode rate" :
                "lowest median short-text server latency, then highest median decode rate"},
            {"records", registry.is_null() ? json::array() : registry.at("records")}};
}

json ModelManager::cancel_calibration(const std::string &id) {
    std::lock_guard lock(mutex_);
    if (calibrating_model_ != id)
        throw RequestError("No calibration running for the model", "model", "calibration_inactive", 409);
    cancel_calibration_ = true;
    return {{"cancel_requested", true}};
}

json ModelManager::calibrate(const std::string &id, const Principal &user, const std::function<bool()> &connected,
                             const std::function<void()> &reauthorize) {
    json manifest, identity;
    json run = {{"state", "calibrating"}, {"admin_id", id}, {"completed", 0},
                {"warmups", 1}, {"repetitions", 5}, {"started_at", ServerStore::now()}};
    {
        std::lock_guard lock(mutex_);
        if (!calibrating_model_.empty())
            throw RequestError("A calibration is running", "model", "calibration_busy", 409);
        manifest = store_.document("models", id);
        identity = calibration_identity(manifest);
        if (identity["environment"].is_null())
            throw RequestError("Calibration environment unavailable", "model", "calibration_unavailable", 503);
        store_.put_document("calibration-runs", id, run);
        cancel_calibration_ = false;
        calibrating_model_ = id;
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes(3);
    auto alive = [&] { return !stopping_ && !cancel_calibration_ && connected() &&
                              std::chrono::steady_clock::now() < deadline; };
    try {
        json samples = json::array(), allocation;
        std::vector<double> rates, latencies;
        for (int n = 0; n <= 5; ++n) {
            reauthorize();
            if (!alive()) throw RequestError("Calibration interrupted", {}, "calibration_interrupted", 409);
            const auto &model_id = manifest.at("id").get_ref<const std::string &>();
            const std::string answer = "ALFA" + std::to_string(120 + n);
            json body = {{"model", model_id}, {"seed", 42}, {"temperature", 0}, {"max_completion_tokens", 96},
                        {"messages", json::array({{{"role","user"},{"content",
                            "Reply with exactly this identifier and nothing else: " + answer}}})}};
            const auto request_id = "cal-" + secure_random_hex(16);
            store_.rate_limit(user);
            UsageAccounting usage(store_, user, request_id, model_id);
            auto prepared = inference_.prepare(body, user.id + "/calibration/" + request_id, alive);
            usage.reserve(*prepared);
            auto result = usage.run(*prepared, {}, alive);
            prepared.reset();
            const auto &r = result.inference;
            const auto begin = r.text.find_first_not_of(" \t\r\n"), end = r.text.find_last_not_of(" \t\r\n");
            if (!r.success || !generation_finished(r.termination.end) || begin == std::string::npos ||
                r.text.substr(begin, end - begin + 1) != answer ||
                !r.resource_metrics.value("allocation_verified", false) || !(r.decode_tokens_per_second > 0))
                throw RequestError("Calibration output, termination or metrics failed verification",
                                   "model", "calibration_quality_failed", 422);
            if (n != 0) {
                if (!allocation.is_null() && allocation.at("effective") != r.resource_metrics.at("effective"))
                    throw RequestError("Effective resources changed during calibration", {}, "calibration_stale", 409);
                allocation = r.resource_metrics;
                rates.push_back(r.decode_tokens_per_second);
                latencies.push_back(r.server_metrics.at("server_latency_ms").get<double>());
                samples.push_back({{"request_id", request_id}, {"metrics", inference_timings(r)},
                    {"input_tokens", r.tokens_prompt}, {"output_tokens", r.tokens_generated},
                    {"speculative_metrics", r.resource_metrics.value("speculative_metrics", json(nullptr))},
                    {"latency_ms", r.server_metrics.at("server_latency_ms")}, {"quality", "exact_match"},
                    {"finish_reason", generation_end_name(r.termination.end)}});
            }
            if (n != 0) {
                auto &sample = samples.back();
                sample["prompt_occupancy"] = double(r.tokens_prompt) /
                    std::max(1, allocation.at("effective_context_per_slot").get<int>());
                sample["cached_prompt_tokens"] = r.tokens_reused;
                sample["planning_ms"] = allocation.value("planning_time_ms", json(nullptr));
                sample["load_ms"] = r.server_metrics.value("model_load_ms", json(nullptr));
            }
            run["completed"] = n + 1;
            store_.put_document("calibration-runs", id, run);
        }
        std::sort(rates.begin(), rates.end());
        std::sort(latencies.begin(), latencies.end());
        std::lock_guard lock(mutex_);
        reauthorize();
        const auto current = store_.document("models", id);
        if (!alive() || current.at("revision") != manifest.at("revision") ||
            calibration_identity(current) != identity)
            throw RequestError("Calibration conditions changed", {}, "calibration_stale", 409);
        json record = {{"identity", identity}, {"objective", "short_text_generation"}, {"created_at", ServerStore::now()},
                       {"samples", samples}, {"allocated_context", allocation.at("effective_context_per_slot")},
                       {"allocation", allocation}, {"decode_tps_median", rates[2]},
                       {"decode_tps_min", rates.front()}, {"decode_tps_max", rates.back()},
                       {"latency_ms_median", latencies[2]}, {"latency_ms_max", latencies.back()},
                       {"speculative_decoding_mode", allocation.value("speculative_mode_effective", "disabled")},
                       {"draft_tokens", allocation.at("effective").value("mtp_draft_tokens", 0)}};
        record["measurement_schema"] = 3;
        record["quality"] = "exact_match";
        record["methodology"] = "short_identifier_v1_cold_prefix";
        record["validated_max_context_length"] = nullptr;
        json placement = json::array();
        for (const auto &row : allocation.value("allocated_memory", json::array()))
            placement.push_back({{"kind",row.at("kind")},{"name",row.at("name")},
                {"model_bytes",row.at("model_bytes")},{"context_bytes",row.at("context_bytes")},
                {"compute_bytes",row.at("compute_bytes")}});
        record["placement"] = placement;
        record["warmups"] = 1;
        record["verified_repetitions"] = samples.size();
        record["latency_ms_min"] = latencies.front();
        record["candidate"] = {{"effective", allocation.at("effective")},
            {"allocated_context", record.at("allocated_context")},
            {"speculative_mode", record.at("speculative_decoding_mode")},
            {"objective", record.at("objective")}};
        auto registry = optional_record(store_, "calibrations", id);
        if (registry.is_null()) registry = {{"records", json::array()}};
        auto &records = registry.at("records").get_ref<json::array_t &>();
        std::erase_if(records, [&](const json &old) {
            return old.value("objective", "") == record.at("objective").get<std::string>() &&
                old.at("identity") == identity && old.at("allocated_context") == record.at("allocated_context") &&
                old.value("placement", json(nullptr)) == placement &&
                old.at("allocation").at("effective") == allocation.at("effective") &&
                old.value("speculative_decoding_mode", "disabled") == record.at("speculative_decoding_mode").get<std::string>() &&
                old.value("draft_tokens", 0) == record.at("draft_tokens").get<int>();
        });
        // Keep a bounded history across contexts, cache formats and draft depths.
        while (records.size() >= 64) {
            const auto stale = std::find_if(records.begin(), records.end(), [&](const json &old) {
                return old.at("identity") != identity;
            });
            if (stale != records.end()) {
                records.erase(stale);
                continue;
            }
            // Keep the long-context and latency/throughput frontier. A smaller
            // allocation is not interchangeable with a larger, slower one.
            const auto dominated = std::find_if(records.begin(), records.end(), [&](const json& a) {
                return std::any_of(records.begin(), records.end(), [&](const json& b) {
                    if (a.value("objective", "") != b.value("objective", "") ||
                        !a.contains("latency_ms_median") || !b.contains("latency_ms_median")) return false;
                    const auto& ac = a.at("allocated_context");
                    const auto& bc = b.at("allocated_context");
                    const auto& al = a.at("latency_ms_median");
                    const auto& bl = b.at("latency_ms_median");
                    const auto& ad = a.at("decode_tps_median");
                    const auto& bd = b.at("decode_tps_median");
                    return bc >= ac && bl <= al && bd >= ad && (bc > ac || bl < al || bd > ad);
                });
            });
            if (dominated != records.end()) records.erase(dominated);
            else {
                // If all are useful, make room in the densest context range.
                std::stable_sort(records.begin(), records.end(), [](const json& a, const json& b) {
                    return a.at("allocated_context") < b.at("allocated_context");
                });
                size_t victim = 1;
                auto gap = [&](size_t i) {
                    return records[i+1].at("allocated_context").get<int>() -
                           records[i-1].at("allocated_context").get<int>();
                };
                for (size_t i = 2; i + 1 < records.size(); ++i)
                    if (gap(i) < gap(victim)) victim = i;
                records.erase(records.begin() + victim);
            }
        }
        records.push_back(record);
        run["state"] = "completed";
        store_.finish_calibration(id, registry, run);
        calibrating_model_.clear();
        activate(current);
        return {{"state", "valid"}, {"record", record}, {"last_run", run}};
    } catch (...) {
        std::lock_guard lock(mutex_);
        calibrating_model_.clear();
        if (cancel_calibration_) {
            run["state"] = "cancelled";
            run["reason"] = "calibration_interrupted";
            store_.put_document("calibration-runs", id, run);
            throw RequestError("Calibration cancelled", {}, "calibration_interrupted", 409);
        }
        run["state"] = "failed";
        try { throw; }
        catch (const RequestError &error) { run["reason"] = error.code; }
        catch (...) { run["reason"] = "calibration_failed"; }
        store_.put_document("calibration-runs", id, run);
        throw;
    }
}
}
