#pragma once

#include "headless_slice.hpp"

#include <filesystem>
#include <string>
#include <vector>

// Twenty-four simulated hours of repeated survival routine. Shared by the command line tool and its test.
namespace soak {

inline constexpr unsigned duration_s = 86400, checkpoint_s = 1800, audit_s = 300;

struct Report {
    std::string failure;                // Empty on success.
    std::string final_state;            // SessionSnapshot bytes after the last step.
    std::vector<std::uint64_t> digests; // One per checkpoint, so a divergence can be located.
    survival_core::json::Object summary;
    std::uint64_t steps{};
};

// Saves to slot at every checkpoint. With reload, play continues on the session read back from disk.
Report run(const std::filesystem::path& slot, bool reload, const headless::Scenario& scenario = {});

} // namespace soak
