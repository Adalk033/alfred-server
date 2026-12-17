#pragma once
#include "alfred/hf_transport.h"
#include "alfred/inference_service.h"
#include <condition_variable>
#include <thread>

namespace alfred {
bool safe_model_path(const std::filesystem::path &path, const std::vector<std::filesystem::path> &roots);
json inspect_gguf(const std::filesystem::path &path, const std::string &first_architecture = {});
class ModelManager {
  public:
    ModelManager(ServerStore &store, LocalInferenceService &inference,
                 std::vector<std::filesystem::path> import_roots = {},
                 std::unique_ptr<HfTransport> transport = {});
    ~ModelManager();
    json import_model(const std::filesystem::path &path, const std::string &id = {},
                      const json &source = json{{"kind", "LocalFile"}}, bool managed = false,
                      const std::function<void()> &tick = {}, const json &expected_files = json::array());
    void request_stop() {
        stopping_.store(true);
        changed_.notify_all();
    }
    json models();
    json model(const std::string &admin_id);
    void remove(const std::string &admin_id, bool delete_file);
    void load(const std::string &admin_id);
    void unload(const std::string &admin_id);
    json plan(const std::string &admin_id);
    json configuration(const std::string &admin_id);
    json preview(const std::string &admin_id, const json &patch);
    json calibration(const std::string &admin_id);
    json calibrate(const std::string &admin_id, const Principal &user,
                   const std::function<bool()> &connected, const std::function<void()> &reauthorize,
                   const std::string &workload = "short_chat", int budget = 96, const json& candidate = json::object(),
                   std::optional<uint64_t> expected_revision = {}, int timeout_seconds = 180);
    json cancel_calibration(const std::string &admin_id);
    json settings(const std::string &admin_id, const json &patch);
    json search(const std::string &query);
    json files(const std::string &repo, const std::string &revision = "main");
    json download(const json &input, const std::string &owner);
    json downloads();
    json download_job(const std::string &id);
    json control(const std::string &id, const std::string &action);

  private:
    ServerStore &store_;
    LocalInferenceService &inference_;
    std::vector<std::filesystem::path> roots_;
    std::unique_ptr<HfTransport> http_;
    std::mutex network_mutex_;
    std::recursive_mutex mutex_;
    std::condition_variable_any changed_;
    std::jthread worker_;
    std::atomic<bool> stopping_{false};
    std::map<std::string, int> actions_;
    std::string calibrating_model_;
    std::atomic<bool> cancel_calibration_{false};
    json calibration_identity(const json &manifest) const;
    json capability_identity(const json &manifest) const;
    json sanitized_model(json manifest) const;
    LLMConfig baseline_configuration(const json &manifest) const;
    json patched_configuration(json manifest, const json &patch) const;
    json calibration_for_manifest(const json &manifest) const;
    void apply_calibration(LLMConfig &config, const json &manifest, const json &record) const;
    void require_no_calibration() const {
        if (!calibrating_model_.empty())
            throw RequestError("Administrative calibration is active", {}, "calibration_busy", 409);
    }
    void activate(const json &manifest);
    void worker();
    void transfer(json job);
};
void register_model_endpoints(httplib::Server &http, ModelManager &manager, const Authorizer &authorize);
} // namespace alfred
