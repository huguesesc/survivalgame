#include "survival_core/audio_events.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace survival_core {
namespace {
using enum AudioEventKind;
constexpr std::array catalog{
    AudioProfile{Footstep, "foley.footstep", 42, NoiseKind::FootstepWalk},
    AudioProfile{GearRustle, "foley.gear_rustle", 14, NoiseKind::FootstepWalk},
    AudioProfile{ShotUnsuppressed, "weapon.shot", 130, NoiseKind::Gunshot},
    AudioProfile{ShotSuppressed, "weapon.shot_suppressed", 98, NoiseKind::Gunshot},
    AudioProfile{Reload, "weapon.reload", 48, NoiseKind::FootstepWalk},
    AudioProfile{BoltCycle, "weapon.bolt", 54, NoiseKind::FootstepWalk},
    AudioProfile{DoorWood, "door.wood", 60, NoiseKind::Door},
    AudioProfile{DoorMetal, "door.metal", 68, NoiseKind::Door},
    AudioProfile{BarricadeWood, "barricade.wood", 70, NoiseKind::Door},
    AudioProfile{BarricadeMetal, "barricade.metal", 78, NoiseKind::Door},
    AudioProfile{VehicleEngine, "vehicle.engine", 72, NoiseKind::Vehicle, true, true},
    AudioProfile{VehicleTire, "vehicle.tire", 26, NoiseKind::Vehicle, true, true},
    AudioProfile{GeneratorHum, "generator.hum", ShelterWorld::generator_db, NoiseKind::Generator, true, true},
    AudioProfile{MedicalUse, "foley.medical", 34, NoiseKind::FootstepWalk},
    AudioProfile{Eat, "foley.eat", 30, NoiseKind::FootstepWalk},
    AudioProfile{Drink, "foley.drink", 28, NoiseKind::FootstepWalk},
    AudioProfile{BulletCrack, "bullet.crack", 105, NoiseKind::Gunshot},
    AudioProfile{BulletWhiz, "bullet.whiz", 62, NoiseKind::FootstepWalk}};
constexpr std::array gait_db{28., 42., 58.};
constexpr std::array surface_db{0., 6., -5., -1., 2., 1., 5.};

// Two sources heard together.
double combined_db(double a, double b) { return 10 * std::log10(std::pow(10, a / 10) + std::pow(10, b / 10)); }
} // namespace

std::span<const AudioProfile> audio_catalog() { return catalog; }
const AudioProfile& audio_profile(AudioEventKind kind) { return catalog.at(static_cast<std::size_t>(kind)); }

double surface_offset_db(Surface surface) { return surface_db.at(static_cast<std::size_t>(surface)); }

Surface weathered(Surface surface, double wetness) {
    const bool hard = surface == Surface::Asphalt || surface == Surface::Gravel;
    return hard && wetness >= 0.6 ? Surface::Puddle : surface;
}

AudioEvent audio_event(AudioEventKind kind, Vec2 origin) {
    const auto& p = audio_profile(kind);
    return {kind, origin, p.source_db, {}, p.attention};
}

AudioEvent gear_rustle(Quantity grams, Vec2 origin) {
    auto out = audio_event(GearRustle, origin);
    out.source_db += 0.6 * std::min(static_cast<double>(grams) / 1000, 45.0); // Rig capacity.
    return out;
}

AudioEvent shoe_step(Surface surface, Gait gait, Vec2 origin) {
    auto out = audio_event(Footstep, origin);
    out.surface = surface;
    out.source_db = gait_db.at(static_cast<std::size_t>(gait)) + surface_offset_db(surface);
    if (gait == Gait::Sprint) out.attention = NoiseKind::FootstepSprint;
    return out;
}

AudioEvent footstep(Surface surface, Gait gait, Quantity grams, Vec2 origin) {
    auto out = shoe_step(surface, gait, origin);
    out.source_db = combined_db(out.source_db, gear_rustle(grams, origin).source_db);
    return out;
}

AudioEvent vehicle_engine(VehicleKind kind, double speed, Vec2 origin) {
    auto out = audio_event(VehicleEngine, origin);
    out.source_db = vehicle_noise_db(kind, speed);
    return out;
}

AudioEvent vehicle_tire(Surface surface, double speed, Vec2 origin) {
    auto out = audio_event(VehicleTire, origin);
    out.surface = surface;
    out.source_db = vehicle_noise_db(VehicleKind::Bicycle, speed) + surface_offset_db(surface);
    return out;
}

double occlusion_db(const ShelterSite* source, const ShelterSite* listener) {
    if (source == listener) return 0;
    return (source ? indoor_damping_db(*source) : 0) + (listener ? indoor_damping_db(*listener) : 0);
}

double audible_db(const AudioEvent& event, Vec2 listener, double masking, double occlusion) {
    return propagated_db({event.origin, event.source_db, event.attention}, listener, masking) - occlusion;
}

double audible_radius_m(double source, double masking, double occlusion, double threshold) {
    // Received level never rises with distance, so halving the interval always converges.
    const auto reaches = [&](double metres) {
        return audible_db({{}, {}, source, {}, {}}, {metres, 0}, masking, occlusion) >= threshold;
    };
    if (!reaches(0)) return 0;
    double near = 0, far = 20000;
    for (int i = 0; i < 60; ++i) (reaches((near + far) / 2) ? near : far) = (near + far) / 2;
    return near;
}

Result emit(Simulation& simulation, const AudioEvent& event) {
    if (audio_profile(event.kind).simulated) return {ErrorCode::Conflict};
    return simulation.emit_sound({event.origin, event.source_db, event.attention});
}

AudioCue audio_cue(const AudioEvent& event, Vec2 listener, double masking, double occlusion) {
    const auto& p = audio_profile(event.kind);
    const double received = audible_db(event, listener, masking, occlusion);
    return {p.cue, event.surface, event.origin, received, std::clamp(received / 100, 0.0, 1.0),
            20000 * std::exp2(-occlusion / 7.5), audible_radius_m(event.source_db, masking, occlusion, 0), p.looping};
}

} // namespace survival_core
