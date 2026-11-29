// ============================================================================
// gpu_manager.cpp - Deteccion y gestion de GPU con CUDA
// ============================================================================
// Detecta GPU NVIDIA usando nvidia-smi y reporta capacidades.
// llama.cpp gestiona CUDA internamente - este modulo solo reporta estado.
// ============================================================================
#include "alfred/gpu_manager.h"
#include "alfred/logger.h"

#include <sstream>
#include <array>
#include <cstdio>
#include <thread>
#include <vector>
#include <algorithm>
#include <nlohmann/json.hpp>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#ifndef ALFRED_CUDA_ENABLED
#define ALFRED_CUDA_ENABLED 0
#endif

namespace alfred {

using json = nlohmann::json;

#if ALFRED_CUDA_ENABLED && defined(_WIN32)
struct CudaRuntimeProbeResult {
    bool cudart_loaded = false;
    bool cublas_loaded = false;
    std::string cudart_dll;
    std::string cublas_dll;
    bool cuda_api_available = false;
    int device_count = -1;
    std::string status;
};

static CudaRuntimeProbeResult probe_cuda_runtime() {
    CudaRuntimeProbeResult r;

    const char* cudart_candidates[] = {
        "cudart64_13.dll",
        "cudart64_130.dll",
        "cudart64_12.dll",
        "cudart64_120.dll",
        "cudart64_11.dll",
        "cudart64_110.dll"
    };

    const char* cublas_candidates[] = {
        "cublas64_13.dll",
        "cublas64_12.dll",
        "cublas64_11.dll"
    };

    HMODULE cudart = nullptr;
    for (const char* dll : cudart_candidates) {
        cudart = LoadLibraryA(dll);
        if (cudart) {
            r.cudart_loaded = true;
            r.cudart_dll = dll;
            break;
        }
    }

    HMODULE cublas = nullptr;
    for (const char* dll : cublas_candidates) {
        cublas = LoadLibraryA(dll);
        if (cublas) {
            r.cublas_loaded = true;
            r.cublas_dll = dll;
            break;
        }
    }

    if (!cudart) {
        r.status = "CUDA runtime no disponible (cudart DLL no encontrada)";
        if (cublas) FreeLibrary(cublas);
        return r;
    }

    using cudaGetDeviceCountFn = int(*)(int*);
    using cudaGetErrorStringFn = const char*(*)(int);

    auto p_cudaGetDeviceCount = reinterpret_cast<cudaGetDeviceCountFn>(
        GetProcAddress(cudart, "cudaGetDeviceCount"));
    auto p_cudaGetErrorString = reinterpret_cast<cudaGetErrorStringFn>(
        GetProcAddress(cudart, "cudaGetErrorString"));

    if (!p_cudaGetDeviceCount || !p_cudaGetErrorString) {
        r.status = "CUDA runtime cargado pero API incompleta (cudaGetDeviceCount/cudaGetErrorString)";
        if (cublas) FreeLibrary(cublas);
        FreeLibrary(cudart);
        return r;
    }

    r.cuda_api_available = true;
    int count = 0;
    int err = p_cudaGetDeviceCount(&count);
    r.device_count = count;
    const char* err_str = p_cudaGetErrorString(err);
    r.status = err_str ? err_str : "cudaGetErrorString devolvio nullptr";

    if (cublas) FreeLibrary(cublas);
    FreeLibrary(cudart);
    return r;
}
#endif

#if ALFRED_CUDA_ENABLED
// Ejecutar comando y capturar salida
static std::string exec_command(const std::string& cmd) {
    std::array<char, 256> buffer;
    std::string result;
#ifdef _WIN32
    std::unique_ptr<FILE, decltype(&_pclose)> pipe(_popen(cmd.c_str(), "r"), _pclose);
#else
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd.c_str(), "r"), pclose);
#endif
    if (!pipe) return "";
    while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    return result;
}
#endif

GPUManager& GPUManager::instance() {
    static GPUManager mgr;
    return mgr;
}

