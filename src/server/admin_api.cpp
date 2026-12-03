#include "alfred/server_api.h"

namespace alfred {
void register_key_endpoints(httplib::Server &http, ServerStore &store, const Authorizer &authorize) {
    auto safe = [](auto handler) {
        return [handler](const httplib::Request &req, httplib::Response &res) {
            try {
                handler(req, res);
            } catch (const RequestError &error) {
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
                 res.set_content(json{{"id", user.id},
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
