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
    json keys();
    json key(const std::string &id);
    json rotate_key(const std::string &id, const std::string &actor);
    void revoke_key(const std::string &id, const std::string &actor);
    void audit(const std::string &event, const std::string &actor, const std::string &target);
    json documents(const std::string &kind);
    json document(const std::string &kind, const std::string &id);
    void put_document(const std::string &kind, const std::string &id, const json &value);
    void erase_document(const std::string &kind, const std::string &id);
    std::filesystem::path directory;
    static int64_t now();

  private:
    std::recursive_mutex mutex_;
    std::unique_ptr<SQLite::Database> db_;
    json insert_key(const json &options, const std::string &actor);
};
} // namespace alfred
