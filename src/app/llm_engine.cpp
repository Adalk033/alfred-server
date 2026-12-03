// ============================================================================
// llm_engine.cpp - Motor de inferencia LLM via llama.cpp
// ============================================================================
// Carga modelos GGUF directamente - NO usa Ollama.
// Soporta CUDA nativo via ggml backend.
// ============================================================================
#include "alfred/llm_engine.h"
#include "alfred/logger.h"

#include "llama.h"
#include "chat.h"
#include "sampling.h"

#include <chrono>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <thread>
#include <filesystem>
#include <mutex>

namespace alfred {

static ggml_type parse_cache_type(const std::string& s) {
    if (s == "q8_0") return GGML_TYPE_Q8_0;
    if (s == "q4_0") return GGML_TYPE_Q4_0;
    if (s == "q5_0") return GGML_TYPE_Q5_0;
    if (s == "q5_1") return GGML_TYPE_Q5_1;
    if (s == "q4_1") return GGML_TYPE_Q4_1;
    return GGML_TYPE_F16;
}

static llama_flash_attn_type to_flash_attn(int v) {
    if (v == 0) return LLAMA_FLASH_ATTN_TYPE_DISABLED;
    if (v == 1) return LLAMA_FLASH_ATTN_TYPE_ENABLED;
    return LLAMA_FLASH_ATTN_TYPE_AUTO;
}

// Lee un metadato GGUF (string) del modelo cargado. Devuelve "" si no existe.
static std::string read_meta_str(const llama_model* m, const std::string& key) {
    if (!m) return "";
    char buf[256];
    int n = llama_model_meta_val_str(m, key.c_str(), buf, sizeof(buf));
    if (n <= 0) return "";
    return std::string(buf, std::min(static_cast<size_t>(n), sizeof(buf) - 1));
}

int LLMEngine::detect_head_dim_k() const {
    if (!model_) return 0;

    // Path preferido: metadato '<arch>.attention.key_length'. Soporta modelos
    // donde head_dim != n_embd / n_head (Gemma 3/4, MQA con dimensiones custom).
    std::string arch = read_meta_str(model_, "general.architecture");
    if (!arch.empty()) {
        std::string v = read_meta_str(model_, arch + ".attention.key_length");
        if (!v.empty()) {
            try { return std::stoi(v); } catch (...) {}
        }
    }

    // Fallback: estimacion clasica n_embd / n_head. Vale para Llama, Mistral,
    // Qwen, Phi y la mayoria de arquitecturas que no expongan key_length.
    int n_embd = llama_model_n_embd(model_);
    int n_head = llama_model_n_head(model_);
    if (n_embd > 0 && n_head > 0) return n_embd / n_head;
    return 0;
}

LLMEngine::LLMEngine() = default;

LLMEngine::~LLMEngine() {
    cleanup();
}

LLMEngine::LLMEngine(LLMEngine&& other) noexcept
    : model_(other.model_), ctx_(other.ctx_),
      config_(std::move(other.config_)),
      model_name_(std::move(other.model_name_)) {
    other.model_ = nullptr;
    other.ctx_ = nullptr;
}

LLMEngine& LLMEngine::operator=(LLMEngine&& other) noexcept {
    if (this != &other) {
        cleanup();
        model_ = other.model_;
        ctx_ = other.ctx_;
        config_ = std::move(other.config_);
        model_name_ = std::move(other.model_name_);
        other.model_ = nullptr;
        other.ctx_ = nullptr;
    }
    return *this;
}

void LLMEngine::cleanup() {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    if (ctx_) {
        llama_free(ctx_);
        ctx_ = nullptr;
    }
    if (model_) {
        llama_model_free(model_);
        model_ = nullptr;
    }
    last_tokens_.clear();
    last_cache_scope_.clear();
    chat_template_.reset();
}

bool LLMEngine::load_model(const LLMConfig& config, const std::atomic<bool>* cancel) {
    std::unique_lock<std::recursive_mutex> lock(state_mutex_, std::defer_lock);
    if (!cancel) lock.lock();
    else {
        while (!lock.try_lock()) {
            if (cancel->load()) return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    if (cancel && cancel->load()) return false;
    cleanup();
    config_ = config;
    last_error_.clear();

    static std::once_flag llama_backend_once;
    std::call_once(llama_backend_once, []() {
        log_info("Inicializando backend llama.cpp/ggml...");
        llama_backend_init();
        log_info("Backend llama.cpp inicializado correctamente");
    });

    const bool gpu_offload_supported = llama_supports_gpu_offload();

    log_info("Cargando modelo LLM: " + config.model_path);
    log_info("  Requested GPU layers: " + std::to_string(config.n_gpu_layers));
    log_info("  llama_supports_gpu_offload: " + std::string(gpu_offload_supported ? "YES" : "NO"));
    log_info("  Context: " + std::to_string(config.n_ctx));
    log_info("  Batch: " + std::to_string(config.n_batch));

    if (config.n_gpu_layers > 0 && !gpu_offload_supported) {
        log_warn("GPU offload solicitado pero backend reporta soporte GPU OFF. Se puede usar CPU fallback.");
    }

    // Verificar que el archivo existe y es accesible
    {
        std::error_code ec;
        auto fsize = std::filesystem::file_size(config.model_path, ec);
        if (ec) {
            last_error_ = "No se pudo acceder al archivo: " + ec.message();
            log_error(last_error_ + " (" + config.model_path + ")");
            return false;
        }
        log_info("  Archivo: " + std::to_string(fsize / (1024*1024)) + " MB");
    }

    // Parametros del modelo
    auto model_params = llama_model_default_params();
    model_params.n_gpu_layers = gpu_offload_supported ? config.n_gpu_layers : 0;
    if (config.use_mmap) {
        model_params.load_mode = config.use_mlock ? LLAMA_LOAD_MODE_MMAP_MLOCK : LLAMA_LOAD_MODE_MMAP;
    } else {
        model_params.load_mode = config.use_mlock ? LLAMA_LOAD_MODE_MLOCK : LLAMA_LOAD_MODE_NONE;
    }
    if (cancel) {
        model_params.progress_callback = [](float, void* data) {
            return !static_cast<const std::atomic<bool>*>(data)->load();
        };
        model_params.progress_callback_user_data = const_cast<std::atomic<bool>*>(cancel);
    }

    auto start = std::chrono::steady_clock::now();

    model_ = llama_model_load_from_file(config.model_path.c_str(), model_params);
    if (!model_) {
        if (cancel && cancel->load()) { last_error_ = "Carga cancelada"; return false; }
        last_error_ = "llama.cpp no pudo cargar el modelo. Puede ser un archivo GGUF invalido, "
                       "corrupto, o memoria insuficiente (GPU layers: " +
                       std::to_string(config.n_gpu_layers) + ")";
        log_error(last_error_ + " (" + config.model_path + ")");
        return false;
    }

    if (cancel && cancel->load()) {
        cleanup();
        last_error_ = "Carga cancelada";
        return false;
    }
    const int model_layers = llama_model_n_layer(model_);
    int effective_gpu_layers = 0;
    if (gpu_offload_supported && config.n_gpu_layers != 0) {
        if (config.n_gpu_layers < 0) {
            effective_gpu_layers = model_layers;
        } else {
            effective_gpu_layers = std::min(config.n_gpu_layers, model_layers);
        }
    }
    log_info("  Model layers total: " + std::to_string(model_layers));
    log_info("  Effective GPU layers (estimado): " + std::to_string(effective_gpu_layers));

    // Parametros del contexto
    auto ctx_params = llama_context_default_params();
    ctx_params.n_ctx           = static_cast<uint32_t>(config.n_ctx);
    ctx_params.n_batch         = static_cast<uint32_t>(config.n_batch);
    ctx_params.n_ubatch        = config.n_ubatch > 0
        ? static_cast<uint32_t>(config.n_ubatch)
        : static_cast<uint32_t>(config.n_batch);

    // FlashAttention en CUDA solo soporta head_dim hasta 256. Modelos con
    // head_dim mayor (p.ej. Gemma 4 E4B usa 512) abortan dentro de
    // llama_init_from_model si pedimos auto/on. Detectamos head_dim leyendo
    // el metadato GGUF '<arch>.attention.key_length' y, si supera 256,
    // forzamos OFF aunque el usuario haya pedido otra cosa.
    int requested_fa = config.flash_attn;
    int head_dim_k = detect_head_dim_k();
    if (head_dim_k > 0) {
        log_info("  Model head_dim (K): " + std::to_string(head_dim_k));
    }
    if (head_dim_k > 256 && requested_fa != 0) {
        log_warn("FlashAttention deshabilitado: head_dim=" + std::to_string(head_dim_k) +
                 " supera lo soportado por el kernel CUDA (256).");
        requested_fa = 0;
    }
    ctx_params.flash_attn_type = to_flash_attn(requested_fa);
    ctx_params.offload_kqv     = config.offload_kqv;
    ctx_params.type_k          = parse_cache_type(config.cache_type_k);
    ctx_params.type_v          = parse_cache_type(config.cache_type_v);

    // Threads: si es 0, usar cores fisicos (logicos / 2, minimo 4)
    int threads = config.n_threads;
    if (threads <= 0) {
        int hw = static_cast<int>(std::thread::hardware_concurrency());
        threads = std::max(4, hw / 2);
    }
    int threads_batch = config.n_threads_batch > 0
        ? config.n_threads_batch
        : threads;
    ctx_params.n_threads       = static_cast<int32_t>(threads);
    ctx_params.n_threads_batch = static_cast<int32_t>(threads_batch);
    log_info("  Threads CPU: " + std::to_string(threads));
    log_info("  flash_attn: " + std::string(llama_flash_attn_type_name(ctx_params.flash_attn_type)));
    log_info("  offload_kqv: " + std::string(config.offload_kqv ? "true" : "false"));
    log_info("  KV cache K/V: " + config.cache_type_k + "/" + config.cache_type_v);
    log_info("  n_ubatch: " + std::to_string(ctx_params.n_ubatch));
    log_info("  n_threads_batch: " + std::to_string(threads_batch));

    ctx_ = llama_init_from_model(model_, ctx_params);
    if (!ctx_) {
        last_error_ = "Error creando contexto LLM (n_ctx=" + std::to_string(config.n_ctx) +
                       "). Puede que el modelo no soporte este tamano de contexto o no haya "
                       "suficiente memoria";
        log_error(last_error_);
        llama_model_free(model_);
        model_ = nullptr;
        return false;
    }

    if (cancel && cancel->load()) {
        cleanup();
        last_error_ = "Carga cancelada";
        return false;
    }
    log_info("  Actual n_ctx usado: " + std::to_string(llama_n_ctx(ctx_)));
    log_info("  Actual n_batch usado: " + std::to_string(llama_n_batch(ctx_)));

    auto end = std::chrono::steady_clock::now();
    double ms = std::chrono::duration<double, std::milli>(end - start).count();

    model_name_ = std::filesystem::path(config.model_path).filename().string();

    log_info("Modelo LLM cargado en " + std::to_string(static_cast<int>(ms)) + "ms: " + model_name_);
    return true;
}

std::string LLMEngine::last_error() const {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    return last_error_;
}

void LLMEngine::unload_model() {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    cleanup();
    model_name_.clear();
    log_info("Modelo LLM descargado");
}

bool LLMEngine::is_loaded() const {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    return model_ != nullptr && ctx_ != nullptr;
}

std::vector<int32_t> LLMEngine::tokenize(const std::string& text, bool add_bos, bool parse_special) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    if (!model_) return {};

    int max_tokens = static_cast<int>(text.size()) + 128;
    std::vector<int32_t> tokens(static_cast<size_t>(max_tokens));

    const llama_vocab* vocab = llama_model_get_vocab(model_);
    int n = llama_tokenize(vocab, text.c_str(), static_cast<int32_t>(text.size()),
                           tokens.data(), max_tokens, add_bos, parse_special);
    if (n < 0) {
        // Buffer demasiado pequeno, reintentar
        max_tokens = -n + 16;
        tokens.resize(static_cast<size_t>(max_tokens));
        n = llama_tokenize(vocab, text.c_str(), static_cast<int32_t>(text.size()),
                           tokens.data(), max_tokens, add_bos, parse_special);
    }

    if (n > 0) {
        tokens.resize(static_cast<size_t>(n));
    } else {
        tokens.clear();
    }
    return tokens;
}

std::string LLMEngine::token_to_string(int32_t token, bool special) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    if (!model_) return "";

    const llama_vocab* vocab = llama_model_get_vocab(model_);
    char buf[64];
    int n = llama_token_to_piece(vocab, token, buf, sizeof(buf), 0, special);
    if (n < 0) {
        std::string piece(static_cast<size_t>(-n), '\0');
        n = llama_token_to_piece(vocab, token, piece.data(), static_cast<int32_t>(piece.size()), 0, special);
        if (n > 0) {
            piece.resize(static_cast<size_t>(n));
            return piece;
        }
    }
    if (n > 0) {
        return std::string(buf, static_cast<size_t>(n));
    }
    return "";
}

llama_sampler* LLMEngine::create_sampler() {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    auto sparams = llama_sampler_chain_default_params();
    llama_sampler* smpl = llama_sampler_chain_init(sparams);

    // 1. Repeat penalty (si esta habilitado)
    if (config_.repeat_penalty != 1.0f && config_.repeat_last_n != 0) {
        const auto* vocab = llama_model_get_vocab(model_);
        const int32_t penalty_last_n = config_.repeat_last_n == -1
            ? static_cast<int32_t>(llama_n_ctx(ctx_))
            : config_.repeat_last_n;
        llama_sampler_chain_add(smpl, llama_sampler_init_penalties(
            llama_vocab_n_tokens(vocab),
            penalty_last_n,
            config_.repeat_penalty,
            0.0f,   // freq penalty
            0.0f)); // presence penalty
    }

    // 2. Top-K (0 = desactivado)
    if (config_.top_k > 0)
        llama_sampler_chain_add(smpl, llama_sampler_init_top_k(config_.top_k));

    // 3. Top-P
    if (config_.top_p < 1.0f)
        llama_sampler_chain_add(smpl, llama_sampler_init_top_p(config_.top_p, 1));

    // 4. Min-P
    if (config_.min_p > 0.0f)
        llama_sampler_chain_add(smpl, llama_sampler_init_min_p(config_.min_p, 1));

    // 5. Temperatura
    llama_sampler_chain_add(smpl, llama_sampler_init_temp(config_.temperature));

    // 6. Distribucion final con seed
    uint32_t seed = (config_.seed < 0)
        ? static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count())
        : static_cast<uint32_t>(config_.seed);
    llama_sampler_chain_add(smpl, llama_sampler_init_dist(seed));

