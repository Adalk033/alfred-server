#pragma once
#include "alfred/inference_request.h"
#include "alfred/server_store.h"
#include <httplib.h>
#include <map>
#include <chrono>

namespace alfred {
struct RegisteredModel {
    std::string id;
    LLMConfig config;
    json capabilities = nullptr;
};
class LocalInferenceService {
public:
    struct Prepared {
        LocalInferenceService& service;
        std::unique_lock<std::timed_mutex> lock;
        InferenceRequest request;
        std::chrono::steady_clock::time_point started;
        Prepared(LocalInferenceService& owner,std::unique_lock<std::timed_mutex> lease,InferenceRequest input);
        ChatResult run(const TokenCallback& callback={},const std::function<bool()>& alive={});
    };
    void register_model(RegisteredModel model);
    json models() const;
    json model(const std::string& id) const;
    std::shared_ptr<Prepared> prepare(const json& body,const std::string& scope,const std::function<bool()>& alive={});
    void unload();
    LLMConfig defaults;
    int output_limit=8192;
    int queue_limit=8;
    int timeout_seconds=120;
private:
    mutable std::mutex registry_mutex_;
    std::map<std::string,RegisteredModel> registry_;
    std::timed_mutex execution_;
    std::atomic<int> queued_{0};
    LLMEngine engine_;
    std::string loaded_;
};
json inference_error(const RequestError& error);
json completion_result(const ChatResult& result,const InferenceRequest& request,const std::string& id,int64_t created);
using Authorizer=std::function<Principal(const httplib::Request&,const std::string&)>;
void register_inference_endpoints(httplib::Server& http,LocalInferenceService& service,const Authorizer& authorize);
}
