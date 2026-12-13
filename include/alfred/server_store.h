#pragma once
#include "alfred/inference_request.h"
#include <SQLiteCpp/SQLiteCpp.h>
#include <filesystem>
#include <mutex>
#include <set>

namespace alfred {
struct Principal {
    std::string id;
    json metadata;
    bool has(const std::string &scope) const;
    bool allows(const std::string &model) const;
};
class ServerStore {
  public:
    explicit ServerStore(const std::filesystem::path &directory);
    Principal authenticate(const std::string &authorization);
    void rate_limit(const Principal &principal);
    json create_key(const json &options, const std::string &actor, bool bootstrap = false);
    json recover_local_admin(const json &options);
    json keys();
    json edit_key(const std::string &id, json patch, const std::string &actor);
    json key_history(const std::string &id);
    json key(const std::string &id);
    json rotate_key(const std::string &id, const std::string &actor);
    void revoke_key(const std::string &id, const std::string &actor);
    void audit(const std::string &event, const std::string &actor, const std::string &target);
    json documents(const std::string &kind);
    json document(const std::string &kind, const std::string &id);
    void put_document(const std::string &kind, const std::string &id, const json &value);
    void finish_calibration(const std::string &id, const json &registry, const json &run);
    void erase_document(const std::string &kind, const std::string &id);
    void begin_usage(const Principal &principal, const std::string &id, const std::string &model);
    void reserve_usage(const std::string &id, int64_t tokens, int64_t minute_limit = 0, int64_t month_limit = 0);
    json quota_usage(const std::string &key_id);
    void finish_usage(const std::string &id, const std::string &state, const json &metrics,
                      std::optional<int64_t> actual_tokens);
    json usage(const std::string &key_id, int64_t from, int64_t to, int limit = 100);
    void prune_usage(int retention_days);
    std::filesystem::path directory;
    static int64_t now();

  private:
    std::recursive_mutex mutex_;
    std::unique_ptr<SQLite::Database> db_;
    void require_manager(const std::string &actor);
    json insert_key(const json &options, const std::string &actor);
};
} // namespace alfred
