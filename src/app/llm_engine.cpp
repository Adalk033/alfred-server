// ============================================================================
// llm_engine.cpp - Motor de inferencia LLM via llama.cpp
// ============================================================================
// Carga modelos GGUF directamente - NO usa Ollama.
// Soporta CUDA nativo via ggml backend.
// ============================================================================
#include "alfred/llm_engine.h"
#include "alfred/logger.h"
#include "alfred/inference_trace.h"
#include "alfred/calibration_execution.h"
#include "alfred/calibration_policy.h"

#include "llama.h"
#include "chat.h"
#include "sampling.h"
#include "mtp_session.h"
#include "fit.h"
#include "build-info.h"
#include "ggml-backend.h"

#include <chrono>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <thread>
#include <filesystem>
#include <mutex>
#include <limits>
#include <stdexcept>
#include <deque>
#include <cstdlib>
#include <cmath>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__linux__)
#include <sys/sysinfo.h>
#endif

namespace alfred {

namespace detail {
// common_fit moves whole tensors. On the last attempt leave room for
// discrete expert placement and driver fluctuations seen across probes.
// This affects the search only. The final admission check stays unchanged.
uint64_t placement_retry_bytes(uint64_t deficit, bool last) {
    constexpr uint64_t mib = 1024 * 1024;
    if (!deficit) return 0;
    const uint64_t units = (deficit - 1) / mib + 1;
    const auto extra = last ? 128u : 0u;
    if (units > UINT64_MAX / mib - extra) throw std::overflow_error("GPU budget overflow");
    return (units + extra) * mib;
}

// Returns the largest checked feasible context, not an unmeasured estimate.
// The callback may change offload placement for each candidate. The predicate
// is expected to become feasible as context shrinks; a bounded search never
// claims that untested placements are globally optimal.
std::optional<uint32_t> bounded_fit_context_search(uint32_t minimum, uint32_t maximum,
        size_t budget, const std::function<bool(uint32_t)>& fits) {
    constexpr uint64_t alignment = 256;
    uint64_t low = (static_cast<uint64_t>(minimum) + alignment - 1) / alignment;
    uint64_t high = static_cast<uint64_t>(maximum) / alignment;
    if (low > high || budget == 0) return {};
    if (fits(static_cast<uint32_t>(high * alignment))) return static_cast<uint32_t>(high * alignment);
    if (--budget == 0 || low == high) return {};
    if (!fits(static_cast<uint32_t>(low * alignment))) return {};
    --budget;
    while (high - low > 1 && budget > 0) {
        const uint64_t mid = low + (high - low) / 2;
        if (fits(static_cast<uint32_t>(mid * alignment))) low = mid;
        else high = mid;
        --budget;
    }
    return static_cast<uint32_t>(low * alignment);
}
} // namespace detail

namespace {
// common_fit_* temporarily replaces llama.cpp's global logger. Serialize its
// use with loading and decoding in all Alfred engine instances.
std::recursive_mutex planning_mutex;
void initialize_backend() {
    static std::once_flag once;
    std::call_once(once, [] { llama_backend_init(); });
}
std::optional<uint64_t> available_system_memory() {
#ifdef _WIN32
    MEMORYSTATUSEX state{};
    state.dwLength = sizeof(state);
    if (GlobalMemoryStatusEx(&state)) return state.ullAvailPhys;
#elif defined(__linux__)
    struct sysinfo state{};
    if (sysinfo(&state) == 0)
        return static_cast<uint64_t>(state.freeram) * state.mem_unit;
#endif
    return {};
}
json memory_rows(const std::vector<common_memory_breakdown_row>& rows) {
    json result = json::array();
    for (const auto& row : rows) {
        const bool device = row.kind == common_memory_breakdown_row::DEVICE;
        result.push_back({{"kind", device ? "device" : row.kind == common_memory_breakdown_row::HOST ? "host" : "buffer_type"},
                          {"name", row.name}, {"model_bytes", row.model},
                          {"context_bytes", row.context}, {"compute_bytes", row.compute},
                          {"total_bytes", device && row.total > 0 ? json(row.total) : json(nullptr)},
                          {"free_bytes", device && row.total > 0 ? json(row.free) : json(nullptr)}});
    }
    return result;
}
} // namespace

static ggml_type parse_cache_type(const std::string& s) {
    if (s == "q8_0") return GGML_TYPE_Q8_0;
    if (s == "q4_0") return GGML_TYPE_Q4_0;
    if (s == "q5_0") return GGML_TYPE_Q5_0;
    if (s == "q5_1") return GGML_TYPE_Q5_1;
    if (s == "q4_1") return GGML_TYPE_Q4_1;
    if (s == "f16") return GGML_TYPE_F16;
    throw std::invalid_argument("Unsupported KV cache type: " + s);
}

static llama_flash_attn_type to_flash_attn(int v) {
    if (v == 0) return LLAMA_FLASH_ATTN_TYPE_DISABLED;
    if (v == 1) return LLAMA_FLASH_ATTN_TYPE_ENABLED;
    return LLAMA_FLASH_ATTN_TYPE_AUTO;
}

namespace {
struct PlannedLoad {
    llama_model_params model = llama_model_default_params();
    llama_context_params context = llama_context_default_params();
    std::vector<float> split = std::vector<float>(llama_max_devices(), 0.0f);
    std::vector<llama_model_tensor_buft_override> overrides =
        std::vector<llama_model_tensor_buft_override>(llama_max_tensor_buft_overrides());
    json report;
    // Own replayed patterns independently of the cache entry's lifetime.
    std::shared_ptr<std::vector<std::string>> replay_patterns;
};
struct PlacementSeed {
    int layers;
    int context;
    std::vector<float> split;
    std::vector<std::pair<std::string, ggml_backend_buffer_type_t>> overrides;
};
struct PlacementCacheEntry {
    std::string identity;
    PlacementSeed seed;
    std::chrono::steady_clock::time_point saved;
    int64_t created;
    std::optional<uint64_t> device_free;
    uint64_t ram_free;
};
// Runtime handles stay process-local; registry persistence uses metadata only.
// planning_mutex covers lookup, measurement, eviction and actual loading.
std::deque<PlacementCacheEntry> placement_cache;
std::string placement_identity(const LLMConfig& c, std::optional<uint64_t> free) {
    if (!c.placement_cache_enabled || c.n_ctx < 0 || c.load_profile == "manual" || c.mtp_draft_tokens ||
        (c.n_gpu_layers != 0 && !free)) return {};
    try {
        const auto path = std::filesystem::canonical(c.model_path);
        std::vector<std::string> files;
        // Include all sibling GGUF parts. This is a short-lived stat identity,
        // not a replacement for registration's weight integrity validation.
        for (const auto& file : std::filesystem::directory_iterator(path.parent_path())) {
            if (file.path().extension() != ".gguf" || !file.is_regular_file()) continue;
            files.push_back(file.path().filename().string() + ":" + std::to_string(file.file_size()) + ":" +
                std::to_string(file.last_write_time().time_since_epoch().count()));
        }
        std::sort(files.begin(), files.end());
        const auto ram = available_system_memory();
        if (!ram) return {};
        json key = {path.string(), files, c.n_ctx, c.n_gpu_layers, c.configured_gpu_layers,
            c.calibrated_context, c.load_profile, c.fit_margin_bytes, c.fit_min_context, c.context_limit,
            c.compact_swa, c.prefix_checkpoint_mib, c.n_batch, c.n_ubatch, c.n_threads, c.n_threads_batch,
            c.flash_attn, c.offload_kqv, c.op_offload, c.use_mmap, c.use_mlock, c.cache_type_k, c.cache_type_v,
            c.placement_identity, c.calibration_evidence, 2};
        for (const auto* name : {"GGML_OP_OFFLOAD_MIN_BATCH", "GGML_CUDA_CUBLAS_COMPUTE_TYPE"}) {
            const auto* value = std::getenv(name);
            key.push_back(value ? json(value) : json(nullptr));
        }
        return key.dump(); // Internal only; never exposed in reports/logs.
    } catch (const std::filesystem::filesystem_error&) { return {}; }
}
int64_t placement_now() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}
json encode_placement(const PlacementCacheEntry& entry) {
    json overrides = json::array();
    for (const auto& [pattern, buffer] : entry.seed.overrides)
        overrides.push_back({{"pattern", pattern}, {"buffer", ggml_backend_buft_name(buffer)}});
    return {{"schema_version", 2}, {"identity", entry.identity}, {"created", entry.created}, {"context", entry.seed.context},
        {"layers", entry.seed.layers}, {"split", entry.seed.split}, {"overrides", overrides},
        {"device_free", entry.device_free ? json(*entry.device_free) : json(nullptr)},
        {"ram_free", entry.ram_free}, {"quality", "unvalidated_candidate"}};
}
PlacementCacheEntry decode_placement(const json& value, const std::string& identity, const LLMConfig& config) {
    if (!value.is_object() || value.dump().size() > 131072 || value.at("schema_version") != 2 || value.at("identity") != identity)
        throw std::runtime_error("candidate_schema");
    const auto age = placement_now() - value.at("created").get<int64_t>();
    const int context = value.at("context").get<int>(), layers = value.at("layers").get<int>();
    if (age < 0 || age >= 900 || context < 1 || context > config.context_limit ||
        (config.n_ctx && context < config.n_ctx) || (!config.n_ctx && context < config.fit_min_context) ||
        layers < -2 || layers > 4096 || (config.n_gpu_layers > 0 && config.n_gpu_layers != layers) ||
        (config.n_gpu_layers == 0 && layers != 0) || (config.n_gpu_layers == -1 && layers == 0))
        throw std::runtime_error("candidate_policy");
    const auto& split_value = value.at("split");
    if (!split_value.is_array() || split_value.size() != size_t(llama_max_devices()))
        throw std::runtime_error("candidate_split");
    auto split = split_value.get<std::vector<float>>();
    for (float weight : split) if (!std::isfinite(weight) || weight < 0 || weight > 4096)
        throw std::runtime_error("candidate_split");
    PlacementSeed seed{layers, context, std::move(split), {}};
    const auto& overrides = value.at("overrides");
    if (!overrides.is_array() || overrides.size() >= size_t(llama_max_tensor_buft_overrides()))
        throw std::runtime_error("candidate_overrides");
    for (const auto& row : overrides) {
        auto pattern = row.at("pattern").get<std::string>();
        const auto name = row.at("buffer").get<std::string>();
        if (pattern.empty() || pattern.size() > 512 || pattern.find('\0') != std::string::npos)
            throw std::runtime_error("candidate_pattern");
        ggml_backend_buffer_type_t found = nullptr;
        // Resolve named default types in this process. Never deserialize handles.
        for (size_t i = 0; i < ggml_backend_dev_count(); ++i) {
            auto type = ggml_backend_dev_buffer_type(ggml_backend_dev_get(i));
            if (name == ggml_backend_buft_name(type)) found = type;
        }
        if (!found) throw std::runtime_error("candidate_buffer");
        seed.overrides.emplace_back(std::move(pattern), found);
    }
    std::optional<uint64_t> free;
    if (!value.at("device_free").is_null()) free = value.at("device_free").get<uint64_t>();
    return {identity, std::move(seed), std::chrono::steady_clock::now(), value.at("created").get<int64_t>(),
            free, value.at("ram_free").get<uint64_t>()};
}
struct PlacementAllocationGuard {
    const LLMConfig& config;
    bool allocated = false;
    ~PlacementAllocationGuard() {
        if (allocated) return;
        try {
            const auto key = placement_identity(config, config.device_free_bytes ? config.device_free_bytes() : std::nullopt);
            placement_cache.erase(std::remove_if(placement_cache.begin(), placement_cache.end(),
                [&](const auto& entry) { return entry.identity == key; }), placement_cache.end());
            if (config.write_placement_candidate) config.write_placement_candidate(nullptr);
        } catch (...) { /* Failed loads must not throw from cleanup. */ }
    }
};
// Serialized by planning_mutex. Count all probes, including retries.
struct FitTiming {
    double fit_ms = 0, measure_ms = 0;
    int fits = 0, measurements = 0;
};
thread_local FitTiming fit_timing;
struct FitTimer {
    double &elapsed;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    ~FitTimer() { elapsed += std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count(); }
};
PlannedLoad measure_placement(const LLMConfig& config, uint64_t placement_adjustment, std::optional<uint64_t> observed,
        const PlacementSeed* seed = nullptr) {
    initialize_backend();
    PlannedLoad plan;
    auto& m = plan.model;
    auto& c = plan.context;
    if (config.load_profile != "manual" && config.load_profile != "auto" &&
        config.load_profile != "performance" && config.load_profile != "long_context")
        throw std::invalid_argument("Unknown load_profile");
    const bool automatic = config.load_profile != "manual";
    if (config.n_ctx < 0 || config.n_gpu_layers < -1 || config.n_batch < 1 || config.n_ubatch < 0 ||
        config.fit_min_context < 512 || config.fit_min_context > 1048576 || config.n_ctx > config.context_limit ||
        config.flash_attn < -1 || config.flash_attn > 1)
        throw std::invalid_argument("Invalid context, batch, GPU layers or fitting limits");
    if (!automatic && (config.n_ctx == 0 || config.n_gpu_layers < 0))
        throw std::invalid_argument("Auto context/GPU layers require an automatic load_profile");
    if (config.n_gpu_layers != 0 && !llama_supports_gpu_offload())
        throw std::invalid_argument("GPU offload requested but unavailable; select CPU explicitly");
    if (config.use_mlock && !llama_supports_mlock())
        throw std::invalid_argument("mlock is unavailable in this runtime");
    m.n_gpu_layers = config.n_gpu_layers;
    // Performance permits context fitting but requires full GPU placement when
    // GPU layers were left auto. Long Context can trade GPU layers for native
    // context. Positive manual values remain constraints in every profile.
    if (config.load_profile == "performance" && m.n_gpu_layers == -1) m.n_gpu_layers = -2;
    m.load_mode = config.use_mmap
        ? (config.use_mlock ? LLAMA_LOAD_MODE_MMAP_MLOCK : LLAMA_LOAD_MODE_MMAP)
        : (config.use_mlock ? LLAMA_LOAD_MODE_MLOCK : LLAMA_LOAD_MODE_NONE);
    c.swa_full = !config.compact_swa;
    c.n_ctx = static_cast<uint32_t>(config.n_ctx);
    c.n_batch = static_cast<uint32_t>(config.n_batch);
    c.n_ubatch = static_cast<uint32_t>(config.n_ubatch > 0 ? config.n_ubatch : config.n_batch);
    c.n_threads = config.n_threads > 0 ? config.n_threads :
        std::max(1, static_cast<int>(std::thread::hardware_concurrency()) / 2);
    c.n_threads_batch = config.n_threads_batch > 0 ? config.n_threads_batch : c.n_threads;
    c.flash_attn_type = to_flash_attn(config.flash_attn);
    c.offload_kqv = config.offload_kqv;
    c.op_offload = config.op_offload;
    c.type_k = parse_cache_type(config.cache_type_k);
    c.type_v = parse_cache_type(config.cache_type_v);
    if (config.mtp_draft_tokens) {
        if (config.mtp_draft_tokens < 1 || config.mtp_draft_tokens > 4 ||
            std::min(c.n_batch, c.n_ubatch) < static_cast<unsigned>(config.mtp_draft_tokens + 2))
            throw std::invalid_argument("MTP needs 1..4 drafts and batch and microbatch >= depth + 2");
        m.load_mtp = true;
        // Match llama-common's bounded recurrent rollback window. The runtime
        // clamps this to zero for models with ordinary partial KV removal.
        c.n_rs_seq = config.mtp_draft_tokens;
        c.n_outputs_max = c.n_outputs_max_per_seq = config.mtp_draft_tokens + 1;
    }
    if (config.flash_attn == 0 && ggml_is_quantized(c.type_v))
        throw std::invalid_argument("Quantized V cache requires Flash Attention; use auto/on or f16 V cache");
    const std::vector<std::string> paths{config.model_path};
    plan.report = {{"schema_version", 1}, {"profile", config.load_profile},
                   {"method", "llama.cpp common_fit no_alloc graph"},
                   {"status", "estimating"}, {"allocated_context_length", nullptr},
                   {"effective_context_per_slot", nullptr}, {"used_context_tokens", nullptr},
                   {"available_context_tokens", nullptr}, {"parallel_slots", 1},
                   {"requested_context_length", config.n_ctx},
                   {"gpu_layers_requested", config.n_gpu_layers},
                   {"reserve_bytes_per_device", config.fit_margin_bytes},
                   {"allocation_verified", false}, {"changes", json::array()}};
    if (seed) {
        m.n_gpu_layers = seed->layers;
        plan.split = seed->split;
        m.tensor_split = plan.split.data();
        plan.replay_patterns = std::make_shared<std::vector<std::string>>();
        for (const auto& item : seed->overrides) plan.replay_patterns->push_back(item.first);
        for (size_t i = 0; i < seed->overrides.size(); ++i)
            plan.overrides[i] = {(*plan.replay_patterns)[i].c_str(), seed->overrides[i].second};
        m.tensor_buft_overrides = plan.overrides.data();
    } else if (automatic) {
        std::vector<size_t> margins(llama_max_devices(), static_cast<size_t>(config.fit_margin_bytes + placement_adjustment));
        const uint32_t minimum = config.load_profile == "long_context" && config.n_ctx == 0
            ? std::numeric_limits<uint32_t>::max() : static_cast<uint32_t>(config.fit_min_context);
        auto draft = c;
        draft.ctx_type = LLAMA_CONTEXT_TYPE_MTP;
        draft.n_rs_seq = 0;
        common_fit_extra_model extra{paths, &m, &draft, true};
        ++fit_timing.fits;
        FitTimer timer{fit_timing.fit_ms};
        const auto fit = common_fit_params(paths, &m, &c, plan.split.data(), plan.overrides.data(),
                                           margins.data(), minimum, config.mtp_draft_tokens ? &extra : nullptr,
                                           GGML_LOG_LEVEL_ERROR);
        if (fit != COMMON_PARAMS_FIT_STATUS_SUCCESS)
            throw std::runtime_error("Automatic memory fitting failed; try a smaller context, partial offload or explicit CPU");
        if (config.n_gpu_layers == -1 && m.n_gpu_layers == 0)
            throw std::runtime_error("Automatic plan would use CPU only; choose CPU explicitly or reduce context");
    }
    uint32_t native = 0, estimated = 0;
    auto rows = [&] {
        ++fit_timing.measurements;
        FitTimer timer{fit_timing.measure_ms};
        return common_fit_measure(paths, &m, &c, &native, &estimated, GGML_LOG_LEVEL_ERROR);
    }();
    if (config.mtp_draft_tokens) {
        // common_fit_params accounts for the draft during automatic placement.
        // Recheck both contexts in the independent final gate, including Manual.
        auto draft = c;
        draft.ctx_type = LLAMA_CONTEXT_TYPE_MTP;
        draft.n_ctx = estimated;
        draft.n_rs_seq = 0;
        auto extra = common_fit_measure(paths, &m, &draft, nullptr, nullptr, GGML_LOG_LEVEL_ERROR);
        for (auto& row : extra) {
            row.model = 0; // Shared weights, separate graph and KV allocations.
            auto match = std::find_if(rows.begin(), rows.end(), [&](const auto& primary) {
                return primary.kind == row.kind && primary.name == row.name;
            });
            if (match == rows.end()) rows.push_back(row);
            else {
                match->context += row.context;
                match->compute += row.compute;
            }
        }
        plan.report["estimated_draft_increment"] = memory_rows(extra);
    }
    if (estimated > static_cast<uint32_t>(config.context_limit)) {
        if (config.n_ctx != 0) throw std::runtime_error("Rounded context exceeds server policy");
        auto bounded = config;
        bounded.n_ctx = config.context_limit;
        auto limited = measure_placement(bounded, placement_adjustment, observed);
        limited.report["requested_context_length"] = 0;
        limited.report["changes"].push_back({{"parameter","n_ctx"},{"requested",0},
            {"effective",bounded.n_ctx},{"source","server"},{"reason","Administrative context ceiling"}});
        return limited;
    }
    plan.report["swa_full"] = c.swa_full;
    plan.report["native_context_length"] = native;
    plan.report["estimated_fit_context_length"] = estimated;
    plan.report["estimated_memory"] = memory_rows(rows);
    plan.report["tensor_split"] = plan.split;
    plan.report["mtp_draft_tokens_requested"] = config.mtp_draft_tokens;
    plan.report["speculative_mode_requested"] = config.mtp_draft_tokens ? "mtp" : "disabled";
    plan.report["flash_attention_active"] = nullptr;
    plan.report["flash_attention_observability"] = "The public llama.cpp context API has no active-state getter; engine input is recorded in effective.flash_attn";
    plan.report["effective"] = {{"n_ctx", estimated}, {"n_gpu_layers", m.n_gpu_layers},
        {"n_batch", c.n_batch}, {"n_ubatch", c.n_ubatch}, {"n_threads", c.n_threads},
        {"n_threads_batch", c.n_threads_batch}, {"cache_type_k", config.cache_type_k},
        {"cache_type_v", config.cache_type_v}, {"flash_attn", config.flash_attn},
        {"offload_kqv", config.offload_kqv}, {"op_offload", config.op_offload}, {"use_mmap", config.use_mmap}, {"use_mlock", config.use_mlock}};
    // A layer count alone hides partial MoE offload. These are runtime-generated
    // tensor patterns, never request text, filenames or conversation state.
    plan.report["tensor_placement_overrides"] = json::array();
    for (const auto &override : plan.overrides) {
        if (!override.pattern) break;
        plan.report["tensor_placement_overrides"].push_back({{"pattern", override.pattern},
            {"buffer", override.buft ? json(ggml_backend_buft_name(override.buft)) : json(nullptr)}});
    }
    if (config.n_ctx == 0)
        plan.report["changes"].push_back({{"parameter", "n_ctx"}, {"requested", 0},
            {"effective", estimated}, {"source", "llama.cpp fit"}, {"reason", "auto context bounded by native metadata and device memory"}});
    if (m.n_gpu_layers != config.n_gpu_layers)
        plan.report["changes"].push_back({{"parameter", "n_gpu_layers"}, {"requested", config.n_gpu_layers},
            {"effective", m.n_gpu_layers}, {"source", "llama.cpp fit"}, {"reason", "profile placement and free device memory"}});
    plan.report["observed_device_free_bytes"] = observed ? json(*observed) : json(nullptr);
    uint64_t host = 0, device_shortfall = 0;
    bool fits = true;
    for (const auto& row : rows) {
        const uint64_t bytes = static_cast<uint64_t>(row.model) + row.context + row.compute;
        if (row.kind == common_memory_breakdown_row::DEVICE) {
            if (row.total > 0 && row.free >= 0) {
                const auto graph_free = static_cast<uint64_t>(row.free);
                const auto free = observed ? std::min(graph_free, *observed) : graph_free;
                if (observed) plan.report["device_budget_free_bytes"] = free;
                const auto required = bytes + config.fit_margin_bytes;
                if (required > free)
                    device_shortfall = std::max(device_shortfall, required - free);
            }
            if (row.total <= 0 || row.free < 0 || device_shortfall) fits = false;
        } else {
            host += bytes;
        }
    }
    const uint64_t checkpoint_budget = static_cast<uint64_t>(config.prefix_checkpoint_mib) * 1024 * 1024;
    plan.report["checkpoint_budget_bytes"] = checkpoint_budget;
    host += checkpoint_budget;
    const auto ram = available_system_memory();
    plan.report["ram_available_bytes"] = ram ? json(*ram) : json(nullptr);
    plan.report["estimated_host_memory_bytes"] = host;
    if (ram && (host > *ram || config.fit_margin_bytes > *ram - host)) fits = false;
    plan.report["device_shortfall_bytes"] = device_shortfall;
    plan.report["placement_adjustment_bytes"] = placement_adjustment;
    plan.report["host_memory_verified"] = ram.has_value();
    plan.report["status"] = fits ? "estimated_fit" : "does_not_fit";
    if (!fits) plan.report["reason"] = "Estimated allocation exceeds current available memory or reserved headroom";
    c.n_ctx = estimated;
    return plan;
}

PlannedLoad prepare_load_candidate(const LLMConfig& config, std::optional<uint64_t> observed) {
    auto plan = measure_placement(config, 0, observed);
    if ((!config.mtp_draft_tokens && !observed) || config.n_gpu_layers != -1 ||
        config.load_profile == "performance" || config.load_profile == "manual") return plan;

    // The draft graph can change after llama.cpp selects tensor overrides.
    // Feed only the measured deficit back into placement. The final gate uses
    // the original reserve on both host and device, including after retries.
    json rejected = json::array();
    uint64_t adjustment = 0;
    for (int attempt = 0; attempt < 3; ++attempt) {
        const auto deficit = plan.report.at("device_shortfall_bytes").get<uint64_t>();
        if (!deficit || !plan.report.value("host_memory_verified", false)) break;
        rejected.push_back({{"effective", plan.report.at("effective")},
            {"shortfall_bytes", deficit}, {"reason", config.mtp_draft_tokens ? "joint_target_draft_device_budget" : "observed_device_budget"}});
        try {
            const auto step = detail::placement_retry_bytes(deficit, attempt == 2);
            if (UINT64_MAX - adjustment < step ||
                UINT64_MAX - adjustment - step < config.fit_margin_bytes)
                throw std::overflow_error("GPU placement margin overflow");
            adjustment += step;
            auto retry = config;
            // Keep explicit and Long Context windows. Auto can refit both axes.
            if (config.n_ctx || config.load_profile == "long_context")
                retry.n_ctx = static_cast<int>(plan.context.n_ctx);
            plan = measure_placement(retry, adjustment, observed);
        } catch (const std::runtime_error& error) {
            plan.report["placement_error"] = error.what();
            break;
        }
    }
    if (!rejected.empty()) {
        plan.report["rejected_placements"] = std::move(rejected);
        plan.report["requested_context_length"] = config.n_ctx;
        if (config.n_ctx == 0 && config.load_profile == "long_context")
            plan.report["changes"].push_back({{"parameter", "n_ctx"}, {"requested", 0},
                {"effective", plan.context.n_ctx}, {"source", "llama.cpp fit"},
                {"reason", "long context retained during placement retry"}});
    }
    return plan;
}

PlannedLoad search_current_memory(const LLMConfig& config, std::optional<uint64_t> observed) {
    std::optional<PlannedLoad> initial;
    std::string initial_error;
    json attempts = json::array();
    try {
        initial.emplace(prepare_load_candidate(config, observed));
        attempts.push_back({{"requested_context_length", 0},
            {"estimated_context_length", initial->report["estimated_fit_context_length"]},
            {"status", initial->report["status"]},
            {"reason", initial->report.value("reason", "")},
            {"estimated_memory", initial->report["estimated_memory"]},
            {"estimated_host_memory_bytes", initial->report["estimated_host_memory_bytes"]}});
        if (initial->report["status"] == "estimated_fit") {
            // A successful fit at the floor can favor weights over KV. Refit
            // placement with a fixed window, keeping the last safe fallback.
            if (config.load_profile == "auto" && config.n_gpu_layers == -1 && !config.mtp_draft_tokens &&
                initial->report.at("estimated_fit_context_length") == config.fit_min_context) {
                // A probe above policy is invalid configuration, not a failed fit.
                // Skip it before validation so the safe floor remains available.
                const auto ceiling = std::min(initial->report.at("native_context_length").get<uint32_t>(),
                                              static_cast<uint32_t>(config.context_limit));
                for (uint32_t target : {32768u, 16384u, 8192u}) {
                    if (target > ceiling || target <= initial->report.at("estimated_fit_context_length").get<uint32_t>())
                        continue;
                    auto probe = config;
                    probe.n_ctx = static_cast<int>(target);
                    try {
                        auto candidate = prepare_load_candidate(probe, observed);
                        auto& report = candidate.report;
                        attempts.push_back({{"requested_context_length", target}, {"status", report.at("status")},
                            {"estimated_context_length", report.at("estimated_fit_context_length")},
                            {"estimated_memory", report.at("estimated_memory")},
                            {"estimated_host_memory_bytes", report.at("estimated_host_memory_bytes")},
                            {"reason", report.value("reason", "")}});
                        if (report.at("status") != "estimated_fit" || !report.value("host_memory_verified", false)
                            || report.at("estimated_fit_context_length") != target) continue;
                        report["requested_context_length"] = 0;
                        report["changes"].push_back({{"parameter", "n_ctx"}, {"requested", 0},
                            {"effective", target}, {"source", "auto"},
                            {"reason", "Fixed context refit within host and device reserves"}});
                        initial.emplace(std::move(candidate));
                        break;
                    } catch (const std::runtime_error& error) {
                        attempts.push_back({{"requested_context_length", target}, {"status", "error"},
                                            {"reason", error.what()}});
                    }
                }
            }
            initial->report["candidates"] = attempts;
            initial->report["candidate_limit"] = 12;
            return std::move(*initial);
        }
    } catch (const std::invalid_argument&) {
        throw; // Bad configuration is not an invitation to retry.
    } catch (const std::exception& error) {
        initial_error = error.what();
        attempts.push_back({{"requested_context_length", 0}, {"status", "error"},
            {"reason", initial_error}});
    }
    uint32_t native = initial ? initial->report["native_context_length"].get<uint32_t>() : 0;
    if (native == 0) {
        // A failed fit may not publish the native context. Read metadata only,
        // with no context graph or weights, before selecting bounded candidates.
        auto metadata = llama_model_default_params();
        metadata.no_alloc = true;
        metadata.load_mode = LLAMA_LOAD_MODE_NONE;
        metadata.n_gpu_layers = 0;
        std::unique_ptr<llama_model, decltype(&llama_model_free)> model(
            llama_model_load_from_file(config.model_path.c_str(), metadata), llama_model_free);
        if (!model) throw std::runtime_error(initial_error.empty() ? "Cannot read model metadata" : initial_error);
        native = static_cast<uint32_t>(llama_model_n_ctx_train(model.get()));
    }
    if (native == 0) throw std::runtime_error("Model does not publish a positive native context length");
    native = std::min(native, static_cast<uint32_t>(config.context_limit));
    const uint32_t upper = initial
        ? std::min(native, initial->report["estimated_fit_context_length"].get<uint32_t>()) : native;
    // The failed initial candidate counts toward the twelve-candidate budget.
    // Exclude it when its exact context was observed; the next aligned value
    // below it is the largest remaining candidate.
    const uint32_t remaining_upper = initial && upper > 0 ? upper - 1 : upper;
    const uint32_t minimum = std::min<uint32_t>(static_cast<uint32_t>(config.fit_min_context), native);
    std::optional<PlannedLoad> best;
    detail::bounded_fit_context_search(minimum, remaining_upper, 11, [&](uint32_t context) {
        auto candidate_config = config;
        candidate_config.n_ctx = static_cast<int>(context);
        try {
            auto candidate = prepare_load_candidate(candidate_config, observed);
            const bool fits = candidate.report["status"] == "estimated_fit";
            attempts.push_back({{"requested_context_length", context},
                {"estimated_context_length", candidate.report["estimated_fit_context_length"]},
                {"status", candidate.report["status"]},
                {"reason", candidate.report.value("reason", "")},
                {"gpu_layers", candidate.model.n_gpu_layers},
                {"estimated_memory", candidate.report["estimated_memory"]},
                {"estimated_host_memory_bytes", candidate.report["estimated_host_memory_bytes"]}});
            if (fits) best.emplace(std::move(candidate));
            return fits;
        } catch (const std::exception& error) {
            attempts.push_back({{"requested_context_length", context}, {"status", "error"},
                {"reason", error.what()}});
            return false;
        }
    });
    PlannedLoad result;
    if (best) result = std::move(*best);
    else if (initial) result = std::move(*initial);
    else {
        result.report = {{"schema_version", 1}, {"profile", config.load_profile},
            {"method", "llama.cpp common_fit no_alloc graph"}, {"status", "does_not_fit"},
            {"allocated_context_length", nullptr}, {"allocation_verified", false},
            {"native_context_length", native}, {"changes", json::array()},
            {"reason", "No candidate fits the available device/host memory and explicit placement constraints"}};
    }
    result.report["requested_context_length"] = 0;
    result.report["candidates"] = std::move(attempts);
    result.report["candidate_limit"] = 12;
    result.report["search_alignment"] = 256;
    result.report["search_method"] = "bounded_binary_largest_verified_candidate";
    result.report["search_limit_scope"] = "candidate evaluations; llama.cpp fit may perform additional internal no_alloc probes";
    if (best) {
        result.report["changes"].push_back({{"parameter", "n_ctx"}, {"requested", 0},
            {"effective", result.report["estimated_fit_context_length"]},
            {"source", "bounded llama.cpp no_alloc search"},
            {"reason", "native/device-only fit exceeded memory; highest verified candidate under RAM, VRAM and placement constraints"}});
    }
    return result;
}
PlannedLoad prepare_load_plan(const LLMConfig& config) {
    const auto started = std::chrono::steady_clock::now();
    fit_timing = {};
    const auto observed = config.n_gpu_layers != 0 && config.device_free_bytes
        ? config.device_free_bytes() : std::nullopt;
    const bool explicit_context = config.n_ctx != 0;
    const auto identity = placement_identity(config, observed);
    initialize_backend();
    const auto ram = available_system_memory();
    std::optional<PlacementCacheEntry> cached;
    std::string cache_source = "none", cache_reason = "no_candidate";
    int64_t cache_age = 0;
    bool candidate_found = false;
    const auto lookup_start = std::chrono::steady_clock::now();
    if (!identity.empty()) {
        for (const auto& entry : placement_cache) if (entry.identity == identity) {
            cached = entry;
            cache_source = "memory";
            break;
        }
        if (!cached && config.read_placement_candidate) {
            try {
                auto value = config.read_placement_candidate();
                if (!value.is_null()) {
                    candidate_found = true;
                    cache_source = "persistent";
                    cached = decode_placement(value, identity, config);
                }
            } catch (const std::exception&) { cache_reason = "invalid_or_incompatible_metadata"; }
        }
    }
    std::optional<PlannedLoad> replay;
    const auto validation_start = std::chrono::steady_clock::now();
    const double lookup_ms = std::chrono::duration<double,std::milli>(validation_start - lookup_start).count();
    if (cached) {
        candidate_found = true;
        cache_age = placement_now() - cached->created;
        const bool expired = cache_age < 0 || cache_age >= 900;
        const bool more_gpu = observed && cached->device_free && *observed > *cached->device_free &&
            *observed - *cached->device_free >= 256 * 1048576ULL;
        const bool more_ram = ram && *ram > cached->ram_free && *ram - cached->ram_free >= 1024 * 1048576ULL;
        if (expired || (!explicit_context && (more_gpu || more_ram))) {
            cache_reason = expired ? "periodic_reconsideration" : "resource_growth_reconsideration";
        } else {
            try {
                auto probe = config;
                if (!explicit_context) probe.n_ctx = cached->seed.context;
                auto checked = measure_placement(probe, 0, observed, &cached->seed);
                if (checked.report["status"] == "estimated_fit" && checked.report.value("host_memory_verified", false)) {
                    checked.report["requested_context_length"] = config.n_ctx;
                    if (!explicit_context) checked.report["changes"].push_back({{"parameter", "n_ctx"}, {"requested", 0},
                        {"effective", checked.context.n_ctx}, {"source", "revalidated_placement_candidate"},
                        {"reason", "Compatible candidate measured against current resources; not quality certification"}});
                    replay.emplace(std::move(checked));
                    cache_reason = "revalidated";
                } else cache_reason = "current_memory_rejected";
            } catch (const std::exception&) { cache_reason = "graph_revalidation_failed"; }
        }
    }
    const double validation_ms = std::chrono::duration<double,std::milli>(
        std::chrono::steady_clock::now() - validation_start).count();
    bool cache_hit = replay.has_value();
    auto plan = replay ? std::move(*replay) : explicit_context || config.load_profile == "manual"
        ? prepare_load_candidate(config, observed) : search_current_memory(config, observed);
    const bool measured = !explicit_context && config.calibrated_context >= config.fit_min_context &&
        (config.load_profile == "auto" || config.load_profile == "performance");
    json comparison = nullptr;
    bool selected_record = false;
    const bool feasible = plan.report["status"] == "estimated_fit";
    const int fresh = feasible ? plan.report.at("estimated_fit_context_length").get<int>() : 0;
    if (measured && !cache_hit) {
        comparison = {{"allocated_context_length", config.calibrated_context},
                      {"status", "smaller_than_current_estimate"}};
        if (config.calibrated_context >= fresh || config.load_profile == "performance") {
            auto probe = config;
            probe.n_ctx = config.calibrated_context;
            try {
                auto candidate = prepare_load_candidate(probe, observed);
                comparison["status"] = candidate.report["status"];
                if (candidate.report["status"] == "estimated_fit" && candidate.report.value("host_memory_verified", false)) {
                    candidate.report["candidates"] = plan.report.value("candidates", json::array());
                    candidate.report["requested_context_length"] = 0;
                    candidate.report["changes"].push_back({{"parameter", "n_ctx"}, {"requested", 0},
                        {"effective", candidate.context.n_ctx}, {"source", "calibration_registry"},
                        {"reason", "Previously measured allocation fits current memory and profile"}});
                    plan = std::move(candidate);
                    selected_record = true;
                } else if (candidate.report["status"] == "estimated_fit") {
                    comparison["status"] = "host_memory_unverified";
                } else comparison["reason"] = candidate.report.value("reason", "");
            } catch (const std::runtime_error& error) {
                comparison["status"] = "error";
                comparison["reason"] = error.what();
            }
        }
        comparison["selected"] = selected_record;
    }
    auto& report = plan.report;
    if (cache_hit && measured) comparison = {{"allocated_context_length", config.calibrated_context},
        {"status", "compatible_cached_selection"}, {"selected", plan.context.n_ctx == unsigned(config.calibrated_context)}};
    report["calibration_evidence"] = config.load_profile == "manual" ? json(nullptr) : config.calibration_evidence;
    if (config.load_profile != "manual" && config.calibration_evidence.is_object() &&
        config.calibration_evidence.value("selection_state", "selected") == "selected") {
        const auto expected = config.calibration_evidence.value("expected_execution", json(nullptr));
        bool execution_matches = expected.is_object() && calibration_execution::contract(report, true) == expected;
        std::string rejection = expected.is_object() ? "measured_execution_changed" : "measured_execution_unavailable";
        // Replay exact runtime-generated placement metadata, not just the six
        // tunable inputs. A larger automatically chosen context is never shrunk
        // merely to recover old timing evidence.
        if (!execution_matches && expected.is_object() && expected.contains("effective") &&
            expected.at("effective").is_object() && expected.at("effective").contains("n_ctx") &&
            expected.at("effective").at("n_ctx") == plan.context.n_ctx) {
            try {
                const std::string seed_identity = "measured_execution";
                auto entry = decode_placement({{"schema_version",2},{"identity",seed_identity},
                    {"created",placement_now()},{"context",expected.at("effective").at("n_ctx")},
                    {"layers",expected.at("effective").at("n_gpu_layers")},
                    {"split",expected.at("tensor_split")},{"overrides",expected.at("tensor_placement_overrides")},
                    {"device_free",observed ? json(*observed) : json(nullptr)}, {"ram_free",ram.value_or(0)}}, seed_identity, config);
                auto probe = config;
                probe.n_ctx = entry.seed.context;
                auto checked = measure_placement(probe, 0, observed, &entry.seed);
                if (checked.report["status"] == "estimated_fit" && checked.report.value("host_memory_verified",false) &&
                    calibration_execution::contract(checked.report, true) == expected) {
                    checked.report["requested_context_length"] = config.n_ctx;
                    const json replaced = {{"status",report.at("status")},{"effective",report.at("effective")},
                        {"estimated_memory",report.value("estimated_memory",json::array())},
                        {"tensor_placement_overrides",report.value("tensor_placement_overrides",json::array())}};
                    plan = std::move(checked);
                    report["calibration_evidence"] = config.calibration_evidence;
                    report["calibration_evidence"]["placement_replayed"] = true;
                    report["calibration_evidence"]["replaced_native_plan"] = replaced;
                    execution_matches = true;
                    cache_hit = false;
                    cached.reset();
                    cache_source = "calibration_registry";
                    cache_reason = "measured_placement_revalidated";
                } else rejection = "measured_placement_rejected_by_current_graph_or_memory";
            } catch (const std::exception&) { rejection = "measured_placement_metadata_not_replayable"; }
        }
        if (!execution_matches) {
            auto fallback = config;
            json restored = json::object();
            const auto previous = config.calibration_evidence.value("fallback_resources",json::object());
            for (const auto& field : config.calibration_evidence.value("automatic_parameters",std::vector<std::string>{}))
                if (calibration_policy::contains(calibration_policy::resource_fields,field) && previous.contains(field)) restored[field] = previous.at(field);
            calibration_policy::apply(fallback, restored);
            fallback.calibrated_context = 0;
            fallback.calibration_evidence["selection_state"] = "configured_fallback";
            fallback.calibration_evidence["rejection_reason"] = rejection;
            fallback.calibration_evidence["rejected_selected_resources"] = fallback.calibration_evidence.value("selected_resources",json::object());
            fallback.calibration_evidence["selected_resources"] = json::object();
            fallback.calibration_evidence["rejected_plan"] = {{"status",report.at("status")},
                {"effective",report.at("effective")},{"estimated_memory",report.value("estimated_memory",json::array())},
                {"tensor_placement_overrides",report.value("tensor_placement_overrides",json::array())}};
            // Do not publish a fallback plan in the namespace of the rejected
            // measured inputs. The previous compatible candidate stays intact.
            fallback.placement_cache_enabled = false;
            fallback.read_placement_candidate = {};
            fallback.write_placement_candidate = {};
            const auto discarded = fit_timing;
            auto numeric = prepare_load_plan(fallback); // At most one fallback; selected state is now cleared.
            numeric.report["calibration_fallback_resources"] = restored;
            auto& metrics = numeric.report["planning_metrics"];
            metrics["fit_calls"] = metrics.value("fit_calls",0) + discarded.fits;
            metrics["measure_calls"] = metrics.value("measure_calls",0) + discarded.measurements;
            metrics["fit_ms"] = metrics.value("fit_ms",0.0) + discarded.fit_ms;
            metrics["measure_ms"] = metrics.value("measure_ms",0.0) + discarded.measure_ms;
            numeric.report["planning_metrics"]["total_ms"] = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
            return numeric;
        }
    }
    std::string persistence_status = config.write_placement_candidate ? "available" : "unavailable";
    if (!identity.empty() && report["status"] == "estimated_fit" && report.value("host_memory_verified", false)) {
        PlacementCacheEntry entry = cache_hit ? *cached : PlacementCacheEntry{
            identity, {plan.model.n_gpu_layers, static_cast<int>(plan.context.n_ctx), plan.split, {}},
            std::chrono::steady_clock::now(), placement_now(), observed, ram.value_or(0)};
        if (!cache_hit) for (const auto& item : plan.overrides) {
            if (!item.pattern) break;
            entry.seed.overrides.emplace_back(item.pattern, item.buft);
        }
        placement_cache.erase(std::remove_if(placement_cache.begin(), placement_cache.end(),
            [&](const auto& old) { return old.identity == identity; }), placement_cache.end());
        if (placement_cache.size() >= 8) placement_cache.pop_front();
        placement_cache.push_back(entry);
        if (!cache_hit && config.write_placement_candidate) {
            try { config.write_placement_candidate(encode_placement(entry)); persistence_status = "saved_candidate"; }
            catch (const std::exception&) { persistence_status = "write_failed_nonfatal"; }
        }
    }
    report["placement_cache"] = {{"hit", cache_hit}, {"candidate_found", candidate_found},
        {"eligible", !identity.empty()}, {"revalidated", cache_hit}, {"capacity", 8}, {"ttl_seconds", 900},
        {"persistent", bool(config.read_placement_candidate)}, {"source", cache_source},
        {"age_seconds", cached ? json(cache_age) : json(nullptr)}, {"lookup_ms", lookup_ms},
        {"validation_ms", validation_ms}, {"reason", cache_reason},
        {"rejected", candidate_found && !cache_hit}, {"persistence_status", persistence_status},
        {"scope", "auto_or_explicit_placement; no_alloc gate before allocation"}};
    report["planning_metrics"] = {{"fit_calls", fit_timing.fits}, {"fit_ms", fit_timing.fit_ms},
        {"measure_calls", fit_timing.measurements}, {"measure_ms", fit_timing.measure_ms},
        {"total_ms", std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count()}};
    report["calibration_candidate"] = comparison;
    report["administrative_context_limit"] = config.context_limit;
    report["runtime_max_context_length"] = nullptr;
    report["validated_max_context_length"] = nullptr; // A short calibration does not validate full occupancy.
    const bool fits = report["status"] == "estimated_fit";
    const int chosen = fits ? report.at("estimated_fit_context_length").get<int>() : 0;
    report["recommended_context_length"] = fits && !explicit_context ? json(chosen) : json(nullptr);
    report["largest_estimated_candidate_length"] = fits && !explicit_context ? json(std::max(chosen, fresh)) : json(nullptr);
    report["context_selection_reason"] = !fits ? "no_fit" : explicit_context ? "explicit_request" : cache_hit ? "revalidated_candidate" :
        selected_record ? "measured_profile_fit" :
        measured && fresh > config.calibrated_context ? "larger_current_fit" :
        chosen == report["native_context_length"] ? "native_fit" : "memory_and_placement";
    calibration_execution::annotate(report);
    return plan;
}
} // namespace

