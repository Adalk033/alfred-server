// ============================================================================
// string_utils.cpp - Utilidades de manipulacion de strings
// ============================================================================
#include "alfred/string_utils.h"
#include <algorithm>
#include <cctype>
#include <sstream>
#include <random>
#include <iomanip>
#include <functional>
#include <utility>

#ifndef ALFRED_NO_OPENSSL
#include <openssl/evp.h>
#endif

namespace alfred {

std::string trim(const std::string& s) {
    auto start = s.find_first_not_of(" \t\n\r\f\v");
    if (start == std::string::npos) return "";
    auto end = s.find_last_not_of(" \t\n\r\f\v");
    return s.substr(start, end - start + 1);
}

std::string to_lower(const std::string& s) {
    std::string result = s;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

void replace_all(std::string& str, const std::string& from, const std::string& to) {
    if (from.empty()) return;
    size_t pos = 0;
    while ((pos = str.find(from, pos)) != std::string::npos) {
        str.replace(pos, from.length(), to);
        pos += to.length();
    }
}

std::vector<std::string> split(const std::string& s, char delimiter) {
    std::vector<std::string> parts;
    std::istringstream stream(s);
    std::string part;
    while (std::getline(stream, part, delimiter)) {
        parts.push_back(part);
    }
    return parts;
}

std::vector<std::string> split(const std::string& s, const std::string& delimiter) {
    std::vector<std::string> parts;
    size_t start = 0;
    size_t end = s.find(delimiter);
    while (end != std::string::npos) {
        parts.push_back(s.substr(start, end - start));
        start = end + delimiter.size();
        end = s.find(delimiter, start);
    }
    parts.push_back(s.substr(start));
    return parts;
}

std::string join(const std::vector<std::string>& parts, const std::string& separator) {
    if (parts.empty()) return "";
    std::ostringstream oss;
    oss << parts[0];
    for (size_t i = 1; i < parts.size(); ++i) {
        oss << separator << parts[i];
    }
    return oss.str();
}

// Fallback cuando OpenSSL no esta disponible: std::hash truncado a 16 hex.
// No es criptografico ni estable entre ejecuciones/toolchains.
static std::string simple_hash(const std::string& input) {
    std::hash<std::string> hasher;
    size_t hash_val = hasher(input);
    std::ostringstream oss;
    oss << std::hex << std::setfill('0') << std::setw(16) << hash_val;
    return oss.str();
}

std::string sha256_string(const std::string& input) {
#ifndef ALFRED_NO_OPENSSL
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digest_len = 0;
    if (EVP_Digest(input.data(), input.size(), digest, &digest_len,
                   EVP_sha256(), nullptr) == 1) {
        std::ostringstream oss;
        oss << std::hex << std::setfill('0');
        for (unsigned int i = 0; i < digest_len; ++i) {
            oss << std::setw(2) << static_cast<int>(digest[i]);
        }
        return oss.str();
    }
#endif
    return simple_hash(input);
}

std::string generate_uuid() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_int_distribution<int> dist(0, 15);
    static std::uniform_int_distribution<int> dist2(8, 11);

    const char* hex = "0123456789abcdef";
    std::string uuid(36, ' ');

    for (int i = 0; i < 36; ++i) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            uuid[i] = '-';
        } else if (i == 14) {
            uuid[i] = '4';
        } else if (i == 19) {
            uuid[i] = hex[dist2(gen)];
        } else {
            uuid[i] = hex[dist(gen)];
        }
    }
    return uuid;
}

std::string truncate(const std::string& text, size_t max_length, const std::string& suffix) {
    if (text.size() <= max_length) return text;
    if (max_length <= suffix.size()) return suffix;
    return text.substr(0, max_length - suffix.size()) + suffix;
}

static const std::vector<std::string> kThoughtStartMarkers = {
        "<|channel|>thought",
        "<|channel>thought",
        "<|thought|>",
        "<thought>",
    };
static const std::vector<std::string> kThoughtEndMarkers = {
        "<|channel|>",
        "<channel|>",
        "</thought>",
        "<|/thought|>",
        "</think>",
        "<|end_thought|>",
};
static const std::vector<std::string> kChannelMarkers = {
    "<channel|>", "<|channel|>", "<|channel>",
};

