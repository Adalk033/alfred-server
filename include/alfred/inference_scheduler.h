#pragma once
#include "alfred/inference_request.h"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <chrono>

namespace alfred {
// One active local inference; FIFO waiters. A lease releases even if preparation,
// streaming, disconnect or generation throws. Never retries an execution.
class InferenceScheduler {
    std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<uint64_t> waiting_;
    uint64_t sequence_ = 0;
    bool active_ = false;

  public:
    struct Lease {
        InferenceScheduler &owner;
        explicit Lease(InferenceScheduler &value) : owner(value) {}
        ~Lease() {
            std::lock_guard lock(owner.mutex_);
            owner.active_ = false;
            owner.changed_.notify_all();
        }
        Lease(const Lease &) = delete;
    };
    std::unique_ptr<Lease> acquire(size_t limit, std::chrono::steady_clock::time_point deadline,
                                   const std::function<bool()> &alive) {
        std::unique_lock lock(mutex_);
        if (waiting_.size() >= limit)
            throw RequestError("Local inference queue is full", {}, "server_busy", 429);
        const auto ticket = ++sequence_;
        waiting_.push_back(ticket);
        try {
            while (true) {
                if (alive && !alive())
                    throw RequestError("Request cancelled", {}, "cancelled", 499);
                if (std::chrono::steady_clock::now() >= deadline)
                    throw RequestError("Request timed out", {}, "request_timeout", 504);
                if (!active_ && waiting_.front() == ticket) {
                    auto result = std::make_unique<Lease>(*this);
                    waiting_.pop_front();
                    active_ = true;
                    return result;
                }
                changed_.wait_for(lock, std::chrono::milliseconds(10));
            }
        } catch (...) {
            std::erase(waiting_, ticket);
            changed_.notify_all();
            throw;
        }
    }
    json snapshot() {
        std::lock_guard lock(mutex_);
        return {{"active", active_ ? 1 : 0}, {"queued", waiting_.size()}};
    }
    size_t queued() {
        std::lock_guard lock(mutex_);
        return waiting_.size();
    }
};
} // namespace alfred
