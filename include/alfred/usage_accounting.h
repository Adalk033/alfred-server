#pragma once
#include "alfred/server_store.h"
#include "alfred/inference_provider.h"
#include <chrono>
namespace alfred {
class UsageAccounting {
    ServerStore &store_;
    std::string id_;
    int64_t minute_limit_, month_limit_, request_limit_, output_limit_;
    bool settled_ = false;
    bool reserved_ = false;
    bool started_ = false;
    json preparation_ = json::object();
    std::chrono::steady_clock::time_point began_ = std::chrono::steady_clock::now();

  public:
    UsageAccounting(ServerStore &store, const Principal &principal, std::string id, const std::string &model);
    ~UsageAccounting();
    void reserve(const ProviderExecution &execution);
    void finish(const ChatResult &result);
    void fail(const std::string &code);
    ChatResult run(ProviderExecution &execution, const TokenCallback &callback,
                   const std::function<bool()> &alive);
};
} // namespace alfred
