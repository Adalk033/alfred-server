#pragma once
#include <openssl/ssl.h>
#include <openssl/x509v3.h>
#include <set>
#include <ctime>
static_assert(OPENSSL_VERSION_MAJOR == 3 && OPENSSL_VERSION_MINOR == 5 && OPENSSL_VERSION_PATCH == 10);

namespace alfred {
// Snapshot the verified leaf, never reread a possibly replaced file for status.
struct ListenerCertificate {
    std::string sha256;
    std::string verified_ip;
    int64_t starts = 0, expires = 0;

    bool capture(const X509 *leaf, const std::string &ip) {
        unsigned char digest[EVP_MAX_MD_SIZE];
        unsigned int length = 0;
        std::tm start{}, end{};
        if (!X509_digest(leaf, EVP_sha256(), digest, &length) || length != 32 ||
            !ASN1_TIME_to_tm(X509_get0_notBefore(leaf), &start) ||
            !ASN1_TIME_to_tm(X509_get0_notAfter(leaf), &end)) return false;
        constexpr char hex[] = "0123456789abcdef";
        sha256.clear();
        for (unsigned i = 0; i < length; ++i) {
            sha256 += hex[digest[i] >> 4];
            sha256 += hex[digest[i] & 15];
        }
        starts = _mkgmtime64(&start);
        expires = _mkgmtime64(&end);
        verified_ip = ip;
        return true;
    }

    json status() const {
        if (sha256.empty() || starts < 0 || expires < 0) return nullptr;
        const auto now = std::time(nullptr);
        return {{"sha256", sha256}, {"verified_ip_san", verified_ip},
                {"not_before_unix", starts}, {"not_after_unix", expires},
                {"state", now < starts ? "not_yet_valid" : now >= expires ? "expired" : "valid"},
                {"renewal_due", expires - now <= 30 * 86400}};
    }
};
inline std::unique_ptr<httplib::SSLServer> private_listener(const json &policy,
                                                           const std::filesystem::path &dir,
                                                           ListenerCertificate *certificate = nullptr) {
    const auto host = policy.at("host").get<std::string>();
    for (const auto &path : {dir, dir / "ca.crt", dir / "server.crt", dir / "server.key"}) {
        const auto flags = GetFileAttributesW(path.c_str());
        if (flags == INVALID_FILE_ATTRIBUTES || (flags & FILE_ATTRIBUTE_REPARSE_POINT) ||
            (path != dir && !std::filesystem::is_regular_file(path)))
            throw RequestError("Missing or unsafe TLS material", {}, "invalid_tls_identity", 503);
    }
    auto server = std::make_unique<httplib::SSLServer>([&](httplib::tls::ctx_t raw) {
        auto *ctx = static_cast<SSL_CTX *>(raw);
        SSL_CTX_set_default_passwd_cb(ctx, [](char *, int, int, void *) { return 0; });
        SSL_CTX_set_options(ctx, SSL_OP_NO_TICKET | SSL_OP_NO_RENEGOTIATION);
        SSL_CTX_set_session_cache_mode(ctx, SSL_SESS_CACHE_OFF);
        if (OpenSSL_version_num() != OPENSSL_VERSION_NUMBER ||
            !SSL_CTX_set_min_proto_version(ctx, TLS1_3_VERSION) ||
            !SSL_CTX_set_max_proto_version(ctx, TLS1_3_VERSION) ||
            !SSL_CTX_set_max_early_data(ctx, 0) || !SSL_CTX_set_num_tickets(ctx, 0) ||
            !SSL_CTX_load_verify_file(ctx, (dir / "ca.crt").string().c_str()) ||
            !SSL_CTX_use_certificate_chain_file(ctx, (dir / "server.crt").string().c_str()) ||
            !SSL_CTX_use_PrivateKey_file(ctx, (dir / "server.key").string().c_str(), SSL_FILETYPE_PEM) ||
            !SSL_CTX_check_private_key(ctx)) return false;
        auto *leaf = SSL_CTX_get0_certificate(ctx);
        STACK_OF(X509) *chain = nullptr;
        SSL_CTX_get0_chain_certs(ctx, &chain);
        std::unique_ptr<X509_STORE_CTX, decltype(&X509_STORE_CTX_free)> verify(
            X509_STORE_CTX_new(), X509_STORE_CTX_free);
        return verify && X509_check_ca(leaf) == 0 &&
            X509_check_ip_asc(leaf, host.c_str(), 0) == 1 &&
            X509_STORE_CTX_init(verify.get(), SSL_CTX_get_cert_store(ctx), leaf, chain) == 1 &&
            X509_STORE_CTX_set_purpose(verify.get(), X509_PURPOSE_SSL_SERVER) == 1 &&
            X509_verify_cert(verify.get()) == 1 &&
            (!certificate || certificate->capture(leaf, host));
    });
    if (!server->is_valid())
        throw RequestError("Check TLS chain, IP SAN, validity and key", {}, "invalid_tls_identity", 503);
    const auto clients = policy.at("allowed_clients").get<std::set<std::string>>();
    server->set_address_family(AF_INET);
    server->set_accept_handler([clients](socket_t sock) {
        sockaddr_in peer{};
        socklen_t size = sizeof(peer);
        char address[INET_ADDRSTRLEN]{};
        return getpeername(sock, reinterpret_cast<sockaddr *>(&peer), &size) == 0 &&
            peer.sin_family == AF_INET &&
            inet_ntop(AF_INET, &peer.sin_addr, address, sizeof(address)) &&
            clients.contains(address);
    });
    return server;
}
} // namespace alfred
