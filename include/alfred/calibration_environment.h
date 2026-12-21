#pragma once
#include "alfred/server_security.h"
#include <nlohmann/json.hpp>
#include <functional>
#include <optional>

namespace alfred {
// Capture once at process startup. Only allowlisted execution controls are
// queried; values are hashed and never exposed as arbitrary environment text.
inline nlohmann::json native_environment_fingerprint(
    const std::function<std::optional<std::string>(const char*)>& read) {
    auto result = nlohmann::json::object();
    for (const auto* name : {"GGML_OP_OFFLOAD_MIN_BATCH", "GGML_CUDA_CUBLAS_COMPUTE_TYPE",
                             "GGML_CUDA_GRAPH_OPT", "GGML_CUDA_GRAPH_CHUNK_SIZE", "GGML_CUDA_PDL",
                             "OMP_WAIT_POLICY", "OMP_NUM_THREADS",
                             "OMP_PROC_BIND", "OMP_PLACES", "OMP_DYNAMIC", "OMP_THREAD_LIMIT"}) {
        const auto value = read(name);
        result[name] = value ? nlohmann::json(sha256_text(*value)) : nlohmann::json(nullptr);
    }
    return result;
}
} // namespace alfred
