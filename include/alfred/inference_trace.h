#pragma once

#ifdef ALFRED_INFERENCE_TRACE
#if defined(_WIN32) && !defined(NOMINMAX)
#define NOMINMAX
#endif
#include <nvtx3/nvToolsExt.h>
#ifdef _WIN32
#include <windows.h>
#include <cstdint>
#endif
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
#ifdef _WIN32
        process_start_ = process_times();
        thread_start_ = thread_times();
#endif
#else
        (void)phase;
#endif
    }
    ~InferenceTraceRange() { finish(); }
    InferenceTraceRange(const InferenceTraceRange &) = delete;
    InferenceTraceRange &operator=(const InferenceTraceRange &) = delete;
    void finish() {
#ifdef ALFRED_INFERENCE_TRACE
        if (active_) {
#ifdef _WIN32
            // These counters measure CPU accounting, not the wall-clock gaps
            // between CUDA APIs. The process includes every worker thread.
            const auto process_end = process_times();
            const auto thread_end = thread_times();
            emit_times(process_start_, process_end, "alfred.cpu.process.user_100ns",
                       "alfred.cpu.process.kernel_100ns");
            emit_times(thread_start_, thread_end, "alfred.cpu.thread.user_100ns",
                       "alfred.cpu.thread.kernel_100ns");
#endif
            nvtxRangePop(); active_ = false;
        }
#endif
    }
private:
#ifdef ALFRED_INFERENCE_TRACE
    bool active_ = true;
#ifdef _WIN32
    struct CpuTimes { uint64_t user = 0, kernel = 0; bool valid = false; };
    static uint64_t ticks(FILETIME time) {
        return (static_cast<uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
    }
    static CpuTimes process_times() {
        FILETIME created{}, exited{}, kernel{}, user{};
        const bool valid = GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user) != 0;
        return {ticks(user), ticks(kernel), valid};
    }
    static CpuTimes thread_times() {
        FILETIME created{}, exited{}, kernel{}, user{};
        const bool valid = GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user) != 0;
        return {ticks(user), ticks(kernel), valid};
    }
    static void emit_counter(const char* label, uint64_t value) {
        nvtxEventAttributes_t event{};
        event.version = NVTX_VERSION;
        event.size = NVTX_EVENT_ATTRIB_STRUCT_SIZE;
        event.messageType = NVTX_MESSAGE_TYPE_ASCII;
        event.message.ascii = label;
        event.payloadType = NVTX_PAYLOAD_TYPE_UNSIGNED_INT64;
        event.payload.ullValue = value;
        nvtxMarkEx(&event);
    }
    static void emit_times(CpuTimes start, CpuTimes end, const char* user, const char* kernel) {
        if (!start.valid || !end.valid || end.user < start.user || end.kernel < start.kernel) return;
        emit_counter(user, end.user - start.user);
        emit_counter(kernel, end.kernel - start.kernel);
    }
    CpuTimes process_start_, thread_start_;
#endif
#endif
};
} // namespace alfred
