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

    // Size-only callers cannot know KV, recurrent state, compute buffers,
    // repacking or mmap residency. Report the serialized weights baseline;
    // never infer a context budget or a placement from a universal formula.
    if (model_bytes > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) {
        result.reasons.emplace_back("model_size_out_of_range");
        return result;
    }
    result.estimated_memory_bytes = model_bytes;
    result.reasons.emplace_back("serialized_weights_only_not_total_memory");
    result.reasons.emplace_back("model_architecture_required_for_fit");
    if (!hardware.gpu_available) {
        result.mode = "cpu";
        if (!hardware.ram_available_bytes) result.reasons.emplace_back("ram_unknown");
        return result;
    }
    if (hardware.gpu_count != 1 || !hardware.gpu_free_bytes || !hardware.gpu_total_bytes) {
        result.reasons.emplace_back("gpu_memory_or_device_unknown");
    }
    return result;
}
}