bool recent_estimate_fits(const LLMConfig &config, const json &plan) {
    const auto ram = available_system_memory();
    if (!ram || !plan.is_object() || plan.value("status","") != "estimated_fit" ||
        !plan.contains("estimated_host_memory_bytes")) return false;
    auto within = [&](uint64_t available, uint64_t required) {
        return available >= required && available - required >= config.fit_margin_bytes;
    };
    if (!within(*ram, plan.at("estimated_host_memory_bytes").get<uint64_t>())) return false;
    if (!config.n_gpu_layers) return true;
    if (!config.device_free_bytes || !plan.contains("estimated_memory")) return false;
    const auto free = config.device_free_bytes();
    if (!free) return false;
    int devices = 0;
    for (const auto &row : plan.at("estimated_memory")) {
        if (row.at("kind") != "device") continue;
        ++devices;
        if (!within(*free, row.at("model_bytes").get<uint64_t>() + row.at("context_bytes").get<uint64_t>() +
                    row.at("compute_bytes").get<uint64_t>())) return false;
    }
    return devices == 1;
}

json plan_model_resources(const LLMConfig& config) {
    std::lock_guard<std::recursive_mutex> guard(planning_mutex);
    try { return prepare_load_plan(config).report; }
    catch (const std::exception& error) {
        return {{"schema_version", 1}, {"status", "error"}, {"reason", error.what()},
                {"allocated_context_length", nullptr}, {"allocation_verified", false},
                {"requested_context_length", config.n_ctx}, {"profile", config.load_profile}};
    }
}

