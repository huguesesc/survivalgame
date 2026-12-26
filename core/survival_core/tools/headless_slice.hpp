#pragma once

#include "survival_core/json.hpp"
#include "survival_core/slice.hpp"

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

// Optional rules for a run. The default is the recorded baseline, whose trace must not change.
struct Scenario {
    survival_core::MedicalRules medical{};
    bool armored{};  // Wears a soft vest and a helmet, and carries medicines.
    bool handling{}; // Fights through the weapon rules, with spread, drop, jams and staged reloads.
};
void equip(survival_core::SliceSeed& seed, const Scenario& scenario);
// One trigger pull with the sidearm. Clears a jam or reloads instead when that is needed, and returns false.
bool pull_trigger(survival_core::Session& session, survival_core::EntityId target, double range, survival_core::BodyZone zone);

struct Report {
    std::string failure;     // Empty on success.
    std::string final_state; // SessionSnapshot bytes after the last step.
    survival_core::json::Object trace;
    unsigned steps{}, checkpoints{};
};

// Saves to slot every checkpoint. With reload, play continues on the session read back from disk.
Report run(const std::filesystem::path& slot, bool reload, const Scenario& scenario = {});

} // namespace headless
