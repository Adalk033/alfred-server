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
        {
            LLMConfig selected;
            selected.load_profile="auto";selected.n_ctx=8192;selected.n_batch=512;selected.n_ubatch=64;
            selected.calibration_evidence={{"selected_resources",{{"n_ubatch",64}}},{"fallback_resources",{{"n_ubatch",128}}},
                {"selection_state","selected"},{"execution_verification",{{"matches_measurement",true}}}};
            json plan={{"status","allocated"},{"allocation_verified",true},
                {"effective",{{"n_ctx",8192},{"n_batch",512},{"n_ubatch",64}}},
                {"calibration_evidence",selected.calibration_evidence}};
            const json preferences={{"n_ctx",8192},{"automatic_parameters",json::array({"n_ubatch"})}};
            auto trace=describe_load_configuration(selected,plan,preferences,false);
            check(trace["n_ubatch"]["selection_source"]=="measured_calibration","Matching actual execution retains measured provenance");
            plan["calibration_evidence"]["execution_verification"]["matches_measurement"]=false;
            trace=describe_load_configuration(selected,plan,preferences,false);
            check(trace["n_ubatch"]["selection_source"]=="calibration_candidate_unverified" &&
                  trace["n_ubatch"]["recommended"].is_null() && trace["n_ubatch"]["effective"]==64,
                  "Actual execution mismatch withdraws recommendation without inventing effective values");
            plan["calibration_evidence"]["selection_state"]="configured_fallback";
            plan["calibration_evidence"]["selected_resources"]=json::object();
            plan["calibration_fallback_resources"]={{"n_ubatch",128}};
            plan["effective"]["n_ubatch"]=128;
            trace=describe_load_configuration(selected,plan,preferences,false);
            check(trace["n_ubatch"]["selection_source"]=="configured_fallback" &&
                  trace["n_ubatch"]["configured"]==128 && trace["n_ubatch"]["effective"]==128 &&
                  trace["n_ctx"]["configured"]==8192 && trace["n_batch"]["configured"]==512,
                  "Numeric fallback trace restores only opted-in values and preserves fixed fields");
        }
        const json body = {{"model", "local/test"}, {"messages", json::array({{{"role", "user"}, {"content", "Hello."}}})}};
        const json inkling = {{"architecture", "inkling2_loop"}, {"name", "Inkling-2-Mini"}};
        const json qwen = {{"architecture", "qwen35"}, {"name", "Qwen3.5-9B"}};
        check(describe_model_profile(inkling)["family"] == "inkling2", "Inkling GGUF identity");
        check(describe_model_profile(qwen)["family"] == "qwen3.5", "Qwen GGUF identity");
        check(describe_model_profile({{"architecture", "llama"}, {"name", "Qwen3.5-9B"}})["family"] == "unknown", "Filename/name impersonation");
        {
            LLMConfig config;
            config.n_ctx = 0;
            config.n_gpu_layers = 0;
            config.n_threads = 0;
            config.use_mmap = false;
            const json planned = {{"status", "estimated_fit"}, {"allocation_verified", false},
                {"parallel_slots", 1}, {"flash_attention_active", nullptr},
                {"effective", {{"n_ctx", 8192}, {"n_gpu_layers", 0}, {"n_threads", 8},
                    {"n_threads_batch", 8}, {"n_batch", 128}, {"n_ubatch", 128},
                    {"flash_attn", -1}, {"use_mmap", false}}}};
            const json preferences = {{"n_ctx", 0}, {"use_mmap", false}, {"n_gpu_layers", 0}};
            auto trace = describe_load_configuration(config, planned, preferences, true);
            check(trace["n_ctx"]["requested"] == 0 && trace["n_ctx"]["configured"] == 0 &&
                      trace["n_ctx"]["planned"] == 8192 && trace["n_ctx"]["effective"].is_null(),
                  "Estimated load trace fabricated allocation or lost explicit auto");
            check(trace["use_mmap"]["requested"] == false && trace["n_gpu_layers"]["requested"] == 0 &&
                      trace["n_gpu_layers"]["administrative_constraint"]["maximum"] == 0,
                  "Load trace lost false/zero/admin policy");
            check(trace["n_threads"]["requested"].is_null() && trace["n_threads"]["source"] == "server_defaults" &&
                      trace["n_threads"]["recommended"] == 8,
                  "Load trace lost provenance or auto thread decision");
            auto allocated = planned;
            allocated["status"] = "allocated"; allocated["allocation_verified"] = true;
            trace = describe_load_configuration(config, allocated, preferences);
            check(trace["n_ctx"]["effective"] == 8192 && trace["n_ctx"]["verification"] == "runtime_getter" &&
                      trace["n_threads"]["effective"] == 8 && trace["use_mmap"]["effective"] == false &&
                      trace["use_mmap"]["verification"] == "runtime_input_only" &&
                      trace["flash_attn"]["effective"].is_null() && trace["flash_attn"]["planned"] == -1,
                  "Trace confused runtime observations with input modes");
            check(trace["n_ctx"]["context_recreation_required"] == true &&
                      trace["n_gpu_layers"]["reload_required"] == true &&
                      trace["load_profile"]["reload_required"] == true &&
                      trace["parallel_slots"]["administrative_constraint"]["maximum"] == 1,
                  "Load control lifecycle or slot restriction missing");
            const auto rejected_trace = describe_load_configuration(config,
                {{"status", "does_not_fit"}, {"reason", "headroom"},
                 {"effective", {{"n_ctx", 8192}}}}, preferences);
            check(rejected_trace["n_ctx"]["effective"].is_null() &&
                      rejected_trace["n_ctx"]["rejection_reason"] == "headroom" &&
                      rejected_trace["n_ctx"]["runtime_supported"].is_null() &&
                      rejected_trace["n_ctx"]["planned"] == 8192 &&
                      rejected_trace["n_ctx"]["recommended"].is_null(),
                  "Rejected plan advertised a supported allocation");
            auto performance = config;
            performance.load_profile = "performance";
            performance.n_gpu_layers = -1;
            auto performance_plan = allocated;
            performance_plan["effective"]["n_gpu_layers"] = -2;
            trace = describe_load_configuration(performance, performance_plan, {{"n_gpu_layers", -1}});
            check(trace["n_gpu_layers"]["requested"] == -1 &&
                      trace["n_gpu_layers"]["configured"] == -1 &&
                      trace["n_gpu_layers"]["planned"] == -2 &&
                      trace["n_gpu_layers"]["effective"] == -2 &&
                      trace["n_gpu_layers"]["verification"] == "runtime_input_only" &&
                      trace["n_gpu_layers"]["recommended"].is_null() &&
                      trace["n_gpu_layers"]["reason"].get<std::string>().find(
                          "load_profile=performance and n_gpu_layers=-1") != std::string::npos,
                  "Native full-offload sentinel was offered as a public settings recommendation");
            performance_plan["allocation_verified"] = false;
            performance_plan["status"] = "estimated_fit";
            trace = describe_load_configuration(performance, performance_plan);
            check(trace["n_gpu_layers"]["planned"] == -2 &&
                      trace["n_gpu_layers"]["effective"].is_null() &&
                      trace["n_gpu_layers"]["recommended"].is_null(),
                  "Estimated native full-offload sentinel was offered as a public recommendation");
            performance_plan["allocation_verified"] = true;
            performance_plan["status"] = "allocated";
            performance_plan["effective"]["n_gpu_layers"] = 25;
            trace = describe_load_configuration(performance, performance_plan);
            check(trace["n_gpu_layers"]["recommended"] == 25,
                  "Valid public GPU layer recommendation was discarded");
            auto long_context = performance;
            long_context.load_profile = "long_context";
            auto long_plan = performance_plan;
            long_plan["effective"]["n_ctx"] = 262144;
            trace = describe_load_configuration(long_context, long_plan);
            check(trace["n_ctx"]["configured"] == 0 && trace["n_ctx"]["planned"] == 262144 &&
                      trace["n_ctx"]["effective"] == 262144 && trace["n_ctx"]["recommended"].is_null() &&
                      trace["n_ctx"]["reason"].get<std::string>().find(
                          "keep n_ctx=0 and load_profile=long_context") != std::string::npos,
                  "Automatic native context was offered outside the explicit settings range");
        }
        {
            std::ifstream file(std::filesystem::path(argv[1]) / "openai-gpt-oss-120b.jinja", std::ios::binary);
            const std::string source((std::istreambuf_iterator<char>(file)), {});
            auto templates = common_chat_templates_init(nullptr, source, "<s>", "</s>");
            const auto controls = describe_template_controls(templates.get());
            check(controls["reasoning_effort"]["values"] == json::array({"low", "medium", "high"}),
                  "Harmony exposed arbitrary effort strings");
            check(controls["reasoning_effort"]["native_default"] == "medium", "Harmony default changed");
        }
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
                request = parse_inference_request(body, defaults, 4096);
                resolve_model_request(request, caps, metadata, {{"top_p", nullptr}});
                check(request.sampling.top_p == 0.8f && request.configuration_trace["top_p"]["source"] == "family_profile",
                      "Legacy null preference masked the family default");
                rejected([&] { auto r = parse_inference_request(body, defaults, 4096); resolve_model_request(r, caps, metadata, {{"reasoning_effort", "high"}}); });
                auto unavailable = caps; unavailable["controls"]["enable_thinking"]["supported"] = false;
                rejected([&] { auto r = parse_inference_request(body, defaults, 4096); resolve_model_request(r, unavailable, metadata, {{"enable_thinking", true}}); });
            }
            check(controls["reasoning_budget"]["supported"] == false, "Invented budget control");
        }
        {
            std::ifstream input(std::filesystem::path(argv[1]) / "Qwen4-35B-A3B.jinja");
            check(input.good(), "Missing Qwen4 template");
            auto templates = common_chat_templates_init(nullptr, std::string(std::istreambuf_iterator<char>(input), {}));
            auto controls = describe_template_controls(templates.get());
            check(controls["reasoning_effort"]["default"] == "off", "Qwen4 default effort conflicts with disabled thinking");
            json options = body;
            options["reasoning_effort"] = "low";
            auto request = parse_inference_request(options, LLMConfig{}, 4096);
            resolve_model_request(request, {{"controls", controls}}, {{"architecture", "qwen4exp"}}, json::object());
            check(request.chat.thinking_enabled, "Qwen4 low effort requires enabled thinking");
            options["enable_thinking"] = false;
            rejected([&] {
                auto conflict = parse_inference_request(options, LLMConfig{}, 4096);
                resolve_model_request(conflict, {{"controls", controls}}, {{"architecture", "qwen4exp"}}, json::object());
            });
        }
        std::cout << "model profile and template controls passed\n";
    } catch (const std::exception &error) { std::cerr << error.what() << '\n'; return 1; }
}
