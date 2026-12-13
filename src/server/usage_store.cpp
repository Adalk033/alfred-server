#include "alfred/server_store.h"
namespace alfred {
namespace {
// Charge against the UTC windows in which the request was admitted, even
// when generation or settlement crosses a boundary. Archived charges never
// include a prompt, response, or request identifier.
struct Totals {
    int64_t minute;
    int64_t day;
    int64_t month;
};
Totals totals(SQLite::Database &db, const std::string &id, int64_t at) {
    SQLite::Statement q(db, R"sql(
        WITH members AS (
            SELECT key_id FROM quota_keys WHERE family=(SELECT family FROM quota_keys WHERE key_id=?1)
        )
        SELECT COALESCE(SUM(CASE WHEN created_at/60=?2/60 THEN charge END),0),
               COALESCE(SUM(CASE WHEN day=?2/86400 THEN charge END),0),
               COALESCE(SUM(charge),0) + (
                   SELECT COALESCE(SUM(charge),0) FROM quota_archive
                   WHERE key_id IN (SELECT key_id FROM members) AND month=strftime('%Y-%m',?2,'unixepoch')
               )
        FROM usage_records
        WHERE key_id IN (SELECT key_id FROM members)
          AND day>=CAST(strftime('%s',?2,'unixepoch','start of month') AS INTEGER)/86400
          AND day<CAST(strftime('%s',?2,'unixepoch','start of month','+1 month') AS INTEGER)/86400
    )sql");
    q.bind(1, id);
    q.bind(2, at);
    q.executeStep();
    return {q.getColumn(0).getInt64(), q.getColumn(1).getInt64(), q.getColumn(2).getInt64()};
}
} // namespace
json ServerStore::quota_usage(const std::string &key_id) {
    std::lock_guard lock(mutex_);
    (void)key(key_id);
    const auto timestamp = now();
    const auto value = totals(*db_, key_id, timestamp);
    return {{"as_of", timestamp}, {"minute", value.minute}, {"day", value.day}, {"month", value.month}};
}
void ServerStore::begin_usage(const Principal &principal, const std::string &id, const std::string &model) {
    std::lock_guard lock(mutex_);
    SQLite::Transaction transaction(*db_);
    SQLite::Statement count(*db_, "SELECT COUNT(*) FROM usage_records WHERE key_id IN "
        "(SELECT key_id FROM quota_keys WHERE family=(SELECT family FROM quota_keys WHERE key_id=?)) AND state='active'");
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
void ServerStore::reserve_usage(const std::string &id, int64_t tokens, int64_t minute_limit, int64_t month_limit) {
    if (tokens < 0)
        throw std::invalid_argument("Negative token reservation");
    std::lock_guard lock(mutex_);
    SQLite::Transaction transaction(*db_);
    SQLite::Statement current(*db_,
                              "SELECT key_id,created_at,token_limit,charge,state FROM usage_records WHERE id=?");
    current.bind(1, id);
    if (!current.executeStep() || current.getColumn(4).getString() != "active")
        throw std::runtime_error("Usage admission unavailable");
    const auto limit = current.getColumn(2).getInt64();
    if (limit > 0 || minute_limit > 0 || month_limit > 0) {
        const auto used = totals(*db_, current.getColumn(0).getString(), current.getColumn(1).getInt64());
        const auto previous = current.getColumn(3).getInt64();
        auto exceeds = [&](int64_t ceiling, int64_t charged) {
            return ceiling > 0 && tokens > ceiling - (charged - previous);
        };
        if (exceeds(minute_limit, used.minute))
            throw RequestError("Minute token quota exceeded", {}, "minute_quota_exceeded", 429);
        if (exceeds(limit, used.day))
            throw RequestError("Daily token quota exceeded", {}, "token_quota_exceeded", 429);
        if (exceeds(month_limit, used.month))
            throw RequestError("Monthly token quota exceeded", {}, "monthly_quota_exceeded", 429);
    }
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
    SQLite::Transaction tx(*db_);
    const int64_t timestamp = now();
    const int64_t cutoff = timestamp - int64_t(retention_days) * 86400;
    SQLite::Statement archive(*db_, R"sql(
        INSERT INTO quota_archive(key_id,month,charge)
        SELECT key_id,strftime('%Y-%m',created_at,'unixepoch'),SUM(charge)
        FROM usage_records WHERE state!='active' AND created_at<?
          AND strftime('%Y-%m',created_at,'unixepoch')=strftime('%Y-%m',?,'unixepoch')
        GROUP BY key_id,2
        ON CONFLICT(key_id,month) DO UPDATE SET charge=charge+excluded.charge
    )sql");
    archive.bind(1, cutoff);
    archive.bind(2, timestamp);
    archive.exec();
    SQLite::Statement expire(*db_, "DELETE FROM quota_archive WHERE month<strftime('%Y-%m',?,'unixepoch')");
    expire.bind(1, timestamp);
    expire.exec();
    SQLite::Statement prune(*db_, "DELETE FROM usage_records WHERE state!='active' AND created_at<?");
    prune.bind(1, cutoff);
    prune.exec();
    tx.commit();
}
} // namespace alfred
