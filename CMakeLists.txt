cmake_minimum_required(VERSION 3.20)
project(AlfredCpp
    VERSION 0.49.0
    LANGUAGES CXX
    DESCRIPTION "Alfred - Asistente IA local en C++ con HuggingFace + CUDA"
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Forzar API minima de Windows 10 para dependencias (ej. cpp-httplib)
# y evitar defaults antiguos en MinGW.
if(WIN32)
    add_compile_definitions(
        WINVER=0x0A00
        _WIN32_WINNT=0x0A00
        NTDDI_VERSION=0x0A000000
    )
endif()

# Build type por defecto: Release (aplica a generadores de config unica como Ninja/Make)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de build (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
    message(STATUS "CMAKE_BUILD_TYPE no especificado, usando Release por defecto")
endif()

# ============================================================================
# Opciones de compilacion
# ============================================================================
option(ALFRED_CUDA        "Habilitar soporte CUDA para inferencia LLM"  ON)
option(ALFRED_BUILD_LEGACY_BACKEND "Build the transitional desktop assistant adapter" ON)
# Arquitecturas de distribucion: 75 Turing, 86 Ampere, 89 Ada y 120 Blackwell RTX.
# Para compilar solo para la GPU local, usar: -DALFRED_CUDA_ARCH=native
set(ALFRED_CUDA_ARCH "75;86;89;120" CACHE STRING "Arquitecturas CUDA objetivo para distribucion")

# Habilitar lenguaje CUDA si esta solicitado y disponible
if(ALFRED_CUDA)
    # Usar cudart dinamico para que el runtime CUDA que requiere el ejecutable
    # se pueda distribuir de forma explicita junto con la aplicacion.
    set(CMAKE_CUDA_RUNTIME_LIBRARY Shared)
    include(CheckLanguage)
    check_language(CUDA)
    if(CMAKE_CUDA_COMPILER)
        enable_language(CUDA)
        # Mantener compilador, headers y librerias en el mismo toolkit cuando
        # hay varias versiones de CUDA instaladas en la maquina.
        get_filename_component(ALFRED_CUDA_BIN_DIR
            "${CMAKE_CUDA_COMPILER}" DIRECTORY)
        get_filename_component(ALFRED_CUDA_TOOLKIT_ROOT
            "${ALFRED_CUDA_BIN_DIR}" DIRECTORY)
        set(CUDAToolkit_ROOT "${ALFRED_CUDA_TOOLKIT_ROOT}"
            CACHE PATH "CUDA toolkit matching CMAKE_CUDA_COMPILER" FORCE)
        message(STATUS "CUDA habilitado: ${CMAKE_CUDA_COMPILER}")
    else()
        message(WARNING "CUDA solicitado pero no se encontro compilador CUDA. Deshabilitando CUDA.")
        set(ALFRED_CUDA OFF)
    endif()
endif()

# ============================================================================
# Dependencias externas via FetchContent
# ============================================================================
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# --- llama.cpp (inferencia LLM + embeddings con CUDA nativo) ---
# Reemplaza Ollama: carga modelos GGUF de HuggingFace directamente
set(GGML_CUDA ${ALFRED_CUDA} CACHE BOOL "CUDA en ggml backend" FORCE)

# No optimizar el backend CPU para la maquina que compila el instalador.
# GGML_NATIVE hace deteccion durante la configuracion y en MSVC puede terminar
# seleccionando /arch:AVX512. El binario resultante falla con 0xC000001D al
# ejecutarse en CPUs modernas que no exponen AVX-512 (por ejemplo Intel
# Alder/Raptor Lake), incluso cuando la inferencia principal usa CUDA.
#
# AVX2 es el maximo permitido para el paquete distribuible de Alfred. Tambien
# fijamos todas las variantes AVX-512 a OFF para que una cache CMake anterior
# no pueda volver a habilitarlas.
set(GGML_NATIVE       OFF CACHE BOOL "No generar instrucciones para la CPU de build" FORCE)
set(GGML_SSE42        ON  CACHE BOOL "ggml: enable SSE 4.2" FORCE)
set(GGML_AVX          ON  CACHE BOOL "ggml: enable AVX" FORCE)
set(GGML_AVX2         ON  CACHE BOOL "ggml: enable AVX2" FORCE)
set(GGML_BMI2         ON  CACHE BOOL "ggml: enable BMI2" FORCE)
set(GGML_AVX512       OFF CACHE BOOL "ggml: disable AVX512F" FORCE)
set(GGML_AVX512_VBMI  OFF CACHE BOOL "ggml: disable AVX512-VBMI" FORCE)
set(GGML_AVX512_VNNI  OFF CACHE BOOL "ggml: disable AVX512-VNNI" FORCE)
set(GGML_AVX512_BF16  OFF CACHE BOOL "ggml: disable AVX512-BF16" FORCE)

set(LLAMA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(LLAMA_BUILD_COMMON ON CACHE BOOL "" FORCE)
set(LLAMA_OPENSSL OFF CACHE BOOL "" FORCE)
set(LLAMA_SUBPROCESS OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

# Arquitecturas CUDA configurables para distribucion multiplataforma
if(ALFRED_CUDA)
    set(CMAKE_CUDA_ARCHITECTURES ${ALFRED_CUDA_ARCH} CACHE STRING "CUDA architectures" FORCE)
    message(STATUS "CUDA architectures: ${CMAKE_CUDA_ARCHITECTURES}")
endif()

# FetchContent necesita un clon sin GIT_SHALLOW para resolver estos commits.
FetchContent_Declare(llama_cpp
    GIT_REPOSITORY https://github.com/ggml-org/llama.cpp
    GIT_TAG        171527522610996f5f0acf12334e185156ca8f44 # v1.1.0
)
FetchContent_MakeAvailable(llama_cpp)

# Fix: llama.cpp usa u8"" literales que en C++20 MSVC son char8_t incompatible
# con const char*. Desactivamos char8_t para targets de llama.cpp.
if(MSVC)
    if(TARGET llama)
        target_compile_options(llama PRIVATE /Zc:char8_t-)
    endif()
    if(TARGET ggml)
        target_compile_options(ggml PRIVATE /Zc:char8_t-)
    endif()
endif()
set(HTTPLIB_REQUIRE_OPENSSL OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_NON_BLOCKING_GETADDRINFO OFF CACHE BOOL "" FORCE)
FetchContent_Declare(httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib
    GIT_TAG        197d1247bd7baabf49ebe6b8813a3a3266ecab23 # v0.68.0
)
FetchContent_MakeAvailable(httplib)

# --- nlohmann/json (parsing JSON para API REST) ---
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
FetchContent_Declare(json
    GIT_REPOSITORY https://github.com/nlohmann/json
    GIT_TAG        55f93686c01528224f448c19128836e7df245f72 # v3.12.0
)
FetchContent_MakeAvailable(json)

# --- spdlog (logging estructurado) ---
FetchContent_Declare(spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog
    GIT_TAG        79524ddd08a4ec981b7fea76afd08ee05f83755d # v1.17.0
)
FetchContent_MakeAvailable(spdlog)

# --- SQLiteCpp (wrapper SQLite para C++) ---
set(SQLITECPP_RUN_CPPLINT OFF CACHE BOOL "" FORCE)
set(SQLITECPP_RUN_CPPCHECK OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SQLiteCpp
    GIT_REPOSITORY https://github.com/SRombauts/SQLiteCpp
    GIT_TAG        df0a28ca9733f687ab7ce77f070c0df84368a45e # 3.4.0
)
FetchContent_MakeAvailable(SQLiteCpp)

# --- PDFium (extraccion de texto desde PDFs) ---
if(ALFRED_BUILD_LEGACY_BACKEND)
# La publicación inmutable 160.0.8179.0 incluye binarios y cabeceras.
set(PDFIUM_RELEASE_URL "https://github.com/bblanchon/pdfium-binaries/releases/download/chromium%2F8179")
if(WIN32)
    set(PDFIUM_ARCHIVE "pdfium-win-x64.tgz")
elseif(APPLE)
    set(PDFIUM_ARCHIVE "pdfium-mac-x64.tgz")
else()
    set(PDFIUM_ARCHIVE "pdfium-linux-x64.tgz")
endif()

FetchContent_Declare(pdfium
    URL            "${PDFIUM_RELEASE_URL}/${PDFIUM_ARCHIVE}"
    TLS_VERIFY     TRUE
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(pdfium)

# El paquete descomprime en <pdfium_SOURCE_DIR>/{include,lib,bin}
set(PDFIUM_INCLUDE_DIR "${pdfium_SOURCE_DIR}/include")
if(WIN32)
    set(PDFIUM_LIBRARY "${pdfium_SOURCE_DIR}/lib/pdfium.dll.lib")
    set(PDFIUM_RUNTIME "${pdfium_SOURCE_DIR}/bin/pdfium.dll")
elseif(APPLE)
    set(PDFIUM_LIBRARY "${pdfium_SOURCE_DIR}/lib/libpdfium.dylib")
    set(PDFIUM_RUNTIME "${PDFIUM_LIBRARY}")
else()
    set(PDFIUM_LIBRARY "${pdfium_SOURCE_DIR}/lib/libpdfium.so")
    set(PDFIUM_RUNTIME "${PDFIUM_LIBRARY}")
endif()

add_library(pdfium SHARED IMPORTED)
set_target_properties(pdfium PROPERTIES
    IMPORTED_LOCATION "${PDFIUM_RUNTIME}"
    IMPORTED_IMPLIB   "${PDFIUM_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${PDFIUM_INCLUDE_DIR}"
)
endif()

# --- OpenSSL (encriptacion AES-256-GCM, opcional) ---
find_package(OpenSSL QUIET)
if(NOT OpenSSL_FOUND)
    message(WARNING "OpenSSL no encontrado. Encriptacion AES-256-GCM deshabilitada.")
    add_compile_definitions(ALFRED_NO_OPENSSL)
endif()

# ============================================================================
# Ejecutable principal: Alfred
# ============================================================================
find_package(Threads REQUIRED)
add_library(alfred_engine STATIC
    src/app/llm_engine.cpp src/app/chat_inference.cpp src/app/tool_protocol.cpp
    src/app/string_utils.cpp src/app/logger.cpp src/app/inference_request.cpp
)
target_include_directories(alfred_engine PUBLIC ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(alfred_engine PUBLIC llama llama-common nlohmann_json::nlohmann_json spdlog::spdlog Threads::Threads)
if(OpenSSL_FOUND)
    target_link_libraries(alfred_engine PUBLIC OpenSSL::Crypto)
endif()
if(MSVC)
    target_compile_options(alfred_engine PRIVATE /W4 /permissive- /utf-8)
endif()

set(ALFRED_SOURCES
    src/app/config.cpp
    src/app/inference_config_validation.cpp
    src/app/paths.cpp
    src/app/gpu_manager.cpp
    src/app/model_fit.cpp
    src/app/encryption.cpp
    src/app/db_manager.cpp
    src/app/database_backup.cpp
    src/app/model_lifecycle.cpp
    src/app/alfred_core.cpp
    src/app/conversation_manager.cpp
    src/app/token_accountant.cpp
    src/app/tone.cpp
    src/app/pdf_extractor.cpp
    src/app/endpoints.cpp
    src/app/http_server.cpp
)

if(ALFRED_BUILD_LEGACY_BACKEND)
    add_executable(alfred src/main.cpp ${ALFRED_SOURCES})
endif()

add_library(alfred_server_store STATIC src/server/security.cpp src/server/store.cpp src/server/usage_store.cpp)
target_include_directories(alfred_server_store PUBLIC ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(alfred_server_store PUBLIC SQLiteCpp nlohmann_json::nlohmann_json)
if(WIN32)
    target_link_libraries(alfred_server_store PUBLIC bcrypt advapi32)
elseif(OpenSSL_FOUND)
    target_link_libraries(alfred_server_store PUBLIC OpenSSL::Crypto)
endif()
add_library(alfred_inference_service STATIC src/server/inference_service.cpp src/server/inference_provider.cpp src/server/server_config.cpp src/server/usage_accounting.cpp)
target_link_libraries(alfred_inference_service PUBLIC alfred_engine alfred_server_store httplib::httplib)
add_library(alfred_model_manager STATIC src/server/model_manager.cpp src/server/model_downloads.cpp src/server/hf_transport.cpp)
target_link_libraries(alfred_model_manager PUBLIC alfred_inference_service)
if(WIN32)
    target_link_libraries(alfred_model_manager PRIVATE winhttp ws2_32)
endif()
if(MSVC)
    target_compile_options(alfred_model_manager PRIVATE /W4 /permissive- /utf-8)
    target_compile_options(alfred_inference_service PRIVATE /W4 /permissive- /utf-8)
endif()
add_library(alfred_server_system STATIC src/server/server_console.cpp src/app/gpu_manager.cpp src/app/model_fit.cpp)
target_link_libraries(alfred_server_system PUBLIC alfred_model_manager)
target_compile_definitions(alfred_server_system PRIVATE ALFRED_CUDA_ENABLED=$<BOOL:${ALFRED_CUDA}>)
if(WIN32)
    target_link_libraries(alfred_server_system PRIVATE winhttp)
endif()
add_executable(alfred-server src/server/main.cpp src/server/admin_api.cpp src/server/model_api.cpp)
target_link_libraries(alfred-server PRIVATE alfred_server_system)
target_compile_definitions(alfred-server PRIVATE ALFRED_VERSION="${PROJECT_VERSION}" ALFRED_CUDA_ENABLED=$<BOOL:${ALFRED_CUDA}>)
if(MSVC)
    target_compile_options(alfred-server PRIVATE /W4 /permissive- /utf-8)
    if(ALFRED_CUDA)
        target_link_options(alfred-server PRIVATE /NODEFAULTLIB:LIBCMT)
    endif()
endif()

if(ALFRED_BUILD_LEGACY_BACKEND)
target_include_directories(alfred PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

# Los warnings estrictos pertenecen al codigo de Alfred. Aplicarlos
# globalmente tambien afectaba a llama.cpp/CUDA y generaba millones de lineas
# de warnings de terceros en cada build del action.
if(MSVC)
    target_compile_options(alfred PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:/W4>
        $<$<COMPILE_LANGUAGE:CXX>:/permissive->
        $<$<COMPILE_LANGUAGE:CXX>:/utf-8>
    )
else()
    target_compile_options(alfred PRIVATE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion
    )
endif()

target_link_libraries(alfred PRIVATE
    alfred_engine
    llama
    llama-common
    httplib::httplib
    nlohmann_json::nlohmann_json
    spdlog::spdlog
    SQLiteCpp
    pdfium
)

# cudadevrt es siempre una biblioteca estatica y declara LIBCMT incluso cuando
# todo el codigo host se compila con /MD. Ignorar esa directiva concreta evita
# mezclar el CRT estatico con MSVCRT; los proyectos generados conservan /MD.
if(MSVC AND ALFRED_CUDA)
    target_link_options(alfred PRIVATE /NODEFAULTLIB:LIBCMT)
endif()

# Copiar runtime de PDFium junto al ejecutable (Windows requiere el DLL al lado).
add_custom_command(TARGET alfred POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PDFIUM_RUNTIME}"
            "$<TARGET_FILE_DIR:alfred>"
)

if(OpenSSL_FOUND)
    target_link_libraries(alfred PRIVATE OpenSSL::SSL OpenSSL::Crypto)
endif()

# Threads requerido por varios componentes
find_package(Threads REQUIRED)
target_link_libraries(alfred PRIVATE Threads::Threads)

# Defines accesibles desde el codigo de Alfred.
target_compile_definitions(alfred PRIVATE
    ALFRED_VERSION="${PROJECT_VERSION}"
    ALFRED_CUDA_ENABLED=$<BOOL:${ALFRED_CUDA}>
)

# Whole Program Optimization + Link-Time Code Generation en Release (MSVC)
# Las demas flags de Release/Debug las gestiona CMake automaticamente
if(MSVC)
    target_compile_options(alfred PRIVATE $<$<CONFIG:Release>:/GL>)
    target_link_options(alfred PRIVATE $<$<CONFIG:Release>:/LTCG>)
endif()

# Install target para distribucion y CI/CD
install(TARGETS alfred
    RUNTIME DESTINATION bin
    COMPONENT Runtime
)
endif()
install(TARGETS alfred-server RUNTIME DESTINATION bin COMPONENT Runtime)

option(ALFRED_BUILD_TESTS "Compilar tests unitarios ligeros" ON)
if(ALFRED_BUILD_TESTS)
    enable_testing()
    add_executable(test_usage_store tests/test_usage_store.cpp)
    target_link_libraries(test_usage_store PRIVATE alfred_server_store Threads::Threads)
    add_test(NAME usage_store COMMAND test_usage_store ${CMAKE_CURRENT_BINARY_DIR}/test-usage)
    add_executable(test_inference_provider tests/test_inference_provider.cpp)
    target_link_libraries(test_inference_provider PRIVATE alfred_inference_service)
    if(MSVC AND ALFRED_CUDA)
        target_link_options(test_inference_provider PRIVATE /NODEFAULTLIB:LIBCMT)
    endif()
    add_test(NAME inference_provider COMMAND test_inference_provider)
    add_executable(test_server_config tests/test_server_config.cpp)
    target_link_libraries(test_server_config PRIVATE alfred_model_manager)
    if(MSVC AND ALFRED_CUDA)
        target_link_options(test_server_config PRIVATE /NODEFAULTLIB:LIBCMT)
    endif()
    add_test(NAME server_config COMMAND test_server_config ${CMAKE_CURRENT_BINARY_DIR}/test-server-config)
    add_executable(test_model_manager tests/test_model_manager.cpp)
    target_link_libraries(test_model_manager PRIVATE alfred_model_manager)
    if(MSVC AND ALFRED_CUDA)
        target_link_options(test_model_manager PRIVATE /NODEFAULTLIB:LIBCMT)
    endif()
    add_test(NAME model_manager COMMAND test_model_manager ${CMAKE_CURRENT_BINARY_DIR}/test-model-manager)
    add_executable(test_server_security tests/test_server_security.cpp)
    target_link_libraries(test_server_security PRIVATE alfred_server_store)
    add_test(NAME server_security COMMAND test_server_security ${CMAKE_CURRENT_BINARY_DIR}/test-server-security)
    add_executable(test_engine_contract tests/test_engine_contract.cpp)
    target_link_libraries(test_engine_contract PRIVATE alfred_engine)
    add_executable(test_inference_request tests/test_inference_request.cpp src/app/inference_request.cpp)
    target_include_directories(test_inference_request PRIVATE ${CMAKE_SOURCE_DIR}/include)
    target_link_libraries(test_inference_request PRIVATE nlohmann_json::nlohmann_json)
    add_test(NAME inference_request COMMAND test_inference_request)
    add_executable(test_chat_templates tests/test_chat_templates.cpp)
    target_link_libraries(test_chat_templates PRIVATE llama-common)
    add_test(NAME chat_templates COMMAND test_chat_templates "${llama_cpp_SOURCE_DIR}/models/templates")

    add_executable(test_tool_protocol
        tests/test_tool_protocol.cpp
        src/app/tool_protocol.cpp
    )
    target_include_directories(test_tool_protocol PRIVATE
        ${CMAKE_SOURCE_DIR}/include
    )
    target_link_libraries(test_tool_protocol PRIVATE
        nlohmann_json::nlohmann_json
    )
    if(MSVC)
        target_compile_options(test_tool_protocol PRIVATE /UNDEBUG)
    else()
        target_compile_options(test_tool_protocol PRIVATE -UNDEBUG)
    endif()

    add_test(NAME tool_protocol COMMAND test_tool_protocol)
    if(ALFRED_BUILD_LEGACY_BACKEND)
    add_executable(test_conversation_history
        tests/test_conversation_history.cpp
        src/app/db_manager.cpp
        src/app/encryption.cpp
        src/app/logger.cpp
        src/app/string_utils.cpp
    )
    target_include_directories(test_conversation_history PRIVATE ${CMAKE_SOURCE_DIR}/include)
    target_link_libraries(test_conversation_history PRIVATE
        nlohmann_json::nlohmann_json spdlog::spdlog SQLiteCpp Threads::Threads
    )
    if(OpenSSL_FOUND)
        target_link_libraries(test_conversation_history PRIVATE OpenSSL::Crypto)
    endif()

    add_test(NAME conversation_history COMMAND test_conversation_history)

    add_executable(test_inference_config_validation
        tests/test_inference_config_validation.cpp
        src/app/inference_config_validation.cpp
    )
    target_include_directories(test_inference_config_validation PRIVATE ${CMAKE_SOURCE_DIR}/include)
    target_link_libraries(test_inference_config_validation PRIVATE nlohmann_json::nlohmann_json)
    add_test(NAME inference_config_validation COMMAND test_inference_config_validation)
    endif()

    add_executable(test_model_fit tests/test_model_fit.cpp src/app/model_fit.cpp)
    target_include_directories(test_model_fit PRIVATE ${CMAKE_SOURCE_DIR}/include)
    add_test(NAME model_fit COMMAND test_model_fit)

    add_executable(test_stream_text tests/test_stream_text.cpp src/app/string_utils.cpp)
    target_include_directories(test_stream_text PRIVATE ${CMAKE_SOURCE_DIR}/include)
    if(OpenSSL_FOUND)
        target_link_libraries(test_stream_text PRIVATE OpenSSL::Crypto)
    endif()
    add_test(NAME stream_text COMMAND test_stream_text)

    if(ALFRED_BUILD_LEGACY_BACKEND)
    add_executable(test_encryption_records
        tests/test_encryption_records.cpp
        src/app/encryption.cpp
        src/app/logger.cpp
    )
    target_include_directories(test_encryption_records PRIVATE ${CMAKE_SOURCE_DIR}/include)
    target_link_libraries(test_encryption_records PRIVATE spdlog::spdlog Threads::Threads)
    if(OpenSSL_FOUND)
        target_link_libraries(test_encryption_records PRIVATE OpenSSL::Crypto)
        set(encryption_test_modes invalid missing roundtrip)
    else()
        set(encryption_test_modes unsupported)
    endif()
    foreach(test_mode IN LISTS encryption_test_modes)
        set(test_path "${CMAKE_CURRENT_BINARY_DIR}/test-encryption/${test_mode}")
        file(MAKE_DIRECTORY "${test_path}")
        add_test(NAME encryption_${test_mode} COMMAND test_encryption_records "${test_path}" "${test_mode}")
    endforeach()
    endif()
endif()

# El runtime de PDFium (DLL en Windows, .so/.dylib en otros) debe acompanar al binario.
if(ALFRED_BUILD_LEGACY_BACKEND)
install(FILES "${PDFIUM_RUNTIME}"
    DESTINATION bin
    COMPONENT Runtime
)
endif()
