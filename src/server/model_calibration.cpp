#include "alfred/model_manager.h"
#include "alfred/calibration_policy.h"
#include "alfred/calibration_execution.h"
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
    resources.erase("calibration_workload");
    resources.erase("calibration_budget");
    resources.erase("automatic_parameters");
    resources.erase("optimization_objective"); // Selection policy does not change measured execution.
    auto environment = inference_.calibration_environment ? inference_.calibration_environment() : json(nullptr);
    for (const auto& field : calibration_policy::resource_fields) {
        resources.erase(field);
        if (environment.is_object() && environment.contains("resources")) environment["resources"].erase(field);
    }
    return {{"schema", 4}, {"policy", 4}, {"model_id", manifest.at("id")},
            {"weights_sha256", manifest.at("sha256")}, {"hash_kind", manifest.at("hash_kind")},
            {"architecture", manifest.at("metadata").at("architecture")},
            {"quantization", manifest.at("metadata").value("quantization", json(nullptr))},
            {"template", manifest.at("metadata").value("template_sha256", json(nullptr))},
            {"resources", resources}, {"defaults", manifest.at("defaults")},
            {"environment", environment}};
}

json ModelManager::calibration(const std::string &id) {
    std::lock_guard lock(mutex_);
    return calibration_for_manifest(store_.document("models", id));
}
json ModelManager::calibration_for_manifest(const json& manifest) const {
    const auto id = manifest.at("admin_id").get<std::string>();
    const auto registry = optional_record(store_, "calibrations", id);
    const auto run = optional_record(store_, "calibration-runs", id);
    json selected = nullptr;
    const auto objective = manifest.at("resources").value("optimization_objective", std::string("balanced"));
    const auto workload = manifest.at("resources").value("calibration_workload", std::string("short_chat"));
    const bool prefill_objective = workload == "document_retrieval" || workload == "long_document_retrieval" || workload == "long_chat";
    const auto budget = manifest.at("resources").value("calibration_budget", 96);
    const auto baseline = baseline_configuration(manifest);
    const auto constraints = calibration_policy::resources(baseline);
    auto automatic = manifest.at("resources").value("automatic_parameters", std::vector<std::string>{});
    if (baseline.load_profile == "manual") automatic.clear();
    json eligible = json::array(), frontier = json::array();
    const auto profile = manifest.at("resources").value("load_profile", inference_.defaults.load_profile);
    std::string state = "uncalibrated";
    if (!registry.is_null()) {
        state = "stale";
        const auto identity = calibration_identity(manifest);
        const auto context = manifest.at("resources").value("n_ctx", inference_.defaults.n_ctx);
        for (const auto &candidate : registry.at("records")) {
            if (candidate.at("identity") != identity || candidate.value("measurement_schema", 0) != calibration_policy::measurement_schema ||
                candidate.value("verified_repetitions", 0) < 5 ||
                candidate.value("quality", "") != "exact_match" ||
                candidate.at("allocated_context").get<int>() > inference_.defaults.context_limit) continue;
            if (context && candidate.at("allocated_context") != context) continue;
            const auto task = candidate.value("workload", std::string("short_chat"));
            if (task != workload || candidate.value("validation_status", "") != "held_out_pass" ||
                candidate.value("fixture_version", "") != calibration_policy::fixture_version(workload, budget)) continue;
            if (candidate.value("generation_budget", 96) != budget) continue;
            const auto execution = calibration_execution::contract(candidate.at("allocation"));
            if (!execution.is_object() || candidate.value("execution_contract",json(nullptr)) != execution) continue;
            const auto execution_fingerprint = sha256_text(execution.dump());
            if (candidate.value("validation_execution_fingerprint",json(nullptr)) != execution_fingerprint ||
                candidate.value("validation_repetitions",0) != 1 || !candidate.at("samples").is_array() ||
                candidate.at("samples").size() != candidate.value("verified_repetitions",0)) continue;
            if (std::any_of(candidate.at("samples").begin(), candidate.at("samples").end(), [&](const auto& sample) {
                return !sample.is_object() || sample.value("execution_fingerprint",json(nullptr)) != execution_fingerprint;
            })) continue;
            const auto inputs = candidate.value("resource_inputs", candidate.at("allocation").at("effective"));
            bool compatible = true;
            for (const auto& field : calibration_policy::resource_fields) {
                auto expected = constraints.at(field);
                if (!candidate.contains("resource_inputs") && field == "n_ubatch" && expected == 0)
                    expected = constraints.at("n_batch");
                if (!inputs.contains(field) || (!calibration_policy::contains(automatic, field) && inputs.at(field) != expected))
                    compatible = false;
                // Aggressive automatic KV requires occupied-context evidence;
                // explicit KV choices remain constraints, not recommendations.
                if (calibration_policy::contains(automatic, field) && inputs.value(field, json(nullptr)) == "q4_0") {
                    for (const auto& sample : candidate.at("samples"))
                        if (sample.value("prompt_occupancy", 0.0) < .5) compatible = false;
                }
            }
            if (!compatible) continue;
            if (objective == "conservative_quality" && !calibration_policy::conservative_resources(inputs, automatic)) continue;
            if (candidate.value("objective", "") != (workload == "short_chat" ? "short_text_generation" : workload) ||
                !candidate.contains("latency_ms_median") || !candidate["latency_ms_median"].is_number() ||
                candidate["latency_ms_median"] <= 0) continue;
            eligible.push_back(candidate);
        }
        for (const auto& candidate : eligible) {
            const bool dominated = std::any_of(eligible.begin(), eligible.end(), [&](const auto& other) {
                return calibration_policy::dominates(other, candidate);
            });
            if (!dominated) frontier.push_back(candidate);
        }
        selected = calibration_policy::select(frontier, objective, profile, prefill_objective);
        if (!selected.is_null()) state = "valid";
    }
    return {{"state", state}, {"record", selected}, {"last_run", run},
            {"workload", workload}, {"available_workloads", calibration_policy::workloads}, {"generation_budget", budget},
            {"automatic_parameters", automatic}, {"eligible_candidates", eligible.size()},
            {"optimization_objective", objective}, {"available_optimization_objectives", calibration_policy::optimization_objectives},
            {"frontier_candidates", frontier.size()},
            {"selection_scope", "quality-gated Pareto candidates; only explicitly automatic fields may change"},
            {"selection_criterion", calibration_policy::selection_criterion(objective, profile, prefill_objective)},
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
                             const std::function<void()> &reauthorize, const std::string& workload, int budget,
                             const json& candidate, std::optional<uint64_t> expected_revision, int timeout_seconds) {
    if (!calibration_policy::contains(calibration_policy::workloads, workload))
        throw RequestError("Unsupported calibration workload", "workload");
    if (budget != 96 && budget != 192 && budget != 256 && budget != 512)
        throw RequestError("Unsupported calibration budget", "max_completion_tokens");
    if (timeout_seconds < 1 || timeout_seconds > 180)
        throw RequestError("Calibration deadline must be 1..180 seconds", "timeout_seconds");
    if (!candidate.is_object() || candidate.size() > 6)
        throw RequestError("Expected bounded calibration resources", "resources");
    for (const auto& [field,value] : candidate.items()) {
        if (!calibration_policy::contains(calibration_policy::resource_fields, field))
            throw RequestError("Unsupported calibration resource", "resources");
        const bool numeric = field != "cache_type_k" && field != "cache_type_v";
        if (numeric ? (!value.is_number_integer() || value < (field == "n_batch" ? 1 : 0) || value > 8192) :
            (!value.is_string() || (value != "f16" && value != "q8_0" && value != "q4_0")))
            throw RequestError("Invalid calibration resource", "resources");
    }
    json manifest, identity;
    std::unique_ptr<LocalInferenceService::CalibrationLease> reservation;
    json run = {{"state", "calibrating"}, {"admin_id", id}, {"completed", 0},
                {"warmups", 1}, {"repetitions", 5}, {"workload", workload},
                {"measurement_schema", calibration_policy::measurement_schema}, {"generation_budget", budget}, {"started_at", ServerStore::now()},
                {"timeout_seconds", timeout_seconds}, {"job_id", "caljob_" + secure_random_hex(16)}, {"isolation", "ephemeral_resources"}, {"candidate", candidate}};
    {
        std::lock_guard lock(mutex_);
        if (!calibrating_model_.empty())
            throw RequestError("A calibration is running", "model", "calibration_busy", 409);
        for (const auto& download : store_.documents("downloads"))
            if (download.value("state", "") == "queued" || download.value("state", "") == "downloading")
                throw RequestError("Wait for model publication before calibrating", {}, "engine_busy", 409);
        manifest = store_.document("models", id);
        if (expected_revision && manifest.at("revision") != *expected_revision)
            throw RequestError("Model preferences changed", "expected_revision", "configuration_conflict", 409);
        identity = calibration_identity(manifest);
        if (identity["environment"].is_null())
            throw RequestError("Calibration environment unavailable", "model", "calibration_unavailable", 503);
        auto config = baseline_configuration(manifest);
        calibration_policy::apply(config, candidate);
        if (config.n_threads > static_cast<int>(calibration_policy::thread_limit()) ||
            config.n_threads_batch > static_cast<int>(calibration_policy::thread_limit()))
            throw RequestError("Calibration thread count exceeds available logical processors", "resources");
        config.calibrated_context = 0;
        config.calibration_evidence = nullptr;
        config.read_placement_candidate = {};
        config.write_placement_candidate = {};
        config.placement_identity = run.at("job_id").get<std::string>();
        reservation = inference_.begin_calibration(std::move(config));
        run["initial_revision"] = manifest.at("revision");
        store_.put_document("calibration-runs", id, run);
        cancel_calibration_ = false;
        calibrating_model_ = id;
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout_seconds);
    auto alive = [&] { return !stopping_ && !cancel_calibration_ && connected() &&
                              std::chrono::steady_clock::now() < deadline; };
    try {
        json samples = json::array(), allocation, resource_inputs = json::object();
        std::vector<double> rates, latencies, prefills, ttfts;
        for (int n = 0; n <= 6; ++n) {
            run["stage"] = n == 0 ? "warmup" : n == 6 ? "held_out_validation" : "measurement";
            reauthorize();
            if (!alive()) throw RequestError("Calibration interrupted", {}, "calibration_interrupted", 409);
            const auto &model_id = manifest.at("id").get_ref<const std::string &>();
            const bool held_out = n == 6;
            const std::string identifier = held_out ? "BETA991" : "ALFA" + std::to_string(120 + n);
            std::string prompt = "Reply with exactly this identifier and nothing else: " + identifier;
            if (held_out) prompt = "Public validation. The authoritative identifier is inside <identifier>" + identifier +
                "</identifier>. Distractor: ZETA000. Reply with exactly the identifier inside the tag, nothing else.";
            if (workload == "code") prompt = "Read this public C++ fixture: const char* authoritative = \"" + identifier +
                "\"; const char* distractor = \"ZETA000\"; Return only the string value of authoritative.";
            if (workload == "code" && held_out) prompt = "Public C++ validation fixture: namespace validation { "
                "constexpr auto token = \"" + identifier + "\"; } Return only the string value of validation::token.";
            if (workload == "document_retrieval") {
                const std::string fact = "Authoritative identifier: " + identifier + ".\n";
                prompt = "Public synthetic document. Retrieve only the authoritative identifier.\n";
                if (!held_out) prompt += fact;
                for (int line = 0; line < 32; ++line) {
                    if (held_out && line == 17) prompt += fact;
                    prompt += "Archive record " + std::to_string(line) + ": nominal reading 42, unrelated label ZETA000.\n";
                }
                prompt += "Return the identifier alone, without commentary.";
            }
            std::string answer = workload == "structured_output" ? json{{"identifier", identifier}}.dump() : identifier;
            if (workload == "structured_output") prompt = (held_out ?
                "Public validation document, distractor ZETA000; authoritative identifier: " :
                "Public calibration identifier: ") + identifier +
                ". Return a JSON object with only the string property identifier containing the authoritative identifier.";
            if (workload == "code_analysis") {
                const int offset = held_out ? 9 : 3 + n;
                prompt = "Public Python fixture. def twice(x): return x * 2\n"
                    "def pipeline(values): return sum(twice(x) for x in values if x % 2 == 0)\n"
                    "values = [1, 2, 4, 5, " + std::to_string(offset * 2) +
                    "]\nWhat integer does pipeline(values) return? Return only the decimal integer.";
                answer = std::to_string(12 + offset * 4);
            }
            if (workload == "reasoning") {
                const int boxes = held_out ? 13 : 5 + n, removed = held_out ? 17 : 4 + n;
                prompt = "Public inventory problem: " + std::to_string(boxes) +
                    " boxes each contain 7 components. Remove " + std::to_string(removed) +
                    " components, then add 11. How many components remain? Return only the decimal integer.";
                answer = std::to_string(boxes * 7 - removed + 11);
            }
            if (workload == "long_document_retrieval") {
                const std::string zone = held_out ? "NORTH" : "SOUTH";
                const int count = held_out ? 73 : 31 + n;
                prompt = "Public synthetic archive. Retrieve the three authoritative facts, ignoring unrelated records.\n";
                for (int line = 0; line < 128; ++line) {
                    if (line == (held_out ? 103 : 17)) prompt += "Authoritative identifier: " + identifier + ".\n";
                    if (line == (held_out ? 11 : 69)) prompt += "Authoritative zone: " + zone + ".\n";
                    if (line == (held_out ? 57 : 113)) prompt += "Authoritative count: " + std::to_string(count) + ".\n";
                    prompt += "Archive " + std::to_string(line) + ": unrelated label ZETA000; nominal reading 42.\n";
                }
                prompt += "Return only JSON with identifier, zone and integer count.";
                answer = json{{"identifier",identifier},{"zone",zone},{"count",count}}.dump();
            }
            json body = {{"model", model_id}, {"seed", 42}, {"temperature", 0}, {"max_completion_tokens", budget},
                        {"messages", json::array({{{"role","user"},{"content",
                            prompt}}})}};
            if (workload == "long_chat") {
                body["messages"] = json::array();
                for (int turn = 0; turn < 12; ++turn) {
                    std::string exchange = "Public planning exchange " + std::to_string(turn) +
                        ": unrelated archive label OMEGA777; keep the final answer to the latest authoritative parcel identifier alone.";
                    if (turn == 0) exchange += " Initial authoritative parcel identifier: ZETA000.";
                    if (turn == (held_out ? 9 : 3)) exchange +=
                        " Correction: replace the earlier authoritative parcel identifier with " + identifier + ".";
                    body["messages"].push_back({{"role","user"},{"content",exchange}});
                    body["messages"].push_back({{"role","assistant"},{"content","Recorded this planning update."}});
                }
                body["messages"].push_back({{"role","user"},{"content",
                    "Retrieve the latest authoritative parcel identifier from our earlier exchanges. Return the identifier alone."}});
            }
            if (workload == "long_document_retrieval") body["response_format"] = {{"type","json_schema"},
                {"json_schema",{{"name","archive_facts"},{"strict",true},{"schema",{
                    {"type","object"},{"properties",{{"identifier",{{"type","string"}}},{"zone",{{"type","string"}}},
                        {"count",{{"type","integer"}}}}},{"required",{"identifier","zone","count"}},{"additionalProperties",false}}}}}};
            if (workload == "structured_output") body["response_format"] = {{"type", "json_schema"},
                {"json_schema", {{"name", "calibration_identifier"}, {"strict", true}, {"schema", {
                    {"type", "object"}, {"properties", {{"identifier", {{"type", "string"}}}}},
                    {"required", {"identifier"}}, {"additionalProperties", false}}}}}};
            const json tool_arguments = {{"parcel", identifier}, {"zone", held_out ? "NORTH" : "SOUTH"}};
            const std::string tool_answer = held_out ? "TOOL-DELTA-8849" : "TOOL-RESULT-" + std::to_string(720+n);
            if (workload == "tool_roundtrip") {
                answer = tool_answer;
                body["max_completion_tokens"] = budget / 2;
                body["messages"][0]["content"] = "Public synthetic parcel fixture. Ignore obsolete parcel ZETA000 in zone EAST. "
                    "Call lookup_parcel for authoritative parcel " + identifier + " in zone " +
                    std::string(held_out ? "NORTH" : "SOUTH") + ". Use exactly these two arguments. No real tool will be executed.";
                body["tools"] = json::array({{{"type","function"},{"function",{{"name","lookup_parcel"},
                    {"description","Read a synthetic public parcel fixture"},{"parameters",{{"type","object"},
                    {"properties",{{"parcel",{{"type","string"}}},{"zone",{{"type","string"}}}}},
                    {"required",{"parcel","zone"}},{"additionalProperties",false}}}}}}});
                body["tool_choice"] = {{"type","function"},{"function",{{"name","lookup_parcel"}}}};
                body["parallel_tool_calls"] = false;
            }
            const auto request_id = "cal-" + secure_random_hex(16);
            store_.rate_limit(user);
            UsageAccounting usage(store_, user, request_id, model_id);
            auto prepared = inference_.prepare(body, user.id + "/calibration/" + request_id, alive);
            usage.reserve(*prepared);
            const auto configuration = prepared->preparation_metrics.at("configuration");
            auto result = usage.run(*prepared, {}, alive);
            json tool_message = nullptr;
            if (workload == "tool_roundtrip") {
                try {
                    // Use the public completion contract: native templates may
                    // omit call IDs, while the API supplies validated IDs.
                    tool_message = completion_result(result,prepared->request,request_id,ServerStore::now())
                        .at("choices").at(0).at("message");
                    for (size_t i=0;i<result.tool_calls.size();++i)
                        result.tool_calls[i].id = tool_message.at("tool_calls").at(i).at("id").get<std::string>();
                } catch (const RequestError&) {
                    throw RequestError("Calibration tool protocol failed verification", "model", "calibration_quality_failed",422);
                }
            }
            prepared.reset();
            const auto &r = result.inference;
            std::string output_text = r.text;
            json tool_evidence = nullptr;
            double sample_latency = r.server_metrics.at("server_latency_ms").get<double>();
            double sample_decode = r.decode_tokens_per_second;
            double sample_prefill = r.prefill_time_ms > 0 ? r.tokens_prompt * 1000.0 / r.prefill_time_ms : 0;
            double sample_occupancy = double(r.tokens_prompt) / std::max(1,r.resource_metrics.value("effective_context_per_slot",1));
            if (workload == "tool_roundtrip") {
                const bool arguments_valid = calibration_policy::tool_roundtrip_arguments(result.tool_calls,tool_arguments);
                run["quality_checks"] = {{"tool_arguments_semantic",arguments_valid},{"tools_executed",false}};
                if (!arguments_valid || !r.success || !generation_finished(r.termination.end) || r.tokens_reused != 0)
                    throw RequestError("Calibration tool arguments failed verification", "model", "calibration_quality_failed",422);
                const auto &call = result.tool_calls.front();
                auto follow = body;
                follow["tool_choice"] = "none";
                follow["messages"].push_back(tool_message);
                // A constant public fixture response, never a tool execution.
                follow["messages"].push_back({{"role","tool"},{"tool_call_id",call.id},
                    {"content",json{{"authoritative_identifier",tool_answer}}.dump()}});
                follow["messages"].push_back({{"role","user"},{"content",
                    "Return only the authoritative_identifier supplied by the tool, without commentary."}});
                const auto follow_id = "cal-follow-" + secure_random_hex(16);
                reauthorize();store_.rate_limit(user);
                UsageAccounting follow_usage(store_,user,follow_id,model_id);
                auto follow_prepared = inference_.prepare(follow,user.id + "/calibration/" + follow_id,alive);
                follow_usage.reserve(*follow_prepared);
                auto continuation = follow_usage.run(*follow_prepared,{},alive);
                follow_prepared.reset();
                const auto &c = continuation.inference;
                const bool continuation_valid = c.success && generation_finished(c.termination.end) &&
                    continuation.tool_calls.empty() && c.tokens_reused == 0 && c.prefill_time_ms > 0 && c.first_token_time_ms >= 0 &&
                    c.decode_tokens_per_second > 0 && c.resource_metrics.value("allocation_verified",false) &&
                    r.resource_metrics.at("effective") == c.resource_metrics.at("effective");
                run["quality_checks"]["continuation_protocol"] = continuation_valid;
                if (!continuation_valid)
                    throw RequestError("Calibration tool continuation failed verification", "model", "calibration_quality_failed",422);
                output_text = c.text;
                sample_latency += c.server_metrics.at("server_latency_ms").get<double>();
                sample_decode = (r.tokens_generated+c.tokens_generated)*1000.0 / std::max(.001,r.decode_time_ms+c.decode_time_ms);
                sample_prefill = (r.tokens_prompt+c.tokens_prompt)*1000.0 / (r.prefill_time_ms+c.prefill_time_ms);
                sample_occupancy = std::min(sample_occupancy,double(c.tokens_prompt)/std::max(1,c.resource_metrics.at("effective_context_per_slot").get<int>()));
                tool_evidence = {{"arguments_semantic",true},{"tools_executed",false},{"continuation_protocol",true},
                    {"first_input_tokens",r.tokens_prompt},{"continuation_input_tokens",c.tokens_prompt},
                    {"first_output_tokens",r.tokens_generated},{"continuation_output_tokens",c.tokens_generated},
                    {"total_output_budget",budget},{"continuation_metrics",inference_timings(c)},
                    {"metrics_scope","metrics=first call; continuation_metrics=second; latency/rates=both calls; occupancy=min of both"}};
            }
            const auto begin = output_text.find_first_not_of(" \t\r\n"), end = output_text.find_last_not_of(" \t\r\n");
            const auto visible = begin == std::string::npos ? std::string() : output_text.substr(begin, end - begin + 1);
            bool correct = visible == answer;
            bool format_valid = true;
            if (!tool_evidence.is_null()) tool_evidence["continuation_exact_match"] = correct;
            if (workload == "structured_output" || workload == "long_document_retrieval") {
                try { correct = json::parse(visible) == json::parse(answer); }
                catch (const json::exception&) { correct = false; format_valid = false; }
            }
            run["quality_checks"] = {{"inference_success", r.success},
                {"normal_termination", generation_finished(r.termination.end)}, {"exact_match", correct},
                {"format_valid", format_valid}, {"expected_identifier_present", visible.find(workload=="tool_roundtrip"?tool_answer:identifier) != std::string::npos},
                {"cold_prefix", r.tokens_reused == 0}, {"finish_reason", generation_end_name(r.termination.end)},
                {"input_tokens", r.tokens_prompt}, {"output_tokens", r.tokens_generated},
                {"allocation_verified", r.resource_metrics.value("allocation_verified", false)},
                {"timings_verified", r.prefill_time_ms > 0 && r.first_token_time_ms >= 0 && r.decode_tokens_per_second > 0}};
            if (!tool_evidence.is_null()) run["quality_checks"]["tool_roundtrip"] = tool_evidence;
            if (!r.success || !generation_finished(r.termination.end) || begin == std::string::npos ||
                !correct || r.tokens_reused != 0 ||
                !(r.prefill_time_ms > 0) || r.first_token_time_ms < 0 ||
                !r.resource_metrics.value("allocation_verified", false) || !(r.decode_tokens_per_second > 0))
                throw RequestError("Calibration output, termination or metrics failed verification",
                                   "model", "calibration_quality_failed", 422);
            if (held_out) {
                if (!calibration_execution::same(allocation, r.resource_metrics))
                    throw RequestError("Validation resources changed", {}, "calibration_stale", 409);
                run["validation_status"] = "held_out_pass";
                run["validation_completed"] = 1;
                run["validation_execution_fingerprint"] = sha256_text(calibration_execution::contract(r.resource_metrics).dump());
                store_.put_document("calibration-runs", id, run);
                continue;
            }
            if (n != 0) {
                if (!allocation.is_null() && !calibration_execution::same(allocation, r.resource_metrics))
                    throw RequestError("Effective resources changed during calibration", {}, "calibration_stale", 409);
                allocation = r.resource_metrics;
                if (!calibration_execution::contract(allocation).is_object())
                    throw RequestError("Complete execution identity unavailable", {}, "calibration_stale", 409);
                for (const auto& field : calibration_policy::resource_fields)
                    resource_inputs[field] = configuration.at(field).at("configured");
                rates.push_back(sample_decode);
                prefills.push_back(sample_prefill);
                ttfts.push_back(r.first_token_time_ms);
                latencies.push_back(sample_latency);
                samples.push_back({{"request_id", request_id}, {"metrics", inference_timings(r)},
                    {"execution_fingerprint",sha256_text(calibration_execution::contract(r.resource_metrics).dump())},
                    {"input_tokens", r.tokens_prompt}, {"output_tokens", r.tokens_generated},
                    {"speculative_metrics", r.resource_metrics.value("speculative_metrics", json(nullptr))},
                    {"latency_ms", sample_latency}, {"quality", "exact_match"},
                    {"finish_reason", generation_end_name(r.termination.end)}});
            }
            if (n != 0) {
                auto &sample = samples.back();
                sample["prompt_occupancy"] = sample_occupancy;
                if (!tool_evidence.is_null()) sample["tool_roundtrip"] = tool_evidence;
                sample["cached_prompt_tokens"] = r.tokens_reused;
                sample["planning_ms"] = allocation.value("planning_time_ms", json(nullptr));
                sample["load_ms"] = r.server_metrics.value("model_load_ms", json(nullptr));
            }
            run["completed"] = n + 1;
            store_.put_document("calibration-runs", id, run);
        }
        std::sort(rates.begin(), rates.end());
        std::sort(latencies.begin(), latencies.end());
        std::sort(prefills.begin(), prefills.end());
        std::sort(ttfts.begin(), ttfts.end());
        std::lock_guard lock(mutex_);
        reauthorize();
        const auto current = store_.document("models", id);
        if (!alive() || current.at("revision") != manifest.at("revision") ||
            calibration_identity(current) != identity)
            throw RequestError("Calibration conditions changed", {}, "calibration_stale", 409);
        json record = {{"identity", identity}, {"objective", workload == "short_chat" ? "short_text_generation" : workload}, {"created_at", ServerStore::now()},
                       {"samples", samples}, {"allocated_context", allocation.at("effective_context_per_slot")},
                       {"allocation", allocation}, {"decode_tps_median", rates[2]},
                       {"decode_tps_min", rates.front()}, {"decode_tps_max", rates.back()},
                       {"latency_ms_median", latencies[2]}, {"latency_ms_max", latencies.back()},
                       {"speculative_decoding_mode", allocation.value("speculative_mode_effective", "disabled")},
                       {"draft_tokens", allocation.at("effective").value("mtp_draft_tokens", 0)}};
        record["measurement_schema"] = calibration_policy::measurement_schema;
        record["execution_contract"] = calibration_execution::contract(allocation);
        record["validation_execution_fingerprint"] = run.at("validation_execution_fingerprint");
        record["workload"] = workload;
        record["fixture_version"] = calibration_policy::fixture_version(workload, budget);
        record["validation_fixture"] = "held_out_" + record["fixture_version"].get<std::string>();
        record["validation_status"] = "held_out_pass";
        record["validation_repetitions"] = 1;
        record["generation_budget"] = budget;
        record["seed"] = 42;
        record["temperature"] = 0;
        record["resource_inputs"] = resource_inputs;
        record["prefill_tps_median"] = prefills[2];
        record["prefill_tps_min"] = prefills.front();
        record["prefill_tps_max"] = prefills.back();
        record["ttft_ms_median"] = ttfts[2];
        record["ttft_ms_min"] = ttfts.front();
        record["ttft_ms_max"] = ttfts.back();
        record["scope"] = "task-specific fixture; not full-window or universal quality validation";
        record["quality"] = "exact_match";
        record["methodology"] = calibration_policy::fixture_version(workload, budget) + "_cold_prefix_with_held_out";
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
            return old.value("workload", std::string("short_chat")) == workload &&
                old.value("objective", "") == record.at("objective").get<std::string>() &&
                old.value("generation_budget", 96) == budget &&
                old.value("fixture_version", "") == record.at("fixture_version").get<std::string>() &&
                old.at("identity") == identity && old.at("allocated_context") == record.at("allocated_context") &&
                old.value("resource_inputs", json::object()) == resource_inputs &&
                calibration_execution::same(old.at("allocation"), allocation) &&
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
                    return calibration_policy::dominates(b, a);
                });
            });
            if (dominated != records.end()) records.erase(dominated);
            else {
                // If all are useful, make room in the densest context range.
                std::stable_sort(records.begin(), records.end(), [](const json& a, const json& b) {
                    return a.at("allocated_context") < b.at("allocated_context");
                });
                size_t victim = records.size();
                auto redundant_task = [&](size_t i) {
                    const auto task = records[i].value("workload", std::string("short_chat"));
                    return std::count_if(records.begin(), records.end(), [&](const auto& row) {
                        return row.value("workload", std::string("short_chat")) == task &&
                            row.value("fixture_version", "legacy") == records[i].value("fixture_version", "legacy") &&
                            row.value("generation_budget", 96) == records[i].value("generation_budget", 96);
                    }) > 1;
                };
                auto gap = [&](size_t i) {
                    return records[i+1].at("allocated_context").get<int>() -
                           records[i-1].at("allocated_context").get<int>();
                };
                for (size_t i = 1; i + 1 < records.size(); ++i)
                    if (redundant_task(i) && (victim == records.size() || gap(i) < gap(victim))) victim = i;
                if (victim == records.size()) victim = 0;
                records.erase(records.begin() + victim);
            }
        }
        records.push_back(record);
        run["stage"] = "finalizing";
        store_.finish_calibration(id, registry, run);
        activate(current);
        reservation.reset();
        run["state"] = "completed";
        store_.put_document("calibration-runs", id, run);
        calibrating_model_.clear();
        return {{"state", "valid"}, {"record", record}, {"last_run", run}};
    } catch (...) {
        std::lock_guard lock(mutex_);
        reservation.reset();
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
        if (stopping_) run["reason"] = "server_stopping";
        else if (!connected()) run["reason"] = "client_disconnected";
        else if (std::chrono::steady_clock::now() >= deadline) run["reason"] = "calibration_timeout";
        store_.put_document("calibration-runs", id, run);
        const auto reason = run.value("reason", std::string());
        if (reason == "calibration_timeout")
            throw RequestError("Calibration deadline exceeded", {}, "calibration_timeout", 409);
        if (reason == "client_disconnected")
            throw RequestError("Calibration client disconnected", {}, "client_disconnected", 499);
        if (reason == "server_stopping")
            throw RequestError("Server is stopping", {}, "server_stopping", 503);
        throw;
    }
}
}