json engine_capabilities() {
    std::lock_guard<std::recursive_mutex> guard(planning_mutex);
    initialize_backend();
    json devices = json::array();
    for (size_t i = 0; i < ggml_backend_dev_count(); ++i) {
        auto device = ggml_backend_dev_get(i);
        ggml_backend_dev_props props{};
        ggml_backend_dev_get_props(device, &props);
        const bool dedicated = props.type == GGML_BACKEND_DEVICE_TYPE_GPU;
        devices.push_back({{"name", props.name ? props.name : ""},
            {"description", props.description ? props.description : ""},
            {"backend", ggml_backend_reg_name(ggml_backend_dev_backend_reg(device))},
            {"device_id", props.device_id ? json(props.device_id) : json(nullptr)},
            {"memory_kind", dedicated ? "dedicated" : props.type == GGML_BACKEND_DEVICE_TYPE_IGPU ? "unified_or_shared" : "system"},
            {"total_bytes", props.memory_total ? json(props.memory_total) : json(nullptr)},
            {"free_bytes", props.memory_total ? json(props.memory_free) : json(nullptr)},
            {"async", props.caps.async}, {"host_buffer", props.caps.host_buffer},
            {"mmap", props.caps.mmap_support}});
    }
    return {{"runtime", "llama.cpp"}, {"runtime_revision", llama_commit()},
            {"runtime_build", llama_build_info()}, {"compiler", llama_compiler()},
            {"gpu_offload", llama_supports_gpu_offload()},
            {"mmap", llama_supports_mmap()}, {"mlock", llama_supports_mlock()},
            {"automatic_memory_fit", true}, {"memory_fit_requires_model", true},
            {"flash_attention", {{"available", nullptr}, {"reason", "requires model and backend graph validation"}}},
            {"cache_types", {"f16", "q8_0", "q4_0", "q5_0", "q5_1", "q4_1"}},
            {"cache_type_compatibility", "validated against model graph; quantized V requires Flash Attention"},
            {"tensor_split", {{"engine_available", true}, {"server_configurable", false}}},
            {"parallel_slots", 1}, {"devices", devices}, {"system_info", llama_print_system_info()}};
}

