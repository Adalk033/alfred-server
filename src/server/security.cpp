#include "alfred/server_security.h"
#include <array>
#include <fstream>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
// BCrypt/SDDL require Windows types. Keep this dependency order.
// clang-format off
#include <windows.h>
#include <bcrypt.h>
#include <sddl.h>
// clang-format on
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef ALFRED_NO_OPENSSL
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif
#endif

namespace alfred {
namespace {
std::string hex(const unsigned char *bytes, size_t count) {
    static const char *digits = "0123456789abcdef";
    std::string out(count * 2, '0');
    for (size_t i = 0; i < count; ++i) {
        out[i * 2] = digits[bytes[i] >> 4];
        out[i * 2 + 1] = digits[bytes[i] & 15];
    }
    return out;
}
#ifdef _WIN32
struct Digest {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    std::vector<unsigned char> object;
    Digest() {
        DWORD length = 0, size = 0;
        if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
            throw std::runtime_error("SHA256 unavailable");
        if (BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&length),
                              sizeof(length), &size, 0) < 0) {
            BCryptCloseAlgorithmProvider(algorithm, 0);
            throw std::runtime_error("SHA256 unavailable");
        }
        object.resize(length);
        if (BCryptCreateHash(algorithm, &hash, object.data(), length, nullptr, 0, 0) < 0) {
            BCryptCloseAlgorithmProvider(algorithm, 0);
            throw std::runtime_error("SHA256 unavailable");
        }
    }
    ~Digest() {
        if (hash)
            BCryptDestroyHash(hash);
        if (algorithm)
            BCryptCloseAlgorithmProvider(algorithm, 0);
    }
    void update(const char *data, size_t size) {
        if (size > 0 && BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<char *>(data)),
                                       static_cast<ULONG>(size), 0) < 0)
            throw std::runtime_error("SHA256 failed");
    }
    std::string finish() {
        std::array<unsigned char, 32> bytes{};
        if (BCryptFinishHash(hash, bytes.data(), static_cast<ULONG>(bytes.size()), 0) < 0)
            throw std::runtime_error("SHA256 failed");
        return hex(bytes.data(), bytes.size());
    }
};
#elif !defined(ALFRED_NO_OPENSSL)
struct Digest {
    EVP_MD_CTX *context = EVP_MD_CTX_new();
    Digest() {
        if (!context || EVP_DigestInit_ex(context, EVP_sha256(), nullptr) != 1) {
            if (context)
                EVP_MD_CTX_free(context);
            throw std::runtime_error("SHA256 unavailable");
        }
    }
    ~Digest() {
        EVP_MD_CTX_free(context);
    }
    void update(const char *data, size_t size) {
        if (EVP_DigestUpdate(context, data, size) != 1)
            throw std::runtime_error("SHA256 failed");
    }
    std::string finish() {
        std::array<unsigned char, 32> bytes{};
        unsigned int size = 0;
        if (EVP_DigestFinal_ex(context, bytes.data(), &size) != 1)
            throw std::runtime_error("SHA256 failed");
        return hex(bytes.data(), size);
    }
};
#else
struct Digest {
    Digest() {
        throw std::runtime_error("Server security requires OpenSSL on this platform");
    }
    void update(const char *, size_t) {}
    std::string finish() {
        return {};
    }
};
#endif
} // namespace
std::string secure_random_hex(size_t count) {
    if (count > 1024)
        throw std::runtime_error("Invalid random byte count");
    std::vector<unsigned char> bytes(count);
#ifdef _WIN32
    if (BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(count), BCRYPT_USE_SYSTEM_PREFERRED_RNG) <
        0)
        throw std::runtime_error("Secure randomness unavailable");
#elif !defined(ALFRED_NO_OPENSSL)
    if (RAND_bytes(bytes.data(), static_cast<int>(count)) != 1)
        throw std::runtime_error("Secure randomness unavailable");
#else
    throw std::runtime_error("Secure randomness unavailable");
#endif
    return hex(bytes.data(), bytes.size());
}
std::string sha256_text(const std::string &text) {
    Digest hash;
    hash.update(text.data(), text.size());
    return hash.finish();
}
std::string sha256_file(const std::filesystem::path &path, const std::function<void()> &tick) {
    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw std::runtime_error("Cannot read model for hashing");
    Digest hash;
    std::vector<char> buffer(1024 * 1024);
    while (file) {
        if (tick)
            tick();
        file.read(buffer.data(), buffer.size());
        hash.update(buffer.data(), static_cast<size_t>(file.gcount()));
    }
    if (!file.eof())
        throw std::runtime_error("Model hash read failed");
    return hash.finish();
}
bool constant_time_equal(const std::string &left, const std::string &right) {
    if (left.size() != right.size())
        return false;
    volatile unsigned char difference = 0;
    for (size_t i = 0; i < left.size(); ++i)
        difference = static_cast<unsigned char>(difference | static_cast<unsigned char>(left[i] ^ right[i]));
    return difference == 0;
}
void secure_data_directory(const std::filesystem::path &path) {
    if (!path.is_absolute())
        throw std::runtime_error("Server data directory must be absolute");
    std::filesystem::create_directories(path);
#ifdef _WIN32
    const auto attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT))
        throw std::runtime_error("Unsafe server data directory");
    // OWNER RIGHTS follows the owner of each child, which can be Administrators
    // when created with an elevated token. Grant the actual account SID instead
    // so the same account can reopen its data with its unelevated token.
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        throw std::runtime_error("Cannot identify server data user");
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    std::vector<unsigned char> user(size);
    const bool identified = size && GetTokenInformation(token, TokenUser, user.data(), size, &size);
    CloseHandle(token);
    if (!identified)
        throw std::runtime_error("Cannot identify server data user");
    LPWSTR sid = nullptr;
    if (!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER *>(user.data())->User.Sid, &sid))
        throw std::runtime_error("Cannot identify server data user");
    const std::wstring acl = L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;" + std::wstring(sid) + L")";
    LocalFree(sid);
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(acl.c_str(),
                                                              SDDL_REVISION_1, &descriptor, nullptr))
        throw std::runtime_error("Cannot construct private data ACL");
    const bool ok =
        SetFileSecurityW(path.c_str(), DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
                         descriptor) != 0;
    LocalFree(descriptor);
    if (!ok)
        throw std::runtime_error("Cannot protect server data directory");
#else
    if (std::filesystem::is_symlink(std::filesystem::symlink_status(path)) || chmod(path.c_str(), 0700) != 0)
        throw std::runtime_error("Cannot protect server data directory");
#endif
}
ServerDataLock::ServerDataLock(const std::filesystem::path &directory) {
    secure_data_directory(directory);
    const auto path = directory / "server.lock";
#ifdef _WIN32
    handle_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                          FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle_ == INVALID_HANDLE_VALUE) {
        handle_ = nullptr;
        throw std::runtime_error("Server data directory is in use");
    }
#else
    descriptor_ = open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    if (descriptor_ < 0 || flock(descriptor_, LOCK_EX | LOCK_NB) != 0) {
        if (descriptor_ >= 0)
            close(descriptor_);
        descriptor_ = -1;
        throw std::runtime_error("Server data directory is in use");
    }
#endif
}
ServerDataLock::~ServerDataLock() {
#ifdef _WIN32
    if (handle_)
        CloseHandle(handle_);
#else
    if (descriptor_ >= 0)
        close(descriptor_);
#endif
}
} // namespace alfred