void GPUManager::refresh() {
    std::lock_guard<std::mutex> lock(info_mutex_);
    detected_ = false;
    gpu_info_ = GPUInfo{};
    detect_locked();
}

void GPUManager::detect() {
    std::lock_guard<std::mutex> lock(info_mutex_);
    detect_locked();
}

void GPUManager::detect_locked() {
    if (detected_) return;
    detected_ = true;

    log_info("Detectando GPU CUDA...");

#if !ALFRED_CUDA_ENABLED
    // La presencia de una GPU o de nvidia-smi no significa que este binario
    // tenga el backend ggml-cuda. La variante CPU debe reportar su capacidad
    // real y evitar autoajustes con capas GPU que no puede usar.
    log_info("Binario compilado sin soporte CUDA - usando CPU solamente");
    gpu_info_.available = false;
    return;
#else
#ifdef _WIN32
    auto cuda_probe = probe_cuda_runtime();
    log_info("CUDA runtime cudart: " + std::string(cuda_probe.cudart_loaded ? "OK" : "NO") +
             (cuda_probe.cudart_dll.empty() ? "" : " (" + cuda_probe.cudart_dll + ")"));
    log_info("CUDA runtime cublas: " + std::string(cuda_probe.cublas_loaded ? "OK" : "NO") +
             (cuda_probe.cublas_dll.empty() ? "" : " (" + cuda_probe.cublas_dll + ")"));

    if (!cuda_probe.cudart_loaded) {
        log_warn("CUDA runtime no disponible: faltan DLLs cudart64_*.dll");
    }
    if (!cuda_probe.cublas_loaded) {
        log_warn("CUDA BLAS no disponible: falta cublas64_*.dll");
    }

    if (cuda_probe.cuda_api_available) {
        log_info("CUDA status: " + cuda_probe.status);
        log_info("CUDA device count: " + std::to_string(std::max(0, cuda_probe.device_count)));
    } else {
        log_warn("CUDA API no disponible en runtime: " + cuda_probe.status);
    }
#endif

    // Intentar nvidia-smi para detectar GPU NVIDIA
    std::string output = exec_command(
        "nvidia-smi --query-gpu=name,driver_version,memory.total,memory.free,memory.used "
        "--format=csv,noheader,nounits 2>&1"
    );

    const size_t first_line_end = output.find('\n');
    const std::string first_line = output.substr(0, first_line_end);
    const bool has_expected_csv =
        std::count(first_line.begin(), first_line.end(), ',') >= 4;

    if (output.empty() || !has_expected_csv) {
#ifdef _WIN32
        // nvidia-smi aporta nombre y VRAM, pero no debe ser la unica fuente
        // de verdad. Si cudart enumero dispositivos, CUDA es utilizable aun
        // cuando nvidia-smi no este en PATH o no devuelva el formato esperado.
        if (cuda_probe.cuda_api_available && cuda_probe.device_count > 0 && cuda_probe.cublas_loaded) {
            gpu_info_.available = true;
            gpu_info_.device_name = "NVIDIA CUDA GPU";
            gpu_info_.device_count = cuda_probe.device_count;
            log_warn("CUDA disponible, pero nvidia-smi no devolvio detalles de GPU");
            return;
        }
#endif
        // Verificar si nvidia-smi existe pero no encontro GPU
        std::string check = exec_command("nvidia-smi --version 2>&1");
        if (check.find("NVIDIA") != std::string::npos) {
            log_warn("nvidia-smi encontrado pero no hay GPU disponible");
        } else {
            log_info("nvidia-smi no encontrado - sin GPU CUDA disponible");
        }
        gpu_info_.available = false;
        return;
    }

    // Parsear salida CSV: name, driver_version, total_mem, free_mem, used_mem
    std::istringstream stream(output);
    std::string line;
    if (std::getline(stream, line)) {
        std::istringstream line_stream(line);
        std::string name, driver, total_str, free_str, used_str;

        std::getline(line_stream, name, ',');
        std::getline(line_stream, driver, ',');
        std::getline(line_stream, total_str, ',');
        std::getline(line_stream, free_str, ',');
        std::getline(line_stream, used_str, ',');

        // Limpiar whitespace
        auto trim_space = [](std::string& s) {
            size_t start = s.find_first_not_of(" \t");
            if (start != std::string::npos) s = s.substr(start);
            size_t end = s.find_last_not_of(" \t\r\n");
            if (end != std::string::npos) s = s.substr(0, end + 1);
        };

        trim_space(name);
        trim_space(driver);
        trim_space(total_str);
        trim_space(free_str);
        trim_space(used_str);

#ifdef _WIN32
        gpu_info_.available = cuda_probe.cuda_api_available && cuda_probe.device_count > 0 && cuda_probe.cublas_loaded;
#else
        gpu_info_.available = true;
#endif
        gpu_info_.device_name = name;
        gpu_info_.driver_version = driver;

        try {
            gpu_info_.total_vram_mb = static_cast<size_t>(std::stoul(total_str));
            gpu_info_.free_vram_mb = static_cast<size_t>(std::stoul(free_str));
            gpu_info_.used_vram_mb = static_cast<size_t>(std::stoul(used_str));
            gpu_info_.vram_known = gpu_info_.total_vram_mb > 0;
        } catch (...) {
            // Si falla el parsing de memoria, aun reportar GPU disponible
        }

        // Contar GPUs
        int count = 1;
        while (std::getline(stream, line)) {
            if (!line.empty()) ++count;
        }
#ifdef _WIN32
        gpu_info_.device_count = std::max(count, cuda_probe.device_count);
#else
        gpu_info_.device_count = count;
#endif

        log_info("GPU detectada: " + gpu_info_.device_name +
                 " (" + std::to_string(gpu_info_.total_vram_mb) + " MB VRAM)");
    }
#endif
}

