#include "alfred/server_security.h"
#include "alfred/server_store.h"
#include <SQLiteCpp/Backup.h>
#include <algorithm>
#include <ctime>

namespace alfred {
namespace {
const std::set<std::string> scopes = {"inference:execute", "models:read",   "models:download",
                                      "calibration:manage", "models:delete",     "models:manage", "system:read",
                                      "system:manage",     "keys:manage",   "usage:read"};
void valid(bool condition, const char *parameter) {
    if (!condition)
        throw RequestError("Invalid key configuration", parameter);
}
json validate_options(const json &options) {
    valid(options.is_object(), "body");
    for (const auto &[name, value] : options.items()) {
        (void)value;
        valid(name == "name" || name == "scopes" || name == "allowed_models" || name == "expires_at" ||
                  name == "rpm" || name == "concurrency" || name == "tokens_per_day",
              name.c_str());
    }
    valid(options.contains("name") && options["name"].is_string(), "name");
    const auto name = options["name"].get<std::string>();
    valid(!name.empty() && name.size() <= 128 &&
              std::none_of(name.begin(), name.end(), [](unsigned char c) { return c < 32; }),
          "name");
    valid(options.contains("scopes") && options["scopes"].is_array() && !options["scopes"].empty(), "scopes");
    std::set<std::string> seen;
    for (const auto &scope : options["scopes"]) {
        valid(scope.is_string(), "scopes");
        auto value = scope.get<std::string>();
        valid(scopes.contains(value) && seen.insert(value).second, "scopes");
    }
    auto models = options.value("allowed_models", json::array({"*"}));
    valid(models.is_array() && !models.empty() && models.size() <= 256, "allowed_models");
    for (const auto &model : models) {
        valid(model.is_string(), "allowed_models");
        auto id = model.get<std::string>();
        valid(id == "*" ||
                  (id.starts_with("local/") && id.size() <= 256 && id.find('*') == std::string::npos),
              "allowed_models");
    }
    auto integer = [&](const char *field, int64_t initial, int64_t low, int64_t high) {
        if (!options.contains(field))
            return initial;
        valid(options[field].is_number_integer(), field);
        const auto value = options[field].get<double>();
        valid(value >= static_cast<double>(low) && value <= static_cast<double>(high), field);
        return options[field].get<int64_t>();
    };
    const auto expires = integer("expires_at", 0, 0, 4102444800LL);
    valid(expires == 0 || expires > ServerStore::now(), "expires_at");
    return {{"name", name},
            {"scopes", options["scopes"]},
            {"allowed_models", models},
            {"expires_at", expires},
            {"rpm", integer("rpm", 60, 1, 100000)},
            {"concurrency", integer("concurrency", 2, 1, 128)},
            {"tokens_per_day", integer("tokens_per_day", 0, 0, 1000000000000LL)}};
}
} // namespace
int64_t ServerStore::now() { return static_cast<int64_t>(std::time(nullptr)); }
bool Principal::has(const std::string &scope) const {
    const auto &values = metadata.at("scopes");
    return std::find(values.begin(), values.end(), scope) != values.end();
}
bool Principal::allows(const std::string &model) const {
    if (!model.starts_with("local/"))
        return false;
    const auto &values = metadata.at("allowed_models");
    return std::find(values.begin(), values.end(), "*") != values.end() ||
           std::find(values.begin(), values.end(), model) != values.end();
}
ServerStore::ServerStore(const std::filesystem::path &root) : directory(root) {
    secure_data_directory(root);
    db_ = std::make_unique<SQLite::Database>(
        (root / "server.db").string(), SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE | SQLite::OPEN_FULLMUTEX);
    db_->setBusyTimeout(5000);
    db_->exec("PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL; PRAGMA foreign_keys=ON;");
    db_->exec("CREATE TABLE IF NOT EXISTS server_schema(version INTEGER NOT NULL);");
    auto version = db_->execAndGet("SELECT COALESCE(MAX(version),0) FROM server_schema").getInt();
    if (version > 3)
        throw std::runtime_error("Server database belongs to a newer version");
    if (version > 0 && version < 3) {
        SQLite::Database backup((root / ("before-schema-3-" + secure_random_hex(4) + ".db")).string(),
                                SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
        SQLite::Backup copy(backup, *db_);
        if (copy.executeStep() != 101)
            throw std::runtime_error("Could not back up server database");
        if (backup.execAndGet("PRAGMA quick_check").getString() != "ok")
            throw std::runtime_error("Server backup failed verification");
    }
    SQLite::Transaction migration(*db_);
    db_->exec("CREATE TABLE IF NOT EXISTS api_keys(id TEXT PRIMARY KEY,verifier TEXT NOT NULL,metadata TEXT "
              "NOT NULL,created_at INTEGER NOT NULL,revoked_at INTEGER NOT NULL DEFAULT 0,last_used_at "
              "INTEGER NOT NULL DEFAULT 0);");
    db_->exec("CREATE TABLE IF NOT EXISTS audit_events(id INTEGER PRIMARY KEY,event TEXT NOT NULL,actor TEXT "
              "NOT NULL,target TEXT NOT NULL,created_at INTEGER NOT NULL);");
    db_->exec("CREATE TABLE IF NOT EXISTS key_rates(key_id TEXT PRIMARY KEY,window INTEGER NOT NULL,count "
              "INTEGER NOT NULL);");
    db_->exec("CREATE TABLE IF NOT EXISTS documents(kind TEXT NOT NULL,id TEXT NOT NULL,value TEXT NOT "
              "NULL,PRIMARY KEY(kind,id));");
    db_->exec("CREATE TABLE IF NOT EXISTS usage_records(id TEXT PRIMARY KEY,key_id TEXT NOT NULL,model TEXT "
              "NOT NULL,"
              "created_at INTEGER NOT NULL,day INTEGER NOT NULL,state TEXT NOT NULL,charge INTEGER NOT NULL "
              "DEFAULT 0,"
              "token_limit INTEGER NOT NULL,metrics TEXT NOT NULL DEFAULT '{}');");
    db_->exec("CREATE INDEX IF NOT EXISTS usage_key_day ON usage_records(key_id,day);");
    // An interrupted process cannot leave concurrency leases held. Keep token
    // reservations conservatively charged until the UTC day expires.
    db_->exec("UPDATE usage_records SET state='interrupted' WHERE state='active';");
    if (version == 0)
        db_->exec("INSERT INTO server_schema(version) VALUES(3);");
    else if (version < 3)
        db_->exec("UPDATE server_schema SET version=3;");
    migration.commit();
}
void ServerStore::audit(const std::string &event, const std::string &actor, const std::string &target) {
    std::lock_guard lock(mutex_);
    SQLite::Statement q(*db_, "INSERT INTO audit_events(event,actor,target,created_at) VALUES(?,?,?,?)");
    q.bind(1, event);
    q.bind(2, actor);
    q.bind(3, target);
    q.bind(4, now());
    q.exec();
}
json ServerStore::insert_key(const json &options, const std::string &actor) {
    auto metadata = validate_options(options);
    // Bind a public catalog selection to the same durable identity used by
    // existing ACLs and usage records. Unknown future registrations retain
    // their exact grant, including when the manifest catalog is empty.
    if (metadata["allowed_models"] != json::array({"*"})) {
        const auto models = documents("models");
        for (auto &allowed : metadata["allowed_models"]) {
            for (const auto &model : models) {
                if (model.contains("public_id") && allowed == model["public_id"]) {
                    allowed = model.at("id");
                    break;
                }
            }
        }
    }
    const auto id = secure_random_hex(8);
    const auto secret = "afk_" + id + "_" + secure_random_hex(32);
    const auto created = now();
    SQLite::Statement q(*db_, "INSERT INTO api_keys(id,verifier,metadata,created_at) VALUES(?,?,?,?)");
    q.bind(1, id);
    q.bind(2, sha256_text(secret));
    q.bind(3, metadata.dump());
    q.bind(4, created);
    q.exec();
    audit("key.created", actor, id);
    metadata["id"] = id;
    metadata["prefix"] = "afk_" + id;
    metadata["created_at"] = created;
    metadata["key"] = secret;
    return metadata;
}
json ServerStore::create_key(const json &options, const std::string &actor, bool bootstrap) {
    std::lock_guard lock(mutex_);
    SQLite::Transaction tx(*db_);
    if (bootstrap && db_->execAndGet("SELECT COUNT(*) FROM api_keys").getInt64() != 0)
        throw RequestError("Bootstrap is already complete", {}, "bootstrap_complete", 409);
    auto result = insert_key(options, actor);
    tx.commit();
    return result;
}
json ServerStore::key(const std::string &id) {
    std::lock_guard lock(mutex_);
    SQLite::Statement q(*db_, "SELECT metadata,created_at,revoked_at,last_used_at FROM api_keys WHERE id=?");
    q.bind(1, id);
    if (!q.executeStep())
        throw RequestError("Key not found", {}, "not_found", 404);
    auto result = json::parse(q.getColumn(0).getString());
    result["id"] = id;
    result["prefix"] = "afk_" + id;
    result["created_at"] = q.getColumn(1).getInt64();
    result["revoked_at"] = q.getColumn(2).getInt64();
    result["last_used_at"] = q.getColumn(3).getInt64();
    return result;
}
json ServerStore::keys() {
    std::lock_guard lock(mutex_);
    SQLite::Statement q(*db_, "SELECT id FROM api_keys ORDER BY created_at,id");
    auto rows = json::array();
    while (q.executeStep())
        rows.push_back(key(q.getColumn(0).getString()));
    return {{"data", rows}};
}
Principal ServerStore::authenticate(const std::string &authorization) {
    const auto denied = []() -> Principal {
        throw RequestError("A valid Bearer key is required", {}, "invalid_api_key", 401);
    };
    if (authorization.size() != 7 + 4 + 16 + 1 + 64 || !authorization.starts_with("Bearer afk_"))
        return denied();
    const auto token = authorization.substr(7);
    const auto id = token.substr(4, 16);
    if (token[20] != '_' || token.substr(21).find_first_not_of("0123456789abcdef") != std::string::npos ||
        id.find_first_not_of("0123456789abcdef") != std::string::npos)
        return denied();
    std::lock_guard lock(mutex_);
    SQLite::Statement q(*db_, "SELECT verifier,metadata,revoked_at FROM api_keys WHERE id=?");
    q.bind(1, id);
    if (!q.executeStep())
        return denied();
    const auto verifier = q.getColumn(0).getString();
    const auto metadata = json::parse(q.getColumn(1).getString());
    const bool verified = constant_time_equal(verifier, sha256_text(token));
    const auto expires = metadata.value("expires_at", int64_t{0});
    if (!verified || q.getColumn(2).getInt64() != 0 || (expires != 0 && expires <= now()))
        return denied();
    SQLite::Statement update(*db_, "UPDATE api_keys SET last_used_at=? WHERE id=?");
    update.bind(1, now());
    update.bind(2, id);
    update.exec();
    return {id, metadata};
}
void ServerStore::rate_limit(const Principal &principal) {
    std::lock_guard lock(mutex_);
    SQLite::Transaction tx(*db_);
    const auto window = now() / 60;
    SQLite::Statement insert(*db_, "INSERT INTO key_rates(key_id,window,count) VALUES(?,?,1) ON "
                                   "CONFLICT(key_id) DO UPDATE SET window=excluded.window,count=CASE WHEN "
                                   "key_rates.window=excluded.window THEN key_rates.count+1 ELSE 1 END");
    insert.bind(1, principal.id);
    insert.bind(2, window);
    insert.exec();
    SQLite::Statement count(*db_, "SELECT count FROM key_rates WHERE key_id=?");
    count.bind(1, principal.id);
    count.executeStep();
    if (count.getColumn(0).getInt64() > principal.metadata.value("rpm", int64_t{60}))
        throw RequestError("Rate limit exceeded", {}, "rate_limit_exceeded", 429);
    tx.commit();
}
void ServerStore::revoke_key(const std::string &id, const std::string &actor) {
    std::lock_guard lock(mutex_);
    (void)key(id);
    SQLite::Transaction tx(*db_);
    SQLite::Statement q(*db_, "UPDATE api_keys SET revoked_at=? WHERE id=? AND revoked_at=0");
    q.bind(1, now());
    q.bind(2, id);
    q.exec();
    audit("key.revoked", actor, id);
    tx.commit();
}
json ServerStore::rotate_key(const std::string &id, const std::string &actor) {
    std::lock_guard lock(mutex_);
    auto old = key(id);
    if (old["revoked_at"] != 0)
        throw RequestError("Key is revoked", {}, "key_revoked", 409);
    json options;
    for (const char *name :
         {"name", "scopes", "allowed_models", "expires_at", "rpm", "concurrency", "tokens_per_day"})
        options[name] = old[name];
    SQLite::Transaction tx(*db_);
    auto replacement = insert_key(options, actor);
    SQLite::Statement q(*db_, "UPDATE api_keys SET revoked_at=? WHERE id=?");
    q.bind(1, now());
    q.bind(2, id);
    q.exec();
    audit("key.rotated", actor, id);
    tx.commit();
    return replacement;
}
json ServerStore::documents(const std::string &kind) {
    std::lock_guard lock(mutex_);
    SQLite::Statement q(*db_, "SELECT value FROM documents WHERE kind=? ORDER BY id");
    q.bind(1, kind);
    auto rows = json::array();
    while (q.executeStep())
        rows.push_back(json::parse(q.getColumn(0).getString()));
    return rows;
}
json ServerStore::document(const std::string &kind, const std::string &id) {
    std::lock_guard lock(mutex_);
    SQLite::Statement q(*db_, "SELECT value FROM documents WHERE kind=? AND id=?");
    q.bind(1, kind);
    q.bind(2, id);
    if (!q.executeStep())
        throw RequestError("Resource not found", {}, "not_found", 404);
    return json::parse(q.getColumn(0).getString());
}
void ServerStore::put_document(const std::string &kind, const std::string &id, const json &value) {
    std::lock_guard lock(mutex_);
    SQLite::Statement q(*db_, "INSERT INTO documents(kind,id,value) VALUES(?,?,?) ON CONFLICT(kind,id) DO "
                              "UPDATE SET value=excluded.value");
    q.bind(1, kind);
    q.bind(2, id);
    q.bind(3, value.dump());
    q.exec();
}
void ServerStore::finish_calibration(const std::string &id, const json &registry, const json &run) {
    std::lock_guard lock(mutex_);
    SQLite::Transaction tx(*db_);
    put_document("calibrations", id, registry);
    put_document("calibration-runs", id, run);
    tx.commit();
}
void ServerStore::erase_document(const std::string &kind, const std::string &id) {
    std::lock_guard lock(mutex_);
    SQLite::Statement q(*db_, "DELETE FROM documents WHERE kind=? AND id=?");
    q.bind(1, kind);
    q.bind(2, id);
    q.exec();
}
} // namespace alfred
