# Dependencias

No se relicencia código de terceros. CMake fija fuentes y conserva sus licencias al descargarlas:

| Proyecto | Commit | Licencia |
|---|---|---|
| ggml-org/llama.cpp v1.2.0 | 7b923e60af99239b876f33c192b736623ab573cf | MIT, con notices internos |
| Wuffs (vendorizado por llama.cpp) | vendor/wuffs en el pin anterior | MIT y Apache-2.0; conservar su LICENSE completo |
| yhirose/cpp-httplib | 197d1247bd7baabf49ebe6b8813a3a3266ecab23 | MIT |
| nlohmann/json | 55f93686c01528224f448c19128836e7df245f72 | MIT |
| gabime/spdlog | 79524ddd08a4ec981b7fea76afd08ee05f83755d | MIT; fmt incluido conserva su licencia |
| SRombauts/SQLiteCpp | df0a28ca9733f687ab7ce77f070c0df84368a45e | MIT; SQLite incluido conserva sus notices |

CUDA es un toolkit/runtime externo de NVIDIA y conserva sus términos. OpenSSL, si se encuentra, conserva su licencia; en Windows el hash y RNG de seguridad usan BCrypt del SO. PDFium y WinUI no forman parte del árbol/build Server.

## OpenSSL for native HTTPS

The optional Windows x64 transport links static libssl and libcrypto from [OpenSSL 3.5.10 LTS](https://openssl-library.org/source/) under [Apache-2.0](https://github.com/openssl/openssl/blob/openssl-3.5.10/LICENSE.txt). Retain the upstream license with distributed binaries. Source archive SHA-256 809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03. No runtime OpenSSL DLL or global provider installation is required.

Use the official openssl-3.5.10.tar.gz release and compare the signed upstream checksum before building. From a clean checkout run scripts/build-openssl.ps1 -Archive PATH in an x64 MSVC developer shell with native Windows Perl. This builds static libraries under out with no assembly, shared libraries, external modules or automatic configuration. The build used portable Strawberry Perl 5.40.5.1 x64 SHA-256 6619fe7eeef921ccddb4aac3972fb602a0c690a3074205b863ade998d7bc79a6. Configure Alfred with -DALFRED_TLS_ROOT=ABSOLUTE_PATH_TO_OUT/openssl-3.5.10 for each backend. Existing builds without this option remain local-only. Never substitute libraries from an unverified directory.

For an update, review [the 3.5 advisories](https://openssl-library.org/news/vulnerabilities-3.5/) including CVE-2026-121482, check branch support and obtain the signed fixed release. Update the digest, paths and compile-time version guard together. Build both backends, run CTest, the native TLS and Caddy contracts, verify the runtime version in system status and inspect the executable imports. Static linkage requires rebuilding and replacing the executable for security fixes. No third-party vulnerability scan or release SBOM is claimed.
