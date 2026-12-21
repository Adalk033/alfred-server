#pragma once

#ifdef ALFRED_INFERENCE_TRACE
#if defined(_WIN32) && !defined(NOMINMAX)
#define NOMINMAX
#endif
#include <nvtx3/nvToolsExt.h>
#endif

namespace alfred {
enum class InferenceTracePhase { model_load, prefill, decode };

// Diagnostic builds only. Fixed labels carry no prompts, tokens, paths, keys,
// model names or request identifiers. Normal builds compile these scopes away.
class InferenceTraceRange {
public:
    explicit InferenceTraceRange(InferenceTracePhase phase) {
#ifdef ALFRED_INFERENCE_TRACE
        const char *label = phase == InferenceTracePhase::model_load ? "alfred.model_load" :
                            phase == InferenceTracePhase::prefill ? "alfred.prefill" : "alfred.decode";
        nvtxRangePushA(label);
#else
        (void)phase;
#endif
    }
    ~InferenceTraceRange() { finish(); }
    InferenceTraceRange(const InferenceTraceRange &) = delete;
    InferenceTraceRange &operator=(const InferenceTraceRange &) = delete;
    void finish() {
#ifdef ALFRED_INFERENCE_TRACE
        if (active_) { nvtxRangePop(); active_ = false; }
#endif
    }
private:
#ifdef ALFRED_INFERENCE_TRACE
    bool active_ = true;
#endif
};
} // namespace alfred
