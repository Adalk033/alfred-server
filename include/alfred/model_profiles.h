#pragma once
#include "alfred/inference_request.h"
struct common_chat_templates;

namespace alfred {
// Registry uses GGUF identity/architecture, never a filename. Profiles describe
// recommendations; runtime controls are independently probed from the template.
json describe_model_profile(const json &metadata);
json sampling_values(const LLMConfig &config);
json describe_template_controls(const common_chat_templates *templates);
void resolve_model_request(InferenceRequest &request, const json &runtime_capabilities,
                           const json &metadata, const json &persistent_defaults);
// Uses the public resource-plan contract. Values without runtime getters are
// labelled as inputs, rather than claiming that a kernel/placement was observed.
json describe_load_configuration(const LLMConfig &config, const json &plan,
                                 const json &resource_preferences = json::object(),
                                 bool cpu_only = false);
} // namespace alfred
