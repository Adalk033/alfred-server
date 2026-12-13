#include "alfred/environment.h"
#include "alfred/hf_transport.h"
#include <cstdlib>
#include <regex>
#include <httplib.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#endif

namespace alfred {
namespace {
void socket_runtime() {
#ifdef _WIN32
    struct Runtime {
        WSADATA data{};
        bool ok = WSAStartup(MAKEWORD(2, 2), &data) == 0;
        ~Runtime() {
            if (ok)
                WSACleanup();
        }
    };
    static Runtime runtime;
    if (!runtime.ok)
        throw RequestError("Network initialization failed", {}, "network_error", 502);
#endif
}
bool public_v4(uint32_t ip) {
    return (ip >> 24) != 0 && (ip >> 24) != 10 && (ip >> 24) != 127 && (ip >> 24) < 224 &&
           (ip >> 16) != 0xa9fe && (ip >> 20) != 0xac1 && (ip >> 16) != 0xc0a8 && (ip >> 22) != 0x191 &&
           (ip >> 17) != 0x6309 && (ip >> 8) != 0xc00000 && (ip >> 8) != 0xc00002 && (ip >> 8) != 0xc63364 &&
           (ip >> 8) != 0xcb0071 && ip != 0xa83f8110;
}
std::string address_text(const sockaddr *address) {
    char text[INET6_ADDRSTRLEN]{};
    const void *source =
        address->sa_family == AF_INET
            ? static_cast<const void *>(&reinterpret_cast<const sockaddr_in *>(address)->sin_addr)
        : address->sa_family == AF_INET6
            ? static_cast<const void *>(&reinterpret_cast<const sockaddr_in6 *>(address)->sin6_addr)
            : nullptr;
    return source && inet_ntop(address->sa_family, source, text, sizeof(text)) ? std::string(text)
                                                                               : std::string{};
}
void require_public_dns(const std::string &host) {
    socket_runtime();
    addrinfo hints{};
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_family = AF_UNSPEC;
    addrinfo *raw = nullptr;
    if (getaddrinfo(host.c_str(), "443", &hints, &raw) != 0)
        throw RequestError("Hugging Face DNS resolution failed", {}, "network_error", 502);
    std::unique_ptr<addrinfo, decltype(&freeaddrinfo)> addresses(raw, freeaddrinfo);
    bool found = false;
    for (auto *item = raw; item; item = item->ai_next) {
        found = true;
        if (!public_network_address(address_text(item->ai_addr)))
            throw RequestError("Private download destinations are blocked", {}, "untrusted_destination");
    }
    if (!found)
        throw RequestError("Hugging Face DNS returned no addresses", {}, "network_error", 502);
}
} // namespace
bool public_network_address(const std::string &text) {
    socket_runtime();
    in_addr v4{};
    if (inet_pton(AF_INET, text.c_str(), &v4) == 1)
        return public_v4(ntohl(v4.s_addr));
    in6_addr v6{};
    if (inet_pton(AF_INET6, text.c_str(), &v6) != 1)
        return false;
    const auto *bytes = reinterpret_cast<const unsigned char *>(&v6);
    bool mapped = true;
    for (int i = 0; i < 10; ++i)
        if (bytes[i])
            mapped = false;
    if (mapped && bytes[10] == 255 && bytes[11] == 255)
        return public_v4((static_cast<uint32_t>(bytes[12]) << 24) | (static_cast<uint32_t>(bytes[13]) << 16) |
                         (static_cast<uint32_t>(bytes[14]) << 8) | bytes[15]);
    return (bytes[0] & 0xe0) == 0x20 &&
           !(bytes[0] == 0x20 && bytes[1] == 0x01 && bytes[2] == 0x0d && bytes[3] == 0xb8) &&
           !(bytes[0] == 0x20 && bytes[1] == 0x02);
}
std::string url_encode(const std::string &value, bool slashes) {
    const char *hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : value) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
            c == '_' || c == '.' || c == '~' || (slashes && c == '/'))
            out += static_cast<char>(c);
        else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}