// Lee un metadato GGUF (string) del modelo cargado. Devuelve "" si no existe.
static std::string read_meta_str(const llama_model* m, const std::string& key) {
    if (!m) return "";
    char buf[256];
    int n = llama_model_meta_val_str(m, key.c_str(), buf, sizeof(buf));
    if (n <= 0) return "";
    return std::string(buf, std::min(static_cast<size_t>(n), sizeof(buf) - 1));
}

int LLMEngine::detect_head_dim_k() const {
    if (!model_) return 0;

    // Path preferido: metadato '<arch>.attention.key_length'. Soporta modelos
    // donde head_dim != n_embd / n_head (Gemma 3/4, MQA con dimensiones custom).
    std::string arch = read_meta_str(model_, "general.architecture");
    if (!arch.empty()) {
        std::string v = read_meta_str(model_, arch + ".attention.key_length");
        if (!v.empty()) {
            try { return std::stoi(v); } catch (...) {}
        }
    }

    // Fallback: estimacion clasica n_embd / n_head. Vale para Llama, Mistral,
    // Qwen, Phi y la mayoria de arquitecturas que no expongan key_length.
    int n_embd = llama_model_n_embd(model_);
    int n_head = llama_model_n_head(model_);
    if (n_embd > 0 && n_head > 0) return n_embd / n_head;
    return 0;
}

