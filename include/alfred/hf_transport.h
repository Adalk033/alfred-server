#pragma once
#include "alfred/inference_request.h"
#include <map>
#include <memory>

namespace alfred {
using HttpHeaders = std::map<std::string, std::string>;
using HeadersCallback = std::function<bool(int, const HttpHeaders &)>;
using DataCallback = std::function<bool(const char *, size_t)>;
class HfTransport {
  public:
    virtual ~HfTransport() = default;
    virtual void get(const std::string &url, uint64_t offset, const std::string &etag,
                     const HeadersCallback &headers, const DataCallback &data) = 0;
    json get_json(const std::string &url);
};
std::unique_ptr<HfTransport> make_hf_transport();
std::unique_ptr<HfTransport> make_offline_transport();
bool trusted_hf_url(const std::string &url);
bool public_network_address(const std::string &address);
std::string url_encode(const std::string &value, bool preserve_slashes = false);
} // namespace alfred
