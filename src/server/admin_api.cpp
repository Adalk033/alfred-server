#include "alfred/server_api.h"

namespace alfred {
void register_key_endpoints(httplib::Server &http, ServerStore &store, const Authorizer &authorize) {
    auto safe = [&store](auto handler) {
        return [handler, &store](const httplib::Request &req, httplib::Response &res) {
            try {
                handler(req, res);
            } catch (const RequestError &error) {
                if (req.path.starts_with("/api/v1/keys") && req.method != "GET") {
                    try {
                        std::string actor = "unauthenticated";
                        if (error.status != 401) {
                            try { actor = store.authenticate(req.get_header_value("Authorization")).id; }
                            catch (const RequestError &) {}
                        }
                        const std::string target = req.matches.size() > 1 ? req.matches[1].str() : "catalog";
                        const std::string operation = req.method == "PATCH" ? "edit" :
                            req.path.ends_with("/rotate") ? "rotate" : req.path.ends_with("/revoke") ? "revoke" : "create";
                        store.audit("key.denied:" + operation + ":" + std::to_string(error.status), actor, target);
                    } catch (...) { /* Preserve the original denial if the audit store is unavailable. */ }
                }
                res.status = error.status;
                res.set_content(inference_error(error).dump(), "application/json");
            } catch (...) {
                res.status = 500;
                res.set_content(inference_error(RequestError("Administrative operation failed", {},
                                                             "internal_error", 500))
                                    .dump(),
                                "application/json");
            }
        };
    };
    http.Get("/api/v1/session", safe([authorize](const httplib::Request &req, httplib::Response &res) {
                 auto user = authorize(req, "");
                 res.set_content(json{{"id", user.id}, {"server_time", ServerStore::now()},
                                      {"scopes", user.metadata["scopes"]},
                                      {"allowed_models", user.metadata["allowed_models"]}}
                                     .dump(),
                                 "application/json");
             }));
    http.Get("/api/v1/keys", safe([&store, authorize](const httplib::Request &req, httplib::Response &res) {
                 authorize(req, "keys:manage");
                 res.set_content(store.keys().dump(), "application/json");
             }));
    http.Post("/api/v1/keys", safe([&store, authorize](const httplib::Request &req, httplib::Response &res) {
                  auto user = authorize(req, "keys:manage");
                  auto body = parse_server_json(req.body);
                  res.status = 201;
                  res.set_content(store.create_key(body, user.id).dump(), "application/json");
              }));
    http.Get(R"(/api/v1/keys/([a-f0-9]{16}))",
             safe([&store, authorize](const httplib::Request &req, httplib::Response &res) {
                 authorize(req, "keys:manage");
                 res.set_content(store.key(req.matches[1]).dump(), "application/json");
             }));
    http.Patch(R"(/api/v1/keys/([a-f0-9]{16}))",
               safe([&store, authorize](const httplib::Request &req, httplib::Response &res) {
                   auto user = authorize(req, "keys:manage");
                   res.set_content(store.edit_key(req.matches[1], parse_server_json(req.body), user.id).dump(), "application/json");
               }));
    http.Get(R"(/api/v1/keys/([a-f0-9]{16})/quota)",
             safe([&store, authorize](const httplib::Request &req, httplib::Response &res) {
                 auto user = authorize(req, "usage:read");
                 if (user.id != req.matches[1].str() && !user.has("keys:manage"))
                     throw RequestError("Cannot read another key's quota", {}, "insufficient_scope", 403);
                 res.set_content(store.quota_usage(req.matches[1]).dump(), "application/json");
             }));
    http.Get(R"(/api/v1/keys/([a-f0-9]{16})/audit)",
             safe([&store, authorize](const httplib::Request &req, httplib::Response &res) {
                 authorize(req, "keys:manage");
                 res.set_content(store.key_history(req.matches[1]).dump(), "application/json");
             }));
    http.Post(R"(/api/v1/keys/([a-f0-9]{16})/revoke)",
              safe([&store, authorize](const httplib::Request &req, httplib::Response &res) {
                  auto user = authorize(req, "keys:manage");
                  store.revoke_key(req.matches[1], user.id);
                  res.set_content(R"({"revoked":true})", "application/json");
              }));
    http.Post(R"(/api/v1/keys/([a-f0-9]{16})/rotate)",
              safe([&store, authorize](const httplib::Request &req, httplib::Response &res) {
                  auto user = authorize(req, "keys:manage");
                  res.set_content(store.rotate_key(req.matches[1], user.id).dump(), "application/json");
              }));
}
} // namespace alfred
