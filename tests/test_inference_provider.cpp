#include "mock_provider.h"
#include "alfred/inference_service.h"
#include <thread>
#include <future>
#include <iostream>
using namespace alfred;
void check(bool ok) {
    if (!ok)
        throw std::runtime_error("provider/scheduler assertion failed");
}
template <class F> void rejects(F action, int status) {
    try {
        action();
    } catch (const RequestError &error) {
        check(error.status == status);
        return;
    }
    throw std::runtime_error("Expected request error");
}
int main() {
    test::MockProvider mock;
    LocalInferenceService local;
    LocalProvider provider(local);
    InferenceRouter router;
    router.add(provider);
    router.add(mock);
    bool duplicate = false;
    try {
        router.add(mock);
    } catch (const std::invalid_argument &) {
        duplicate = true;
    }
    check(duplicate);
    json body = {{"model", "mock/fixture"},
                 {"messages", json::array({{{"role", "user"}, {"content", "hello"}}})},
                 {"temperature", 0},
                 {"seed", 0}};
    auto prepared = router.prepare(body, "key-a");
    check(prepared->request.explicit_sampling.contains("seed"));
    std::string streamed;
    auto result = prepared->run(
        [&](const std::string &part) {
            streamed += part;
            return true;
        },
        {});
    check(streamed == "fixture" &&
          completion_result(result, prepared->request, "test", 0)["usage"]["total_tokens"] == 4);
    body["model"] = "local/missing";
    rejects([&] { router.prepare(body, "key-a"); }, 404);
    body["model"] = "other/missing";
    rejects([&] { router.prepare(body, "key-a"); }, 404);
    check(mock.executions == 1); // Failure cannot route to another provider.
    rejects([&] { prepared->run({}, [] { return false; }); }, 499);
    prepared->request.chat.tool_choice = "required";
    rejects([&] { completion_result(result, prepared->request, "test", 0); }, 502);
    prepared->request.chat.tool_choice = "auto";
    prepared->request.chat.tools = {{"test", "", {{"type", "object"}, {"properties", json::object()}}}};
    result.tool_calls = {{"duplicate", "test", json::object()}, {"duplicate", "test", json::object()}};
    auto calls =
        completion_result(result, prepared->request, "test", 0)["choices"][0]["message"]["tool_calls"];
    check(calls[0]["id"] != calls[1]["id"]);
    prepared->request.chat.parallel_tool_calls = false;
    rejects([&] { completion_result(result, prepared->request, "test", 0); }, 502);

    InferenceScheduler scheduler;
    auto deadline = [] { return std::chrono::steady_clock::now() + std::chrono::seconds(5); };
    auto first = scheduler.acquire(4, deadline(), {});
    std::vector<int> order;
    std::mutex results;
    std::vector<std::future<void>> workers;
    for (int i = 0; i < 3; ++i) {
        workers.push_back(std::async(std::launch::async, [&, i] {
            auto lease = scheduler.acquire(3, deadline(), {});
            std::lock_guard lock(results);
            order.push_back(i);
        }));
        while (scheduler.queued() != size_t(i + 1))
            std::this_thread::yield();
    }
    rejects([&] { scheduler.acquire(3, deadline(), {}); }, 429);
    first.reset();
    for (auto &worker : workers)
        worker.get();
    check(order == std::vector<int>({0, 1, 2}));
    auto held = scheduler.acquire(1, deadline(), {});
    rejects(
        [&] { scheduler.acquire(1, std::chrono::steady_clock::now() + std::chrono::milliseconds(20), {}); },
        504);
    rejects([&] { scheduler.acquire(1, deadline(), [] { return false; }); }, 499);
    check(scheduler.queued() == 0);
    held.reset();
    check(bool(scheduler.acquire(1, deadline(), {})));
    std::cout << "Provider routing, streaming, tools, cancellation, bounded FIFO: PASS\n";
    return 0;
}
