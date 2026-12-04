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
            }
            check(controls["reasoning_budget"]["supported"] == false, "Invented budget control");
        }
        std::cout << "model profile and template controls passed\n";
    } catch (const std::exception &error) { std::cerr << error.what() << '\n'; return 1; }
}
