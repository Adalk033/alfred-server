// Unit checks do not need weights; optional GGUF exercises real allocation.
#include "alfred/llm_engine.h"
#include <cstdlib>
#include <iostream>
#include "planner_trace.h"
#include "ggml-backend.h"
using namespace alfred;
namespace alfred::detail {
uint64_t placement_retry_bytes(uint64_t, bool);
std::optional<uint32_t> bounded_fit_context_search(uint32_t minimum, uint32_t maximum,
    size_t budget, const std::function<bool(uint32_t)>& fits);
}
static void require(bool value, const char* message) {
    if (!value) { std::cerr << message << std::endl; std::exit(1); }
}
int main(int argc, char** argv) {
    PlannerTrace trace;
    const bool tracing = argc > 11 && std::string(argv[11]) == "trace";
    if (tracing) {
#ifdef _WIN32
        _putenv_s("GGML_SCHED_DEBUG", "2");
#else
        setenv("GGML_SCHED_DEBUG", "2", 1);
#endif
        llama_log_set(PlannerTrace::log, &trace);
    }
    {
        constexpr uint64_t mib = 1024 * 1024;
        require(detail::placement_retry_bytes(0, true) == 0, "No retry on fit");
        require(detail::placement_retry_bytes(mib + 1, false) == 2*mib, "Round deficit up");
        require(detail::placement_retry_bytes(102399616, true) == 226*mib, "Last Inkling retry");
        bool rejected = false;
        try { detail::placement_retry_bytes(UINT64_MAX, true); }
        catch (const std::overflow_error&) { rejected = true; }
        require(rejected, "Reject wrapping margin");
        std::vector<uint32_t> tried;
        auto found = detail::bounded_fit_context_search(4096, 262144, 12, [&](uint32_t context) {
            tried.push_back(context); return context <= 50000;
        });
        require(found == 49920 && tried.size() <= 12, "Bounded search missed the largest aligned feasible context");
        require(tried.front() == 262144 && tried[1] == 4096, "Search did not bracket native and minimum");
        for (const auto context : tried) require(context % 256 == 0, "Unaligned context candidate");
        tried.clear();
        found = detail::bounded_fit_context_search(4097, 10000, 12, [&](uint32_t context) {
            tried.push_back(context); return context <= 6000;
        });
        require(found == 5888 && tried.size() <= 12, "Search violated non-aligned minimum or maximum");
        tried.clear();
        found = detail::bounded_fit_context_search(4096, 262144, 12, [&](uint32_t context) {
            tried.push_back(context); return true;
        });
        require(found == 262144 && tried.size() == 1, "Native fit triggered unnecessary probing");
        tried.clear();
        found = detail::bounded_fit_context_search(4096, 262144, 12, [&](uint32_t context) {
            tried.push_back(context); return false;
        });
        require(!found && tried.size() == 2, "No-fit search fabricated a context or retried without a bound");
        tried.clear();
        found = detail::bounded_fit_context_search(4096, 2147483647u, 3, [&](uint32_t context) {
            tried.push_back(context); return context <= 100000;
        });
        require(found == 4096 && tried.size() == 3, "Budget exhaustion must preserve the checked feasible candidate");
        require(!detail::bounded_fit_context_search(4096, 2048, 12, [](uint32_t) { return true; }),
                "Search crossed its minimum constraint");
        require(!detail::bounded_fit_context_search(4096, 262144, 0, [](uint32_t) { return true; }),
                "Zero-budget search evaluated a candidate");
    }
    auto capabilities = engine_capabilities();
    require(capabilities["devices"].is_array() && !capabilities["devices"].empty(), "No actual backend devices");
    require(capabilities["parallel_slots"] == 1, "Unsupported concurrency advertised");
    require(capabilities["flash_attention"]["available"].is_null(), "Model-independent Flash Attention claim");
    LLMConfig config;
    config.n_gpu_layers = 0;
    config.n_ctx = 0;
    auto manual = plan_model_resources(config);
    require(manual["status"] == "error" && manual["allocated_context_length"].is_null(), "Manual auto context accepted");
    config.n_ctx = 512;
    config.cache_type_v = "q8_0";
    config.flash_attn = 0;
    auto incompatible = plan_model_resources(config);
    require(incompatible["status"] == "error" && !incompatible["allocation_verified"].get<bool>(), "Invalid cache accepted");
    config.cache_type_v = "invented";
    require(plan_model_resources(config)["status"] == "error", "Unknown cache silently became f16");
    config.cache_type_v = "f16";
    config.load_profile = "invented";
    require(plan_model_resources(config)["status"] == "error", "Unknown profile accepted");
    config.load_profile = "manual";
    config.model_path = "missing-resource-planner-fixture.gguf";
    auto missing = plan_model_resources(config);
    require(missing["status"] == "error" && missing["allocated_context_length"].is_null(), "Missing model allocation fabricated");
    if (argc > 1) {
        config.model_path = argv[1];
        config.n_ctx = 4096;
        config.n_batch = 512;
        config.n_ubatch = 256;
        config.flash_attn = -1;
        config.n_gpu_layers = argc > 2 && std::string(argv[2]) == "cuda" ? 99 : 0;
        if (argc > 3) {
            config.mtp_draft_tokens = std::stoi(argv[3]);
            config.n_gpu_layers = argc > 4 ? std::stoi(argv[4]) : -1;
            config.load_profile = config.n_gpu_layers < 0 ? "auto" : "manual";
            if (argc > 5) {
                // Preserve the MiB CLI and allow exact replay of a recorded driver snapshot.
                const std::string amount = argv[5];
                const bool bytes = !amount.empty() && amount.back() == 'B';
                const auto available = std::stoull(amount) * (bytes ? 1ULL : 1048576ULL);
                if (argc > 6) config.n_ctx = std::stoi(argv[6]);
                if (argc > 7) config.cache_type_k = config.cache_type_v = argv[7];
                if (argc > 8) config.n_ubatch = std::stoi(argv[8]);
                if (argc > 9) config.flash_attn = std::stoi(argv[9]);
                if (argc > 10) config.compact_swa = std::stoi(argv[10]) != 0;
                config.device_free_bytes = [available] { return available; };
            }
        }
        auto plan = plan_model_resources(config);
        if (tracing) plan["graph_trace"] = trace.report(config.model_path);
        std::cout << plan.dump() << std::endl;
        require(plan["status"] == "estimated_fit", "Real model does not fit");
        require(plan["native_context_length"].get<int>() > 0, "Native context missing");
        require(plan["allocated_context_length"].is_null(), "Estimate presented as allocation");
        require(plan["tensor_placement_overrides"].is_array(), "Partial offload is not observable");
        if (argc > 3) {
            if (config.mtp_draft_tokens)
                require(plan.contains("estimated_draft_increment"), "Missing MTP memory estimate");
            return 0;
        }
        config.load_profile = "auto";
        if (config.n_gpu_layers != 0) config.device_free_bytes = []() -> std::optional<uint64_t> {
            for (size_t i = 0; i < ggml_backend_dev_count(); ++i) {
                auto device = ggml_backend_dev_get(i);
                if (ggml_backend_dev_type(device) != GGML_BACKEND_DEVICE_TYPE_GPU) continue;
                size_t free = 0, total = 0;
                ggml_backend_dev_memory(device, &free, &total);
                return free;
            }
            return {};
        };
        auto initial = plan_model_resources(config);
        auto repeated = plan_model_resources(config);
        std::cout << json{{"placement_replay_comparison", {{"fresh", initial}, {"repeated", repeated}}}}.dump() << std::endl;
        require(repeated["status"] == "estimated_fit", "Repeated placement did not fit");
        if (repeated["placement_cache"]["hit"] == true) require(repeated["planning_metrics"]["fit_calls"] == 0 &&
                repeated["planning_metrics"]["measure_calls"] == 1, "Replay reran the fitter or skipped measurement");
        require(initial["effective"] == repeated["effective"] &&
                initial["tensor_placement_overrides"] == repeated["tensor_placement_overrides"],
                "Replay changed explicit controls or placement");
        config.n_ubatch = 64;
        auto changed = plan_model_resources(config);
        require(changed["placement_cache"]["hit"] == false, "Changed microbatch reused an incompatible plan");
        config.n_ubatch = 256;
        if (config.n_gpu_layers != 0) {
            uint64_t required = config.fit_margin_bytes;
            for (const auto& row : repeated["estimated_memory"])
                if (row["kind"] == "device") required += row["model_bytes"].get<uint64_t>() +
                    row["context_bytes"].get<uint64_t>() + row["compute_bytes"].get<uint64_t>();
            // A tiny driver-snapshot change inside one identity bucket must
            // still pass the admission gate. No physical pressure is applied.
            if ((required - 1) / (64 * 1048576ULL) == (required + 1) / (64 * 1048576ULL)) {
                auto original = config.device_free_bytes;
                auto available = required + 1;
                config.device_free_bytes = [&available] { return available; };
                auto boundary = plan_model_resources(config);
                require(boundary["status"] == "estimated_fit", "Boundary candidate did not fit");
                available = required - 1;
                auto rejected = plan_model_resources(config);
                require(rejected["status"] == "does_not_fit" &&
                    rejected["placement_cache"]["hit"] == false, "Cached candidate bypassed current memory admission");
                config.device_free_bytes = original;
            }
        }
        LLMEngine engine;
        require(engine.load_model(config), engine.last_error().c_str());
        auto allocated = engine.resource_plan();
        require(allocated["allocation_verified"] == true && allocated["allocated_context_length"] == engine.context_length(), "Actual allocation missing");
        require(allocated["allocated_memory"].is_array(), "Actual buffer breakdown missing");
        // External memory changes can invalidate a bucket between calls. A
        // fresh fit is correct; actual cache hits are required by the repeated
        // load integration bank, not by every individual load.
        if (allocated["placement_cache"]["hit"] == true)
            require(allocated["planning_metrics"]["fit_calls"] == 0 &&
                    allocated["planning_metrics"]["measure_calls"] == 1, "Cached load skipped revalidation");
        std::cout << allocated.dump() << std::endl;
        engine.unload_model();
        require(engine.resource_plan()["allocated_context_length"].is_null() && !engine.resource_plan()["allocation_verified"].get<bool>(), "Stale allocation after unload");
    }
}
