#pragma once
#include "alfred/inference_request.h"
#include <algorithm>
#include <set>

namespace alfred {
// Deliberately closed subset. Never pass external references or arbitrary
// regular expressions to the native grammar converter.
inline void validate_response_schema(const json &node, unsigned depth, int &remaining) {
    const auto check = [](bool accepted, const char *message) {
        if (!accepted) throw RequestError(message, "response_format.json_schema.schema");
    };
    check(depth <= 6 && --remaining >= 0, "Schema exceeds depth or node limit");
    check(node.is_object() && node.contains("type") && node["type"].is_string(), "Expected a typed schema");
    const auto &type = node["type"];
    if (type == "object") {
        check(node.size() == 4 && node.contains("properties") && node["properties"].is_object() &&
              node.contains("required") && node["required"].is_array() &&
              node.contains("additionalProperties") && node["additionalProperties"] == false,
              "Objects require properties, required and additionalProperties=false only");
        const auto &props = node["properties"];
        check(!props.empty() && props.size() <= 24 && node["required"].size() == props.size(),
              "Use 1 to 24 required properties");
        for (const auto &[name, sub] : props.items()) {
            check(!name.empty() && name.size() <= 64 && name.find_first_not_of(
                "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos,
                "Unsupported property name");
            check(std::find(node["required"].begin(), node["required"].end(), name) != node["required"].end(),
                  "Every property must be required");
            validate_response_schema(sub, depth + 1, remaining);
        }
    } else if (type == "array") {
        check(node.size() == 2 && node.contains("items"), "Arrays require a single items schema");
        validate_response_schema(node["items"], depth + 1, remaining);
    } else {
        check(type == "string" || type == "integer" || type == "number" || type == "boolean" || type == "null",
              "Unsupported schema type");
        if (type == "string" && node.size() == 2 && node.contains("enum")) {
            const auto &values = node["enum"];
            check(values.is_array() && !values.empty() && values.size() <= 16, "Invalid enum size");
            for (const auto &value : values)
                check(value.is_string() && value.get_ref<const std::string &>().size() <= 128, "Expected short enum strings");
        } else check(node.size() == 1, "Unsupported schema constraint");
    }
}

inline bool response_matches(const json &schema, const json &value) {
    const auto &type = schema.at("type");
    if (type == "object") {
        if (!value.is_object()) return false;
        if (!schema.contains("properties")) return true;
        if (value.size() != schema["properties"].size()) return false;
        for (const auto &[key, sub] : schema["properties"].items())
            if (!value.contains(key) || !response_matches(sub, value[key])) return false;
        return true;
    }
    if (type == "array") return value.is_array() && std::all_of(value.begin(), value.end(),
        [&](const json &item) { return response_matches(schema.at("items"), item); });
    if (type == "string") return value.is_string() && (!schema.contains("enum") ||
        std::find(schema["enum"].begin(), schema["enum"].end(), value) != schema["enum"].end());
    if (type == "integer") return value.is_number_integer();
    if (type == "number") return value.is_number();
    if (type == "boolean") return value.is_boolean();
    return type == "null" && value.is_null();
}
} // namespace alfred
