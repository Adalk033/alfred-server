#include "alfred/server_config.h"
#include "alfred/server_security.h"
#include "alfred/hf_transport.h"
#include <iostream>
#include <fstream>
using namespace alfred;
static void check(bool ok, const char *what) {
    if (!ok)
        throw std::runtime_error(what);
}
template <class F> static void rejected(F action) {
    try {
        action();
    } catch (const RequestError &) {
        return;
    }
    throw std::runtime_error("invalid configuration accepted");
}
int main(int argc, char **argv) {
    try {
        check(argc == 2, "data directory required");
        const auto root = std::filesystem::absolute(argv[1]) / secure_random_hex(6);
        std::filesystem::create_directories(root);
        auto config = default_server_config(root);
        check(validate_server_config(config) == config, "default schema");
        check(config["resources"]["load_profile"] == "auto" && config["resources"]["n_ctx"] == 0,
              "New server must default to Auto");
        auto legacy = config;
        legacy["resources"] = {{"n_ctx",16384},{"n_gpu_layers",999}};
        check(validate_server_config(legacy)["resources"]["load_profile"] == "manual", "Legacy policy changed");
        legacy["resources"]["context_limit"] = 262144;
        legacy["resources"]["n_ctx"] = 196608;
        check(server_engine_config(validate_server_config(legacy)).n_ctx == 196608, "Administrative override ignored");
        auto network = config;
        auto &tls = network["network"]["https"];
        tls = {{"enabled", true}, {"host", "192.168.50.10"}, {"port", 8443},
               {"allowed_clients", json::array({"10.0.0.2"})}};
        validate_server_config(network);
        for (auto host : {"0.0.0.0", "::", "8.8.8.8", "172.32.0.1", "10.0.0.01",
                          "127.0.0.1", "10.0.0.300", "192.168.1.", "10.0.0.1/8", "localhost"}) {
            tls["host"] = host;
            rejected([&] { validate_server_config(network); });
        }
        tls["host"] = "172.16.0.1";
        tls["allowed_clients"] = json::array();
        rejected([&] { validate_server_config(network); });
        tls["allowed_clients"] = json::array({"10.0.0.1", "0.0.0.0"});
        rejected([&] { validate_server_config(network); });
        auto automatic = config;
        automatic["resources"]["load_profile"] = "auto";
        automatic["resources"]["n_ctx"] = 0;
        automatic["resources"]["n_gpu_layers"] = -1;
        auto resolved_auto = server_engine_config(validate_server_config(automatic));
        check(resolved_auto.prefix_checkpoint_mib == 0, "Prefix checkpoint must be opt-in");
        check(resolved_auto.mtp_draft_tokens == 0, "MTP must be opt-in");
        for (int depth = 1; depth <= 4; ++depth) {
            auto small = automatic;
            auto &r = small["resources"];
            r["mtp_draft_tokens"] = depth;
            r["n_batch"] = depth + 2;
            r["n_ubatch"] = depth + 1;
            rejected([&] { validate_server_config(small); });
            r["n_ubatch"] = depth + 2;
            validate_server_config(small);
            r["n_ubatch"] = 0;
            validate_server_config(small);
            r["n_batch"] = depth + 1;
            rejected([&] { validate_server_config(small); });
        }
        automatic["resources"]["mtp_draft_tokens"] = 3;
        check(server_engine_config(validate_server_config(automatic)).mtp_draft_tokens == 3,
              "MTP draft length changed");
        automatic["resources"]["prefix_checkpoint_mib"] = 256;
        check(server_engine_config(validate_server_config(automatic)).prefix_checkpoint_mib == 256,
              "Prefix checkpoint budget was not preserved");
        check(resolved_auto.n_ctx == 0 && resolved_auto.n_gpu_layers == -1 &&
                  resolved_auto.load_profile == "auto", "Auto intent was not preserved");
        automatic["resources"]["fit_margin_bytes"] = 4294967296ULL;
        check(server_engine_config(validate_server_config(automatic)).fit_margin_bytes == 4294967296ULL,
              "Resource headroom was narrowed to 32 bits");
        automatic["resources"]["load_profile"] = "manual";
        rejected([&] { validate_server_config(automatic); });
        for (const auto &patch : std::vector<json>{{{"host", "0.0.0.0"}},
                                                   {{"port", 0}},
                                                   {{"port", "8080"}},
                                                   {{"schema_version", 2}},
                                                   {{"api_key", "not-a-real-key"}},
                                                   {{"resources", {{"n_ctx", 1}}}},
                                                   {{"resources", {{"n_threads", 257}}}},
                                                   {{"resources", {{"prefix_checkpoint_mib", 257}}}},
                                                   {{"resources", {{"mtp_draft_tokens", 5}}}},
                                                   {{"resources", {{"mtp_draft_tokens", -1}}}},
                                                   {{"resources", {{"mtp_draft_tokens", 1.5}}}},
                                                   {{"resources", {{"prefix_checkpoint_mib", -1}}}},
                                                   {{"resources", {{"prefix_checkpoint_mib", 1.5}}}},
                                                   {{"network", {{"offline", "true"}}}},
                                                   {{"sampling", {{"seed", -1}}}},
                                                   {{"sampling", {{"repeat_penalty", 0}}}},
                                                   {{"limits", {{"queue_size", 0}}}},
                                                   {{"logging", {{"level", "trace"}}}}}) {
            auto bad = config;
            bad.merge_patch(patch);
            rejected([&] { validate_server_config(bad); });
        }
        config["port"] = 9081;
        save_server_config(root / "server.json", config, false);
        const auto original = sha256_file(root / "server.json");
        rejected([&] { save_server_config(root / "server.json", config, false); });
        check(sha256_file(root / "server.json") == original, "refused write changed config");
        const auto environment = [&](const std::string &key) -> std::optional<std::string> {
            if (key == "ALFRED_SERVER_DATA_DIR")
                return root.string();
            if (key == "ALFRED_SERVER_PORT")
                return "9082";
            if (key == "ALFRED_SERVER_OFFLINE")
                return "false";
            return {};
        };
        auto options = resolve_server_options({"serve", "--port", "9083", "--offline"}, environment);
        check(options.effective["port"] == 9083 && options.effective["network"]["offline"] == true,
              "CLI did not override env/file");
        options = resolve_server_options({"serve"}, environment);
        check(options.effective["port"] == 9082, "env did not override file");
        const auto only_root = [&](const std::string &key) -> std::optional<std::string> {
            if (key == "ALFRED_SERVER_DATA_DIR")
                return root.string();
            return {};
        };
        options = resolve_server_options({"serve"}, only_root);
        check(options.effective["port"] == 9081, "file default ignored");
        for (const auto &args : std::vector<std::vector<std::string>>{{"serve", "--port", "8080junk"},
                                                                      {"serve", "--port"},
                                                                      {"serve", "--api-key", "bad"},
                                                                      {"serve", "surprise"},
                                                                      {"keys", "inspect"},
                                                                      {"unknown"}})
            rejected([&] { resolve_server_options(args, only_root); });
        config["backend"] = "cpu";
        check(server_engine_config(config).n_gpu_layers == 0, "CPU uses GPU override");
        config["sampling"]["seed"] = 0;
        check(server_engine_config(config).seed == 0, "seed 0 lost in file config");
        auto offline = make_offline_transport();
        bool touched = false;
        rejected([&] {
            offline->get(
                "https://huggingface.co/api/models", 0, "",
                [&](int, const HttpHeaders &) {
                    touched = true;
                    return true;
                },
                [&](const char *, size_t) {
                    touched = true;
                    return true;
                });
        });
        check(!touched, "offline policy reached HTTP callbacks");
        std::cout << "versioned config, precedence, fail-closed validation and atomic persistence passed\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
