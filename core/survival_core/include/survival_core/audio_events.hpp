#pragma once

#include "ai_director.hpp"
#include "vehicles.hpp"

#include <span>

namespace survival_core {

// Q054. Puddle also covers any hard surface under standing water.
enum class Surface { Asphalt, Gravel, Grass, ForestFloor, InteriorWood, InteriorStone, Puddle };
enum class Gait { Crouch, Walk, Sprint };

enum class AudioEventKind {
    Footstep, GearRustle, ShotUnsuppressed, ShotSuppressed, Reload, BoltCycle,
    DoorWood, DoorMetal, BarricadeWood, BarricadeMetal, VehicleEngine, VehicleTire, GeneratorHum,
    MedicalUse, Eat, Drink,
    BulletCrack, BulletWhiz // A round passing by, never where it landed.
};
// Fictional game levels at 1 m, not measurements. The host maps each cue name to its own asset.
// No cue confirms a hit or a kill (D-008).
struct AudioProfile {
    AudioEventKind kind;
    std::string_view cue;
    double source_db;
    NoiseKind attention; // Existing AI class, so saves keep their format.
    bool looping{};
    bool simulated{};    // A world already queues this sound. Emitting it again would double it.
};
std::span<const AudioProfile> audio_catalog();
const AudioProfile& audio_profile(AudioEventKind kind);

struct AudioEvent {
    AudioEventKind kind{};
    Vec2 origin{};
    double source_db{};
    Surface surface{}; // Only meaningful for footsteps and tires.
    NoiseKind attention{};
};
AudioEvent audio_event(AudioEventKind kind, Vec2 origin);
AudioEvent shoe_step(Surface surface, Gait gait, Vec2 origin);
// One step including the rustle of what is carried.
AudioEvent footstep(Surface surface, Gait gait, Quantity carried_grams, Vec2 origin);
AudioEvent gear_rustle(Quantity carried_grams, Vec2 origin);
AudioEvent vehicle_engine(VehicleKind kind, double speed_mps, Vec2 origin);
AudioEvent vehicle_tire(Surface surface, double speed_mps, Vec2 origin);

double surface_offset_db(Surface surface); // Relative to dry asphalt.
// Ground wetness is WeatherWorld's 0..1 value. Interiors stay dry.
Surface weathered(Surface surface, double ground_wetness);

// Walls between two places. Null means outdoors. Both walls count when each side is in its own building.
double occlusion_db(const ShelterSite* source, const ShelterSite* listener);
double audible_db(const AudioEvent& event, Vec2 listener, double masking_db, double occlusion_db);
// Farthest distance at which the event still reaches threshold_db. Zero when it never does.
double audible_radius_m(double source_db, double masking_db, double occlusion_db, double threshold_db);

// Queue the sound for infected and the director. Pass the source level without occlusion, because
// the director muffles sounds inside occupied buildings itself.
Result emit(Simulation& simulation, const AudioEvent& event);

// Plain data for an engine adapter. Gain and filter are presentation only.
struct AudioCue {
    std::string_view cue;
    Surface surface;
    Vec2 origin;
    double received_db, volume; // volume is 0..1.
    double low_pass_hz, attenuation_radius_m;
    bool looping;
};
AudioCue audio_cue(const AudioEvent& event, Vec2 listener, double masking_db, double occlusion_db);

} // namespace survival_core
