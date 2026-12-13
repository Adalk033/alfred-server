#pragma once
#include "alfred/draft_projection.h"
#include <llama.h>
#include <ggml-cpu.h>
#include <chrono>
#include <fstream>
#include <random>
#include <cmath>

// Run only after authenticating both target shards. Synthetic head inputs isolate
// projection cost. No generation or draft acceptance is inferred from this test.
static void probe_projection(const char *first, const char *second, int32_t n) {
    ggml_cpu_init();
    auto params = llama_model_default_params();
    params.vocab_only = true;
    params.n_gpu_layers = 0;
    std::unique_ptr<llama_model, decltype(&llama_model_free)> model(
        llama_model_load_from_file(first, params), llama_model_free);
    require(model != nullptr, "tokenizer load");
    auto vocab = llama_model_get_vocab(model.get());
    require(llama_vocab_n_tokens(vocab) == n, "tokenizer size");
    std::vector<int32_t> required;
    for (int i = 0; i < n; ++i)
        if (llama_vocab_is_control(vocab, i) || llama_vocab_is_eog(vocab, i)) required.push_back(i);
    const std::string sample = "¿Qué año? pingüino Álamo-732 漢字 🧪 Δx_42 <tool_call>{\"name\":\"buscar\"}</tool_call>";
    std::vector<llama_token> ids(256);
    int count = llama_tokenize(vocab, sample.data(), int(sample.size()), ids.data(), int(ids.size()), false, true);
    require(count > 0, "multilingual fixture");
    required.insert(required.end(), ids.begin(), ids.begin() + count);
    auto map = alfred::DraftProjection::build(n, 32768, 65536, required);
    require(map.has_value(), "required IDs exceed draft allowance");
    for (auto id : required)
        require(std::binary_search(map->rows().begin(), map->rows().end(), id), "missing mandatory token");

    for (auto path : {first, second}) {
        Metadata meta(path);
        auto tensor = gguf_find_tensor(meta.g, "output.weight");
        if (tensor < 0) continue;
        auto shape = gguf_get_tensor_ne(meta.g, tensor);
        auto type = gguf_get_tensor_type(meta.g, tensor);
        require(shape[1] == n && shape[0] > 0 && shape[0] <= 65536, "head shape");
        int width = int(shape[0]);
        auto stride = ggml_row_size(type, width);
        auto traits = ggml_get_type_traits_cpu(type);
        require(traits && traits->vec_dot, "missing CPU dot product");
        auto input = ggml_get_type_traits_cpu(traits->vec_dot_type);
        require(input && input->from_float, "missing input quantizer");
        std::vector<uint8_t> weights(stride * n), activation(ggml_row_size(traits->vec_dot_type, width));
        std::ifstream file(path, std::ios::binary);
        file.seekg(gguf_get_data_offset(meta.g) + gguf_get_tensor_offset(meta.g, tensor));
        require(bool(file.read(reinterpret_cast<char*>(weights.data()), weights.size())), "read output head");
        std::vector<float> x(width), full(n), reduced(map->rows().size());
        std::mt19937 random(1213);
        auto project = [&](bool filtered) {
            auto &out = filtered ? reduced : full;
            auto start = std::chrono::steady_clock::now();
            for (size_t j = 0; j < out.size(); ++j) {
                size_t row = filtered ? map->rows()[j] : j;
                traits->vec_dot(width, &out[j], 0, weights.data() + stride * row, 0, activation.data(), 0, 1);
            }
            return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now()-start).count();
        };
        std::cout << "head=" << ggml_type_name(type) << " width=" << width << " rows=" << n
                  << " selected=" << reduced.size() << " mapping_bytes=" << map->rows().capacity()*sizeof(int32_t)
                  << " logits_bytes=" << reduced.size()*sizeof(float) << '\n';
        for (int r = -1; r < 5; ++r) {
            for (float &v : x) v = float(random() % 2001) / 1000.f - 1.f;
            input->from_float(x.data(), activation.data(), width);
            double a = project(r % 2 != 0), b = project(r % 2 == 0);
            if (r % 2 != 0) std::swap(a,b);
            for (size_t j = 0; j < reduced.size(); ++j)
                require(std::isfinite(reduced[j]) && reduced[j] == full[map->original_id(j).value()], "logit mismatch");
            auto best = std::max_element(full.begin(), full.end()) - full.begin();
            auto local = std::max_element(reduced.begin(), reduced.end()) - reduced.begin();
            std::cout << "repeat=" << r << " full_ms=" << a << " reduced_ms=" << b
                      << " same_top1=" << (map->original_id(local).value() == best) << '\n';
        }
        return;
    }
    throw std::runtime_error("no output head");
}
