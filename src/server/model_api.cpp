#include "alfred/model_manager.h"

namespace alfred {
void register_model_endpoints(httplib::Server &http, ModelManager &manager, const Authorizer &authorize) {
    auto safe = [](auto handler) {
        return [handler](const httplib::Request &req, httplib::Response &res) {
            try {
                handler(req, res);
            } catch (const RequestError &error) {
                res.status = error.status;
                res.set_content(inference_error(error).dump(), "application/json");
            } catch (...) {
                res.status = 500;
                res.set_content(
                    inference_error(RequestError("Model operation failed", {}, "model_operation_failed", 500))
                        .dump(),
                    "application/json");
            }
        };
    };
    auto permitted = [&manager](const Principal &user, const std::string &id) {
        auto value = manager.model(id);
        if (!user.allows(value["id"].get<std::string>()))
            throw RequestError("Model not found", {}, "not_found", 404);
        return value;
    };
    auto owned = [&manager](const Principal &user, const std::string &id) {
        auto job = manager.download_job(id);
        if ((job["owner"] != user.id && !user.has("models:manage")) ||
            !user.allows(job["model_id"].get<std::string>()))
            throw RequestError("Download not found", {}, "not_found", 404);
        return job;
    };
    http.Get("/api/v1/models",
             safe([&manager, authorize](const httplib::Request &req, httplib::Response &res) {
                 auto user = authorize(req, "models:read");
                 auto result = manager.models();
                 auto rows = json::array();
                 for (const auto &model : result["data"])
                     if (user.allows(model["id"].get<std::string>()))
                         rows.push_back(model);
                 result["data"] = rows;
                 if (!user.has("system:read"))
                     result.erase("runtime");
                 res.set_content(result.dump(), "application/json");
             }));
    http.Get(R"(/api/v1/models/(mdl_[a-f0-9]{16}))",
             safe([authorize, permitted](const httplib::Request &req, httplib::Response &res) {
                 auto user = authorize(req, "models:read");
                 res.set_content(permitted(user, req.matches[1]).dump(), "application/json");
             }));
    http.Post(
        "/api/v1/models/import",
        safe([&manager, authorize](const httplib::Request &req, httplib::Response &res) {
            auto user = authorize(req, "models:manage");
            auto body = parse_server_json(req.body);
            if (!body.is_object() || !body.contains("id") || !body["id"].is_string() ||
                !body.contains("path") || !body["path"].is_string())
                throw RequestError("An explicit model id and approved server path are required");
            for (const auto &[name, value] : body.items()) {
                (void)value;
                if (name != "id" && name != "path")
                    throw RequestError("Unsupported import parameter", name);
            }
            if (!user.allows(body["id"].get<std::string>()))
                throw RequestError("Model ID is not permitted", {}, "model_not_allowed", 403);
            res.status = 201;
            res.set_content(
                manager.import_model(body["path"].get<std::string>(), body["id"].get<std::string>()).dump(),
                "application/json");
        }));
    http.Delete(R"(/api/v1/models/(mdl_[a-f0-9]{16}))",
                safe([&manager, authorize, permitted](const httplib::Request &req, httplib::Response &res) {
                    auto user = authorize(req, "models:delete");
                    permitted(user, req.matches[1]);
                    bool physical = false;
                    if (req.has_param("delete_file")) {
                        const auto value = req.get_param_value("delete_file");
                        if (value != "true" && value != "false")
                            throw RequestError("delete_file must be true or false", "delete_file");
                        physical = value == "true";
                    }
                    manager.remove(req.matches[1], physical);
                    res.set_content(R"({"removed":true})", "application/json");
                }));
    http.Get(R"(/api/v1/models/(mdl_[a-f0-9]{16})/configuration)",
             safe([&manager, authorize, permitted](const httplib::Request &req, httplib::Response &res) {
                 auto user = authorize(req, "models:read");
                 permitted(user, req.matches[1]);
                 res.set_content(manager.configuration(req.matches[1]).dump(), "application/json");
             }));
    http.Post(R"(/api/v1/models/(mdl_[a-f0-9]{16})/configuration/preview)",
              safe([&manager, authorize, permitted](const httplib::Request &req, httplib::Response &res) {
                  auto user = authorize(req, "models:manage");
                  authorize(req, "system:read");
                  permitted(user, req.matches[1]);
                  res.set_content(manager.preview(req.matches[1], parse_server_json(req.body)).dump(), "application/json");
              }));
    http.Get(R"(/api/v1/models/(mdl_[a-f0-9]{16})/plan)",
             safe([&manager, authorize, permitted](const httplib::Request &req, httplib::Response &res) {
                 auto user = authorize(req, "models:manage");
                 authorize(req, "system:read");
                 permitted(user, req.matches[1]);
                 res.set_content(manager.plan(req.matches[1]).dump(), "application/json");
             }));
    http.Get(R"(/api/v1/models/(mdl_[a-f0-9]{16})/calibration)",
             safe([&manager, authorize, permitted](const httplib::Request &req, httplib::Response &res) {
                 auto user = authorize(req, "system:read");
                 authorize(req, "models:read");
                 permitted(user, req.matches[1]);
                 res.set_content(manager.calibration(req.matches[1]).dump(), "application/json");
             }));
    http.Post(R"(/api/v1/models/(mdl_[a-f0-9]{16})/calibration/(run|cancel))",
              safe([&manager, authorize, permitted](const httplib::Request &req, httplib::Response &res) {
                  const std::string id = req.matches[1];
                  const auto access = [&] {
                      auto user = authorize(req, "calibration:manage");
                      authorize(req, "system:read");
                      authorize(req, "models:manage");
                      authorize(req, "inference:execute");
                      permitted(user, id);
                      return user;
                  };
                  auto user = access();
                  auto options = req.body.empty() ? json::object() : parse_server_json(req.body);
                  if (!options.is_object() || options.size() > 5 ||
                      (options.contains("workload") && !options["workload"].is_string()) ||
                      (options.contains("max_completion_tokens") && !options["max_completion_tokens"].is_number_integer()) ||
                      (options.contains("timeout_seconds") && (!options["timeout_seconds"].is_number_integer() || options["timeout_seconds"] < 1 || options["timeout_seconds"] > 180)) ||
                      (options.contains("resources") && !options["resources"].is_object()) ||
                      (options.contains("expected_revision") && !(options["expected_revision"].is_number_unsigned() ||
                        (options["expected_revision"].is_number_integer() && options["expected_revision"] >= 0))) ||
                      (req.matches[2] == "cancel" && !options.empty()))
                      throw RequestError("Expected optional workload and max_completion_tokens", "body");
                  for (const auto& item : options.items())
                      if (item.key() != "workload" && item.key() != "max_completion_tokens" && item.key() != "resources" && item.key() != "expected_revision" && item.key() != "timeout_seconds")
                          throw RequestError("Unknown calibration option", "body");
                  if (options.contains("max_completion_tokens")) {
                      const auto& budget = options["max_completion_tokens"];
                      if (budget != 96 && budget != 192 && budget != 256 && budget != 512)
                          throw RequestError("Unsupported calibration budget", "max_completion_tokens");
                  }
                  const auto result = req.matches[2] == "cancel" ? manager.cancel_calibration(id) :
                      manager.calibrate(id, user, [&] { return !req.is_connection_closed(); }, [&] { access(); },
                          options.value("workload", std::string("short_chat")), options.value("max_completion_tokens", 96), options.value("resources", json::object()),
                          options.contains("expected_revision") ? std::optional<uint64_t>(options["expected_revision"].get<uint64_t>()) : std::nullopt, options.value("timeout_seconds", 180));
                  res.set_content(result.dump(), "application/json");
              }));
    http.Post(R"(/api/v1/models/(mdl_[a-f0-9]{16})/load)",
              safe([&manager, authorize, permitted](const httplib::Request &req, httplib::Response &res) {
                  auto user = authorize(req, "models:manage");
                  permitted(user, req.matches[1]);
                  manager.load(req.matches[1]);
                  res.set_content(R"({"loaded":true})", "application/json");
              }));
    http.Post(R"(/api/v1/models/(mdl_[a-f0-9]{16})/unload)",
              safe([&manager, authorize, permitted](const httplib::Request &req, httplib::Response &res) {
                  auto user = authorize(req, "models:manage");
                  permitted(user, req.matches[1]);
                  manager.unload(req.matches[1]);
                  res.set_content(R"({"unloaded":true})", "application/json");
              }));
    http.Patch(R"(/api/v1/models/(mdl_[a-f0-9]{16})/settings)",
               safe([&manager, authorize, permitted](const httplib::Request &req, httplib::Response &res) {
                   auto user = authorize(req, "models:manage");
                   permitted(user, req.matches[1]);
                   res.set_content(manager.settings(req.matches[1], parse_server_json(req.body)).dump(),
                                   "application/json");
               }));
    http.Get("/api/v1/catalog/search",
             safe([&manager, authorize](const httplib::Request &req, httplib::Response &res) {
                 authorize(req, "models:download");
                 res.set_content(manager.search(req.get_param_value("query")).dump(), "application/json");
             }));
    http.Get("/api/v1/catalog/files",
             safe([&manager, authorize](const httplib::Request &req, httplib::Response &res) {
                 authorize(req, "models:download");
                 res.set_content(manager
                                     .files(req.get_param_value("repo"), req.has_param("revision")
                                                                             ? req.get_param_value("revision")
                                                                             : "main")
                                     .dump(),
                                 "application/json");
             }));
    http.Post("/api/v1/models/download",
              safe([&manager, authorize](const httplib::Request &req, httplib::Response &res) {
                  auto user = authorize(req, "models:download");
                  auto body = parse_server_json(req.body);
                  if (!body.is_object() || !body.contains("id") || !body["id"].is_string())
                      throw RequestError("Explicit model id is required", "id");
                  if (!user.allows(body["id"].get<std::string>()))
                      throw RequestError("Model ID is not permitted", {}, "model_not_allowed", 403);
                  res.status = 202;
                  res.set_content(manager.download(body, user.id).dump(), "application/json");
              }));
    http.Get("/api/v1/downloads",
             safe([&manager, authorize](const httplib::Request &req, httplib::Response &res) {
                 auto user = authorize(req, "models:download");
                 auto result = manager.downloads();
                 auto rows = json::array();
                 for (const auto &job : result["data"])
                     if ((job["owner"] == user.id || user.has("models:manage")) &&
                         user.allows(job["model_id"].get<std::string>()))
                         rows.push_back(job);
                 res.set_content(json{{"data", rows}}.dump(), "application/json");
             }));
    http.Get(R"(/api/v1/downloads/(dl_[a-f0-9]{16}))",
             safe([authorize, owned](const httplib::Request &req, httplib::Response &res) {
                 auto user = authorize(req, "models:download");
                 res.set_content(owned(user, req.matches[1]).dump(), "application/json");
             }));
    http.Post(R"(/api/v1/downloads/(dl_[a-f0-9]{16})/(pause|resume|cancel))",
              safe([&manager, authorize, owned](const httplib::Request &req, httplib::Response &res) {
                  auto user = authorize(req, "models:download");
                  owned(user, req.matches[1]);
                  res.set_content(manager.control(req.matches[1], req.matches[2]).dump(), "application/json");
              }));
}
} // namespace alfred
