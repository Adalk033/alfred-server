#include "alfred/gpu_manager.h"
#include <limits>

namespace alfred {
ModelFitEstimate estimate_model_fit(const HardwareMemorySnapshot& hardware,
                                    uint64_t model_bytes, int n_ctx) {
    ModelFitEstimate result;
    if (model_bytes == 0 || n_ctx <= 0) {
        result.reasons.emplace_back("model_or_context_unknown");
        return result;
    }

    // Reserva aproximada de 256 KiB por token mas 20% para pesos y trabajo.
    // La arquitectura y el tipo real de KV pueden cambiar considerablemente la cifra.
    constexpr uint64_t context_per_token = 256ULL * 1024ULL;
    const auto max = std::numeric_limits<uint64_t>::max();
    const uint64_t context = static_cast<uint64_t>(n_ctx) * context_per_token;
    if (model_bytes > max - context) {
        result.reasons.emplace_back("estimate_overflow");
        return result;
    }
    const uint64_t base = model_bytes + context;
    if (base > max - base / 5) {
        result.reasons.emplace_back("estimate_overflow");
        return result;
    }
    const uint64_t needed = base + base / 5;
    result.estimated_memory_bytes = needed;
    result.reasons.emplace_back("approximate_estimate");

    auto classify = [&](uint64_t available) {
        if (available < needed) return std::string("unlikely");
        // At least 20% additional free capacity indicates more headroom.
        return available - needed < needed / 5 ? std::string("tight") : std::string("likely_fits");
    };
    if (!hardware.gpu_available) {
        result.mode = "cpu";
        if (!hardware.ram_available_bytes) {
            result.reasons.emplace_back("ram_unknown");
            return result;
        }
        result.assessment = classify(*hardware.ram_available_bytes);
        result.reasons.emplace_back("cpu_memory_estimate");
        return result;
    }
    if (hardware.gpu_count != 1 || !hardware.gpu_free_bytes || !hardware.gpu_total_bytes) {
        result.reasons.emplace_back("gpu_memory_or_device_unknown");
        return result;
    }
    const uint64_t gpu = *hardware.gpu_free_bytes;
    if (gpu >= needed) {
        result.mode = "gpu";
        result.assessment = classify(gpu);
        result.reasons.emplace_back("gpu_memory_estimate");
        return result;
    }
    if (!hardware.ram_available_bytes) {
        result.reasons.emplace_back("ram_unknown_for_mixed");
        return result;
    }
    const uint64_t ram = *hardware.ram_available_bytes;
    if (ram >= needed || gpu == 0) {
        result.mode = "cpu";
        result.assessment = classify(ram);
        result.reasons.emplace_back("cpu_memory_estimate");
        return result;
    }
    result.mode = "mixed";
    const uint64_t combined = ram > max - gpu ? max : ram + gpu;
    // La suma no prueba que el reparto de pesos y KV sea viable.
    result.assessment = combined >= needed ? "tight" : "unlikely";
    result.reasons.emplace_back("mixed_memory_estimate");
    return result;
}
}