GPUInfo GPUManager::info() const {
    std::lock_guard<std::mutex> lock(info_mutex_);
    return gpu_info_;
}

HardwareMemorySnapshot GPUManager::memory_snapshot() const {
    const GPUInfo gpu = info();
    HardwareMemorySnapshot snapshot;
    snapshot.gpu_available = gpu.available;
    snapshot.gpu_count = gpu.device_count;
    if (gpu.vram_known) {
        constexpr uint64_t mib = 1024ULL * 1024ULL;
        snapshot.gpu_total_bytes = static_cast<uint64_t>(gpu.total_vram_mb) * mib;
        snapshot.gpu_free_bytes = static_cast<uint64_t>(gpu.free_vram_mb) * mib;
    }
#ifdef _WIN32
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) {
        snapshot.ram_total_bytes = memory.ullTotalPhys;
        snapshot.ram_available_bytes = memory.ullAvailPhys;
    }
#endif
    return snapshot;
}

bool GPUManager::has_cuda() const {
    std::lock_guard<std::mutex> lock(info_mutex_);
    return gpu_info_.available;
}

size_t GPUManager::free_vram_mb() const {
    std::lock_guard<std::mutex> lock(info_mutex_);
    return gpu_info_.free_vram_mb;
}

int GPUManager::optimal_gpu_layers(size_t model_size_mb) const {
    const auto hardware = memory_snapshot();
    constexpr uint64_t mib = 1024ULL * 1024ULL;
    if (model_size_mb > UINT64_MAX / mib) return 0;
    const auto fit = estimate_model_fit(hardware, static_cast<uint64_t>(model_size_mb) * mib, 2048);
    if (fit.mode == "gpu" && fit.assessment != "unlikely") return 99;
    if (fit.mode != "mixed" || !fit.estimated_memory_bytes || !hardware.gpu_free_bytes) return 0;
    const double ratio = static_cast<double>(*hardware.gpu_free_bytes) / *fit.estimated_memory_bytes;
    return std::max(0, std::min(40, static_cast<int>(ratio * 40.0 * 0.8)));
}

