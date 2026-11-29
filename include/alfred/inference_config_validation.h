#pragma once
#include "alfred/config.h"
#include <nlohmann/json.hpp>
#include <string>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace alfred {
// Applies a partial object to a copy. On failure neither output is modified.
bool validate_inference_settings(const AppConfig& current, const nlohmann::json& patch,
    AppConfig& candidate, std::unordered_map<std::string, std::string>& persisted,
    std::string& error);
// Invalid legacy entries keep the supplied defaults; their names are returned without values.
void restore_inference_settings(AppConfig& config,
    const std::unordered_map<std::string, std::string>& settings,
    std::vector<std::string>& invalid_fields);
const std::vector<std::string>& inference_setting_names();
std::mutex& inference_settings_mutex();
std::mutex& inference_settings_writer_mutex();
// Caller holds inference_settings_mutex when reading or writing shared config.
AppConfig copy_inference_settings(const AppConfig& source);
void apply_inference_settings(AppConfig& target, const AppConfig& source);
}
