#pragma once
#include <filesystem>
#include <string>

namespace alfred {
std::string secure_random_hex(size_t bytes);
std::string sha256_text(const std::string& text);
std::string sha256_file(const std::filesystem::path& path);
bool constant_time_equal(const std::string& left,const std::string& right);
void secure_data_directory(const std::filesystem::path& path);
}
