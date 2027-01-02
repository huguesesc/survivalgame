#include "benchmark.hpp"

#include <exception>
#include <iostream>
#include <string_view>

int main(int argc, char** argv) {
    const std::string_view mode = argc > 1 ? argv[1] : "--markdown";
    if (argc > 2 || (mode != "--json" && mode != "--markdown")) {
        std::cerr << "Usage: survival_bench [--json|--markdown]\n";
        return 2;
    }
    try {
        const auto report = survival_core::bench::run();
        std::cout << (mode == "--json" ? report.json() : report.markdown()) << '\n';
    } catch (const std::exception& error) {
        std::cerr << "Benchmark failed: " << error.what() << '\n';
        return 1;
    }
}
