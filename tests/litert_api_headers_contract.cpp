// Compile-only contract against public LiteRT-LM headers. No engine is linked,
// installed or advertised, and no model or credential is opened.
#include "c/engine.h"
#include <type_traits>

static_assert(LITERT_LM_C_API_VERSION_MAJOR == 1);
static_assert(LITERT_LM_C_API_VERSION_MINOR >= 2);
using Status = LiteRtLmStatusCode;
static_assert(std::is_same_v<decltype(&litert_lm_get_api_version), Status (*)(int*, int*, int*)>);
static_assert(std::is_same_v<decltype(&litert_lm_engine_create),
    Status (*)(const LiteRtLmEngineSettings*, LiteRtLmEngine**)>);
static_assert(std::is_same_v<decltype(&litert_lm_engine_create_session),
    Status (*)(LiteRtLmEngine*, LiteRtLmSessionConfig*, LiteRtLmSession**)>);
static_assert(std::is_same_v<decltype(&litert_lm_session_cancel_process), Status (*)(LiteRtLmSession*)>);
static_assert(std::is_same_v<decltype(&litert_lm_session_delete), void (*)(LiteRtLmSession*)>);
static_assert(std::is_same_v<decltype(&litert_lm_engine_delete), void (*)(LiteRtLmEngine*)>);
static_assert(std::is_same_v<decltype(&litert_lm_session_generate_content_stream),
    Status (*)(LiteRtLmSession*, const LiteRtLmInputData* const*, size_t, LiteRtLmStreamCallback, void*)>);
