#include "alfred/inference_request.h"
#include <cstdlib>
#include <iostream>
using namespace alfred;
static void check(bool ok, const char *message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}
int run() {
    {
        InferenceRequest request;
        request.sampling.max_tokens = 512;
        LLMConfig config;
        config.load_profile = "auto";
        config.n_ctx = 0;
        auto advice = request.context_advice(config, 8192, 32768);
        check(advice.at("next_load_candidate") == 12800, "Auto must leave conversation headroom");
        config.load_profile = "performance";
        check(request.context_advice(config, 8192, 32768).at("next_load_candidate") == 8704, "Performance budget");
        config.load_profile = "long_context";
        check(request.context_advice(config, 8192, 32768).at("next_load_candidate") == 32768, "Long context");
        config.n_ctx = 16384;
        config.load_profile = "manual";
        check(request.context_advice(config, 8192, 16384).at("next_load_candidate") == 16384, "Manual preserved");
        request.explicit_sampling.insert("max_tokens");
        advice = request.context_advice(config, 16300, 16384);
        check(advice.at("next_load_candidate").is_null() && advice.at("action") == "request_exceeds_context",
              "No silent context truncation");
    }
    {
        LLMConfig defaults;
        bool rejected = false;
        try {
            parse_inference_request({{"model", "local/test"},
                                     {"messages", json::array({{{"role", "user"}, {"content", "hello"}}})},
                                     {"repeat_penalty", 0}},
                                    defaults, 4096);
        } catch (const RequestError &) {
            rejected = true;
        }
        check(rejected, "zero repeat penalty would divide by zero");
    }
    check(parse_server_json("{\"ok\":true}")["ok"] == true, "bounded JSON parser");
    for (const auto &source :
         std::vector<std::string>{"{", std::string(80, '[') + "0" + std::string(80, ']')}) {
        bool rejected = false;
        try {
            parse_server_json(source);
        } catch (const RequestError &) {
            rejected = true;
        }
        check(rejected, "malformed or deeply nested JSON accepted");
    }
    LLMConfig defaults;
    const json minimal = {{"model", "local/test"},
                          {"messages", json::array({{{"role", "user"}, {"content", "Hello"}}})}};
    auto r = parse_inference_request(minimal, defaults, 4096);
    for (const char* field : {"reasoning_content", "reasoning"}) {
    for (const auto &reasoning : std::vector<json>{nullptr, "", "Synthetic prior reasoning"}) {
        auto history = minimal;
        history["messages"].push_back({{"role", "assistant"}, {"content", "43"}, {field, reasoning}});
        history["messages"].push_back({{"role", "user"}, {"content", "Add ten"}});
        auto parsed = parse_inference_request(history, defaults, 4096);
        check(parsed.chat.turn[1].reasoning_content == (reasoning.is_null() ? "" : reasoning.get<std::string>()),
              "assistant reasoning history lost");
        for (const auto &role : {"user", "system", "developer", "tool"}) {
            history["messages"][1]["role"] = role;
            bool rejected = false;
            try { (void)parse_inference_request(history, defaults, 4096); }
            catch (const RequestError &e) { rejected = e.param == std::string("messages.")+field; }
            check(rejected, "reasoning must belong to assistant");
        }
    }
    for (const auto &bad : std::vector<json>{42, true, json::object(), json::array(), std::string(1024*1024+1, 'x')}) {
        auto history = minimal;
        history["messages"].push_back({{"role", "assistant"}, {"content", "43"}, {field, bad}});
        bool rejected = false;
        try { (void)parse_inference_request(history, defaults, 4096); }
        catch (const RequestError &e) { rejected = e.param == std::string("messages.")+field; }
        check(rejected, "invalid reasoning accepted");
    }
    }
    {
        auto history=minimal;
        history["messages"].push_back({{"role","assistant"},{"content","43"},
            {"reasoning_content","Public reasoning"},{"reasoning","Public reasoning"}});
        check(parse_inference_request(history,defaults,4096).chat.turn[1].reasoning_content=="Public reasoning",
              "Equal aliases must normalize once");
        history["messages"][1]["reasoning"]="Different public reasoning";
        bool conflict=false;
        try{(void)parse_inference_request(history,defaults,4096);}catch(const RequestError& e){conflict=e.param=="messages.reasoning";}
        check(conflict,"Conflicting reasoning aliases accepted");
        history["messages"][1]["reasoning"]=nullptr;
        check(parse_inference_request(history,defaults,4096).chat.turn[1].reasoning_content=="Public reasoning",
              "Null alias erased canonical history");
        history["messages"][1]["reasoning_details"]=json::array();
        bool unknown=false;
        try{(void)parse_inference_request(history,defaults,4096);}catch(const RequestError& e){unknown=e.param=="messages.reasoning_details";}
        check(unknown,"Unknown reasoning payload silently ignored");
    }
    {
        auto history = minimal;
        const auto call = [](const char *id) { return json{{"id", id}, {"type", "function"},
            {"function", {{"name", "clock"}, {"arguments", "{}"}}}}; };
        history["messages"].push_back({{"role", "assistant"}, {"content", nullptr},
            {"reasoning_content", "Use both synthetic clocks"}, {"tool_calls", json::array({call("a"),call("b")})}});
        for (const auto *id : {"b", "a"})
            history["messages"].push_back({{"role", "tool"}, {"content", ""}, {"tool_call_id", id}});
        auto parsed = parse_inference_request(history, defaults, 4096);
        check(parsed.chat.turn[1].tool_calls.size() == 2 && !parsed.chat.turn[1].reasoning_content.empty(),
              "parallel tool reasoning lost");
        history["messages"][3]["tool_call_id"] = "b";
        bool rejected = false;
        try { (void)parse_inference_request(history, defaults, 4096); }
        catch (const RequestError &) { rejected = true; }
        check(rejected, "duplicate tool result accepted");
    }
    check(r.chat.system.empty() && r.chat.history.empty() && r.chat.tools.empty(), "hidden client state");
    check(!r.chat.truncate_history && r.chat.enforce_output_reserve, "overflow must be explicit");
    auto body = minimal;
    body["messages"][0]["content"] = "Hola";
    body["stream"] = true;
    body["max_tokens"] = 32768;
    bool diagnosed = false;
    try {
        (void)parse_inference_request(body, defaults, 8192);
    } catch (const RequestError &error) {
        diagnosed = error.status == 400 && error.param == "max_tokens" &&
                    error.code == "output_limit_exceeded" &&
                    std::string(error.what()).find("8192") != std::string::npos;
        if (!diagnosed) std::cerr << error.param << ": " << error.what() << " (" << error.code << ")\n";
    }
    check(diagnosed, "missing actionable error for a provider requesting 32768 tokens");
    body["max_tokens"] = 2048;
    r = parse_inference_request(body, defaults, 8192);
    check(r.output_reserve(128) == 2048, "explicit budget changed");
    for (const auto *key : {"max_tokens", "max_completion_tokens"}) {
        auto automatic = minimal;
        automatic[key] = nullptr;
        r = parse_inference_request(automatic, defaults, 512);
        check(!r.explicit_output_parameter() && r.output_reserve(128) == 128 &&
                  r.output_reserve(0) == 0 && r.output_reserve(-64) == 0 && r.output_reserve(4096) == 512,
              "automatic reserve must fit the prompt and the administrative cap");
    }
    body = minimal;
    body["response_format"] = {{"type","json_object"}};
    check(parse_inference_request(body, defaults, 4096).chat.response_schema["type"] == "object", "JSON mode lost");
    body["response_format"] = json::parse(R"({"type":"json_schema","json_schema":{"name":"result","strict":true,
      "schema":{"type":"object","properties":{"values":{"type":"array","items":{"type":"integer"}}},
      "required":["values"],"additionalProperties":false}}})");
    check(!parse_inference_request(body, defaults, 4096).chat.response_schema.is_null(), "Nested schema rejected");
    body = minimal;
    body["seed"] = 0;
    body["temperature"] = 0;
    body["top_k"] = 0;
    body["top_p"] = 0;
    body["min_p"] = 0;
    body["max_completion_tokens"] = 1;
    r = parse_inference_request(body, defaults, 4096);
    check(r.sampling.seed == 0 && r.sampling.temperature == 0 && r.sampling.top_p == 0 &&
              r.sampling.max_tokens == 1,
          "zero lost");
    check(defaults.temperature == 0.7f && defaults.seed == -1, "mutated defaults");
    for (const auto &patch : std::vector<json>{
             {{"seed", -1}},
             {{"seed", uint64_t(-1)}},
             {{"seed", 1.5}},
             {{"max_tokens", 0}},
             {{"max_completion_tokens", 4097}},
             {{"temperature", 3}},
             {{"temperature", true}},
             {{"top_p", "1"}},
             {{"n", 2}},
             {{"stream", 1}},
             {{"stop", ""}},
             {{"stop", json::array({"a", "b", "c", "d", "e"})}},
             {{"response_format", {{"type", "json_object"}}},{"stream",true}},
             {{"response_format", {{"type", "json_schema"}}}},
             {{"response_format", {{"type", "unknown"}}}},
             {{"messages", json::array()}},
             {{"stream_options", {{"include_usage", true}}}},
             {{"tool_choice", "required"}},
             {{"messages",
               json::array({{{"role", "tool"}, {"content", "x"}, {"tool_call_id", "missing"}}})}}}) {
        auto invalid = minimal;
        invalid.update(patch);
        bool rejected = false;
        try {
            (void)parse_inference_request(invalid, defaults, 4096);
        } catch (const RequestError &) {
            rejected = true;
        }
        check(rejected, patch.dump().c_str());
    }
    body = minimal;
    body["max_tokens"] = 32;
    body["max_completion_tokens"] = 32;
    bool rejected = false;
    try {
        (void)parse_inference_request(body, defaults, 4096);
    } catch (const RequestError &) {
        rejected = true;
    }
    check(rejected, "ambiguous token limits");
    body = minimal;
    body["temperature"] = nullptr;
    r = parse_inference_request(body, defaults, 4096);
    check(r.sampling.temperature == defaults.temperature, "nullable default");
    body = minimal;
    body["messages"].insert(body["messages"].begin(), json{{"role", "system"}, {"content", "Speak Spanish"}});
    r = parse_inference_request(body, defaults, 4096);
    check(r.chat.turn[0].content == "Speak Spanish", "system prompt changed");
    body = minimal;
    body["tools"] = json::array(
        {{{"type", "function"}, {"function", {{"name", "clock"}, {"parameters", {{"type", "object"}}}}}}});
    body["tool_choice"] = "none";
    r = parse_inference_request(body, defaults, 4096);
    check(r.chat.tools.empty(), "tool_choice none");
    std::cout << "inference request contract passed\n";
    return 0;
}
int main() {
    try {
        return run();
    } catch (const RequestError &error) {
        std::cerr << error.param << ": " << error.what() << '\n';
        return 1;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