bool trusted_hf_url(const std::string &url) {
    if (url.size() > 16384 || url.find_first_of("\r\n\\#") != std::string::npos)
        return false;
    static const std::regex pattern(
        R"(^https://(huggingface\.co|[a-zA-Z0-9-]+(?:\.[a-zA-Z0-9-]+)*\.(?:huggingface\.co|hf\.co))(/[!-~]*)?$)");
    return std::regex_match(url, pattern);
}
json HfTransport::get_json(const std::string &url) {
    std::string body;
    get(
        url, 0, "",
        [](int status, const HttpHeaders &) {
            if (status != 200)
                throw RequestError("Hugging Face request failed", {}, "catalog_unavailable", 502);
            return true;
        },
        [&](const char *data, size_t size) {
            if (body.size() + size > 16 * 1024 * 1024)
                throw RequestError("Catalog response exceeds limit", {}, "catalog_too_large", 502);
            body.append(data, size);
            return true;
        });
    auto parsed = json::parse(
        body,
        [](int depth, json::parse_event_t, json &) {
            if (depth > 64)
                throw RequestError("Catalog nesting limit exceeded", {}, "invalid_catalog", 502);
            return true;
        },
        false);
    if (parsed.is_discarded())
        throw RequestError("Invalid catalog JSON", {}, "invalid_catalog", 502);
    return parsed;
}
namespace {
#ifdef _WIN32
std::wstring wide(const std::string &text) {
    const auto n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                                       static_cast<int>(text.size()), nullptr, 0);
    if (!n && !text.empty())
        throw RequestError("Invalid URL", {}, "invalid_url");
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), out.data(),
                        n);
    return out;
}
std::string narrow(const std::wstring &text) {
    const auto n = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0,
                                       nullptr, nullptr);
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), n, nullptr,
                        nullptr);
    return out;
}
struct Handle {
    HINTERNET value = nullptr;
    explicit Handle(HINTERNET h) : value(h) {
        if (!h)
            throw RequestError("HTTPS operation failed", {}, "network_error", 502);
    }
    ~Handle() {
        WinHttpCloseHandle(value);
    }
    operator HINTERNET() const {
        return value;
    }
    Handle(const Handle &) = delete;
};
std::string header(HINTERNET request, DWORD kind) {
    DWORD bytes = 0;
    WinHttpQueryHeaders(request, kind, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &bytes,
                        WINHTTP_NO_HEADER_INDEX);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER)
        return {};
    std::wstring text(bytes / sizeof(wchar_t), L'\0');
    if (!WinHttpQueryHeaders(request, kind, WINHTTP_HEADER_NAME_BY_INDEX, text.data(), &bytes,
                             WINHTTP_NO_HEADER_INDEX))
        return {};
    text.resize(bytes / sizeof(wchar_t));
    while (!text.empty() && text.back() == L'\0')
        text.pop_back();
    return narrow(text);
}
class NativeTransport final : public HfTransport {
  public:
    void get(const std::string &initial, uint64_t offset, const std::string &etag,
             const HeadersCallback &on_headers, const DataCallback &receive) override {
        Handle session(WinHttpOpen(L"AlfredServer/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME,
                                   WINHTTP_NO_PROXY_BYPASS, 0));
        WinHttpSetTimeouts(session, 10000, 10000, 10000, 10000);
        auto url = initial;
        for (int redirect = 0; redirect < 6; ++redirect) {
            if (!trusted_hf_url(url))
                throw RequestError("Download origin is not authorized", {}, "untrusted_origin");
            auto address = wide(url);
            URL_COMPONENTS parts{};
            parts.dwStructSize = sizeof(parts);
            parts.dwHostNameLength = static_cast<DWORD>(-1);
            parts.dwUrlPathLength = static_cast<DWORD>(-1);
            parts.dwExtraInfoLength = static_cast<DWORD>(-1);
            if (!WinHttpCrackUrl(address.c_str(), static_cast<DWORD>(address.size()), 0, &parts) ||
                parts.nScheme != INTERNET_SCHEME_HTTPS || parts.nPort != 443)
                throw RequestError("Invalid HTTPS URL", {}, "invalid_url");
            const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
            require_public_dns(narrow(host));
            std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
            if (parts.dwExtraInfoLength)
                path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
            Handle connection(WinHttpConnect(session, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0));
            Handle request(WinHttpOpenRequest(connection, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                              WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
            DWORD disabled =
                WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_COOKIES;
            if (!WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled)))
                throw RequestError("Cannot secure HTTPS redirects", {}, "network_error", 502);
            std::wstring headers = L"Accept-Encoding: identity\r\n";
            if (offset) {
                headers += L"Range: bytes=" + std::to_wstring(offset) + L"-\r\n";
                if (!etag.empty())
                    headers += L"If-Range: " + wide(etag) + L"\r\n";
            }
            if (host == L"huggingface.co") {
                const auto secret = environment_value("HF_TOKEN").value_or("");
                if (!secret.empty()) {
                    if (secret.find_first_of("\r\n") != std::string::npos)
                        throw RequestError("Invalid HF credential", {}, "credential_error", 500);
                    headers += L"Authorization: Bearer " + wide(secret) + L"\r\n";
                }
            }
            if (!WinHttpSendRequest(request, headers.c_str(), static_cast<DWORD>(headers.size()),
                                    WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
                !WinHttpReceiveResponse(request, nullptr))
                throw RequestError("HTTPS request failed", {}, "network_error", 502);
            WINHTTP_CONNECTION_INFO peer{};
            peer.cbSize = sizeof(peer);
            DWORD peer_size = sizeof(peer);
            if (!WinHttpQueryOption(request, WINHTTP_OPTION_CONNECTION_INFO, &peer, &peer_size) ||
                !public_network_address(
                    address_text(reinterpret_cast<const sockaddr *>(&peer.RemoteAddress))))
                throw RequestError("Download peer is not public", {}, "untrusted_destination");
            DWORD status = 0, length = sizeof(status);
            if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                     WINHTTP_HEADER_NAME_BY_INDEX, &status, &length, WINHTTP_NO_HEADER_INDEX))
                throw RequestError("Invalid HTTPS response", {}, "network_error", 502);
            if (status >= 300 && status <= 399) {
                auto next = header(request, WINHTTP_QUERY_LOCATION);
                if (next.starts_with("/"))
                    next = "https://" + narrow(host) + next;
                url = next;
                continue;
            }
            HttpHeaders metadata = {{"etag", header(request, WINHTTP_QUERY_ETAG)},
                                    {"content-length", header(request, WINHTTP_QUERY_CONTENT_LENGTH)},
                                    {"content-range", header(request, WINHTTP_QUERY_CONTENT_RANGE)},
                                    {"accept-ranges", header(request, WINHTTP_QUERY_ACCEPT_RANGES)}};
            if (!on_headers(static_cast<int>(status), metadata))
                return;
            char buffer[65536];
            DWORD count = 0;
            while (WinHttpReadData(request, buffer, sizeof(buffer), &count)) {
                if (count == 0)
                    return;
                if (!receive(buffer, count))
                    return;
            }
            throw RequestError("Download connection interrupted", {}, "network_error", 502);
        }
        throw RequestError("Too many HTTPS redirects", {}, "network_error", 502);
    }
};
#else
class NativeTransport final : public HfTransport {
  public:
    void get(const std::string &, uint64_t, const std::string &, const HeadersCallback &,
             const DataCallback &) override {
        throw RequestError("HF HTTPS transport is not available on this platform build", {},
                           "network_unavailable", 503);
    }
};
#endif
} // namespace
std::unique_ptr<HfTransport> make_hf_transport() {
    return std::make_unique<NativeTransport>();
}
std::unique_ptr<HfTransport> make_offline_transport() {
    class Disabled final : public HfTransport {
      public:
        void get(const std::string &, uint64_t, const std::string &, const HeadersCallback &,
                 const DataCallback &) override {
            throw RequestError("Hugging Face network access is disabled", {}, "network_disabled", 503);
        }
    };
    return std::make_unique<Disabled>();
}
} // namespace alfred
