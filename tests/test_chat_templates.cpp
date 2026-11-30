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
                if (part.is_input && part.text.find("Current literal: User: Assistant: </s>") != std::string::npos) marked = true;
            }
            if (!marked) throw std::runtime_error(std::string("User text lost its provenance in ") + fixture);
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
