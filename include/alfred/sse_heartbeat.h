#pragma once
#include <chrono>
#include <cstddef>
#include <string_view>

namespace alfred {
// Polled by the inference thread, including prefill and hidden reasoning.
// SSE comments keep idle transports alive without exposing reasoning or authorizing tools.
class SseHeartbeat {
public:
    using Clock = std::chrono::steady_clock;
    explicit SseHeartbeat(Clock::time_point now = Clock::now()) : last_(now) {}
    template<class Writer>
    bool poll(Writer&& write, Clock::time_point now = Clock::now()) {
        if (now - last_ < std::chrono::seconds(15)) return true;
        last_ = now;
        if (!write(std::string_view(": keep-alive\n\n"))) return false;
        ++count_;
        return true;
    }
    std::size_t count() const { return count_; }
private:
    Clock::time_point last_;
    std::size_t count_ = 0;
};
} // namespace alfred
