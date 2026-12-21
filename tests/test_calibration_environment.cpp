#include "alfred/calibration_environment.h"
#include <iostream>
#include <map>
#include <stdexcept>

int main() {
    try {
        std::map<std::string,std::string> environment;
        auto capture = [&] {
            return alfred::native_environment_fingerprint([&](const char* name) -> std::optional<std::string> {
                const auto found = environment.find(name);
                if (found == environment.end()) return std::nullopt;
                return found->second;
            });
        };
        const auto absent = capture();
        environment["OMP_WAIT_POLICY"] = "PASSIVE";
        const auto passive = capture();
        environment["OMP_WAIT_POLICY"] = "ACTIVE";
        const auto active = capture();
        if (absent == passive || passive == active) throw std::runtime_error("OpenMP policy identity collision");
        environment["UNRELATED_PRIVATE_TOKEN"] = "must-not-enter-calibration";
        if (capture() != active) throw std::runtime_error("unrelated environment affects identity");
        environment["OMP_WAIT_POLICY"] = "";
        if (capture() == absent) throw std::runtime_error("empty and absent process controls conflated");
        environment["GGML_CUDA_GRAPH_OPT"] = "0";
        if (capture()["GGML_CUDA_GRAPH_OPT"].is_null()) throw std::runtime_error("graph mode missing from identity");
        const auto serialized = passive.dump();
        if (serialized.find("PASSIVE") != std::string::npos || serialized.find("must-not-enter-calibration") != std::string::npos)
            throw std::runtime_error("raw process values exposed");
        std::cout << "PASS: process execution controls isolate calibration identities without raw values\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