LLMEngine::LLMEngine() = default;

LLMEngine::~LLMEngine() {
    cleanup();
}

LLMEngine::LLMEngine(LLMEngine&& other) noexcept
    : model_(other.model_), ctx_(other.ctx_), draft_ctx_(std::exchange(other.draft_ctx_, nullptr)),
      config_(std::move(other.config_)),
      model_name_(std::move(other.model_name_)) {
    other.model_ = nullptr;
    other.ctx_ = nullptr;
}

LLMEngine& LLMEngine::operator=(LLMEngine&& other) noexcept {
    if (this != &other) {
        cleanup();
        model_ = other.model_;
        ctx_ = other.ctx_;
        draft_ctx_ = std::exchange(other.draft_ctx_, nullptr);
        config_ = std::move(other.config_);
        model_name_ = std::move(other.model_name_);
        other.model_ = nullptr;
        other.ctx_ = nullptr;
    }
    return *this;
}

void LLMEngine::clear_checkpoint() {
    checkpoint_tokens_ = 0;
    std::vector<uint8_t>().swap(checkpoint_);
}

void LLMEngine::capture_checkpoint(size_t tokens) {
    const auto began = std::chrono::steady_clock::now();
    resource_plan_["prefix_checkpoint_capture_status"] = "unavailable";
    const size_t bytes = llama_state_seq_get_size(ctx_, 0);
    resource_plan_["prefix_checkpoint_capture_bytes"] = bytes;
    const auto free_ram = available_system_memory();
    const size_t limit = size_t(config_.prefix_checkpoint_mib) * 1024 * 1024;
    if (bytes && bytes <= limit && free_ram && bytes <= *free_ram &&
        *free_ram - bytes >= config_.fit_margin_bytes) {
        try {
            checkpoint_tokens_ = 0;
            checkpoint_.resize(bytes);
            if (llama_state_seq_get_data(ctx_, checkpoint_.data(), bytes, 0) == bytes) {
                llama_synchronize(ctx_);
                checkpoint_tokens_ = tokens;
            }
        } catch (const std::bad_alloc&) {
            checkpoint_tokens_ = 0;
        }
        if (!checkpoint_tokens_) std::vector<uint8_t>().swap(checkpoint_);
        resource_plan_["prefix_checkpoint_capture_status"] = checkpoint_tokens_ ? "captured" : "capture_failed";
    } else if (bytes > limit) resource_plan_["prefix_checkpoint_capture_status"] = "budget_exceeded";
    else if (bytes) resource_plan_["prefix_checkpoint_capture_status"] = "ram_reserve_rejected";
    resource_plan_["prefix_checkpoint_capture_ms"] = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - began).count();
}

void LLMEngine::discard_prefix() {
    std::lock_guard lock(state_mutex_);
    if (!last_tokens_.empty() || checkpoint_tokens_) clear_context_memory();
}

void LLMEngine::clear_context_memory() {
    if (draft_ctx_) llama_memory_clear(llama_get_memory(draft_ctx_), true);
    if (ctx_) llama_memory_clear(llama_get_memory(ctx_), true);
    clear_checkpoint();
    last_tokens_.clear();
    if (ctx_ && resource_plan_.is_object()) {
        resource_plan_["prefix_checkpoint_bytes"] = 0;
        resource_plan_["prefix_checkpoint_tokens"] = 0;
        resource_plan_["used_context_tokens"] = 0;
        resource_plan_["available_context_tokens"] = llama_n_ctx_seq(ctx_);
    }
}

void LLMEngine::cleanup() {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    std::lock_guard<std::recursive_mutex> planning_guard(planning_mutex);
    if (draft_ctx_) {
        llama_free(draft_ctx_);
        draft_ctx_ = nullptr;
    }
    if (ctx_) {
        llama_free(ctx_);
        ctx_ = nullptr;
    }
    if (model_) {
        llama_model_free(model_);
        model_ = nullptr;
    }
    last_tokens_.clear();
    last_cache_scope_.clear();
    clear_checkpoint();
    chat_template_.reset();
    if (resource_plan_.is_object()) {
        if (resource_plan_.value("status", "") == "allocated") resource_plan_["status"] = "unloaded";
        resource_plan_["allocation_verified"] = false;
        resource_plan_["allocated_context_length"] = nullptr;
        resource_plan_["effective_context_per_slot"] = nullptr;
        resource_plan_["used_context_tokens"] = nullptr;
        resource_plan_["available_context_tokens"] = nullptr;
        resource_plan_.erase("prefix_checkpoint_bytes");
        resource_plan_.erase("prefix_checkpoint_tokens");
        resource_plan_.erase("allocated_memory");
        resource_plan_.erase("draft_memory");
        resource_plan_.erase("speculative_metrics");
        resource_plan_["speculative_mode_effective"] = nullptr;
    }
}

