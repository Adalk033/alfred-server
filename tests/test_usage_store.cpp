#include "alfred/server_store.h"
#include "alfred/server_security.h"
#include <thread>
#include <future>
#include <atomic>
#include <iostream>
using namespace alfred;
void check(bool ok) {
    if (!ok)
        throw std::runtime_error("Usage quota assertion failed");
}
int main(int argc, char **argv) {
    try {
        check(argc == 2);
        const auto root = std::filesystem::absolute(argv[1]) / secure_random_hex(8);
        std::string secret;
        {
            ServerStore store(root);
            auto created = store.create_key({{"name", "quota"},
                                             {"scopes", json::array({"inference:execute", "usage:read"})},
                                             {"concurrency", 2},
                                             {"tokens_per_day", 100}},
                                            "test", true);
            secret = created["key"];
            auto principal = store.authenticate("Bearer " + secret);
            std::atomic<int> attempted{0}, accepted{0}, denied{0};
            std::vector<std::future<void>> workers;
            for (int i = 0; i < 8; ++i)
                workers.push_back(std::async(std::launch::async, [&, i] {
                    const auto id = "race-" + std::to_string(i);
                    bool admitted = false;
                    try {
                        store.begin_usage(principal, id, "local/test");
                        admitted = true;
                        ++accepted;
                    } catch (const RequestError &error) {
                        check(error.status == 429);
                        ++denied;
                    }
                    ++attempted;
                    while (attempted.load() < 8)
                        std::this_thread::yield();
                    if (admitted)
                        store.finish_usage(id, "completed", {{"total_tokens", 10}}, 10);
                }));
            for (auto &worker : workers)
                worker.get();
            check(accepted == 2 && denied == 6);
            store.begin_usage(principal, "reserve-a", "local/test");
            store.begin_usage(principal, "reserve-b", "local/test");
            store.reserve_usage("reserve-a", 70);
            bool limited = false;
            try {
                store.reserve_usage("reserve-b", 11);
            } catch (const RequestError &error) {
                limited = error.status == 429;
            }
            check(limited);
            store.finish_usage("reserve-a", "completed", {{"total_tokens", 30}}, 30);
            store.finish_usage("reserve-a", "completed", {{"total_tokens", 999}},
                               999);              // No double settlement.
            store.reserve_usage("reserve-b", 40); // Reconciliation releases unused reserve.
            store.finish_usage("reserve-b", "failed", {{"usage_status", "unknown"}}, std::nullopt);
            auto usage = store.usage(principal.id, 0, ServerStore::now());
            check(usage["summary"]["charged_tokens"] == 90 && usage["summary"]["requests"] == 4);
            check(store.usage("another-key", 0, ServerStore::now())["data"].empty());
            check(usage.dump().find(secret) == std::string::npos);
            store.begin_usage(principal, "crash", "local/test");
            store.reserve_usage("crash", 10);
        }
        {
            ServerStore store(root);
            auto principal = store.authenticate("Bearer " + secret);
            auto usage = store.usage(principal.id, 0, ServerStore::now());
            check(usage["summary"]["charged_tokens"] == 100 && usage["summary"]["active"] == 0);
            bool unknown = false;
            for(const auto &row:usage["data"])
                if(row["request_id"]=="crash") unknown = row["metrics"]["usage_status"]=="unknown";
            check(unknown);
            store.begin_usage(principal, "after-restart", "local/test");
            bool limited = false;
            try {
                store.reserve_usage("after-restart", 1);
            } catch (const RequestError &error) {
                limited = error.status == 429;
            }
            check(limited);
            store.finish_usage("after-restart", "failed", {{"usage_status", "not_started"}}, 0);
            // Keep the billing aggregate even if detailed retention is shorter.
            const auto now = ServerStore::now();
            SQLite::Database db((root / "server.db").string(), SQLite::OPEN_READWRITE);
            if (db.execAndGet("SELECT CAST(strftime('%d','now') AS INTEGER)").getInt() >= 3) {
                SQLite::Statement insert(db, "INSERT INTO usage_records(id,key_id,model,created_at,day,state,charge,token_limit) "
                    "VALUES('old',?,'local/test',?,?,'completed',27,0)");
                insert.bind(1,principal.id);
                insert.bind(2,int64_t(now-172800));
                insert.bind(3,int64_t(now/86400-2));
                insert.exec();
                store.prune_usage(1);
                store.prune_usage(1);
                check(store.quota_usage(principal.id)["month"]==127);
                check(store.quota_usage(principal.id)["day"]==100);
            }
            store.prune_usage(1);
            check(store.usage(principal.id, 0, ServerStore::now())["summary"]["charged_tokens"] == 100);
        }
        std::cout
            << "Atomic concurrency, token reservations, reconciliation, persistence and isolation: PASS\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
