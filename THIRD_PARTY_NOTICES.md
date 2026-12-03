# Dependencias

No se relicencia código de terceros. CMake fija fuentes y conserva sus licencias al descargarlas:

| Proyecto | Commit | Licencia |
|---|---|---|
| ggml-org/llama.cpp | 171527522610996f5f0acf12334e185156ca8f44 | MIT, con notices internos |
| yhirose/cpp-httplib | 197d1247bd7baabf49ebe6b8813a3a3266ecab23 | MIT |
| nlohmann/json | 55f93686c01528224f448c19128836e7df245f72 | MIT |
| gabime/spdlog | 79524ddd08a4ec981b7fea76afd08ee05f83755d | MIT; fmt incluido conserva su licencia |
| SRombauts/SQLiteCpp | df0a28ca9733f687ab7ce77f070c0df84368a45e | MIT; SQLite incluido conserva sus notices |

CUDA es un toolkit/runtime externo de NVIDIA y conserva sus términos. OpenSSL, si se encuentra, conserva su licencia; en Windows el hash y RNG de seguridad usan BCrypt del SO. PDFium y WinUI no forman parte del árbol/build Server.
