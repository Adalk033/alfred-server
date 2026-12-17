// ============================================================================
// llm_engine.h - Motor de inferencia LLM via llama.cpp
// ============================================================================
// REEMPLAZA OLLAMA COMPLETAMENTE
// Carga modelos GGUF de HuggingFace directamente usando llama.cpp.
// Soporte nativo CUDA para inferencia acelerada por GPU.
//
// Modelos recomendados (descargar de HuggingFace en formato GGUF):
//   - gemma-2-9b-it (Q5_K_M para 16GB+ VRAM, Q4_K_M para 8GB)
//   - llama-3.1-8b-instruct (alternativa)
//   - mistral-7b-instruct (alternativa ligera)
// ============================================================================
#pragma once

#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <mutex>
#include <atomic>
#include <optional>
#include <cstdint>
#include "alfred/tool_protocol.h"

// Forward declarations de llama.cpp
struct llama_model;
struct llama_context;
struct llama_sampler;
struct llama_vocab;
class common_chat_session;

namespace alfred {

struct LLMConfig {
    std::string model_path;
    int n_ctx           = 2048;
    int n_gpu_layers    = 20;
    int configured_gpu_layers = -1;
    int calibrated_context = 0;
    json calibration_evidence = nullptr;
    // Private advisory plans must neither read nor evict production candidates.
    bool placement_cache_enabled = true;
    // Optional independent snapshot for a single CUDA device. Never serialized.
    std::function<std::optional<uint64_t>()> device_free_bytes;
    // Optional registry-owned metadata persistence. Never serializes runtime
    // pointers, buffers, tokens, prompts or checkpoints.
    std::string placement_identity;
    std::function<json()> read_placement_candidate;
    std::function<void(const json&)> write_placement_candidate;
    // Automatic fitting is opt-in. Zero context and -1 GPU layers are auto only
    // for non-manual profiles; explicit positive values are never reduced.
    std::string load_profile = "manual";
    uint64_t fit_margin_bytes = 1024ULL * 1024ULL * 1024ULL;
    int fit_min_context = 4096;
    int context_limit = 131072;
    bool compact_swa = false;
    int prefix_checkpoint_mib = 0;
    int mtp_draft_tokens = 0;
    int n_batch         = 128;   // batch logico (tokens por llama_decode)
    int n_ubatch        = 0;     // micro-batch (0 = usar n_batch)
    int n_threads       = 0;     // 0 = auto (cores fisicos)
    int n_threads_batch = 0;     // 0 = igual a n_threads

    // --- Aceleracion GPU ---
    int  flash_attn     = -1;    // -1 auto, 0 off, 1 on
    bool offload_kqv    = true;  // KV cache en GPU
    bool op_offload     = true;  // Per-context native host-operation offload policy
    bool use_mmap       = true;
    bool use_mlock      = false;

    // --- KV cache quantization ---
    // "f16" (default), "q8_0" (~50% VRAM), "q4_0" (~25% VRAM)
    std::string cache_type_k = "f16";
    std::string cache_type_v = "f16";

