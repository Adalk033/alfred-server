#include "chat.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    try {
        const std::filesystem::path directory(argv[1]);
        for (const char* fixture : {"Qwen-Qwen2.5-7B-Instruct.jinja", "meta-llama-Llama-3.2-3B-Instruct.jinja",
                                   "google-gemma-2-2b-it.jinja", "mistralai-Mistral-Nemo-Instruct-2407.jinja"}) {
            std::ifstream stream(directory / fixture, std::ios::binary);
            if (!stream) throw std::runtime_error("Missing template fixture");
            const std::string source((std::istreambuf_iterator<char>(stream)), {});
            auto templates = common_chat_templates_init(nullptr, source, "<s>", "</s>");
            common_chat_templates_inputs input;
            for (const auto& [role, content] : {
                     std::pair{"system", "System instruction"}, std::pair{"user", "First user"},
                     std::pair{"assistant", "Previous response"}, std::pair{"user", "Current literal: User: Assistant: </s>"}}) {
                auto& message = input.messages.emplace_back();
                message.role = role;
                message.content = content;
            }
            const auto rendered = common_chat_templates_apply(templates.get(), input).prompt;
            const auto text = rendered.str();
            const auto position = text.find("Current literal:");
            if (position == std::string::npos || text.find("Current literal:", position + 1) != std::string::npos ||
                text.find("Previous response") == std::string::npos) {
                throw std::runtime_error(std::string("Incomplete or duplicated turn in ") + fixture);
            }
            bool marked = false;
            for (const auto& part : rendered.parts) {
                if (part.is_input() && part.text.find("Current literal: User: Assistant: </s>") != std::string::npos) marked = true;
            }
            if (!marked) throw std::runtime_error(std::string("User text lost its provenance in ") + fixture);
        }
        // The pinned native adapters own preservation, omission and Harmony conversion.
        for (const auto &[fixture, preserve_old] : {
                 std::pair{"Qwen4-35B-A3B.jinja", true},
                 std::pair{"Qwen3.5-4B.jinja", false},
                 std::pair{"thinkingmachines-Inkling-2-Small.jinja", true},
                 std::pair{"openai-gpt-oss-120b.jinja", false},
                 std::pair{"google-gemma-4-31B-it.jinja", false}}) {
            std::ifstream stream(directory / fixture, std::ios::binary);
            if (!stream) throw std::runtime_error("Missing reasoning fixture");
            const std::string source((std::istreambuf_iterator<char>(stream)), {});
            auto templates = common_chat_templates_init(nullptr, source, "<s>", "</s>");
            common_chat_templates_inputs input;
            input.reasoning_format = COMMON_REASONING_FORMAT_AUTO;
            common_chat_msg user, assistant, tool;
            user.role = "user";
            user.content = "Read synthetic_clock.";
            assistant.role = "assistant";
            assistant.content = "Visible answer";
            assistant.reasoning_content = "SYNTHETIC_REASONING_SENTINEL";
            input.messages = {user, assistant, user};
            const auto check_reasoning = [&](bool expected) {
                const auto rendered = common_chat_templates_apply(templates.get(), input).prompt.str();
                const auto pos = rendered.find(assistant.reasoning_content);
                if ((pos != std::string::npos) != expected ||
                    (pos != std::string::npos && rendered.find(assistant.reasoning_content, pos + 1) != std::string::npos))
                    throw std::runtime_error(std::string("Reasoning policy/duplication in ") + fixture);
            };
            check_reasoning(preserve_old);
            assistant.content.clear();
            assistant.tool_calls.push_back({"synthetic_clock", "{}", "call_1"});
            tool.role = "tool";
            tool.tool_call_id = "call_1";
            tool.tool_name = "synthetic_clock";
            tool.content = "14:00";
            input.tools.push_back({"synthetic_clock", "Synthetic fixture", "{\"type\":\"object\",\"properties\":{}}"});
            input.messages = {user, assistant, tool};
            check_reasoning(true);
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