bool LLMEngine::load_model(const LLMConfig& requested_config, const std::atomic<bool>* cancel) {
    auto config = requested_config;
    InferenceTraceRange load_trace(InferenceTracePhase::model_load);
    std::unique_lock<std::recursive_mutex> lock(state_mutex_, std::defer_lock);
    if (!cancel) lock.lock();
    else {
        while (!lock.try_lock()) {
            if (cancel->load()) return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    if (cancel && cancel->load()) return false;
    std::lock_guard<std::recursive_mutex> planning_guard(planning_mutex);
    cleanup();
    config_ = config;
    last_error_.clear();
    resource_plan_ = nullptr;
    initialize_backend();

    const bool gpu_offload_supported = llama_supports_gpu_offload();

    log_info("Cargando modelo LLM: " + config.model_path);
    log_info("  Requested GPU layers: " + std::to_string(config.n_gpu_layers));
    log_info("  llama_supports_gpu_offload: " + std::string(gpu_offload_supported ? "YES" : "NO"));
    log_info("  Context: " + std::to_string(config.n_ctx));
    log_info("  Batch: " + std::to_string(config.n_batch));

    if (config.n_gpu_layers != 0 && !gpu_offload_supported) {
        last_error_ = "GPU offload requested but unavailable; select CPU explicitly";
        return false;
    }

    // Verificar que el archivo existe y es accesible
    {
        std::error_code ec;
        auto fsize = std::filesystem::file_size(config.model_path, ec);
        if (ec) {
            last_error_ = "No se pudo acceder al archivo: " + ec.message();
            log_error(last_error_ + " (" + config.model_path + ")");
            return false;
        }
        log_info("  Archivo: " + std::to_string(fsize / (1024*1024)) + " MB");
    }

    const auto planning_start = std::chrono::steady_clock::now();
    PlacementAllocationGuard candidate_guard{config};
    std::optional<PlannedLoad> planned;
    try {
        planned.emplace(prepare_load_plan(config));
        resource_plan_ = planned->report;
        if (resource_plan_.contains("calibration_fallback_resources")) {
            calibration_policy::apply(config,resource_plan_.at("calibration_fallback_resources"));
            config.calibrated_context = 0;
            config.calibration_evidence = resource_plan_.at("calibration_evidence");
            config.placement_cache_enabled = false;
            config.read_placement_candidate = {};
            config.write_placement_candidate = {};
            config_ = config;
        }
        resource_plan_["planning_time_ms"] = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - planning_start).count();
        if (resource_plan_["status"] != "estimated_fit") {
            last_error_ = resource_plan_.value("reason", "Resource plan does not fit");
            return false;
        }
    } catch (const std::exception& error) {
        last_error_ = std::string("Resource planning failed: ") + error.what();
        resource_plan_ = {{"status", "error"}, {"reason", last_error_},
            {"allocation_verified", false}, {"allocated_context_length", nullptr}};
        return false;
    }
    auto model_params = planned->model;
    config_.n_ctx = static_cast<int>(planned->context.n_ctx);
    config_.n_gpu_layers = model_params.n_gpu_layers;
    if (cancel) {
        model_params.progress_callback = [](float, void* data) {
            return !static_cast<const std::atomic<bool>*>(data)->load();
        };
        model_params.progress_callback_user_data = const_cast<std::atomic<bool>*>(cancel);
    }

    auto start = std::chrono::steady_clock::now();

    model_ = llama_model_load_from_file(config.model_path.c_str(), model_params);
    resource_plan_["model_weights_load_ms"] = std::chrono::duration<double,std::milli>(
        std::chrono::steady_clock::now() - start).count();
    if (!model_) {
        resource_plan_["status"] = "load_failed";
        if (cancel && cancel->load()) { last_error_ = "Carga cancelada"; return false; }
        last_error_ = "llama.cpp no pudo cargar el modelo. Puede ser un archivo GGUF invalido, "
                       "corrupto, o memoria insuficiente (GPU layers: " +
                       std::to_string(config.n_gpu_layers) + ")";
        log_error(last_error_ + " (" + config.model_path + ")");
        return false;
    }

    if (cancel && cancel->load()) {
        cleanup();
        last_error_ = "Carga cancelada";
        return false;
    }
    const int model_layers = llama_model_n_layer(model_);
    int effective_gpu_layers = 0;
    if (gpu_offload_supported && config_.n_gpu_layers != 0) {
        if (config_.n_gpu_layers < 0) {
            effective_gpu_layers = model_layers;
        } else {
            effective_gpu_layers = std::min(config_.n_gpu_layers, model_layers);
        }
    }
    log_info("  Model layers total: " + std::to_string(model_layers));
    log_info("  Effective GPU layers (estimado): " + std::to_string(effective_gpu_layers));

    // The exact context graph was validated with no_alloc by the planner.
    // Flash Attention compatibility comes from llama.cpp, not a fixed head-dim
    // guess; explicit choices are never silently changed by Alfred.
    auto ctx_params = planned->context;
    const int threads = ctx_params.n_threads;
    const int threads_batch = ctx_params.n_threads_batch;
    log_info("  Threads CPU: " + std::to_string(threads));
    log_info("  flash_attn: " + std::string(llama_flash_attn_type_name(ctx_params.flash_attn_type)));
    log_info("  offload_kqv: " + std::string(config.offload_kqv ? "true" : "false"));
    log_info("  KV cache K/V: " + config.cache_type_k + "/" + config.cache_type_v);
    log_info("  n_ubatch: " + std::to_string(ctx_params.n_ubatch));
    log_info("  n_threads_batch: " + std::to_string(threads_batch));

    const auto context_allocation_start = std::chrono::steady_clock::now();
    ctx_ = llama_init_from_model(model_, ctx_params);
    resource_plan_["context_allocation_ms"] = std::chrono::duration<double,std::milli>(
        std::chrono::steady_clock::now() - context_allocation_start).count();
    if (!ctx_) {
        resource_plan_["status"] = "context_allocation_failed";
        last_error_ = "Error creando contexto LLM (n_ctx=" + std::to_string(config.n_ctx) +
                       "). Puede que el modelo no soporte este tamano de contexto o no haya "
                       "suficiente memoria";
        log_error(last_error_);
        llama_model_free(model_);
        model_ = nullptr;
        return false;
    }

    if (cancel && cancel->load()) {
        cleanup();
        last_error_ = "Carga cancelada";
        return false;
    }
    if (config.mtp_draft_tokens) {
        const auto removal = common_context_can_seq_rm(ctx_);
        const bool rollback = removal == COMMON_CONTEXT_SEQ_RM_TYPE_PART ||
            (removal == COMMON_CONTEXT_SEQ_RM_TYPE_RS &&
             llama_n_rs_seq(ctx_) >= static_cast<unsigned>(config.mtp_draft_tokens));
        if (llama_model_n_layer_nextn(model_) <= 0)
            resource_plan_["speculative_fallback_reason"] = "No NextN layers";
        else if (!rollback)
            resource_plan_["speculative_fallback_reason"] = "Target rollback unavailable";
    }
    if (config.mtp_draft_tokens && !resource_plan_.contains("speculative_fallback_reason")) {
        auto draft = ctx_params;
        draft.ctx_type = LLAMA_CONTEXT_TYPE_MTP;
        draft.ctx_other = ctx_;
        draft.n_ctx = llama_n_ctx(ctx_);
        draft.n_rs_seq = 0;
        draft_ctx_ = llama_init_from_model(model_, draft);
        if (!draft_ctx_) resource_plan_["speculative_fallback_reason"] = "MTP context allocation failed";
        else if (common_context_can_seq_rm(draft_ctx_) != COMMON_CONTEXT_SEQ_RM_TYPE_PART) {
            llama_free(draft_ctx_);
            draft_ctx_ = nullptr;
            resource_plan_["speculative_fallback_reason"] = "Draft rollback unavailable";
        }
    }
    resource_plan_["speculative_mode_effective"] = draft_ctx_ ? "mtp" : "disabled";
    resource_plan_["effective"]["mtp_draft_tokens"] = draft_ctx_ ? config.mtp_draft_tokens : 0;
    if (draft_ctx_) resource_plan_["draft_memory"] = memory_rows(common_memory_breakdown_rows(draft_ctx_));
    log_info("  Actual n_ctx usado: " + std::to_string(llama_n_ctx(ctx_)));
    log_info("  Actual n_batch usado: " + std::to_string(llama_n_batch(ctx_)));

    auto end = std::chrono::steady_clock::now();
    double ms = std::chrono::duration<double, std::milli>(end - start).count();

    resource_plan_["status"] = "allocated";
    resource_plan_["allocation_verified"] = true;
    resource_plan_["allocated_context_length"] = llama_n_ctx(ctx_);
    resource_plan_["effective_context_per_slot"] = llama_n_ctx_seq(ctx_);
    resource_plan_["used_context_tokens"] = 0;
    resource_plan_["available_context_tokens"] = llama_n_ctx_seq(ctx_);
    resource_plan_["allocated_memory"] = memory_rows(common_memory_breakdown_rows(ctx_));
    resource_plan_["effective"]["n_ctx"] = llama_n_ctx(ctx_);
    resource_plan_["effective"]["n_batch"] = llama_n_batch(ctx_);
    resource_plan_["effective"]["n_ubatch"] = llama_n_ubatch(ctx_);
    resource_plan_["effective"]["n_threads"] = llama_n_threads(ctx_);
    resource_plan_["effective"]["n_threads_batch"] = llama_n_threads_batch(ctx_);
    resource_plan_["effective"]["parallel_slots"] = llama_n_seq_max(ctx_);
    resource_plan_["parallel_slots"] = llama_n_seq_max(ctx_);
    resource_plan_["model_load_time_ms"] = ms;
    calibration_execution::annotate(resource_plan_);

    model_name_ = std::filesystem::path(config.model_path).filename().string();

    log_info("Modelo LLM cargado en " + std::to_string(static_cast<int>(ms)) + "ms: " + model_name_);
    candidate_guard.allocated = true;
    return true;
}

std::string LLMEngine::last_error() const {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    return last_error_;
}

void LLMEngine::unload_model() {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    cleanup();
    model_name_.clear();
    log_info("Modelo LLM descargado");
}

bool LLMEngine::is_loaded() const {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    return model_ != nullptr && ctx_ != nullptr;
}

std::vector<int32_t> LLMEngine::tokenize(const std::string& text, bool add_bos, bool parse_special) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    if (!model_) return {};

    int max_tokens = static_cast<int>(text.size()) + 128;
    std::vector<int32_t> tokens(static_cast<size_t>(max_tokens));

    const llama_vocab* vocab = llama_model_get_vocab(model_);
    int n = llama_tokenize(vocab, text.c_str(), static_cast<int32_t>(text.size()),
                           tokens.data(), max_tokens, add_bos, parse_special);
    if (n < 0) {
        // Buffer demasiado pequeno, reintentar
        max_tokens = -n + 16;
        tokens.resize(static_cast<size_t>(max_tokens));
        n = llama_tokenize(vocab, text.c_str(), static_cast<int32_t>(text.size()),
                           tokens.data(), max_tokens, add_bos, parse_special);
    }

    if (n > 0) {
        tokens.resize(static_cast<size_t>(n));
    } else {
        tokens.clear();
    }
    return tokens;
}

std::string LLMEngine::token_to_string(int32_t token, bool special) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    if (!model_) return "";

    const llama_vocab* vocab = llama_model_get_vocab(model_);
    char buf[64];
    int n = llama_token_to_piece(vocab, token, buf, sizeof(buf), 0, special);
    if (n < 0) {
        std::string piece(static_cast<size_t>(-n), '\0');
        n = llama_token_to_piece(vocab, token, piece.data(), static_cast<int32_t>(piece.size()), 0, special);
        if (n > 0) {
            piece.resize(static_cast<size_t>(n));
            return piece;
        }
    }
    if (n > 0) {
        return std::string(buf, static_cast<size_t>(n));
    }
    return "";
}

llama_sampler* LLMEngine::create_sampler() {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    auto sparams = llama_sampler_chain_default_params();
    llama_sampler* smpl = llama_sampler_chain_init(sparams);

    // 1. Repeat penalty (si esta habilitado)
    const bool output_penalties = config_.presence_penalty != 0.0f || config_.frequency_penalty != 0.0f;
    if ((config_.repeat_penalty != 1.0f && config_.repeat_last_n != 0) || output_penalties) {
        const auto* vocab = llama_model_get_vocab(model_);
        const int32_t penalty_last_n = config_.repeat_last_n == -1 || (config_.repeat_last_n == 0 && output_penalties)
            ? static_cast<int32_t>(llama_n_ctx(ctx_))
            : config_.repeat_last_n;
        llama_sampler_chain_add(smpl, llama_sampler_init_penalties(
            llama_vocab_n_tokens(vocab),
            penalty_last_n,
            config_.repeat_last_n == 0 ? 1.0f : config_.repeat_penalty,
            config_.frequency_penalty,
            config_.presence_penalty));
    }

    // 2. Top-K (0 = desactivado)
    if (config_.top_k > 0)
        llama_sampler_chain_add(smpl, llama_sampler_init_top_k(config_.top_k));

    // 3. Top-P
    if (config_.top_p < 1.0f)
        llama_sampler_chain_add(smpl, llama_sampler_init_top_p(config_.top_p, 1));

    // 4. Min-P
    if (config_.min_p > 0.0f)
        llama_sampler_chain_add(smpl, llama_sampler_init_min_p(config_.min_p, 1));

    // 5. Temperatura
    llama_sampler_chain_add(smpl, llama_sampler_init_temp(config_.temperature));

    // 6. Distribucion final con seed
    uint32_t seed = (config_.seed < 0)
        ? static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count())
        : static_cast<uint32_t>(config_.seed);
    llama_sampler_chain_add(smpl, llama_sampler_init_dist(seed));

    return smpl;
}

