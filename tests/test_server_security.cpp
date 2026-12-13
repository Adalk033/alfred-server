#include "alfred/server_security.h"
#include "alfred/server_store.h"
#include <fstream>
#include <iostream>
#include <thread>
using namespace alfred;
static void check(bool ok, const char *what) {
    if (!ok)
        throw std::runtime_error(what);
}
template <class F> static void denied(F work, int expected) {
    try {
        work();
    } catch (const RequestError &e) {
        check(e.status == expected, "wrong denial status");
        return;
    }
    throw std::runtime_error("operation was not denied");
}
int main(int argc, char **argv) {
    try {
        check(argc == 2, "test data base required");
        check(sha256_text("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
              "SHA256 vector");
        check(constant_time_equal("abc", "abc") && !constant_time_equal("abc", "abd") &&
                  !constant_time_equal("a", "ab"),
              "comparison");
        std::set<std::string> values;
        for (int i = 0; i < 100; ++i) {
            auto v = secure_random_hex(32);
            check(v.size() == 64 && values.insert(v).second, "random token collision");
        }
        const auto root = std::filesystem::absolute(argv[1]) / secure_random_hex(8);
        std::string secret, id;
        {
            ServerDataLock exclusive(root);
            bool locked = false;
            try {
                ServerDataLock competing(root);
            } catch (const std::exception &) {
                locked = true;
            }
            check(locked, "concurrent data directory owners");
            {
                std::ofstream file(root / "hash-fixture");
                file << "abc";
            }
            check(sha256_file(root / "hash-fixture") == sha256_text("abc"), "file hash vector");
            ServerStore store(root);
            auto admin = store.create_key(
                {{"name", "test admin"}, {"scopes", json::array({"keys:manage", "models:read", "models:download", "models:manage",
                    "models:delete", "system:read", "system:manage", "usage:read", "inference:execute", "calibration:manage"})}}, "fixture",
                true);
            secret = admin["key"].get<std::string>();
            id = admin["id"].get<std::string>();
            auto principal = store.authenticate("Bearer " + secret);
            check(principal.id == id && principal.has("keys:manage") && !principal.has("unknown"),
                  "scope separation");
            denied(
                [&] {
                    store.create_key({{"name", "duplicate"}, {"scopes", json::array({"keys:manage"})}},
                                     "fixture", true);
                },
                409);
            denied([&] { store.authenticate("Bearer invalid"); }, 401);
            auto altered = secret;
            altered.back() = altered.back() == 'a' ? 'b' : 'a';
            denied([&] { store.authenticate("Bearer " + altered); }, 401);
            const auto listing = store.keys().dump();
            check(listing.find(secret) == std::string::npos && listing.find("verifier") == std::string::npos,
                  "secret exposed");
            auto client = store.create_key({{"name", "client"},
                                            {"scopes", json::array({"inference:execute", "models:read"})},
                                            {"allowed_models", json::array({"local/one"})},
                                            {"rpm", 1}, {"concurrency", 1}, {"tokens_per_month", 50},
                                            {"tokens_per_day", 100}, {"tokens_per_minute", 40}},
                                           id);
            const auto client_token = client["key"].get<std::string>();
            auto p = store.authenticate("Bearer " + client_token);
            check(p.allows("local/one") && !p.allows("local/two") && !p.allows("openrouter/anything"),
                  "model policy");
            store.rate_limit(p);
            denied([&] { store.rate_limit(p); }, 429);
            store.begin_usage(p, "before", "local/one");
            store.reserve_usage("before", 35, 40, 50);
            auto rotated = store.rotate_key(client["id"].get<std::string>(), id);
            denied([&] { store.authenticate("Bearer " + client_token); }, 401);
            auto new_token = rotated["key"].get<std::string>();
            check(store.authenticate("Bearer " + new_token).allows("local/one"), "rotation policy changed");
            const auto replacement = store.authenticate("Bearer " + new_token);
            check(replacement.metadata.at("tokens_per_month")==50, "rotation lost quotas");
            denied([&] { store.begin_usage(replacement, "overlap", "local/one"); }, 429);
            store.finish_usage("before", "completed", json::object(), 30);
            check(store.quota_usage(replacement.id)["day"]==30, "rotation reset consumption");
            store.begin_usage(replacement, "after", "local/one");
            denied([&] { store.reserve_usage("after", 21, 0, 50); }, 429);
            denied([&] { store.reserve_usage("after", 41, 40, 0); }, 429);
            store.reserve_usage("after", 10, 40, 50);
            store.finish_usage("after", "completed", json::object(), 9);
            check(store.quota_usage(replacement.id)["month"]==39, "settlement mismatch");
            store.revoke_key(rotated["id"].get<std::string>(), id);
            denied([&] { store.authenticate("Bearer " + new_token); }, 401);
            denied(
                [&] { store.create_key({{"name", "bad"}, {"scopes", json::array({"unknown:scope"})}}, id); },
                400);
            SQLite::Database inspect((root / "server.db").string(), SQLite::OPEN_READONLY);
            auto verifier = inspect.execAndGet("SELECT verifier FROM api_keys LIMIT 1").getString();
            check(verifier.size() == 64 && verifier != secret, "plaintext verifier");
        }
        {
            SQLite::Database old((root / "server.db").string(), SQLite::OPEN_READWRITE);
            old.exec("DROP TABLE quota_keys; DROP TABLE quota_archive; UPDATE server_schema SET version=3;");
        }
        {
            ServerStore store(root);
            check(store.authenticate("Bearer " + secret).id == id, "restart lost key");
            bool backup = false;
            for (const auto &file : std::filesystem::directory_iterator(root))
                if (file.path().filename().string().starts_with("before-schema-4-")) {
                    SQLite::Database saved(file.path().string(), SQLite::OPEN_READONLY);
                    check(saved.execAndGet("PRAGMA quick_check").getString() == "ok", "backup corrupt");
                    backup = true;
                }
            check(backup, "migration did not preserve a verified backup");
        }
        std::cout << "server security and persistence passed\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
