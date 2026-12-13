#include "alfred/draft_contract.h"
#include "alfred/server_security.h"
#include <gguf.h>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <cstring>

using namespace alfred;
namespace {
void require(bool ok, const char *message) {
    if (!ok) throw std::runtime_error(message);
}
struct Metadata {
    std::unique_ptr<gguf_context, decltype(&gguf_free)> storage;
    gguf_context *g;
    explicit Metadata(const char *path)
        : storage(gguf_init_from_file(path, {true, nullptr}), gguf_free), g(storage.get()) {
        require(g != nullptr, "invalid GGUF");
    }
    int64_t key(const char *name, gguf_type kind) const {
        const auto k = gguf_find_key(g, name);
        require(k >= 0 && gguf_get_kv_type(g, k) == kind, name);
        return k;
    }
    std::string text(const char *name) const { return gguf_get_val_str(g, key(name, GGUF_TYPE_STRING)); }
    uint32_t number(const char *name) const { return gguf_get_val_u32(g, key(name, GGUF_TYPE_UINT32)); }
    int64_t array(const char *name, gguf_type kind) const {
        const auto k = key(name, GGUF_TYPE_ARRAY);
        require(gguf_get_arr_type(g, k) == kind, name);
        return k;
    }
};
}
#include "draft_projection_probe.h"
int main(int argc, char **argv) try {
    require(dflash_proposal_budget(8, 1, 8) == 0 && dflash_proposal_budget(8, 2, 8) == 1 &&
            dflash_proposal_budget(8, 40, 8) == 7 && dflash_proposal_budget(8, 8, 4) == 3, "anchor budget");
    const DraftBoundary expected{12, 12, 111, 222, 7, 8};
    require(expected.matches(expected), "paired replay");
    for (auto member : {&DraftBoundary::target_digest, &DraftBoundary::draft_digest,
                        &DraftBoundary::scope, &DraftBoundary::model_pair}) {
        auto restored = expected;
        ++(restored.*member);
        require(!restored.matches(expected), "stale checkpoint");
    }
    auto partial = expected;
    ++partial.draft_next;
    require(!partial.matches(expected), "one-sided rollback");
    auto valid = [](std::vector<DraftTraceRow> rows) {
        return valid_dflash_batch(rows, 12, 5, 100, 8, 3, 8, 15);
    };
    require(valid({{12,5},{13,0},{14,99}}) && !valid({{12,6},{13,0}}) &&
            !valid({{12,5},{14,0}}) && !valid({{12,5},{13,100}}) &&
            !valid({{12,5},{13,0},{14,1},{15,2}}), "anchor, positions and output budget");
    require(draft_memory_fits(100, 10, 60, 25, 5) &&
            !draft_memory_fits(100, 10, 60, 25, 6) &&
            !draft_memory_fits(UINT64_MAX, 1, UINT64_MAX, 0, 0), "joint rollback budget");
    DraftReadiness gates;
    require(gates.missing().size() == 5, "unsafe defaults");
    gates.post_ple_rows = true;
    require(gates.missing().size() == 4, "PLE alone must not enable decoding");
    auto subset = DraftProjection::build(10, 3, 5, {9, 5, 9, 0});
    require(subset && subset->rows() == std::vector<int32_t>({0,1,2,5,9}) &&
            !subset->original_id(5), "draft ID map");
    require(!DraftProjection::build(10, 3, 4, {7, 8}) &&
            !DraftProjection::build(10, 3, 5, {-1}) &&
            !DraftProjection::build(10, 3, 5, {10}), "fallback to full vocabulary");
    if (argc == 1) return 0;
    require(argc == 5, "supply two ordered target shards, Q4_K_M and Q8_0");
    const std::string hashes[] = {
        "a3279790ac5ed52479275f9d7877f473f98261620541184d51a46d4414e2cc3b",
        "419b93856e79a6f2338160d98d3b6b75042c57786af92c3010405b7b808dc4b4",
        "6105d5449d575c797247cd624b72fe8c36f5507d371285ce1036a902edb8b4ca",
        "641fb7844ce537112ac48b6a73d24dc5069eddb206e8a4f9e2fe21511640546c"};
    for (int i = 1; i < argc; ++i)
        require(sha256_file(argv[i]) == hashes[i-1], "unverified artifact or shard order");
    Metadata target(argv[1]);
    require(target.text("general.architecture") == "qwen4exp", "target architecture");
    const auto vocab = target.array("tokenizer.ggml.tokens", GGUF_TYPE_STRING);
    const auto n = gguf_get_arr_n(target.g, vocab);
    for (int i : {3,4}) {
        Metadata draft(argv[i]);
        require(draft.text("general.architecture") == "dflash" &&
                draft.number("dflash.block_size") == 8 && draft.number("dflash.selector_top_k") == 16,
                "draft architecture");
        require(draft.number("dflash.embedding_length") == target.number("qwen4exp.embedding_length"), "width");
        const auto layers = draft.array("dflash.target_layers", GGUF_TYPE_INT32);
        require(gguf_get_arr_n(draft.g, layers) == 5, "layer count");
        const auto *ids = static_cast<const int32_t *>(gguf_get_arr_data(draft.g, layers));
        for (int j = 0; j < 5; ++j)
            require(ids[j] == 20 + 4*j && static_cast<uint32_t>(ids[j]) < target.number("qwen4exp.block_count"), "layers");
        const auto dv = draft.array("tokenizer.ggml.tokens", GGUF_TYPE_STRING);
        require(n == gguf_get_arr_n(draft.g, dv) && n > 248077, "vocabulary size");
        for (size_t j = 0; j < n; ++j)
            require(std::strcmp(gguf_get_arr_str(target.g, vocab, j), gguf_get_arr_str(draft.g, dv, j)) == 0,
                    "token index mismatch");
        std::cout << hashes[i-1] << " verified metadata, tokens=" << n << ", runtime disabled\n";
    }
    probe_projection(argv[1], argv[2], int32_t(n));
    return 0;
} catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
}