    return smpl;
}

LLMResult LLMEngine::generate(const std::string& prompt, bool enforce_output_reserve) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    return generate_streaming(prompt, nullptr, nullptr, enforce_output_reserve);
}

LLMResult LLMEngine::generate_streaming(const std::string& prompt, TokenCallback callback,
                                        const std::atomic<bool>* cancel,
                                        bool enforce_output_reserve) {
    LLMResult result;
    std::unique_lock<std::recursive_mutex> lock(state_mutex_, std::defer_lock);
    if (!cancel) lock.lock();
    else {
        while (!lock.try_lock()) {
            if (cancel->load()) { result.termination.end = GenerationEnd::cancelled; result.success = false; result.error = "Cancelado"; return result; }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    if (cancel && cancel->load()) { result.termination.end = GenerationEnd::cancelled; result.success = false; result.error = "Cancelado"; return result; }

    auto start = std::chrono::steady_clock::now();
    auto tokens = tokenize(prompt);
    const auto tokenized = std::chrono::steady_clock::now();
    std::string output;
    result = generate_tokens(std::move(tokens), [&](int32_t, const std::string& piece) {
        output += piece;
        return !callback || callback(piece) ? std::optional<GenerationEnd>{} : GenerationEnd::interrupted;
    }, cancel, enforce_output_reserve);
    result.text = std::move(output);
    result.tokenize_time_ms = std::chrono::duration<double, std::milli>(tokenized - start).count();
    return result;
}

LLMResult LLMEngine::generate_tokens(std::vector<int32_t> tokens, const DecodedCallback& callback,
                                     const std::atomic<bool>* cancel, bool enforce_output_reserve,
                                     const std::function<bool()>& consumer_alive, common_chat_session* chat) {
    LLMResult result;
    if (!is_loaded()) {
        result.success = false;
        result.termination.end = GenerationEnd::model_unavailable;
        result.error = "Modelo no cargado";
        return result;
    }

    auto stop_requested = [&]() {
        if (cancel && cancel->load()) {
            result.termination.end = GenerationEnd::cancelled;
            result.error = "Cancelado";
        } else if (consumer_alive && !consumer_alive()) {
            result.termination.end = GenerationEnd::interrupted;
            result.error = "Consumidor desconectado";
        } else {
            return false;
        }
        result.success = false;
        result.termination.terminal_token.reset();
        return true;
    };
    if (stop_requested()) return result;

    // La API de abort solo interrumpe ejecucion CPU; GPU se comprueba entre lotes.
    struct AbortReset {
        llama_context* context;
        ~AbortReset() { llama_set_abort_callback(context, nullptr, nullptr); }
    } abort_reset{ctx_};
    if (cancel) {
        llama_set_abort_callback(ctx_, [](void* data) {
            return static_cast<const std::atomic<bool>*>(data)->load();
        }, const_cast<std::atomic<bool>*>(cancel));
    }
    auto start = std::chrono::steady_clock::now();

    if (tokens.empty()) {
        result.success = false;
        result.termination.end = GenerationEnd::tokenization_error;
        result.error = "Error tokenizando prompt";
        return result;
    }

    if (cancel && cancel->load()) { result.termination.end = GenerationEnd::cancelled; result.success = false; result.error = "Cancelado"; return result; }
    result.tokens_prompt = static_cast<int>(tokens.size());

    // Verificar que no excede el contexto
    int n_ctx = llama_n_ctx(ctx_);
    result.context_tokens = n_ctx;
    result.max_tokens = config_.max_tokens;
    // Solicitudes con adjuntos deben dejar la reserva de respuesta configurada.
    // Se reutilizan los tokens del prompt completo, sin una segunda tokenizacion.
    if (enforce_output_reserve &&
        (static_cast<int64_t>(result.tokens_prompt) + config_.max_tokens > n_ctx)) {
        result.success = false;
        result.termination.end = GenerationEnd::context_limit;
        result.error_code = "attachment_context_exceeded";
        result.error = "Los adjuntos y el contexto no caben junto con la reserva de respuesta. "
                       "Reduce el contenido o ajusta el contexto y la respuesta maxima.";
        return result;
    }
    if (result.tokens_prompt >= n_ctx) {
        result.success = false;
        result.termination.end = GenerationEnd::context_limit;
        result.error = "Prompt excede el contexto (" +
                       std::to_string(result.tokens_prompt) + " >= " +
                       std::to_string(n_ctx) + ")";
        return result;
    }

    // Prefix caching: detectar prefijo comun con la generacion anterior
    size_t common_prefix = 0;
    size_t cmp_len = std::min(tokens.size(), last_tokens_.size());
    for (; common_prefix < cmp_len; ++common_prefix) {
        if (tokens[common_prefix] != last_tokens_[common_prefix]) break;
    }
    // Heuristica: si el prefijo comun es todo el prompt nuevo, debemos reprocesar al menos
    // el ultimo token (para producir logits). Lo recortamos a tokens.size()-1.
    if (common_prefix > 0 && common_prefix == tokens.size())
        common_prefix = tokens.size() - 1;
    // Solo vale la pena si el ahorro es significativo
    if (common_prefix < tokens.size() / 4) {
        common_prefix = 0;
    }

    // Crear batch y procesar tokens del prompt.
    llama_batch batch = llama_batch_init(config_.n_batch, 0, 1);
    const auto free_batch = [](llama_batch* value) { llama_batch_free(*value); };
    std::unique_ptr<llama_batch, decltype(free_batch)> batch_guard(&batch, free_batch);
    int total_tokens = static_cast<int>(tokens.size());

    auto decode_prompt_from = [&](size_t prefix_to_reuse) -> bool {
        if (prefix_to_reuse == 0) {
            llama_memory_clear(llama_get_memory(ctx_), true);
        } else if (!llama_memory_seq_rm(llama_get_memory(ctx_), 0,
                                        static_cast<int32_t>(prefix_to_reuse), -1)) {
            return false;
        }

        batch.n_tokens = 0;
        for (int i = static_cast<int>(prefix_to_reuse); i < total_tokens; ++i) {
            if (cancel && cancel->load()) return false;
            batch.token[batch.n_tokens] = tokens[static_cast<size_t>(i)];
            batch.pos[batch.n_tokens] = i;
            batch.n_seq_id[batch.n_tokens] = 1;
            batch.seq_id[batch.n_tokens][0] = 0;
            batch.logits[batch.n_tokens] = (i == total_tokens - 1) ? 1 : 0;
            batch.n_tokens++;

            if (batch.n_tokens >= config_.n_batch) {
                if (stop_requested() || llama_decode(ctx_, batch) != 0) {
                    return false;
                }
                batch.n_tokens = 0;
            }
        }

        if (stop_requested()) return false;
        if (batch.n_tokens > 0) {
            if (llama_decode(ctx_, batch) != 0) {
                return false;
            }
        }

        return true;
    };

    const auto prefill_start = std::chrono::steady_clock::now();
    auto finish_prefill = [&]() {
        result.prefill_time_ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - prefill_start).count();
    };

    // Algunos modelos (p.ej. ciertas variantes Qwen) pueden fallar al reutilizar
    // KV cache entre turnos. Si falla con prefijo, reintentar una vez con KV limpio.
    if (!decode_prompt_from(common_prefix)) {
        if (!stop_requested() && common_prefix > 0) {
            log_debug("Prefill completo tras invalidar el prefijo KV");
            common_prefix = 0;
            if (!decode_prompt_from(0)) result.success = false;
        } else {
            result.success = false;
        }
        if (!result.success) {
            if (!stop_requested()) {
                result.termination.end = GenerationEnd::prefill_error;
                result.error = "Error decodificando prompt";
            }
            llama_memory_clear(llama_get_memory(ctx_), true);
            last_tokens_.clear();
            finish_prefill();
            return result;
        }
    }
    finish_prefill();
    result.tokens_reused = static_cast<int>(common_prefix);
    const auto decode_start = std::chrono::steady_clock::now();

    // El sampler nativo de chat incorpora la gramática y sus disparadores.
    std::unique_ptr<common_sampler, decltype(&common_sampler_free)> grammar_sampler(nullptr, common_sampler_free);
    std::unique_ptr<llama_sampler, decltype(&llama_sampler_free)> sampler(nullptr, llama_sampler_free);
    if (chat && !chat->grammar().empty()) {
        common_params_sampling sampling;
        sampling.seed = config_.seed < 0 ? LLAMA_DEFAULT_SEED : static_cast<uint32_t>(config_.seed);
        sampling.top_k = config_.top_k;
        sampling.top_p = config_.top_p;
        sampling.min_p = config_.min_p;
        sampling.min_keep = 1;
        sampling.temp = config_.temperature;
        sampling.penalty_repeat = config_.repeat_penalty;
        sampling.penalty_last_n = config_.repeat_last_n == -1 ? static_cast<int>(llama_n_ctx(ctx_)) : config_.repeat_last_n;
        sampling.samplers = {COMMON_SAMPLER_TYPE_PENALTIES, COMMON_SAMPLER_TYPE_TOP_K,
                             COMMON_SAMPLER_TYPE_TOP_P, COMMON_SAMPLER_TYPE_MIN_P,
                             COMMON_SAMPLER_TYPE_TEMPERATURE};
        chat->apply_sampling(sampling);
        grammar_sampler.reset(common_sampler_init(model_, sampling));
    } else {
        sampler.reset(create_sampler());
    }
    if (!grammar_sampler && !sampler) {
        last_tokens_.clear();
        result.success = false;
        result.error = "No se pudo inicializar el sampler";
        return result;
    }

    // Generar tokens
    int n_generated = 0;
    const int remaining_context = n_ctx - result.tokens_prompt;
    const int max_tokens = std::min(config_.max_tokens, remaining_context);
    result.termination.end = remaining_context < config_.max_tokens
        ? GenerationEnd::context_limit : GenerationEnd::token_limit;
    const llama_vocab* vocab = llama_model_get_vocab(model_);
    llama_token eos = llama_vocab_eos(vocab);

    for (int i = 0; i < max_tokens; ++i) {
        if (stop_requested()) break;
        const llama_token token = grammar_sampler
            ? common_sampler_sample(grammar_sampler.get(), ctx_, -1)
            : llama_sampler_sample(sampler.get(), ctx_, -1);

        if (llama_vocab_is_eog(vocab, token) || token == eos) {
            result.termination = {GenerationEnd::eog, token};
            break;
        }
        if (grammar_sampler) common_sampler_accept(grammar_sampler.get(), token, true);

        ++n_generated;
        if (n_generated == 1) {
            result.first_token_time_ms = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start).count();
        }
        if (stop_requested()) break;
        if (const auto stop = callback(token, token_to_string(token, chat != nullptr))) {
            result.termination.end = *stop;
            if (*stop == GenerationEnd::stop_sequence) result.termination.terminal_token = token;
            result.success = generation_finished(*stop);
            break;
        }
        // El último token no necesita logits para una iteración que no ocurrirá.
        if (i + 1 == max_tokens) break;

        // Preparar batch para siguiente token
        batch.n_tokens = 0;
        batch.token[0] = token;
        batch.pos[0] = result.tokens_prompt + i;
        batch.n_seq_id[0] = 1;
        batch.seq_id[0][0] = 0;
        batch.logits[0] = 1;
        batch.n_tokens = 1;

        if (llama_decode(ctx_, batch) != 0) {
            result.success = false;
            result.termination.end = cancel && cancel->load() ? GenerationEnd::cancelled : GenerationEnd::decode_error;
            result.error = cancel && cancel->load() ? "Cancelado" :
                "Error durante generacion en token " + std::to_string(i);
            break;
        }
        // Match the token identity to the state actually advanced by llama_decode.
        // EOG, callback stops and the final undecoded budget token never reach here.
        tokens.push_back(token);
    }

    stop_requested();
    if (!result.success) llama_memory_clear(llama_get_memory(ctx_), true);

    // Preserve the exact decoded prefix, including generated tokens in the KV state.
    // Recurrent models cannot roll back to the old prompt after each continuation.
    // A changed template or content still goes through seq_rm and its clean fallback.
    if (result.success) {
        last_tokens_ = std::move(tokens);
    } else {
        last_tokens_.clear();
    }

    auto end = std::chrono::steady_clock::now();
    result.tokens_generated = n_generated;
    result.decode_time_ms = std::chrono::duration<double, std::milli>(end - decode_start).count();
    if (result.decode_time_ms > 0 && n_generated > 0)
        result.decode_tokens_per_second = n_generated * 1000.0 / result.decode_time_ms;
    result.generation_time_ms = std::chrono::duration<double, std::milli>(end - start).count();

    if (result.tokens_generated > 0 && result.success) {
        double tokens_per_sec = result.decode_tokens_per_second;
        log_debug("Generacion completada: " + std::to_string(n_generated) +
                  " tokens en " + std::to_string(static_cast<int>(result.generation_time_ms)) +
                  "ms (decode " + std::to_string(static_cast<int>(tokens_per_sec)) + " t/s)");
    }

    return result;
}

