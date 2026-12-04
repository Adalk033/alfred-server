// ============================================================================
// gpu_manager.h - Deteccion y gestion de GPU con CUDA
// ============================================================================
// Equivalente a: OldProject/backend/gpu/gpu_manager.py
// Detecta GPUs NVIDIA via CUDA, reporta VRAM disponible,
// y configura parametros de inferencia segun la GPU detectada.
// Ya no usa Ollama - la GPU se gestiona directamente via llama.cpp + CUDA.
// ============================================================================
#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <cstdint>
#include <optional>

namespace alfred {

struct GPUInfo {
    bool available = false;
    std::string device_name;
    std::string driver_version;
    size_t total_vram_mb = 0;
    size_t free_vram_mb = 0;
    size_t used_vram_mb = 0;
    bool vram_known = false;
    int compute_capability_major = 0;
    int compute_capability_minor = 0;
    int device_count = 0;
};

// Instantanea: valores ausentes representan memoria no observable, no cero libre.
struct HardwareMemorySnapshot {
    bool gpu_available = false;
    int gpu_count = 0;
    std::optional<uint64_t> gpu_total_bytes;
    std::optional<uint64_t> gpu_free_bytes;
    std::optional<uint64_t> ram_total_bytes;
    std::optional<uint64_t> ram_available_bytes;
};

struct ModelFitEstimate {
    std::string assessment = "unknown";
    std::string mode = "unknown";
    std::optional<uint64_t> estimated_memory_bytes;
    std::vector<std::string> reasons;
};

// Size-only compatibility helper. estimated_memory_bytes is serialized weights
// only, never total memory or proof of fit. Use plan_model_resources with GGUF
// metadata for architecture-aware planning. No GPU placement is inferred here.
ModelFitEstimate estimate_model_fit(const HardwareMemorySnapshot& hardware,
                                    uint64_t model_bytes, int n_ctx);

// Resultado del auto-tune de parametros de inferencia
struct AutoTuneSettings {
    int n_ctx         = 2048;
    int n_gpu_layers  = 0;
    int n_batch       = 128;
    int n_ubatch      = 128;
    int n_threads     = 0;
    int max_tokens    = 1024;
    int flash_attn    = -1;        // -1 auto, 0 off, 1 on
    bool offload_kqv  = true;
    std::string cache_type_k = "f16";
    std::string cache_type_v = "f16";
    size_t vram_total_mb = 0;
    size_t vram_free_mb  = 0;
    int cpu_cores        = 0;
    bool gpu_available   = false;
};

class GPUManager {
public:
    static GPUManager& instance();

    // Detectar GPUs disponibles
    void detect();

    // Refrescar info de GPU (re-detectar VRAM actual)
    void refresh();

    // Obtener informacion de GPU (copia: refresh() puede mutar en paralelo)
    GPUInfo info() const;

    // Copia del estado GPU detectado y memoria RAM actual; no refresca GPU.
    HardwareMemorySnapshot memory_snapshot() const;

    // Tiene GPU CUDA disponible?
    bool has_cuda() const;

    // Obtener VRAM libre en MB
    size_t free_vram_mb() const;

    // Calcular capas optimas para offload a GPU segun VRAM
    int optimal_gpu_layers(size_t model_size_mb) const;

    // Reporte de estado como texto
    std::string status_report() const;

    // Reporte como JSON
    std::string status_json() const;

    // Auto-tune: calcular parametros optimos segun hardware y modelo
    AutoTuneSettings auto_tune(size_t model_size_mb = 0) const;
    AutoTuneSettings auto_tune(size_t model_size_mb, const HardwareMemorySnapshot& snapshot) const;

private:
    GPUManager() = default;
    void detect_locked();   // cuerpo de detect(); requiere info_mutex_ tomado

    // refresh() (handlers de /models/autotune, change_model) muta gpu_info_
    // mientras /health lo lee desde otro thread: todo acceso va con lock.
    mutable std::mutex info_mutex_;
    GPUInfo gpu_info_;
    bool detected_ = false;
};

} // namespace alfred
