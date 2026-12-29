#include "soak_24h.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iostream>

namespace fs = std::filesystem;

int main(int argc, char**) {
    if (argc != 1) {
        std::cerr << "usage: survival_soak_24h\n";
        return 2;
    }
    try {
        const auto now = [] { return std::chrono::steady_clock::now(); };
        const auto dir = fs::temp_directory_path() / ("survival-soak-" + std::to_string(now().time_since_epoch().count()));
        if (!fs::create_directory(dir)) throw std::runtime_error("cannot create " + dir.string());
        soak::Report runs[2];
        double seconds[2];
        for (int i = 0; i < 2; ++i) {
            const auto began = now();
            runs[i] = soak::run(dir / (i ? "reference.json" : "reloaded.json"), i == 0);
            seconds[i] = std::chrono::duration<double>(now() - began).count();
        }
        fs::remove_all(dir);
        for (const auto& r : runs) if (!r.failure.empty()) throw std::runtime_error(r.failure);
        if (const auto [a, b] = std::ranges::mismatch(runs[0].digests, runs[1].digests); a != runs[0].digests.end())
            throw std::runtime_error("runs diverged at checkpoint " + std::to_string(a - runs[0].digests.begin() + 1));
        if (runs[0].final_state != runs[1].final_state) throw std::runtime_error("final states differ");
        std::printf("PASS %llu steps, %u simulated seconds, %zu disk reloads matched an uninterrupted run\n",
                    static_cast<unsigned long long>(runs[0].steps), soak::duration_s, runs[0].digests.size());
        // Wall clock includes saves, reloads, audits and invariant checks.
        for (int i = 0; i < 2; ++i)
            std::printf("%s: %.3f s wall clock, %.0f simulated seconds per real second, %.2f us per step\n",
                        i ? "uninterrupted" : "with reloads", seconds[i], soak::duration_s / seconds[i],
                        seconds[i] * 1e6 / static_cast<double>(runs[i].steps));
        std::cout << survival_core::json::serialize(runs[0].summary) << '\n';
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        return 1;
    }
}
