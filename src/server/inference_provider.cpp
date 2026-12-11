#include "alfred/inference_provider.h"

namespace alfred {
void InferenceRouter::add(InferenceProvider &provider) {
    auto name = provider.name();
    if (name.empty() || name.find('/') != std::string::npos || providers_.contains(name))
        throw std::invalid_argument("Provider namespace must be unique");
    providers_.emplace(name, &provider);
}
InferenceProvider &InferenceRouter::resolve(const std::string &id) const {
    auto found = providers_.find(id.substr(0, id.find('/')));
    if (id.find('/') == std::string::npos || found == providers_.end())
        throw RequestError("Model not found", "model", "model_not_found", 404);
    return *found->second;
}
std::string InferenceRouter::canonical_id(const std::string &id) const {
    const auto provider = providers_.find(id.substr(0, id.find('/')));
    return provider == providers_.end() ? id : provider->second->canonical_id(id);
}
json InferenceRouter::models() const {
    auto rows = json::array();
    for (const auto &[name, provider] : providers_) {
        const auto catalog = provider->models();
        for (const auto &model : catalog.at("data")) {
            if (!model.at("id").get<std::string>().starts_with(name + "/"))
                throw RequestError("Invalid provider catalog", {}, "provider_error", 502);
            rows.push_back(model);
        }
    }
    return {{"object", "list"}, {"data", rows}};
}
json InferenceRouter::model(const std::string &id) const { return resolve(id).model(id); }
std::shared_ptr<ProviderExecution> InferenceRouter::prepare(const json &body, const std::string &scope,
                                                            const std::function<bool()> &alive) {
    auto request = parse_inference_request(body, defaults, output_limit);
    auto &provider = resolve(request.model);
    provider.model(request.model); // Existence/capabilities belong to this exact provider. No fallback.
    return provider.prepare(std::move(request), scope, alive);
}
} // namespace alfred
