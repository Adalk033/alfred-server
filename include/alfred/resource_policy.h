#pragma once
#include "alfred/calibration_policy.h"
#include <llama.h>

namespace alfred {
inline json resource_parameter_schema(int context_limit, bool cpu_only) {
    json result = json::array();
    auto field = [&](const char* name, const char* label, const char* kind, json minimum, json maximum,
                     json values = nullptr, json automatic_value = nullptr) {
        json modes = json::array({"default", "manual"});
        if (calibration_policy::contains(calibration_policy::resource_fields, name) ||
            std::string_view(name) == "n_ctx" || std::string_view(name) == "n_gpu_layers") modes.push_back("automatic");
        result.push_back({{"name", name}, {"label", label}, {"kind", kind}, {"modes", modes},
            {"minimum", minimum}, {"maximum", maximum}, {"values", values},
            {"automatic_value", automatic_value}, {"lifecycle", "next_load"}});
    };
    field("n_ctx", "Contexto", "integer", 512, context_limit, nullptr, 0);
    field("n_gpu_layers", "Capas GPU", "integer", 0, cpu_only ? 0 : 8192, nullptr, -1);
    field("n_batch", "Lote", "integer", 1, 8192);
    field("n_ubatch", "Microlote (0: heredar lote nativo)", "integer", 0, 8192);
    field("n_threads", "Hilos (0: default nativo)", "integer", 0, 8192);
    field("n_threads_batch", "Hilos de lote (0: heredar hilos)", "integer", 0, 8192);
    field("cache_type_k", "KV K", "enum", nullptr, nullptr, json::array({"f16","q8_0","q4_0"}));
    field("cache_type_v", "KV V", "enum", nullptr, nullptr, json::array({"f16","q8_0","q4_0"}));
    field("flash_attn", "Flash Attention (efectivo puede ser desconocido)", "enum", nullptr, nullptr, json::array({-1,0,1}));
    field("offload_kqv", "Offload K/Q/V", "boolean", nullptr, nullptr);
    field("op_offload", "Permitir offload de operaciones host (por contexto)", "boolean", nullptr, nullptr);
    field("use_mmap", "Mapeo de pesos", "boolean", nullptr, nullptr);
    result.back()["native_supported"] = llama_supports_mmap();
    if (!llama_supports_mmap()) {result.back()["kind"] = "enum"; result.back()["values"] = json::array({false});}
    field("use_mlock", "Bloqueo RAM (requiere soporte nativo)", "boolean", nullptr, nullptr);
    result.back()["native_supported"] = llama_supports_mlock();
    if (!llama_supports_mlock()) {result.back()["kind"] = "enum"; result.back()["values"] = json::array({false});}
    field("fit_margin_bytes", "Reserva GPU (bytes)", "integer", 0, uint64_t{1099511627776});
    field("fit_min_context", "Mínimo del ajuste automático", "integer", 512, context_limit);
    return result;
}
}
