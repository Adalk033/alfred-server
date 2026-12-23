cmake_minimum_required(VERSION 3.20)
project(AlfredServer
    VERSION 1.0.20
    LANGUAGES CXX
    DESCRIPTION "Independent local GGUF inference server"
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
        message(FATAL_ERROR "CUDA requested but no CUDA compiler was found. Configure the CUDA toolchain, or explicitly select -DALFRED_CUDA=OFF for a CPU build.")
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
# Rollback baseline: 1579b02545274244eb159d204218d8dfab37baf0 (v1.1.1).
set(ALFRED_LLAMA_REVISION 7b923e60af99239b876f33c192b736623ab573cf)
# FindOpenMP's NVCC/MSVC candidate must reach the host compiler. Passing
# -openmp directly to NVCC fails on a clean configure and disables ggml's CPU
# OpenMP too. This selects a candidate; CMake still compiles/links its probe.
if(MSVC AND ALFRED_CUDA AND NOT DEFINED OpenMP_CUDA_FLAG)
    set(OpenMP_CUDA_FLAG "-Xcompiler=-openmp")
endif()
FetchContent_Declare(llama_cpp
    # Keep sources from earlier pins intact when reusing a build directory.
    SOURCE_DIR    "${CMAKE_BINARY_DIR}/_deps/llama_cpp-${ALFRED_LLAMA_REVISION}-src"
    GIT_REPOSITORY https://github.com/ggml-org/llama.cpp
    GIT_TAG        ${ALFRED_LLAMA_REVISION} # official llama.cpp v1.2.0
)
FetchContent_MakeAvailable(llama_cpp)
# A requested feature is not evidence that it reached the native runtime.
# In particular, FindOpenMP can fail its CUDA probe while MSVC supports OpenMP
# for the CPU backend, silently changing hybrid CPU execution characteristics.
if(WIN32 AND MSVC AND GGML_OPENMP AND NOT GGML_OPENMP_ENABLED)
    message(FATAL_ERROR
        "OpenMP was requested but ggml disabled it. Refusing a silent serial CPU fallback. "
        "Inspect FindOpenMP C/CXX/CUDA diagnostics and configure the matching toolchain; "
        "an intentional serial build must explicitly set GGML_OPENMP=OFF.")
endif()
find_package(Git REQUIRED)
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${llama_cpp_SOURCE_DIR}" rev-parse HEAD
    OUTPUT_VARIABLE ALFRED_LLAMA_ACTUAL_REVISION OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE ALFRED_LLAMA_REVISION_STATUS)
if(NOT ALFRED_LLAMA_REVISION_STATUS EQUAL 0 OR
   NOT ALFRED_LLAMA_ACTUAL_REVISION STREQUAL ALFRED_LLAMA_REVISION)
    message(FATAL_ERROR "llama.cpp source identity must match pinned ${ALFRED_LLAMA_REVISION}; got '${ALFRED_LLAMA_ACTUAL_REVISION}'. Use a matching isolated checkout.")
endif()
if(NOT EXISTS "${llama_cpp_SOURCE_DIR}/models/templates/Qwen4-35B-A3B.jinja")
    message(FATAL_ERROR
        "Missing Qwen4 template in ${llama_cpp_SOURCE_DIR}. "
        "Use llama.cpp ${ALFRED_LLAMA_REVISION}. For offline builds set "
        "FETCHCONTENT_SOURCE_DIR_LLAMA_CPP to the matching checkout. "
        "Otherwise refresh the dependency with FETCHCONTENT_FULLY_DISCONNECTED=OFF "
        "and FETCHCONTENT_UPDATES_DISCONNECTED=OFF.")
endif()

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
set(ALFRED_TLS_ROOT "" CACHE PATH "Verified OpenSSL 3.5.10 static source build (Windows x64)")
if(ALFRED_TLS_ROOT)
    set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
endif()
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


# --- OpenSSL (encriptacion AES-256-GCM, opcional) ---
find_package(OpenSSL QUIET)
if(NOT OpenSSL_FOUND)
    message(WARNING "OpenSSL unavailable; Windows security uses the native BCrypt provider.")
    add_compile_definitions(ALFRED_NO_OPENSSL)
endif()

