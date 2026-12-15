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
    // No weights are needed: validation holds the execution lease while the
    // next request queues, then controlled errors reveal which revision ran.
    {
        LocalInferenceService service;
        std::promise<void> entered, release, queued;
        auto ready = entered.get_future();
        auto released = release.get_future().share();
        auto waiter_ready = queued.get_future();
        std::atomic<int> validations{0};
        std::atomic<bool> announced{false};
        RegisteredModel old;
        old.id = "local/revision-test";
        old.revision = 1;
        old.validate = [&] {
            if (validations.fetch_add(1) == 0) {
                entered.set_value();
                check(released.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
            }
            throw RequestError("old revision", {}, "old_revision", 409);
        };
        service.register_model(old);
        const json input = {{"model", old.id},
            {"messages", json::array({{{"role", "user"}, {"content", "fixture"}}})}};
        auto active = std::async(std::launch::async, [&] {
            rejects([&] { service.prepare(input, "key-a"); }, 409);
        });
        check(ready.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
        auto waiter = std::async(std::launch::async, [&] {
            rejects([&] { service.prepare(input, "key-b", [&] {
                if (!announced.exchange(true)) queued.set_value();
                return true;
            }); }, 410);
        });
        check(waiter_ready.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
        auto current = old;
        current.revision = 2;
        current.validate = [] { throw RequestError("current revision", {}, "new_revision", 410); };
        service.register_model(std::move(current));
        release.set_value();
        active.get();
        waiter.get();
        check(validations.load() == 1);
    }
    {
        LocalInferenceService service;
        auto lease = service.begin_calibration(LLMConfig{});
        check(service.status()["state"] == "calibrating");
        auto other = std::async(std::launch::async, [&] {
            rejects([&] { service.unload(); }, 409);
            rejects([&] { service.unload_model("missing"); }, 409);
            rejects([&] { service.register_model(RegisteredModel{}); }, 409);
            rejects([&] { service.unregister_model("missing"); }, 409);
            rejects([&] { service.resource_plan("missing"); }, 409);
            rejects([&] { service.token_budget(json::object()); }, 409);
            rejects([&] { service.begin_calibration(LLMConfig{}); }, 409);
            rejects([&] { service.prepare({{"model","local/test"}, {"messages",json::array({
                {{"role","user"},{"content","public fixture"}}})}}, "external"); }, 409);
        });
        other.get();
        lease.reset();
        auto released = std::async(std::launch::async, [&] { service.unload(); });
        released.get();
        check(service.status()["state"] == "idle");
    }
    std::cout << "Provider routing, streaming, tools, cancellation, bounded FIFO: PASS\n";
    return 0;
}
