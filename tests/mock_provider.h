#pragma once
#include "alfred/inference_provider.h"
namespace alfred::test {
// Test-only, no HTTP client, never registered by the production binary.
class MockProvider final : public InferenceProvider {
    struct Execution : ProviderExecution {
        explicit Execution(InferenceRequest request) : ProviderExecution(std::move(request)) {}
        ChatResult run(const TokenCallback &callback, const std::function<bool()> &alive) override {
            if (alive && !alive())
                throw RequestError("Cancelled", {}, "cancelled", 499);
            ChatResult result;
            result.inference.success = true;
            result.inference.termination.end = GenerationEnd::eog;
            result.inference.text = "fixture";
            result.inference.tokens_prompt = 3; // Fixture counts, never a real tokenizer claim.
            result.inference.tokens_generated = 1;
            if (callback && !callback(result.inference.text))
                throw RequestError("Disconnected", {}, "cancelled", 499);
            return result;
        }
    };

  public:
    int executions = 0;
    std::string name() const override { return "mock"; }
    json models() const override {
        return {{"object", "list"}, {"data", json::array({model("mock/fixture")})}};
    }
    json model(const std::string &id) const override {
        if (id != "mock/fixture")
            throw RequestError("Missing fixture", "model", "model_not_found", 404);
        return {
            {"id", id},
            {"object", "model"},
            {"owned_by", "mock"},
            {"alfred", {{"provider", "mock"}, {"capabilities", {{"text", true}, {"tool_calls", false}}}}}};
    }
    std::shared_ptr<ProviderExecution> prepare(InferenceRequest request, const std::string &,
                                               const std::function<bool()> &alive) override {
        if (!request.chat.tools.empty())
            throw RequestError("Tools unsupported", "tools", "unsupported_capability");
        if (alive && !alive())
            throw RequestError("Cancelled", {}, "cancelled", 499);
        ++executions;
        return std::make_shared<Execution>(std::move(request));
    }
};
} // namespace alfred::test