LLMResult LLMEngine::generate(const std::string& prompt, bool enforce_output_reserve) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    return generate_streaming(prompt, nullptr, nullptr, enforce_output_reserve);
}

LLMResult LLMEngine::generate_streaming(const std::string& prompt, TokenCallback callback,
                                        const std::atomic<bool>* cancel,
                                        bool enforce_output_reserve) {
    LLMResult result;
    std::unique_lock<std::recursive_mutex> lock(state_mutex_, std::defer_lock);
    if (!cancel) lock.lock();
    else {
        while (!lock.try_lock()) {
            if (cancel->load()) { result.termination.end = GenerationEnd::cancelled; result.success = false; result.error = "Cancelado"; return result; }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    if (cancel && cancel->load()) { result.termination.end = GenerationEnd::cancelled; result.success = false; result.error = "Cancelado"; return result; }

    auto start = std::chrono::steady_clock::now();
    auto tokens = tokenize(prompt);
    const auto tokenized = std::chrono::steady_clock::now();
    std::string output;
    result = generate_tokens(std::move(tokens), [&](int32_t, const std::string& piece) {
        output += piece;
        return !callback || callback(piece) ? std::optional<GenerationEnd>{} : GenerationEnd::interrupted;
    }, cancel, enforce_output_reserve);
    result.text = std::move(output);
    result.tokenize_time_ms = std::chrono::duration<double, std::milli>(tokenized - start).count();
    return result;
}

LLMResult LLMEngine::generate_tokens(std::vector<int32_t> tokens, const DecodedCallback& callback,
                                     const std::atomic<bool>* cancel, bool enforce_output_reserve,
                                     const std::function<bool()>& consumer_alive, common_chat_session* chat) {
    std::lock_guard<std::recursive_mutex> planning_guard(planning_mutex);
    LLMResult result;
    result.tokens_prompt_evaluated = 0;
    result.tokens_prompt_evaluation_work = 0;
    if (!is_loaded()) {
        result.success = false;
        result.termination.end = GenerationEnd::model_unavailable;
        result.error = "Modelo no cargado";
        return result;
    }

    for (const auto* field : {"prefix_checkpoint_capture_ms", "prefix_checkpoint_capture_bytes",
                              "prefix_checkpoint_restore_ms", "prefix_checkpoint_restore_bytes"})
        resource_plan_[field] = nullptr;
    resource_plan_["prefix_checkpoint_capture_status"] = "not_attempted";
    resource_plan_["prefix_checkpoint_restore_status"] = "not_attempted";
    auto stop_requested = [&]() {
        if (cancel && cancel->load()) {
            result.termination.end = GenerationEnd::cancelled;
            result.error = "Cancelado";
        } else if (consumer_alive && !consumer_alive()) {
            result.termination.end = GenerationEnd::interrupted;
            result.error = "Consumidor desconectado";
        } else {
            return false;
        }
        result.success = false;
        result.termination.terminal_token.reset();
        return true;
    };
    if (stop_requested()) return result;

    // La API de abort solo interrumpe ejecucion CPU; GPU se comprueba entre lotes.
    struct AbortReset {
        llama_context* context;
        ~AbortReset() { llama_set_abort_callback(context, nullptr, nullptr); }
    } abort_reset{ctx_};
    if (cancel) {
        llama_set_abort_callback(ctx_, [](void* data) {
            return static_cast<const std::atomic<bool>*>(data)->load();
        }, const_cast<std::atomic<bool>*>(cancel));
    }
    auto start = std::chrono::steady_clock::now();

    if (tokens.empty()) {
        result.success = false;
        result.termination.end = GenerationEnd::tokenization_error;
        result.error = "Error tokenizando prompt";
        return result;
    }

    if (cancel && cancel->load()) { result.termination.end = GenerationEnd::cancelled; result.success = false; result.error = "Cancelado"; return result; }
    result.tokens_prompt = static_cast<int>(tokens.size());

    // Verificar que no excede el contexto
    int n_ctx = llama_n_ctx(ctx_);
    result.context_tokens = n_ctx;
    result.max_tokens = config_.max_tokens;
    // Solicitudes con adjuntos deben dejar la reserva de respuesta configurada.
    // Se reutilizan los tokens del prompt completo, sin una segunda tokenizacion.
    if (enforce_output_reserve &&
        (static_cast<int64_t>(result.tokens_prompt) + config_.max_tokens > n_ctx)) {
        result.success = false;
        result.termination.end = GenerationEnd::context_limit;
        result.error_code = "attachment_context_exceeded";
        result.error = "Los adjuntos y el contexto no caben junto con la reserva de respuesta. "
                       "Reduce el contenido o ajusta el contexto y la respuesta maxima.";
        return result;
    }
    if (result.tokens_prompt >= n_ctx) {
        result.success = false;
        result.termination.end = GenerationEnd::context_limit;
        result.error = "Prompt excede el contexto (" +
                       std::to_string(result.tokens_prompt) + " >= " +
                       std::to_string(n_ctx) + ")";
        return result;
    }

    std::optional<MtpSession> mtp;
    if (draft_ctx_) {
        clear_context_memory();
        resource_plan_.erase("speculative_metrics");
        mtp.emplace(ctx_, draft_ctx_, config_.mtp_draft_tokens);
    }
    // Prefix caching: detectar prefijo comun con la generacion anterior
    size_t common_prefix = 0;
    size_t cmp_len = std::min(tokens.size(), last_tokens_.size());
    for (; common_prefix < cmp_len; ++common_prefix) {
        if (tokens[common_prefix] != last_tokens_[common_prefix]) break;
    }
    result.tokens_prefix_candidate = static_cast<int>(common_prefix);
    result.prefix_cache_status = last_tokens_.empty() ? "empty_state" : "no_common_prefix";
    // Heuristica: si el prefijo comun es todo el prompt nuevo, debemos reprocesar al menos
    // el ultimo token (para producir logits). Lo recortamos a tokens.size()-1.
    if (common_prefix > 0 && common_prefix == tokens.size())
        common_prefix = tokens.size() - 1;
    // Solo vale la pena si el ahorro es significativo
    if (common_prefix < tokens.size() / 4) {
        common_prefix = 0;
    }
    result.tokens_prefix_attempted = static_cast<int>(common_prefix);
    if (result.tokens_prefix_candidate > 0)
        result.prefix_cache_status = common_prefix > 0 ? "reuse_attempted" : "below_reuse_threshold";

    // A target-only checkpoint cannot reconstruct the drafter's hidden rows.
    if (mtp) result.prefix_cache_status = "mtp_paired_state_unavailable";

    // Crear batch y procesar tokens del prompt.
    common_batch batch(ctx_);
    int total_tokens = static_cast<int>(tokens.size());

    bool prefix_removal_rejected = false;
    bool checkpoint_restored = false;
    // A checkpoint is tied to the prefix of last_tokens_ and one live context.
    // Any scope change or incompatible prefix discards the snapshot.
    if (checkpoint_tokens_ > common_prefix) {
        clear_checkpoint();
    }
    auto decode_prompt_from = [&](size_t prefix_to_reuse) -> bool {
        result.tokens_prompt_evaluated = 0;
        if (prefix_to_reuse == 0) {
            clear_checkpoint();
            llama_memory_clear(llama_get_memory(ctx_), true);
        // A compact sliding cache cannot recreate evicted positions on rewind.
        // Restore a matching full checkpoint or re-evaluate from the beginning.
        } else if ((config_.compact_swa && prefix_to_reuse < last_tokens_.size()) ||
                   !llama_memory_seq_rm(llama_get_memory(ctx_), 0,
                                        static_cast<int32_t>(prefix_to_reuse), -1)) {
            prefix_removal_rejected = true;
            if (!checkpoint_tokens_ || stop_requested()) return false;
            const auto restoring = std::chrono::steady_clock::now();
            resource_plan_["prefix_checkpoint_restore_bytes"] = checkpoint_.size();
            llama_memory_clear(llama_get_memory(ctx_), true);
            const auto restored = llama_state_seq_set_data(ctx_, checkpoint_.data(), checkpoint_.size(), 0);
            llama_synchronize(ctx_);
            const bool verified = restored == checkpoint_.size() &&
                llama_memory_seq_pos_max(llama_get_memory(ctx_), 0) == static_cast<llama_pos>(checkpoint_tokens_ - 1);
            resource_plan_["prefix_checkpoint_restore_ms"] = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - restoring).count();
            resource_plan_["prefix_checkpoint_restore_status"] = verified ? "restored" : "restore_failed";
            if (!verified) return false;
            prefix_to_reuse = common_prefix = checkpoint_tokens_;
            checkpoint_restored = true;
        }

        const auto decode_batch = [&]() {
            if (mtp ? !mtp->prefill(batch) : llama_process(ctx_, LLAMA_PROCESS_TYPE_DECODE, batch.get()) != 0) {
                result.tokens_prompt_evaluated.reset();
                result.tokens_prompt_evaluation_work.reset();
                return false;
            }
            *result.tokens_prompt_evaluated += batch.size();
            if (result.tokens_prompt_evaluation_work)
                *result.tokens_prompt_evaluation_work += batch.size();
            return true;
        };
        batch.clear();
        for (int i = static_cast<int>(prefix_to_reuse); i < total_tokens; ++i) {
            if (cancel && cancel->load()) return false;
            batch.add(tokens[static_cast<size_t>(i)], i, 0, i == total_tokens - 1);
            if (batch.size() >= config_.n_batch) {
                if (stop_requested() || !decode_batch()) {
                    return false;
                }
                // Only capture on clean replay after the runtime rejected rollback.
                // Leave a final batch to regenerate logits without saving user text to disk.
                if (prefix_removal_rejected && !prefix_to_reuse && config_.prefix_checkpoint_mib > 0 &&
                    i + 1 < total_tokens && total_tokens - i - 1 <= config_.n_batch) {
                    capture_checkpoint(static_cast<size_t>(i + 1));
                }
                batch.clear();
            }
        }

        if (stop_requested()) return false;
        if (batch.size() > 0) {
            if (!decode_batch()) {
                return false;
            }
        }

        return true;
    };

    const auto prefill_start = std::chrono::steady_clock::now();
    InferenceTraceRange prefill_trace(InferenceTracePhase::prefill);
    auto finish_prefill = [&]() {
        prefill_trace.finish();
        result.prefill_time_ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - prefill_start).count();
    };

    // Algunos modelos (p.ej. ciertas variantes Qwen) pueden fallar al reutilizar
    // KV cache entre turnos. Si falla con prefijo, reintentar una vez con KV limpio.
    if (!decode_prompt_from(common_prefix)) {
        if (common_prefix > 0)
            result.prefix_cache_status = prefix_removal_rejected ? "runtime_rejected" : "prefix_prefill_failed";
        if (!stop_requested() && common_prefix > 0) {
            log_debug("Prefill completo tras invalidar el prefijo KV");
            common_prefix = 0;
            if (!decode_prompt_from(0)) result.success = false;
        } else {
            result.success = false;
        }
        if (!result.success) {
            if (!stop_requested()) {
                result.termination.end = GenerationEnd::prefill_error;
                result.error = "Error decodificando prompt";
            }
            clear_context_memory();
            finish_prefill();
            result.resource_metrics = resource_plan_;
            return result;
        }
    }
    finish_prefill();
    result.prompt_evaluation_complete = true;
    result.tokens_reused = static_cast<int>(common_prefix);
    if (common_prefix > 0) result.prefix_cache_status = checkpoint_restored ? "checkpoint_restored" : "reused";
    resource_plan_["prefix_checkpoint_bytes"] = checkpoint_.size();
    resource_plan_["prefix_checkpoint_tokens"] = checkpoint_tokens_;
    const auto decode_start = std::chrono::steady_clock::now();
    InferenceTraceRange decode_trace(InferenceTracePhase::decode);
    if (mtp) mtp->begin(tokens);

    // El sampler nativo de chat incorpora la gramática y sus disparadores.
    std::unique_ptr<common_sampler, decltype(&common_sampler_free)> grammar_sampler(nullptr, common_sampler_free);
    std::unique_ptr<llama_sampler, decltype(&llama_sampler_free)> sampler(nullptr, llama_sampler_free);
    if (chat && !chat->grammar().empty()) {
        common_params_sampling sampling;
        sampling.seed = config_.seed < 0 ? LLAMA_DEFAULT_SEED : static_cast<uint32_t>(config_.seed);
        sampling.top_k = config_.top_k;
        sampling.top_p = config_.top_p;
        sampling.min_p = config_.min_p;
        sampling.min_keep = 1;
        sampling.temp = config_.temperature;
        sampling.penalty_repeat = config_.repeat_last_n == 0 ? 1.0f : config_.repeat_penalty;
        sampling.penalty_present = config_.presence_penalty;
        sampling.penalty_freq = config_.frequency_penalty;
        sampling.penalty_last_n = config_.repeat_last_n == -1 ||
            (config_.repeat_last_n == 0 && (config_.presence_penalty != 0.0f || config_.frequency_penalty != 0.0f))
            ? static_cast<int>(llama_n_ctx(ctx_)) : config_.repeat_last_n;
        sampling.samplers = {COMMON_SAMPLER_TYPE_PENALTIES, COMMON_SAMPLER_TYPE_TOP_K,
                             COMMON_SAMPLER_TYPE_TOP_P, COMMON_SAMPLER_TYPE_MIN_P,
                             COMMON_SAMPLER_TYPE_TEMPERATURE};
        chat->apply_sampling(sampling);
        grammar_sampler.reset(common_sampler_init(model_, sampling));
    } else {
        sampler.reset(create_sampler());
    }
    if (!grammar_sampler && !sampler) {
        clear_context_memory();
        result.success = false;
        result.error = "No se pudo inicializar el sampler";
        result.resource_metrics = resource_plan_;
        return result;
    }

    // Generar tokens
    int n_generated = 0;
    const int remaining_context = n_ctx - result.tokens_prompt;
    const int max_tokens = std::min(config_.max_tokens, remaining_context);
    result.termination.end = remaining_context < config_.max_tokens
        ? GenerationEnd::context_limit : GenerationEnd::token_limit;
    const llama_vocab* vocab = llama_model_get_vocab(model_);
    llama_token eos = llama_vocab_eos(vocab);

    for (int i = 0; i < max_tokens; ++i) {
        if (stop_requested()) break;
        const int row = mtp ? mtp->logits_row() : -1;
        const llama_token token = grammar_sampler
            ? common_sampler_sample(grammar_sampler.get(), ctx_, row)
            : llama_sampler_sample(sampler.get(), ctx_, row);

        if (llama_vocab_is_eog(vocab, token) || token == eos) {
            result.termination = {GenerationEnd::eog, token};
            break;
        }
        if (grammar_sampler) common_sampler_accept(grammar_sampler.get(), token, true);

        ++n_generated;
        if (n_generated == 1) {
            result.first_token_time_ms = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start).count();
        }
        if (stop_requested()) break;
        if (const auto stop = callback(token, token_to_string(token, chat != nullptr))) {
            result.termination.end = *stop;
            if (*stop == GenerationEnd::stop_sequence) result.termination.terminal_token = token;
            result.success = generation_finished(*stop);
            break;
        }
        // El último token no necesita logits para una iteración que no ocurrirá.
        if (i + 1 == max_tokens) break;
        if (mtp) {
            if (mtp->advance(tokens, token, max_tokens - i - 1)) continue;
            result.success = false;
            result.termination.end = GenerationEnd::decode_error;
            result.error = "MTP verification or rollback failed";
            break;
        }

        // Preparar batch para siguiente token
        batch.clear();
        batch.add(token, result.tokens_prompt + i, 0, true);

        if (llama_process(ctx_, LLAMA_PROCESS_TYPE_DECODE, batch.get()) != 0) {
            result.success = false;
            result.termination.end = cancel && cancel->load() ? GenerationEnd::cancelled : GenerationEnd::decode_error;
            result.error = cancel && cancel->load() ? "Cancelado" :
                "Error durante generacion en token " + std::to_string(i);
            break;
        }
        // Match the token identity to the state actually advanced by llama_process.
        // EOG, callback stops and the final undecoded budget token never reach here.
        tokens.push_back(token);
    }

    stop_requested();
    // Preserve the exact decoded prefix, including generated tokens in the KV state.
    // Recurrent models cannot roll back to the old prompt after each continuation.
    // A changed template or content still goes through seq_rm and its clean fallback.
    if (mtp) {
        resource_plan_["speculative_metrics"] = mtp->metrics();
        mtp.reset();
        clear_context_memory();
    } else if (result.success) {
        last_tokens_ = std::move(tokens);
    } else {
        clear_context_memory();
    }

    auto end = std::chrono::steady_clock::now();
    decode_trace.finish();
    result.tokens_generated = n_generated;
    result.decode_time_ms = std::chrono::duration<double, std::milli>(end - decode_start).count();
    if (result.decode_time_ms > 0 && n_generated > 0)
        result.decode_tokens_per_second = n_generated * 1000.0 / result.decode_time_ms;
    result.generation_time_ms = std::chrono::duration<double, std::milli>(end - start).count();
    if (resource_plan_.is_object()) {
        const auto used = result.success ? static_cast<uint32_t>(last_tokens_.size()) : 0u;
        resource_plan_["used_context_tokens"] = used;
        resource_plan_["available_context_tokens"] = llama_n_ctx_seq(ctx_) > used ? llama_n_ctx_seq(ctx_) - used : 0;
        result.resource_metrics = resource_plan_;
    }

    if (result.tokens_generated > 0 && result.success) {
        double tokens_per_sec = result.decode_tokens_per_second;
        log_debug("Generacion completada: " + std::to_string(n_generated) +
                  " tokens en " + std::to_string(static_cast<int>(result.generation_time_ms)) +
                  "ms (decode " + std::to_string(static_cast<int>(tokens_per_sec)) + " t/s)");
    }

    return result;
}

