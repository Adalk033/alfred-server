#pragma once
#include "llama.h"
#include "gguf.h"
#include <regex>
#include <mutex>

// Diagnostic executable only. Never retain unfiltered runtime log lines.
class PlannerTrace {
    std::mutex mutex_;
    std::string pending_;
    alfred::json nodes_ = alfred::json::array();
    alfred::json inputs_ = alfred::json::array();
    int graph_ = 0, split_ = -1;
    std::string backend_;
    size_t omitted_ = 0;
    void line(const std::string& text) {
        static const std::regex split(R"(## SPLIT #([0-9]+): ([A-Za-z0-9_]+) # ([0-9]+) inputs)");
        static const std::regex node(R"(node #\s*([0-9]+) \(\s*([A-Za-z0-9_]+)\):\s*([A-Za-z0-9_.()/-]+) \(\s*([0-9.]+)([KMG])\) \[\s*([A-Za-z0-9_]+))");
        std::smatch match;
        if (std::regex_search(text, match, split)) {
            split_ = std::stoi(match[1]);
            if (!split_) ++graph_;
            backend_ = match[2];
            static const std::regex input(R"(\[([A-Za-z0-9_.()/-]+) \(\s*([0-9.]+)([KMG])\)\])");
            for (std::sregex_iterator it(text.begin(), text.end(), input), end; it != end; ++it) {
                const auto& item = *it;
                const double scale = item[3] == "G" ? 1073741824. : item[3] == "M" ? 1048576. : 1024.;
                const double bytes = std::stod(item[2]) * scale;
                if (bytes < 128 * 1048576.) continue;
                inputs_.erase(std::remove_if(inputs_.begin(), inputs_.end(), [&](const auto& old) {
                    return old["name"] == item[1].str() && old["destination"] == backend_;
                }), inputs_.end());
                if (inputs_.size() >= 256) { ++omitted_; continue; }
                inputs_.push_back({{"graph", graph_}, {"split", split_}, {"destination", backend_},
                    {"name", item[1].str()}, {"approximate_bytes", bytes}});
            }
        } else if (std::regex_search(text, match, node)) {
            const double scale = match[5] == "G" ? 1073741824. : match[5] == "M" ? 1048576. : 1024.;
            const double bytes = std::stod(match[4]) * scale;
            alfred::json sources = alfred::json::array();
            // Source names use a fixed 20-character display field and may
            // contain spaces/parentheses (views) or '#' (backend copies).
            static const std::regex source(R"( ([A-Za-z0-9_ .()/#-]{20}) \(\s*([0-9.]+)([KMG])\) \[\s*([A-Za-z0-9_]+))");
            const auto tail = text.substr(match.position() + match.length());
            for (std::sregex_iterator it(tail.begin(), tail.end(), source), end; it != end; ++it) {
                const auto& item = *it;
                const double factor = item[3] == "G" ? 1073741824. : item[3] == "M" ? 1048576. : 1024.;
                const double size = std::stod(item[2]) * factor;
                if (size >= 128 * 1048576.) sources.push_back({{"name_display", item[1].str()},
                    {"backend", item[4].str()}, {"approximate_bytes", size}});
            }
            if (bytes < 128 * 1048576. && sources.empty()) return;
            nodes_.erase(std::remove_if(nodes_.begin(), nodes_.end(), [&](const auto& old) {
                return old["name"] == match[3].str() && old["op"] == match[2].str() && old["backend"] == match[6].str();
            }), nodes_.end());
            if (nodes_.size() >= 256) { ++omitted_; return; }
            nodes_.push_back({{"graph", graph_}, {"split", split_}, {"split_backend", backend_},
                {"node", std::stoi(match[1])}, {"op", match[2].str()}, {"name", match[3].str()},
                {"backend", match[6].str()}, {"approximate_bytes", bytes}, {"large_sources", sources}});
        }
    }
public:
    ~PlannerTrace() { llama_log_set(nullptr, nullptr); }
    static void log(ggml_log_level, const char* text, void* opaque) {
        auto& self = *static_cast<PlannerTrace*>(opaque);
        std::lock_guard guard(self.mutex_);
        for (const char* p = text; *p; ++p) {
            if (*p == '\n') { self.line(self.pending_); self.pending_.clear(); }
            else if (self.pending_.size() < 8192) self.pending_ += *p;
        }
    }
    alfred::json report(const std::string& model_path) {
        std::lock_guard guard(mutex_);
        ggml_context* tensors = nullptr;
        gguf_init_params params{true, &tensors};
        auto* metadata = gguf_init_from_file(model_path.c_str(), params);
        if (metadata && tensors) {
            for (auto& input : inputs_) {
                auto* tensor = ggml_get_tensor(tensors, input["name"].get<std::string>().c_str());
                if (!tensor) continue;
                input["gguf_dimensions"] = {tensor->ne[0], tensor->ne[1], tensor->ne[2], tensor->ne[3]};
                input["gguf_bytes"] = ggml_nbytes(tensor);
                input["gguf_type"] = ggml_type_name(tensor->type);
            }
        }
        if (tensors) ggml_free(tensors);
        if (metadata) gguf_free(metadata);
        return {{"method", "GGML_SCHED_DEBUG=2; no_alloc graphs, including fitter probes"},
            {"size_precision", "rounded runtime display; not exact allocation bytes"},
            {"minimum_bytes", 128 * 1048576}, {"nodes", nodes_}, {"split_inputs", inputs_}, {"omitted", omitted_},
            {"dimensions", nullptr}, {"tensor_values_recorded", false}};
    }
};
