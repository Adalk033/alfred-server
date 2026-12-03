#include "alfred/server_store.h"
namespace alfred {
void ServerStore::begin_usage(const Principal &principal, const std::string &id, const std::string &model) {
    std::lock_guard lock(mutex_);
    SQLite::Transaction transaction(*db_);
    SQLite::Statement count(*db_, "SELECT COUNT(*) FROM usage_records WHERE key_id=? AND state='active'");
    count.bind(1, principal.id);
    count.executeStep();
    if (count.getColumn(0).getInt64() >= principal.metadata.at("concurrency").get<int64_t>())
        throw RequestError("Key concurrency limit exceeded", {}, "concurrency_limit_exceeded", 429);
    SQLite::Statement insert(*db_,
                             "INSERT INTO usage_records(id,key_id,model,created_at,day,state,token_limit) "
                             "VALUES(?,?,?,?,?,'active',?)");
    insert.bind(1, id);
    insert.bind(2, principal.id);
    insert.bind(3, model);
    const auto timestamp = now();
    insert.bind(4, timestamp);
    insert.bind(5, timestamp / 86400);
    insert.bind(6, principal.metadata.at("tokens_per_day").get<int64_t>());
    insert.exec();
    transaction.commit();
}
void ServerStore::reserve_usage(const std::string &id, int64_t tokens) {
    if (tokens < 0)
        throw std::invalid_argument("Negative token reservation");
    std::lock_guard lock(mutex_);
    SQLite::Transaction transaction(*db_);
    SQLite::Statement current(*db_,
                              "SELECT key_id,day,token_limit,charge,state FROM usage_records WHERE id=?");
    current.bind(1, id);
    if (!current.executeStep() || current.getColumn(4).getString() != "active")
        throw std::runtime_error("Usage admission unavailable");
    const auto limit = current.getColumn(2).getInt64();
    SQLite::Statement sum(*db_, "SELECT COALESCE(SUM(charge),0) FROM usage_records WHERE key_id=? AND day=?");
    sum.bind(1, current.getColumn(0).getString());
    sum.bind(2, current.getColumn(1).getInt64());
    sum.executeStep();
    if (limit > 0 && sum.getColumn(0).getInt64() - current.getColumn(3).getInt64() + tokens > limit)
        throw RequestError("Daily token quota exceeded", {}, "token_quota_exceeded", 429);
    SQLite::Statement update(*db_, "UPDATE usage_records SET charge=? WHERE id=?");
    update.bind(1, tokens);
    update.bind(2, id);
    update.exec();
    transaction.commit();
}
void ServerStore::finish_usage(const std::string &id, const std::string &state, const json &metrics,
                               std::optional<int64_t> actual_tokens) {
    std::lock_guard lock(mutex_);
    SQLite::Statement update(
        *db_,
        "UPDATE usage_records SET state=?,metrics=?,charge=COALESCE(?,charge) WHERE id=? AND state='active'");
    update.bind(1, state);
    update.bind(2, metrics.dump());
    if (actual_tokens)
        update.bind(3, *actual_tokens);
    else
        update.bind(3);
    update.bind(4, id);
    update.exec(); // Conditional transition makes settlement idempotent.
}
json ServerStore::usage(const std::string &key_id, int64_t from, int64_t to, int limit) {
    std::lock_guard lock(mutex_);
    if (from < 0 || to < from || limit < 1 || limit > 1000)
        throw RequestError("Invalid usage interval or limit", "from");
    const std::string filter = " WHERE created_at>=? AND created_at<=? AND (?='' OR key_id=?)";
    auto bind = [&](SQLite::Statement &query) {
        query.bind(1, from);
        query.bind(2, to);
        query.bind(3, key_id);
        query.bind(4, key_id);
    };
    SQLite::Statement query(*db_,
                            "SELECT id,key_id,model,created_at,state,charge,metrics FROM usage_records" +
                                filter + " ORDER BY created_at DESC,id DESC LIMIT ?");
    bind(query);
    query.bind(5, limit);
    auto rows = json::array();
    while (query.executeStep()) {
        auto metrics = json::parse(query.getColumn(6).getString());
        if (!metrics.contains("usage_status"))
            metrics.update(
                {{"usage_status", query.getColumn(4).getString() == "active" ? "in_progress" : "unknown"},
                 {"prompt_tokens", nullptr},
                 {"completion_tokens", nullptr},
                 {"total_tokens", nullptr}});
        rows.push_back({{"request_id", query.getColumn(0).getString()},
                        {"key_id", query.getColumn(1).getString()},
                        {"model", query.getColumn(2).getString()},
                        {"provider", "local"},
                        {"created_at", query.getColumn(3).getInt64()},
                        {"state", query.getColumn(4).getString()},
                        {"charged_tokens", query.getColumn(5).getInt64()},
                        {"metrics", metrics},
                        {"upstream_cost", nullptr},
                        {"cost_status", "not_applicable"}});
    }
    SQLite::Statement totals(
        *db_, "SELECT COUNT(*),COALESCE(SUM(charge),0),COALESCE(SUM(state='active'),0) FROM usage_records" +
                  filter);
    bind(totals);
    totals.executeStep();
    return {{"object", "list"},
            {"data", rows},
            {"summary",
             {{"requests", totals.getColumn(0).getInt64()},
              {"charged_tokens", totals.getColumn(1).getInt64()},
              {"active", totals.getColumn(2).getInt64()}}},
            {"from", from},
            {"to", to},
            {"timestamps", "unix_seconds_utc"}};
}
void ServerStore::prune_usage(int retention_days) {
    if (retention_days < 1)
        throw std::invalid_argument("Retention must include the current quota day");
    std::lock_guard lock(mutex_);
    SQLite::Statement prune(*db_, "DELETE FROM usage_records WHERE state!='active' AND created_at<?");
    prune.bind(1, now() - int64_t(retention_days) * 86400);
    prune.exec();
}
} // namespace alfred