std::string LLMEngine::model_name() const {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    return model_name_;
}

int LLMEngine::context_length() const {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    if (ctx_) return llama_n_ctx(ctx_);
    return config_.n_ctx;
}

bool LLMEngine::try_get_status(bool& loaded, std::string& model_name) const {
    if (!state_mutex_.try_lock()) {
        return false;
    }

    loaded = (model_ != nullptr && ctx_ != nullptr);
    model_name = model_name_;
    state_mutex_.unlock();
    return true;
}

std::optional<LLMRuntimeInfo> LLMEngine::try_runtime_info() const {
    std::unique_lock<std::recursive_mutex> lock(state_mutex_, std::try_to_lock);
    if (!lock || !ctx_ || !model_) return std::nullopt;
    const bool gpu_supported = llama_supports_gpu_offload();
    const int layers = llama_model_n_layer(model_);
    const int estimated = !gpu_supported ? 0 : config_.n_gpu_layers < 0
        ? layers : std::min(config_.n_gpu_layers, layers);

    LLMRuntimeInfo info;
    info.max_tokens = config_.max_tokens;
    info.n_ctx = static_cast<int>(llama_n_ctx(ctx_));
    info.n_batch = static_cast<int>(llama_n_batch(ctx_));
    info.n_ubatch = static_cast<int>(llama_n_ubatch(ctx_));
    info.gpu_layers_requested = resource_plan_.is_object()
        ? resource_plan_.value("gpu_layers_requested", config_.n_gpu_layers) : config_.n_gpu_layers;
    info.gpu_layers_estimated = estimated;
    info.mode = estimated > 0 ? "gpu_requested" : "cpu";
    info.resource_plan = resource_plan_;
    if (config_.configured_gpu_layers > 0 && !gpu_supported) {
        info.fallback_reason = "gpu_unavailable";
    } else if (config_.configured_gpu_layers > 0 && config_.n_gpu_layers != config_.configured_gpu_layers) {
        info.fallback_reason = estimated > 0 ? "reduced_gpu_layers" : "cpu_after_gpu_selection";
    }
    return info;
}

json LLMEngine::resource_plan() const {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    return resource_plan_;
}

int LLMEngine::count_tokens(const std::string& text) const {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    if (!model_) return -1;
    if (text.empty()) return 0;
    const llama_vocab* vocab = llama_model_get_vocab(model_);
    // llama_tokenize con buffer nulo devuelve -n_tokens_reales.
    int n = llama_tokenize(vocab, text.c_str(), static_cast<int32_t>(text.size()),
                           nullptr, 0, /*add_bos=*/false, /*parse_special=*/false);
    return n < 0 ? -n : n;
}

LLMResult LLMEngine::warmup(const std::atomic<bool>* cancel) {
    std::unique_lock<std::recursive_mutex> lock(state_mutex_, std::defer_lock);
    if (!cancel) lock.lock();
    else {
        while (!lock.try_lock()) {
            if (cancel->load()) { LLMResult r; r.success = false; r.error = "Cancelado"; return r; }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    if (cancel && cancel->load()) { LLMResult r; r.success = false; r.error = "Cancelado"; return r; }
    struct RestoreMaxTokens {
        int& target;
        int original;
        ~RestoreMaxTokens() { target = original; }
    } restore{config_.max_tokens, config_.max_tokens};
    config_.max_tokens = 1;
    return generate_streaming("Hola", nullptr, cancel);
}

void LLMEngine::apply_sampling_config(const LLMConfig& config) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.temperature = config.temperature;
    config_.top_p = config.top_p;
    config_.top_k = config.top_k;
    config_.min_p = config.min_p;
    config_.repeat_penalty = config.repeat_penalty;
    config_.presence_penalty = config.presence_penalty;
    config_.frequency_penalty = config.frequency_penalty;
    config_.repeat_last_n = config.repeat_last_n;
    config_.max_tokens = config.max_tokens;
    config_.seed = config.seed;
}

void LLMEngine::set_temperature(float temp) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.temperature = temp;
}
void LLMEngine::set_top_p(float top_p) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.top_p = top_p;
}
void LLMEngine::set_max_tokens(int max_tokens) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.max_tokens = max_tokens;
}
void LLMEngine::set_top_k(int v) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.top_k = v;
}
void LLMEngine::set_min_p(float v) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.min_p = v;
}
void LLMEngine::set_repeat_penalty(float v) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.repeat_penalty = v;
}
void LLMEngine::set_repeat_last_n(int v) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.repeat_last_n = v;
}

} // namespace alfred
