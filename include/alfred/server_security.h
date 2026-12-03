#pragma once
#include <filesystem>
#include <functional>
#include <string>

namespace alfred {
std::string secure_random_hex(size_t bytes);
std::string sha256_text(const std::string &text);
std::string sha256_file(const std::filesystem::path &path, const std::function<void()> &tick = {});
bool constant_time_equal(const std::string &left, const std::string &right);
void secure_data_directory(const std::filesystem::path &path);
class ServerDataLock {
  public:
    explicit ServerDataLock(const std::filesystem::path &directory);
    ~ServerDataLock();
    ServerDataLock(const ServerDataLock &) = delete;
    ServerDataLock &operator=(const ServerDataLock &) = delete;

  private:
    void *handle_ = nullptr;
    int descriptor_ = -1;
};
} // namespace alfred
