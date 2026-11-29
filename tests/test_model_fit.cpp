#include "alfred/gpu_manager.h"
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace alfred;
static void require(bool value, const char* message) {
    if (!value) { std::cerr << message << '\n'; std::exit(1); }
}
int main() {
    constexpr uint64_t gib = 1024ULL * 1024ULL * 1024ULL;
    HardwareMemorySnapshot hardware;
    auto unknown = estimate_model_fit(hardware, 0, 2048);
    require(unknown.assessment == "unknown" && !unknown.estimated_memory_bytes, "unknown size");
    hardware.ram_available_bytes = 16 * gib;
    auto cpu = estimate_model_fit(hardware, 4 * gib, 2048);
    require(cpu.mode == "cpu" && cpu.assessment == "likely_fits", "CPU estimate");
    hardware.gpu_available = true;
    hardware.gpu_count = 1;
    auto missing = estimate_model_fit(hardware, 4 * gib, 2048);
    require(missing.mode == "unknown" && missing.assessment == "unknown", "unknown VRAM");
    hardware.gpu_total_bytes = 8 * gib;
    hardware.gpu_free_bytes = 8 * gib;
    auto gpu = estimate_model_fit(hardware, 4 * gib, 2048);
    require(gpu.mode == "gpu" && gpu.assessment == "likely_fits", "GPU estimate");
    const uint64_t needed = *gpu.estimated_memory_bytes;
    hardware.gpu_free_bytes = needed;
    require(estimate_model_fit(hardware, 4 * gib, 2048).assessment == "tight", "exact threshold");
    hardware.gpu_free_bytes = needed + needed / 5;
    require(estimate_model_fit(hardware, 4 * gib, 2048).assessment == "likely_fits", "headroom threshold");
    hardware.gpu_free_bytes = needed - 1;
    hardware.ram_available_bytes = 0;
    require(estimate_model_fit(hardware, 4 * gib, 2048).assessment == "unlikely", "below threshold");
    hardware.ram_available_bytes = 16 * gib;
    hardware.gpu_free_bytes = 0;
    auto zero = estimate_model_fit(hardware, 4 * gib, 2048);
    require(zero.mode == "cpu" && zero.assessment == "likely_fits", "known zero VRAM");
    hardware.gpu_free_bytes = gib;
    auto cpuPreferred = estimate_model_fit(hardware, 4 * gib, 2048);
    require(cpuPreferred.mode == "cpu" && cpuPreferred.assessment == "likely_fits", "RAM alone preferred over mixed");
    hardware.ram_available_bytes = needed - gib;
    auto mixed = estimate_model_fit(hardware, 4 * gib, 2048);
    require(mixed.mode == "mixed" && mixed.assessment == "tight", "mixed capacity remains uncertain");
    hardware.ram_available_bytes = gib;
    auto small = estimate_model_fit(hardware, 4 * gib, 2048);
    require(small.mode == "mixed" && small.assessment == "unlikely", "insufficient memory");
    hardware.gpu_count = 2;
    require(estimate_model_fit(hardware, gib, 2048).assessment == "unknown", "multiple GPUs");
    require(!estimate_model_fit(hardware, std::numeric_limits<uint64_t>::max(), 2048).estimated_memory_bytes, "overflow");
    require(!estimate_model_fit(hardware, gib, 0).estimated_memory_bytes, "invalid context");
    return 0;
}
