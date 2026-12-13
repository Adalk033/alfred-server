#pragma once
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>

namespace alfred {
inline std::optional<std::string> environment_value(const char *name) {
#ifdef _MSC_VER
    char *raw = nullptr;
    size_t length = 0;
    if (_dupenv_s(&raw, &length, name) != 0) return {};
    const std::unique_ptr<char, decltype(&std::free)> value(raw, std::free);
    if (value) return std::string(value.get());
#else
    if (const auto *value = std::getenv(name)) return std::string(value);
#endif
    return {};
}
}
