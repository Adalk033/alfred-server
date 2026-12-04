#include "alfred/model_profiles.h"
#include "chat.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

using namespace alfred;
static void check(bool value, const char *message) { if (!value) throw std::runtime_error(message); }
template<class F> static void rejected(F work) {
    try { work(); } catch (const RequestError &) { return; }
    throw std::runtime_error("Invalid capability accepted");
}
int main(int argc, char **argv) {
    try {
        if (argc != 2) throw std::runtime_error("Expected llama template directory");
        const json body = {{"model", "local/test"}, {"messages", json::array({{{"role", "user"}, {"content", "Hello."}}})}};
        const json inkling = {{"architecture", "inkling2_loop"}, {"name", "Inkling-2-Mini"}};
        const json qwen = {{"architecture", "qwen35"}, {"name", "Qwen3.5-9B"}};
        check(describe_model_profile(inkling)["family"] == "inkling2", "Inkling GGUF identity");
        check(describe_model_profile(qwen)["family"] == "qwen3.5", "Qwen GGUF identity");
        check(describe_model_profile({{"architecture", "llama"}, {"name", "Qwen3.5-9B"}})["family"] == "unknown", "Filename/name impersonation");
        for (const auto &[filename, metadata] : std::vector<std::pair<std::string, json>>{
                {"thinkingmachines-Inkling-2-Small.jinja", inkling}, {"Qwen3.5-4B.jinja", qwen}}) {
            std::ifstream file(std::filesystem::path(argv[1]) / filename, std::ios::binary);
            check(static_cast<bool>(file), "Missing upstream template");
            const std::string source((std::istreambuf_iterator<char>(file)), {});
            auto templates = common_chat_templates_init(nullptr, source, "<s>", "</s>");
            const auto controls = describe_template_controls(templates.get());
            const json caps = {{"controls", controls}, {"default_reasoning_effort", controls["reasoning_effort"]["default"]}};
            LLMConfig defaults;
            auto request = parse_inference_request(body, defaults, 4096);
            if (metadata == inkling) {
                check(controls["reasoning_effort"]["supported"] == true, "Missing effort control");
                check(controls["enable_thinking"]["supported"] == false, "Effort model falsely advertises off toggle");
                auto options = body; options["reasoning_effort"] = 0.35;
                request = parse_inference_request(options, defaults, 4096);
                resolve_model_request(request, caps, metadata, json::object());
                check(request.chat.reasoning_effort == 0.35, "Numeric effort changed");
                options["reasoning_effort"] = "invalid";
                rejected([&] { auto r = parse_inference_request(options, defaults, 4096); resolve_model_request(r, caps, metadata, {}); });
                options["reasoning_effort"] = nullptr; options["enable_thinking"] = false;
                rejected([&] { auto r = parse_inference_request(options, defaults, 4096); resolve_model_request(r, caps, metadata, {}); });
                request = parse_inference_request(body, defaults, 4096);
                resolve_model_request(request, caps, metadata, {{"reasoning_effort", "high"}});
                check(request.chat.reasoning_effort == "high" &&
                          request.configuration_trace["reasoning_effort"]["requested"].is_null() &&
                          request.configuration_trace["reasoning_effort"]["effective"] == "high" &&
                          request.configuration_trace["reasoning_effort"]["source"] == "model_preferences",
                      "Omitted effort preference or original requested value lost");
                options = body; options["reasoning_effort"] = "low";
                request = parse_inference_request(options, defaults, 4096);
                resolve_model_request(request, caps, metadata, {{"reasoning_effort", "high"}});
                check(request.chat.reasoning_effort == "low" &&
                          request.configuration_trace["reasoning_effort"]["requested"] == "low" &&
                          request.configuration_trace["reasoning_effort"]["source"] == "request",
                      "Explicit effort did not override model preference");
                options["reasoning_effort"] = 0;
                request = parse_inference_request(options, defaults, 4096);
                resolve_model_request(request, caps, metadata, {{"reasoning_effort", "high"}});
                check(request.chat.reasoning_effort == 0, "Numeric zero effort replaced by preference");
                rejected([&] { auto r = parse_inference_request(body, defaults, 4096); resolve_model_request(r, caps, metadata, {{"enable_thinking", false}}); });
                rejected([&] { auto r = parse_inference_request(body, defaults, 4096); resolve_model_request(r, caps, metadata, {{"reasoning_effort", 1}}); });
                auto unavailable = caps; unavailable["controls"]["reasoning_effort"]["supported"] = false;
                rejected([&] { auto r = parse_inference_request(body, defaults, 4096); resolve_model_request(r, unavailable, metadata, {{"reasoning_effort", "high"}}); });
            } else {
                check(controls["enable_thinking"]["supported"] == true, "Qwen toggle not detected");
                auto options = body;
                options["chat_template_kwargs"] = {{"enable_thinking", true}};
                options["temperature"] = 0;
                defaults.top_k = 0; // service already applies persistent model defaults
                request = parse_inference_request(options, defaults, 4096);
                resolve_model_request(request, caps, metadata, {{"top_k", 0}});
                check(request.sampling.temperature == 0 && request.configuration_trace["temperature"]["source"] == "request", "Explicit zero overridden by mode");
                check(request.sampling.top_p > .94 && request.sampling.top_p < .96, "Thinking-mode sampling");
                check(request.sampling.top_k == defaults.top_k, "Persistent preference overwritten");
                options["enable_thinking"] = false;
                rejected([&] { (void)parse_inference_request(options, defaults, 4096); });
                options = body; options["reasoning_effort"] = "high";
                rejected([&] { auto r = parse_inference_request(options, defaults, 4096); resolve_model_request(r, caps, metadata, {}); });
                request = parse_inference_request(body, defaults, 4096);
                resolve_model_request(request, caps, metadata, {{"enable_thinking", true}});
                check(request.chat.enable_thinking == true && request.configuration_trace["reasoning_mode"] == "thinking" &&
                          request.configuration_trace["enable_thinking"]["requested"].is_null() &&
                          request.configuration_trace["enable_thinking"]["source"] == "model_preferences" &&
                          request.sampling.temperature == 1.0f,
                      "Persistent thinking did not choose thinking-mode defaults");
                options = body; options["enable_thinking"] = false;
                request = parse_inference_request(options, defaults, 4096);
                resolve_model_request(request, caps, metadata, {{"enable_thinking", true}});
                check(request.chat.enable_thinking == false && request.configuration_trace["reasoning_mode"] == "non_thinking" &&
                          request.configuration_trace["enable_thinking"]["requested"] == false &&
                          request.configuration_trace["enable_thinking"]["source"] == "request" &&
                          request.sampling.temperature == 0.7f,
                      "Explicit thinking false replaced by model preference");
                defaults.top_p = 0.4f;
                request = parse_inference_request(body, defaults, 4096);
                resolve_model_request(request, caps, metadata, {{"enable_thinking", true}, {"top_p", 0.4}});
                check(request.sampling.top_p == 0.4f && request.configuration_trace["top_p"]["source"] == "model_preferences",
                      "Thinking mode replaced persistent sampling");
                rejected([&] { auto r = parse_inference_request(body, defaults, 4096); resolve_model_request(r, caps, metadata, {{"reasoning_effort", "high"}}); });
                auto unavailable = caps; unavailable["controls"]["enable_thinking"]["supported"] = false;
                rejected([&] { auto r = parse_inference_request(body, defaults, 4096); resolve_model_request(r, unavailable, metadata, {{"enable_thinking", true}}); });
            }
            check(controls["reasoning_budget"]["supported"] == false, "Invented budget control");
        }
        std::cout << "model profile and template controls passed\n";
    } catch (const std::exception &error) { std::cerr << error.what() << '\n'; return 1; }
}