std::string_view complete_stream_marker_prefix(std::string_view text) {
    size_t partial = 0;
    for (const auto* set : {&kThoughtStartMarkers, &kThoughtEndMarkers, &kChannelMarkers}) {
        for (const auto& marker : *set) {
            const size_t limit = std::min(text.size(), marker.size() - 1);
            for (size_t size = partial + 1; size <= limit; ++size) {
                if (text.substr(text.size() - size) == std::string_view(marker).substr(0, size))
                    partial = size;
            }
        }
    }
    return text.substr(0, text.size() - partial);
}

std::string Utf8StreamBuffer::append(std::string_view chunk, bool final) {
    std::string input = std::move(pending_);
    pending_.clear();
    input.append(chunk);
    std::string output;
    output.reserve(input.size());
    constexpr std::string_view replacement = "\xef\xbf\xbd";

    for (size_t offset = 0; offset < input.size();) {
        const auto lead = static_cast<unsigned char>(input[offset]);
        if (lead < 0x80) {
            output.push_back(input[offset++]);
            continue;
        }
        const size_t width = lead >= 0xc2 && lead <= 0xdf ? 2 :
            lead >= 0xe0 && lead <= 0xef ? 3 : lead >= 0xf0 && lead <= 0xf4 ? 4 : 0;
        if (width == 0) {
            output.append(replacement);
            ++offset;
            continue;
        }

        size_t valid = 1;
        while (valid < width && offset + valid < input.size()) {
            const auto byte = static_cast<unsigned char>(input[offset + valid]);
            const unsigned min = valid == 1 && lead == 0xe0 ? 0xa0 : valid == 1 && lead == 0xf0 ? 0x90 : 0x80;
            const unsigned max = valid == 1 && lead == 0xed ? 0x9f : valid == 1 && lead == 0xf4 ? 0x8f : 0xbf;
            if (byte < min || byte > max) break;
            ++valid;
        }
        if (valid == width) {
            output.append(input, offset, width);
        } else if (!final && offset + valid == input.size()) {
            pending_.assign(input, offset, valid);
            break;
        } else {
            output.append(replacement);
        }
        offset += valid;
    }
    return output;
}

std::string extract_final_response_text(const std::string& text) {
    if (text.empty()) return "";

    auto find_earliest = [](const std::string& s,
                            size_t from,
                            const std::vector<std::string>& markers,
                            size_t* marker_len) -> size_t {
        size_t best_pos = std::string::npos;
        size_t best_len = 0;
        for (const auto& marker : markers) {
            size_t p = s.find(marker, from);
            if (p != std::string::npos && (best_pos == std::string::npos || p < best_pos)) {
                best_pos = p;
                best_len = marker.size();
            }
        }
        if (marker_len) *marker_len = best_len;
        return best_pos;
    };

    std::string out;
    out.reserve(text.size());

    bool found_block = false;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t start_len = 0;
        size_t start = find_earliest(text, pos, kThoughtStartMarkers, &start_len);
        if (start == std::string::npos) {
            out.append(text, pos, std::string::npos);
            break;
        }

        found_block = true;
        out.append(text, pos, start - pos);

        size_t end_len = 0;
        size_t end = find_earliest(text, start + start_len, kThoughtEndMarkers, &end_len);
        if (end == std::string::npos) {
            break;
        }
        pos = end + end_len;
    }

    auto extract_after_last_marker = [](const std::string& s) -> std::string {
        size_t best_pos = std::string::npos;
        size_t best_len = 0;
        for (const auto& marker : kChannelMarkers) {
            size_t p = s.rfind(marker);
            if (p != std::string::npos && (best_pos == std::string::npos || p > best_pos)) {
                best_pos = p;
                best_len = marker.size();
            }
        }

        if (best_pos == std::string::npos) return "";
        return trim(s.substr(best_pos + best_len));
    };

    std::string cleaned;

    if (!found_block) {
        cleaned = trim(text);
        // Caso observado en produccion: el modelo puede emitir razonamiento
        // en claro y luego delimitar la respuesta final con <channel|>.
        std::string after_channel = extract_after_last_marker(cleaned);
        if (!after_channel.empty()) {
            cleaned = std::move(after_channel);
        }
    } else {
        cleaned = trim(out);
    }

    // Limpieza defensiva de tags huerfanos de canal.
    replace_all(cleaned, "<|channel|>", "");
    replace_all(cleaned, "<channel|>", "");
    replace_all(cleaned, "<|channel>", "");
    return trim(cleaned);
}

} // namespace alfred