std::string LLMEngine::model_name() const {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    return model_name_;
}

int LLMEngine::context_length() const {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    if (ctx_) return llama_n_ctx(ctx_);
    return config_.n_ctx;
}

bool LLMEngine::try_get_status(bool& loaded, std::string& model_name) const {
    if (!state_mutex_.try_lock()) {
        return false;
    }

    loaded = (model_ != nullptr && ctx_ != nullptr);
    model_name = model_name_;
    state_mutex_.unlock();
    return true;
}

std::optional<LLMRuntimeInfo> LLMEngine::try_runtime_info() const {
    std::unique_lock<std::recursive_mutex> lock(state_mutex_, std::try_to_lock);
    if (!lock || !ctx_ || !model_) return std::nullopt;
    const bool gpu_supported = llama_supports_gpu_offload();
    const int layers = llama_model_n_layer(model_);
    const int estimated = !gpu_supported ? 0 : config_.n_gpu_layers < 0
        ? layers : std::min(config_.n_gpu_layers, layers);

    LLMRuntimeInfo info;
    info.max_tokens = config_.max_tokens;
    info.n_ctx = static_cast<int>(llama_n_ctx(ctx_));
    info.n_batch = static_cast<int>(llama_n_batch(ctx_));
    info.n_ubatch = static_cast<int>(llama_n_ubatch(ctx_));
    info.gpu_layers_requested = config_.n_gpu_layers;
    info.gpu_layers_estimated = estimated;
    info.mode = estimated > 0 ? "gpu_requested" : "cpu";
    if (config_.configured_gpu_layers > 0 && !gpu_supported) {
        info.fallback_reason = "gpu_unavailable";
    } else if (config_.configured_gpu_layers > 0 && config_.n_gpu_layers != config_.configured_gpu_layers) {
        info.fallback_reason = estimated > 0 ? "reduced_gpu_layers" : "cpu_after_gpu_selection";
    }
    return info;
}

