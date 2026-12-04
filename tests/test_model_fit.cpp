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
    require(cpu.mode == "cpu" && cpu.assessment == "unknown" && cpu.estimated_memory_bytes == 4 * gib,
            "Size-only CPU result must not certify total memory");
    hardware.gpu_available = true;
    hardware.gpu_count = 1;
    auto missing = estimate_model_fit(hardware, 4 * gib, 2048);
    require(missing.mode == "unknown" && missing.assessment == "unknown", "unknown VRAM");
    hardware.gpu_total_bytes = 8 * gib;
    hardware.gpu_free_bytes = 8 * gib;
    auto gpu = estimate_model_fit(hardware, 4 * gib, 2048);
    require(gpu.mode == "unknown" && gpu.assessment == "unknown", "VRAM alone cannot establish architecture fit");
    const uint64_t needed = *gpu.estimated_memory_bytes;
    hardware.gpu_free_bytes = needed;
    require(estimate_model_fit(hardware, 4 * gib, 2048).assessment == "unknown", "Weights equal free memory excludes cache and buffers");
    hardware.gpu_free_bytes = needed + needed / 5;
    require(estimate_model_fit(hardware, 4 * gib, 2048).assessment == "unknown", "Arbitrary headroom is not proof of fit");
    hardware.gpu_free_bytes = needed - 1;
    hardware.ram_available_bytes = 0;
    require(estimate_model_fit(hardware, 4 * gib, 2048).assessment == "unknown", "No universal physical residency assumption");
    hardware.ram_available_bytes = 16 * gib;
    hardware.gpu_free_bytes = 0;
    auto zero = estimate_model_fit(hardware, 4 * gib, 2048);
    require(zero.mode == "unknown" && zero.assessment == "unknown", "Zero VRAM cannot silently recommend CPU fallback");
    hardware.gpu_free_bytes = gib;
    auto cpuPreferred = estimate_model_fit(hardware, 4 * gib, 2048);
    require(cpuPreferred.mode == "unknown" && cpuPreferred.assessment == "unknown", "RAM cannot choose a placement without model metadata");
    hardware.ram_available_bytes = needed - gib;
    auto mixed = estimate_model_fit(hardware, 4 * gib, 2048);
    require(mixed.mode == "unknown" && mixed.assessment == "unknown", "RAM and VRAM must not be treated as interchangeable");
    hardware.ram_available_bytes = gib;
    auto small = estimate_model_fit(hardware, 4 * gib, 2048);
    require(small.mode == "unknown" && small.assessment == "unknown", "Insufficient serialized-weight headroom still needs architecture-aware planning");
    hardware.gpu_count = 2;
    require(estimate_model_fit(hardware, gib, 2048).assessment == "unknown", "multiple GPUs");
    require(!estimate_model_fit(hardware, std::numeric_limits<uint64_t>::max(), 2048).estimated_memory_bytes, "overflow");
    require(!estimate_model_fit(hardware, gib, 0).estimated_memory_bytes, "invalid context");
    const auto shortContext = estimate_model_fit(hardware, gib, 512);
    const auto longContext = estimate_model_fit(hardware, gib, 131072);
    require(shortContext.estimated_memory_bytes == longContext.estimated_memory_bytes,
            "Size-only helper must not invent a universal KV slope");
    return 0;
}