# ============================================================================
# Ejecutable principal: Alfred
# ============================================================================
find_package(Threads REQUIRED)
add_library(alfred_engine STATIC
    src/app/llm_engine.cpp src/app/chat_inference.cpp src/app/tool_protocol.cpp
    src/app/string_utils.cpp src/app/logger.cpp src/app/inference_request.cpp src/app/model_profiles.cpp
)
target_include_directories(alfred_engine PUBLIC ${CMAKE_SOURCE_DIR}/include)
option(ALFRED_INFERENCE_TRACE "Diagnostic fixed-label NVTX inference phase ranges" OFF)
if(ALFRED_INFERENCE_TRACE)
    if(NOT ALFRED_CUDA)
        message(FATAL_ERROR "NVTX diagnostic tracing requires the CUDA toolkit build")
    endif()
    find_path(ALFRED_NVTX_INCLUDE_DIR nvtx3/nvToolsExt.h
        HINTS ${CUDAToolkit_INCLUDE_DIRS} "${ALFRED_CUDA_TOOLKIT_ROOT}/include" REQUIRED)
    target_include_directories(alfred_engine PRIVATE "${ALFRED_NVTX_INCLUDE_DIR}")
    target_compile_definitions(alfred_engine PRIVATE ALFRED_INFERENCE_TRACE=1)
endif()
target_link_libraries(alfred_engine PUBLIC llama llama-common nlohmann_json::nlohmann_json spdlog::spdlog Threads::Threads)
if(OpenSSL_FOUND)
    target_link_libraries(alfred_engine PUBLIC OpenSSL::Crypto)
endif()
if(MSVC)
    target_compile_options(alfred_engine PRIVATE /W4 /permissive- /utf-8)
    target_compile_options(alfred_engine PRIVATE $<$<CONFIG:Release>:/GL>)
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
if(ALFRED_TLS_ROOT)
    if(NOT WIN32 OR NOT EXISTS "${ALFRED_TLS_ROOT}/include/openssl/opensslv.h")
        message(FATAL_ERROR "Expected an OpenSSL Windows build directory")
    endif()
    target_compile_definitions(alfred_inference_service PUBLIC ALFRED_NATIVE_TLS CPPHTTPLIB_OPENSSL_SUPPORT)
    target_include_directories(alfred_inference_service PUBLIC "${ALFRED_TLS_ROOT}/include")
    target_link_libraries(alfred_inference_service PUBLIC
        "${ALFRED_TLS_ROOT}/libssl.lib" "${ALFRED_TLS_ROOT}/libcrypto.lib"
        ws2_32 crypt32 advapi32 user32 bcrypt)