    // --- Sampling ---
    float temperature    = 0.7f;
    float top_p          = 0.9f;
    int   top_k          = 40;
    float min_p          = 0.05f;
    float repeat_penalty = 1.10f;
    float presence_penalty = 0.0f;
    float frequency_penalty = 0.0f;
    int   repeat_last_n  = 64;
    int   max_tokens     = 1024;
    int   seed           = -1;
};

enum class GenerationEnd {
    eog,
    token_limit,
    context_limit,
    stop_sequence,
    cancelled,
    interrupted,
    tokenization_error,
    prefill_error,
    decode_error,
    model_unavailable,
    internal_error,
};

inline const char* generation_end_name(GenerationEnd end) {
    switch (end) {
    case GenerationEnd::eog: return "eog";
    case GenerationEnd::token_limit: return "token_limit";
    case GenerationEnd::context_limit: return "context_limit";
    case GenerationEnd::stop_sequence: return "stop_sequence";
    case GenerationEnd::cancelled: return "cancelled";
    case GenerationEnd::interrupted: return "interrupted";
    case GenerationEnd::tokenization_error: return "tokenization_error";
    case GenerationEnd::prefill_error: return "prefill_error";
    case GenerationEnd::decode_error: return "decode_error";
    case GenerationEnd::model_unavailable: return "model_unavailable";
    default: return "internal_error";
    }
}

inline bool generation_finished(GenerationEnd end) {
    return end == GenerationEnd::eog || end == GenerationEnd::stop_sequence;
}

inline bool generation_truncated(GenerationEnd end) {
    return end == GenerationEnd::token_limit || end == GenerationEnd::context_limit;
}

struct GenerationStatus {
    GenerationEnd end = GenerationEnd::internal_error;
    std::optional<int32_t> terminal_token;
    std::string prompt_format;
    json diagnostics;
};

struct LLMResult {
    GenerationStatus termination;
    std::string text;
    int tokens_generated = 0;
    int tokens_prompt = 0;
    // Confirmed successful decode batches in the final prefill attempt. A
    // failed batch may have evaluated a partial ubatch, so its count is unknown.
    std::optional<int> tokens_prompt_evaluated;
    std::optional<int> tokens_prompt_evaluation_work; // includes discarded retry work
    bool prompt_evaluation_complete = false;
    double generation_time_ms = 0.0;
    double tokenize_time_ms = -1.0;
    double prefill_time_ms = -1.0;
    double decode_time_ms = -1.0;
    double first_token_time_ms = -1.0; // sin primer token
    double first_visible_time_ms = -1.0;
    json resource_metrics = json::object();
    json server_metrics = json::object();
    double decode_tokens_per_second = 0.0;
    int tokens_reused = 0;
    // Token identity matches before policy/runtime checks are candidates only.
    // No token values, prompts or authorization scope identifiers are exposed.
    int tokens_prefix_candidate = 0;
    int tokens_prefix_attempted = 0;
    std::string prefix_cache_status = "not_evaluated";
    bool prefix_cache_scope_changed = false;
    int context_tokens = 0;
    int max_tokens = 0;
    bool success = true;
    std::string error;
    std::string error_code;
};

struct LLMRuntimeInfo {
    int max_tokens = 0;
    int n_ctx = 0;
    int n_batch = 0;
    int n_ubatch = 0;
    int gpu_layers_requested = 0;
    int gpu_layers_estimated = 0;
    std::string mode;
    std::string fallback_reason;
    json resource_plan = nullptr;
};

// Estimates use llama.cpp's architecture-aware no_alloc graph. No weights are
// allocated. Allocation fields remain null until a real load succeeds.
json plan_model_resources(const LLMConfig& config);
bool recent_estimate_fits(const LLMConfig &config, const json &plan);
json engine_capabilities();

struct ChatMessage {
    std::string role;
    std::string content;
    std::vector<ToolCall> tool_calls;
    std::string tool_call_id;
    std::string tool_name;
    std::string reasoning_content; // unprivileged assistant history; native template owns rendering
};

struct ChatRequest {
    std::string system;
    std::vector<ChatMessage> history;
    std::vector<ChatMessage> turn;
    std::vector<ToolSpec> tools;
    bool thinking_enabled = false;
    std::optional<bool> enable_thinking;
    json reasoning_effort = nullptr;
    bool enforce_output_reserve = false;
    bool truncate_history = true; // legacy adapter only; public inference rejects overflow
    bool trim_output = true;
    bool parallel_tool_calls = true;
    json tool_choice = "auto";
    json response_schema = nullptr;
    std::vector<std::string> stops;
    std::string cache_scope = "legacy";
    std::optional<LLMConfig> sampling; // ephemeral, restored under engine lock
};

struct ChatResult {
    LLMResult inference;
    std::string reasoning;
    std::vector<ToolCall> tool_calls;
};

// Callback para streaming de tokens
using TokenCallback = std::function<bool(const std::string& token)>;

class LLMEngine {
public:
    LLMEngine();
    ~LLMEngine();

    // No copiable, movible
    LLMEngine(const LLMEngine&) = delete;
    LLMEngine& operator=(const LLMEngine&) = delete;
    LLMEngine(LLMEngine&& other) noexcept;
    LLMEngine& operator=(LLMEngine&& other) noexcept;

