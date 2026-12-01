#include "alfred/string_utils.h"
#include "alfred/stop_sequence.h"
#include "alfred/sse_heartbeat.h"

#include <iostream>
#include <stdexcept>
#include <string>

static void expect(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

int main() {
    try {
        const auto start = alfred::SseHeartbeat::Clock::time_point{};
        alfred::SseHeartbeat heartbeat(start);
        int writes = 0;
        const auto writer = [&](std::string_view value) {
            expect(value == ": keep-alive\n\n", "heartbeat must be an SSE comment");
            ++writes;
            return true;
        };
        expect(heartbeat.poll(writer, start + std::chrono::seconds(14)), "early heartbeat poll");
        expect(writes == 0, "heartbeat emitted too soon");
        expect(heartbeat.poll(writer, start + std::chrono::seconds(15)), "heartbeat write");
        expect(writes == 1 && heartbeat.count() == 1, "heartbeat count");
        expect(!heartbeat.poll([](std::string_view) { return false; }, start + std::chrono::seconds(30)), "failed heartbeat must stop generation");
        expect(heartbeat.count() == 1, "failed heartbeat counted as delivered");
        const std::string sample = "A\xc3\xa9\xe2\x82\xac\xf0\x9f\x8c\x8e!";
        for (size_t split = 0; split <= sample.size(); ++split) {
            alfred::Utf8StreamBuffer buffer;
            auto result = buffer.append(std::string_view(sample).substr(0, split));
            result += buffer.append(std::string_view(sample).substr(split), true);
            expect(result == sample, "UTF-8 fragmentado");
        }
        alfred::Utf8StreamBuffer invalid;
        expect(invalid.append("\xf0\x9f").empty(), "retiene bytes incompletos");
        expect(invalid.append("!", true) == "\xef\xbf\xbd!", "conserva ASCII despues de datos invalidos");
        expect(invalid.append("\xc0", true) == "\xef\xbf\xbd", "rechaza longitud no canonica");
        expect(invalid.append("\xf0\x9f", true) == "\xef\xbf\xbd", "vacia el final truncado");

        const std::string marker = "<|channel|>thought";
        for (size_t split = 1; split < marker.size(); ++split) {
            const auto partial = "Visible " + marker.substr(0, split);
            expect(alfred::complete_stream_marker_prefix(partial) == "Visible ", "retiene marcador parcial");
        }
        const std::string complete = marker + "interno</think>" + sample;
        expect(alfred::extract_final_response_text(complete) == sample, "extrae solo texto final");
        expect(alfred::complete_stream_marker_prefix("Markdown <p>") == "Markdown <p>", "conserva texto literal");

        const std::vector<std::string> stops = {"<turn:end>", "[DONE]"};
        const auto held = alfred::scan_stop_sequence("visible<turn:", stops);
        expect(!held.stopped && held.visible == 7, "retiene una secuencia de parada fragmentada");
        const auto complete_stop = alfred::scan_stop_sequence("<turn:end>extra", stops);
        expect(complete_stop.stopped && complete_stop.visible == 0, "no publica el stop ni texto posterior");
        const auto literal = alfred::scan_stop_sequence("User: Assistant: </s>", stops);
        expect(!literal.stopped && literal.visible == 21, "conserva roles y EOS literales");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
