#pragma once
#include "alfred/inference_request.h"
#include "alfred/inference_provider.h"
#include "alfred/inference_scheduler.h"
#include "alfred/server_store.h"
#include <chrono>
#include <httplib.h>
#include <map>
#include <shared_mutex>

namespace alfred {
struct RegisteredModel {
    std::string id;
    LLMConfig config;
    json capabilities = nullptr;
    uint64_t revision = 0;
    std::function<void()> validate;
    json metadata = json::object();
    json persistent_defaults = json::object();
    json resource_preferences = json::object();
    std::string public_id;
    std::string display_name;
    json effective_context = nullptr;
    json context_plan = nullptr;
    int previous_context = 0;
    int persisted_context = 0;
    std::function<void(int, const json &)> observe_context;
};
class LocalInferenceService {
  public:
    struct Prepared : ProviderExecution {
        LocalInferenceService &service;
        std::shared_lock<std::shared_mutex> administrative_slot;
        std::unique_ptr<InferenceScheduler::Lease> slot;
        std::unique_lock<std::timed_mutex> lock;
        std::chrono::steady_clock::time_point started;
        Prepared(LocalInferenceService &owner, std::unique_ptr<InferenceScheduler::Lease> admission,
                 std::unique_lock<std::timed_mutex> lease, InferenceRequest input,
                 std::chrono::steady_clock::time_point began);
        ChatResult run(const TokenCallback &callback = {}, const std::function<bool()> &alive = {}) override;
    };
    class CalibrationLease {
        LocalInferenceService& service_;
        std::unique_lock<std::shared_mutex> lock_;
      public:
        CalibrationLease(LocalInferenceService& service, LLMConfig config);
        ~CalibrationLease();
        CalibrationLease(const CalibrationLease&) = delete;
    };
    std::unique_ptr<CalibrationLease> begin_calibration(LLMConfig config) {
        return std::make_unique<CalibrationLease>(*this, std::move(config));
    }
    void register_model(RegisteredModel model);
    std::string canonical_id(const std::string &id) const;
    json models() const;
    json model(const std::string &id) const;
    std::shared_ptr<Prepared> prepare(const json &body, const std::string &scope,
                                      const std::function<bool()> &alive = {});
    std::shared_ptr<Prepared> prepare_request(InferenceRequest request, const std::string &scope,
                                              const std::function<bool()> &alive = {});
    void unload();
    void unload_model(const std::string &id);
    void request_stop() { stopping_.store(true); }
    void unregister_model(const std::string &id);
    json status();
    json scheduler_status() { return scheduler_.snapshot(); }
    json token_budget(const json &body);
    json resource_plan(const std::string &id, std::optional<int> context = {});
    json preview_resource_plan(const std::string &id, LLMConfig config);
    json configuration(const std::string &id);
    void unload_if_idle(int seconds);
    std::function<json()> calibration_environment;
    LLMConfig defaults;
    bool cpu_only = false;
    int output_limit = 8192;
    int queue_limit = 8;
    int timeout_seconds = 120;

  private:
    std::shared_lock<std::shared_mutex> ordinary_access();
    std::shared_mutex administrative_;
    std::atomic<bool> calibrating_{false};
    inline static thread_local LocalInferenceService* calibration_owner_ = nullptr;
    std::optional<LLMConfig> calibration_config_;
    void clear_loaded_context();
    mutable std::mutex registry_mutex_;
    uint64_t registry_epoch_ = 0;
    // One advisory query only. Never used by the engine load path.
    uint64_t estimate_epoch_ = 0;
    std::string estimate_id_;
    int estimate_context_ = -1;
    std::chrono::steady_clock::time_point estimated_at_{};
    json last_estimate_ = nullptr;
    std::map<std::string, RegisteredModel> registry_;
    std::timed_mutex execution_;
    InferenceScheduler scheduler_;
    std::atomic<bool> stopping_{false};
    LLMEngine engine_;
    std::string loaded_;
    uint64_t loaded_revision_ = 0;
    std::chrono::steady_clock::time_point last_activity_ = std::chrono::steady_clock::now();
};
class LocalProvider final : public InferenceProvider {
    LocalInferenceService &service_;

  public:
    explicit LocalProvider(LocalInferenceService &service) : service_(service) {}
    std::string name() const override { return "local"; }
    std::string canonical_id(const std::string &id) const override { return service_.canonical_id(id); }
    json models() const override { return service_.models(); }
    json model(const std::string &id) const override { return service_.model(id); }
    std::shared_ptr<ProviderExecution> prepare(InferenceRequest request, const std::string &scope,
                                               const std::function<bool()> &alive) override {
        return service_.prepare_request(std::move(request), scope, alive);
    }
};
json inference_error(const RequestError &error);
json completion_result(const ChatResult &result, const InferenceRequest &request, const std::string &id,
                       int64_t created);
using Authorizer = std::function<Principal(const httplib::Request &, const std::string &)>;
void register_inference_endpoints(httplib::Server &http, InferenceRouter &service,
                                  const Authorizer &authorize, ServerStore &store);
} // namespace alfred
