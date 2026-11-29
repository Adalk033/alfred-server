#include "alfred/string_utils.h"

#include <iostream>
#include <stdexcept>
#include <string>

static void expect(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

int main() {
    try {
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
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
