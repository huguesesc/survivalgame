#include "headless_slice.hpp"

#include <chrono>
#include <fstream>
#include <iostream>
#include <string_view>

namespace fs = std::filesystem;

int main(int argc, char** argv) {
    fs::path trace;
    if (argc == 3 && std::string_view(argv[1]) == "--trace-out" && *argv[2]) trace = argv[2];
    else if (argc != 1) {
        std::cerr << "usage: survival_headless_slice [--trace-out <path.json>]\n";
        return 2;
    }
    try {
        const auto clock = [] { return std::chrono::steady_clock::now(); };
        const auto dir = fs::temp_directory_path() / ("survival-slice-" + std::to_string(clock().time_since_epoch().count()));
        if (!fs::create_directory(dir)) throw std::runtime_error("cannot create " + dir.string());
        const auto began = clock();
        const auto played = headless::run(dir / "reloaded.json", true);
        const double seconds = std::chrono::duration<double>(clock() - began).count();
        const auto reference = headless::run(dir / "reference.json", false);
        fs::remove_all(dir);
        for (const auto* r : {&played, &reference})
            if (!r->failure.empty()) throw std::runtime_error(r->failure);
        const auto text = survival_core::json::serialize(played.trace);
        if (played.final_state != reference.final_state || text != survival_core::json::serialize(reference.trace))
            throw std::runtime_error("the reloaded run diverged from the uninterrupted run");
        if (!trace.empty()) {
            std::ofstream out(trace, std::ios::binary);
            out << text << '\n';
            out.close();
            if (!out) throw std::runtime_error("cannot write " + trace.string());
        }
        std::cout << "PASS " << played.steps << " steps, " << played.checkpoints
                  << " disk reloads matched an uninterrupted run, " << seconds << " s\n"
                  << survival_core::json::serialize(played.trace.at("summary")) << '\n';
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        return 1;
    }
}
