#pragma once
#include "alfred/inference_request.h"
#include <memory>
#include <map>

namespace alfred {
// Providers receive validated internal requests. They never receive an HTTP DTO,
// credentials, client history storage or permission to execute tools.
struct ProviderExecution {
    InferenceRequest request;
    std::optional<int> prompt_tokens;
    json preparation_metrics = json::object();
    explicit ProviderExecution(InferenceRequest input) : request(std::move(input)) {}
    virtual ~ProviderExecution() = default;
    virtual ChatResult run(const TokenCallback &callback = {}, const std::function<bool()> &alive = {}) = 0;
};
class InferenceProvider {
  public:
    virtual ~InferenceProvider() = default;
    virtual std::string name() const = 0;
    virtual std::string canonical_id(const std::string &id) const { return id; }
    virtual json models() const = 0;
    virtual json model(const std::string &id) const = 0;
    virtual std::shared_ptr<ProviderExecution> prepare(InferenceRequest request, const std::string &scope,
                                                       const std::function<bool()> &alive) = 0;
};
class InferenceRouter {
  public:
    LLMConfig defaults;
    int output_limit = 8192;
    void add(InferenceProvider &provider);
    std::string canonical_id(const std::string &id) const;
    json models() const;
    json model(const std::string &id) const;
    std::shared_ptr<ProviderExecution> prepare(const json &body, const std::string &scope,
                                               const std::function<bool()> &alive = {});

  private:
    std::map<std::string, InferenceProvider *> providers_;
    InferenceProvider &resolve(const std::string &id) const;
};
} // namespace alfred
