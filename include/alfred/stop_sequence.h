#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace alfred {

struct StopMatch {
    size_t visible;
    bool stopped;
};

// Keep a suffix that could become a complete protocol stop on the next token.
inline StopMatch scan_stop_sequence(std::string_view pending, const std::vector<std::string>& stops) {
    size_t first = std::string_view::npos;
    size_t held = 0;
    for (const auto& stop : stops) {
        if (stop.empty()) continue;
        first = std::min(first, pending.find(stop));
        for (size_t length = std::min(stop.size() - 1, pending.size()); length > held; --length) {
            if (pending.ends_with(std::string_view(stop).substr(0, length))) {
                held = length;
                break;
            }
        }
    }
    return first == std::string_view::npos ? StopMatch{pending.size() - held, false} : StopMatch{first, true};
}

} // namespace alfred