endif()
add_library(alfred_model_manager STATIC src/server/model_manager.cpp src/server/model_downloads.cpp src/server/model_calibration.cpp src/server/hf_transport.cpp)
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
if(WIN32)
    enable_language(RC)
    configure_file(src/server/version.rc.in "${CMAKE_CURRENT_BINARY_DIR}/alfred-version.rc" @ONLY)
    target_sources(alfred-server PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/alfred-version.rc")
endif()
target_link_libraries(alfred-server PRIVATE alfred_server_system)
execute_process(COMMAND git -C "${CMAKE_CURRENT_SOURCE_DIR}" rev-parse HEAD
    OUTPUT_VARIABLE ALFRED_SOURCE_REVISION OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT ALFRED_SOURCE_REVISION MATCHES "^[0-9a-f]+$")
    set(ALFRED_SOURCE_REVISION "unknown")
endif()
target_compile_definitions(alfred-server PRIVATE ALFRED_VERSION="${PROJECT_VERSION}"
    ALFRED_SOURCE_REVISION="${ALFRED_SOURCE_REVISION}" ALFRED_CUDA_ENABLED=$<BOOL:${ALFRED_CUDA}>)
if(MSVC)
    target_compile_options(alfred-server PRIVATE /W4 /permissive- /utf-8)
    target_compile_options(alfred-server PRIVATE $<$<CONFIG:Release>:/GL>)
    target_link_options(alfred-server PRIVATE $<$<CONFIG:Release>:/LTCG>)
    if(ALFRED_CUDA)
        target_link_options(alfred-server PRIVATE /NODEFAULTLIB:LIBCMT)
    endif()
endif()

install(TARGETS alfred-server RUNTIME DESTINATION bin COMPONENT Runtime)

option(ALFRED_BUILD_TESTS "Compilar tests unitarios ligeros" ON)
set(ALFRED_LITERT_API_HEADERS "" CACHE PATH "Optional public LiteRT-LM header checkout for compile-only contract; no backend")
if(ALFRED_LITERT_API_HEADERS)
    add_library(litert_api_headers_contract OBJECT EXCLUDE_FROM_ALL tests/litert_api_headers_contract.cpp)
    target_include_directories(litert_api_headers_contract PRIVATE "${ALFRED_LITERT_API_HEADERS}")
endif()
if(ALFRED_BUILD_TESTS)
    if(WIN32)
        add_executable(test_data_directory_acl tests/test_data_directory_acl.cpp src/server/security.cpp)
        target_include_directories(test_data_directory_acl PRIVATE include)
        target_link_libraries(test_data_directory_acl PRIVATE bcrypt advapi32)
        add_test(NAME data_directory_acl COMMAND test_data_directory_acl ${CMAKE_CURRENT_BINARY_DIR}/test-data-acl)
    endif()
    # Isolated upstream baseline for draft verification. Never installed or
    # launched by the service.
    add_executable(alfred_spec_probe EXCLUDE_FROM_ALL
        "${llama_cpp_SOURCE_DIR}/examples/speculative-simple/speculative-simple.cpp")
    target_link_libraries(alfred_spec_probe PRIVATE llama-common llama Threads::Threads)
    target_compile_features(alfred_spec_probe PRIVATE cxx_std_17)
    # Probe only. Keep the pinned checkout and production graph unchanged.
    if(MSVC AND NOT BUILD_SHARED_LIBS)
        set(qwen_source "${llama_cpp_SOURCE_DIR}/src/models/qwen4exp.cpp")
        file(READ "${qwen_source}" graph)
        set(tap [=[        if ((size_t) il < cparams.embeddings_layer_inp.size() && cparams.embeddings_layer_inp[il]) {
            res->t_layer_inp[il] = hc_stream_mean(ctx0, res_hc);
            cb(res->t_layer_inp[il], "layer_inp", il);
            ggml_build_forward_expand(gf, res->t_layer_inp[il]);
        }]=])
        set(anchor "        ggml_tensor * cur = attn_mix.cur;")
        string(FIND "${graph}" "${tap}" tap_index)
        string(FIND "${graph}" "${anchor}" anchor_index)
        if(tap_index GREATER 0 AND anchor_index GREATER tap_index)
            string(REPLACE "${tap}" "" graph "${graph}")
            string(REPLACE "hc_stream_mean(ctx0, res_hc)" "cur" mixed "${tap}")
            string(REPLACE "${anchor}" "${anchor}\n${mixed}" graph "${graph}")
            set(mixed_source "${CMAKE_CURRENT_BINARY_DIR}/qwen4exp-mixed.cpp")
            file(CONFIGURE OUTPUT "${mixed_source}" CONTENT "${graph}" @ONLY)
            # The upstream sample uses a strict > termination test and passes
            # zero as an unlimited draft size on the last remaining token.
            file(READ "${llama_cpp_SOURCE_DIR}/examples/speculative-simple/speculative-simple.cpp" driver)
            string(REPLACE "n_predict > params.n_predict" "n_predict >= params.n_predict" driver "${driver}")
            string(REPLACE "/* .drafting   = */ true," "/* .drafting   = */ n_draft_max > 0," driver "${driver}")
            set(bounded_source "${CMAKE_CURRENT_BINARY_DIR}/speculative-bounded.cpp")
            file(CONFIGURE OUTPUT "${bounded_source}" CONTENT "${driver}" @ONLY)
            add_executable(alfred_dflash_probe EXCLUDE_FROM_ALL "${bounded_source}" "${mixed_source}")
            target_include_directories(alfred_dflash_probe PRIVATE
                "${llama_cpp_SOURCE_DIR}/src/models" "${llama_cpp_SOURCE_DIR}/src" "${llama_cpp_BINARY_DIR}/src")
            target_link_libraries(alfred_dflash_probe PRIVATE llama-common llama Threads::Threads)
            target_compile_options(alfred_dflash_probe PRIVATE /Zc:char8_t-)
        endif()
    endif()
    enable_testing()
    add_executable(test_calibration_environment tests/test_calibration_environment.cpp)
    target_link_libraries(test_calibration_environment PRIVATE alfred_server_store)
    add_test(NAME calibration_environment COMMAND test_calibration_environment)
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
    add_executable(test_draft_contract tests/test_draft_contract.cpp)
    target_link_libraries(test_draft_contract PRIVATE alfred_model_manager)
    if(MSVC AND ALFRED_CUDA)
        target_compile_options(test_draft_contract PRIVATE /utf-8)
        target_link_options(test_draft_contract PRIVATE /NODEFAULTLIB:LIBCMT)
    endif()
    add_test(NAME draft_contract COMMAND test_draft_contract)
    add_executable(test_model_manager tests/test_model_manager.cpp)
    target_link_libraries(test_model_manager PRIVATE alfred_model_manager)
    if(MSVC AND ALFRED_CUDA)
        target_link_options(test_model_manager PRIVATE /NODEFAULTLIB:LIBCMT)
    endif()
    add_test(NAME model_manager COMMAND test_model_manager ${CMAKE_CURRENT_BINARY_DIR}/test-model-manager "${llama_cpp_SOURCE_DIR}/models/templates")
    add_test(NAME model_manager_junction COMMAND test_model_manager ${CMAKE_CURRENT_BINARY_DIR}/test-model-manager "${llama_cpp_SOURCE_DIR}/models/templates" --junction)
    add_executable(test_server_security tests/test_server_security.cpp)
    target_link_libraries(test_server_security PRIVATE alfred_server_store)
    add_test(NAME server_security COMMAND test_server_security ${CMAKE_CURRENT_BINARY_DIR}/test-server-security)
    add_executable(test_engine_contract tests/test_engine_contract.cpp)
    target_link_libraries(test_engine_contract PRIVATE alfred_engine)
    add_executable(test_inference_request tests/test_inference_request.cpp src/app/inference_request.cpp)
    target_include_directories(test_inference_request PRIVATE ${CMAKE_SOURCE_DIR}/include)
    target_link_libraries(test_inference_request PRIVATE nlohmann_json::nlohmann_json)
    add_test(NAME inference_request COMMAND test_inference_request)
    add_executable(test_model_profiles tests/test_model_profiles.cpp)
    target_link_libraries(test_model_profiles PRIVATE alfred_engine)
    add_test(NAME model_profiles COMMAND test_model_profiles "${llama_cpp_SOURCE_DIR}/models/templates")
    add_executable(test_resource_planner tests/test_resource_planner.cpp)
    target_link_libraries(test_resource_planner PRIVATE alfred_engine)
    add_test(NAME resource_planner COMMAND test_resource_planner)
    add_executable(test_calibration_policy tests/test_calibration_policy.cpp)
    target_include_directories(test_calibration_policy PRIVATE ${CMAKE_SOURCE_DIR}/include)
    target_link_libraries(test_calibration_policy PRIVATE nlohmann_json::nlohmann_json llama)
    add_test(NAME calibration_policy COMMAND test_calibration_policy)
    if(MSVC AND ALFRED_CUDA)
        target_link_options(test_model_profiles PRIVATE /NODEFAULTLIB:LIBCMT)
        target_link_options(test_resource_planner PRIVATE /NODEFAULTLIB:LIBCMT)
    endif()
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

    add_executable(test_model_fit tests/test_model_fit.cpp src/app/model_fit.cpp)
    target_include_directories(test_model_fit PRIVATE ${CMAKE_SOURCE_DIR}/include)
    add_test(NAME model_fit COMMAND test_model_fit)

    add_executable(test_stream_text tests/test_stream_text.cpp src/app/string_utils.cpp)
    target_include_directories(test_stream_text PRIVATE ${CMAKE_SOURCE_DIR}/include)
    if(OpenSSL_FOUND)
        target_link_libraries(test_stream_text PRIVATE OpenSSL::Crypto)
    endif()
    add_test(NAME stream_text COMMAND test_stream_text)

endif()