std::string GPUManager::status_report() const {
    GPUInfo snapshot = info();
    std::ostringstream oss;
    oss << "=== Estado GPU ===\n";

    if (!snapshot.available) {
        oss << "  GPU CUDA: No disponible\n";
        oss << "  Modo: CPU solamente\n";
    } else {
        oss << "  GPU: " << snapshot.device_name << "\n";
        oss << "  Driver: " << snapshot.driver_version << "\n";
        oss << "  VRAM Total: " << snapshot.total_vram_mb << " MB\n";
        oss << "  VRAM Libre: " << snapshot.free_vram_mb << " MB\n";
        oss << "  VRAM Usada: " << snapshot.used_vram_mb << " MB\n";
        oss << "  GPUs encontradas: " << snapshot.device_count << "\n";
    }

    oss << "==================\n";
    return oss.str();
}

std::string GPUManager::status_json() const {
    GPUInfo snapshot = info();
    json j;
    // Nombres canonicos usados por el cliente WinUI.
    j["has_cuda"] = snapshot.available;
    j["vram_total_mb"] = snapshot.total_vram_mb;
    j["vram_free_mb"] = snapshot.free_vram_mb;
    j["vram_used_mb"] = snapshot.used_vram_mb;

    // Alias legacy para consumidores anteriores del API.
    j["available"] = snapshot.available;
    j["device_name"] = snapshot.device_name;
    j["driver_version"] = snapshot.driver_version;
    j["total_vram_mb"] = snapshot.total_vram_mb;
    j["free_vram_mb"] = snapshot.free_vram_mb;
    j["used_vram_mb"] = snapshot.used_vram_mb;
    j["device_count"] = snapshot.device_count;
    return j.dump();
}

AutoTuneSettings GPUManager::auto_tune(size_t model_size_mb) const {
    return auto_tune(model_size_mb, memory_snapshot());
}

AutoTuneSettings GPUManager::auto_tune(size_t model_size_mb,
                                      const HardwareMemorySnapshot& hardware) const {
    AutoTuneSettings s;
    const int hw_threads = static_cast<int>(std::thread::hardware_concurrency());
    s.cpu_cores = std::max(1, hw_threads / 2);
    s.n_threads = s.cpu_cores;
    s.gpu_available = hardware.gpu_available;
    constexpr uint64_t mib = 1024ULL * 1024ULL;
    s.vram_total_mb = hardware.gpu_total_bytes ? static_cast<size_t>(*hardware.gpu_total_bytes / mib) : 0;
    s.vram_free_mb = hardware.gpu_free_bytes ? static_cast<size_t>(*hardware.gpu_free_bytes / mib) : 0;
    s.n_ctx = 2048;
    s.n_batch = 64;
    s.n_ubatch = 64;
    s.max_tokens = 1024;
    s.n_gpu_layers = 0;
    s.flash_attn = 0;
    s.offload_kqv = false;

    if (model_size_mb > UINT64_MAX / mib) return s;
    const auto fit = estimate_model_fit(hardware, static_cast<uint64_t>(model_size_mb) * mib, s.n_ctx);
    if (fit.mode == "gpu" && fit.assessment != "unlikely") {
        s.n_gpu_layers = 99;
        s.n_batch = s.n_ubatch = 128;
        s.flash_attn = -1;
        s.offload_kqv = true;
    } else if (fit.mode == "mixed" && fit.estimated_memory_bytes && hardware.gpu_free_bytes) {
        const double ratio = static_cast<double>(*hardware.gpu_free_bytes) / *fit.estimated_memory_bytes;
        s.n_gpu_layers = std::max(0, std::min(40, static_cast<int>(ratio * 40.0 * 0.8)));
        s.flash_attn = s.n_gpu_layers > 0 ? -1 : 0;
        s.offload_kqv = s.n_gpu_layers > 0;
    }
    return s;
}

} // namespace alfred
