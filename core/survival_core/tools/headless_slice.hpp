#pragma once

#include "survival_core/json.hpp"
#include "survival_core/simulation.hpp"

#include <filesystem>
#include <span>
#include <string>
#include <vector>

// Scripted solo hour around the Gémenos pilot. Shared by the command line tool and its test.
namespace headless {

inline constexpr unsigned duration_s = 3600, checkpoint_s = 180, sample_s = 5;

// Ground anchors copied from data/gemenos_pilot. Metres east and north of the pilot centre.
struct Place {
    const char* source; // Feature ID in buildings.json or landmarks.geojson.
    const char* name;
    survival_core::Vec2 at;
    double z;
};
const std::vector<Place>& places();

// Mapped roads, tracks and paths between the Maison du Parc and the abbey, simplified to 3 m.
// Elevation sampled from core_height.png. Drivability on the ground is not verified.
struct Point { survival_core::Vec2 at; double z; };
std::span<const Point> road();
inline constexpr std::size_t chapel_stop = 8, farm_stop = 15, mill_stop = 25, abbey_stop = 33;

struct Report {
    std::string failure;     // Empty on success.
    std::string final_state; // SessionSnapshot bytes after the last step.
    survival_core::json::Object trace;
    unsigned steps{}, checkpoints{};
};

// Saves to slot every checkpoint. With reload, play continues on the session read back from disk.
Report run(const std::filesystem::path& slot, bool reload);

} // namespace headless