int LLMEngine::count_tokens(const std::string& text) const {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    if (!model_) return -1;
    if (text.empty()) return 0;
    const llama_vocab* vocab = llama_model_get_vocab(model_);
    // llama_tokenize con buffer nulo devuelve -n_tokens_reales.
    int n = llama_tokenize(vocab, text.c_str(), static_cast<int32_t>(text.size()),
                           nullptr, 0, /*add_bos=*/false, /*parse_special=*/false);
    return n < 0 ? -n : n;
}

LLMResult LLMEngine::warmup(const std::atomic<bool>* cancel) {
    std::unique_lock<std::recursive_mutex> lock(state_mutex_, std::defer_lock);
    if (!cancel) lock.lock();
    else {
        while (!lock.try_lock()) {
            if (cancel->load()) { LLMResult r; r.success = false; r.error = "Cancelado"; return r; }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    if (cancel && cancel->load()) { LLMResult r; r.success = false; r.error = "Cancelado"; return r; }
    struct RestoreMaxTokens {
        int& target;
        int original;
        ~RestoreMaxTokens() { target = original; }
    } restore{config_.max_tokens, config_.max_tokens};
    config_.max_tokens = 1;
    return generate_streaming("Hola", nullptr, cancel);
}

void LLMEngine::apply_sampling_config(const LLMConfig& config) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.temperature = config.temperature;
    config_.top_p = config.top_p;
    config_.top_k = config.top_k;
    config_.min_p = config.min_p;
    config_.repeat_penalty = config.repeat_penalty;
    config_.repeat_last_n = config.repeat_last_n;
    config_.max_tokens = config.max_tokens;
    config_.seed = config.seed;
}

void LLMEngine::set_temperature(float temp) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.temperature = temp;
}
void LLMEngine::set_top_p(float top_p) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.top_p = top_p;
}
void LLMEngine::set_max_tokens(int max_tokens) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.max_tokens = max_tokens;
}
void LLMEngine::set_top_k(int v) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.top_k = v;
}
void LLMEngine::set_min_p(float v) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.min_p = v;
}
void LLMEngine::set_repeat_penalty(float v) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.repeat_penalty = v;
}
void LLMEngine::set_repeat_last_n(int v) {
    std::lock_guard<std::recursive_mutex> lock(state_mutex_);
    config_.repeat_last_n = v;
}

} // namespace alfred