    // Cargar modelo GGUF
    bool load_model(const LLMConfig& config, const std::atomic<bool>* cancel = nullptr);

    // Descargar modelo de memoria
    void unload_model();
    void discard_prefix();

    // Verificar si hay modelo cargado
    bool is_loaded() const;

    // Generar respuesta completa
    LLMResult generate(const std::string& prompt, bool enforce_output_reserve = false);

    // Generar con streaming (callback recibe cada token)
    LLMResult generate_streaming(const std::string& prompt, TokenCallback callback,
                                 const std::atomic<bool>* cancel = nullptr,
                                 bool enforce_output_reserve = false);
    ChatResult generate_chat(const ChatRequest& request, const TokenCallback& callback = {},
                             const std::atomic<bool>* cancel = nullptr,
                             const std::function<bool()>& consumer_alive = {});
    json chat_capabilities();
    int count_chat_tokens(const ChatRequest& request);

    // Obtener info del modelo cargado
    std::string model_name() const;
    int context_length() const;

    // Intentar leer estado rapido sin bloquear. Devuelve false si el engine
    // esta ocupado (p.ej. inferencia en curso) y no pudo tomar el lock.
    bool try_get_status(bool& loaded, std::string& model_name) const;
    std::optional<LLMRuntimeInfo> try_runtime_info() const;
    json resource_plan() const;

    // Cuenta tokens reales usando el tokenizer del modelo cargado.
    // Devuelve -1 si no hay modelo. No agrega BOS ni tokens especiales salvo
    // que el texto los contenga literalmente.
    int count_tokens(const std::string& text) const;

    // Ultimo error de carga
    std::string last_error() const;

    // Cambiar parametros de sampling sin recargar modelo
    // Aplica todos los ajustes de muestreo bajo un unico bloqueo.
    void apply_sampling_config(const LLMConfig& config);
    LLMResult warmup(const std::atomic<bool>* cancel = nullptr);
    void set_temperature(float temp);
    void set_top_p(float top_p);
    void set_max_tokens(int max_tokens);
    void set_top_k(int v);
    void set_min_p(float v);
    void set_repeat_penalty(float v);
    void set_repeat_last_n(int v);

private:
    llama_model* model_ = nullptr;
    llama_context* ctx_ = nullptr;
    llama_context* draft_ctx_ = nullptr;
    LLMConfig config_;
    std::string model_name_;
    std::string last_error_;
    json resource_plan_ = nullptr;
    mutable std::recursive_mutex state_mutex_;

    // Prefix caching: tokens de la ultima generacion para detectar prefijo comun
    std::vector<int32_t> last_tokens_;
    std::string last_cache_scope_;
    std::vector<uint8_t> checkpoint_;
    size_t checkpoint_tokens_ = 0;

    // Tokenizar texto
    std::vector<int32_t> tokenize(const std::string& text, bool add_bos = true,
                                  bool parse_special = false);

    // Detokenizar token individual
    std::string token_to_string(int32_t token, bool special = false);

    using DecodedCallback = std::function<std::optional<GenerationEnd>(int32_t, const std::string&)>;
    LLMResult generate_tokens(std::vector<int32_t> tokens, const DecodedCallback& callback,
                              const std::atomic<bool>* cancel, bool enforce_output_reserve,
                              const std::function<bool()>& consumer_alive = {},
                              common_chat_session* chat = nullptr);

    struct ChatTemplateState;
    std::shared_ptr<ChatTemplateState> chat_template_;
    ChatTemplateState& chat_template();
    common_chat_session prepare_chat(const ChatRequest& request, size_t begin);
    std::vector<int32_t> tokenize_chat_parts(const common_chat_session& session);

    // Crear sampler chain
    llama_sampler* create_sampler();

    // Detecta head_dim de la K-cache leyendo metadatos GGUF. 0 si no se sabe.
    int detect_head_dim_k() const;

    // Call while holding state_mutex_: clearing retained state also invalidates
    // its usage snapshot, including early failure paths before decode finishes.
    void clear_checkpoint();
    void capture_checkpoint(size_t tokens);
    void clear_context_memory();
    void cleanup();
};

} // namespace alfred
