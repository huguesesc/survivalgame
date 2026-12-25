#include "survival_core/vehicles.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace survival_core {
namespace {
using enum ErrorCode;
struct Profile {
    CargoCapacity trunk, cab;
    double capacity, top_speed, units_per_metre, rolling_db, db_per_mps;
};

constexpr std::array profiles{
    Profile{{20000,30000,6}, {2000,3000,2}, 0, 12, 0, 26, 1.0},
    Profile{{300000,450000,35}, {10000,15000,8}, 100, 45, 0.003, 42, 0.8},
    Profile{{800000,1200000,60}, {15000,20000,10}, 80, 40, 0.005, 72, 0.7}
};

const Profile& profile(VehicleKind kind) {
    return profiles[static_cast<unsigned>(kind)];
}
} // namespace

double vehicle_noise_db(VehicleKind kind, double speed) {
    return profile(kind).rolling_db + profile(kind).db_per_mps * speed;
}

bool VehicleWorld::valid(EntityId id, const Vehicle& v) {
    return id && v.trunk && v.cab && v.trunk != v.cab &&
        v.kind >= VehicleKind::Bicycle && v.kind <= VehicleKind::CombustionUtility &&
        v.energy >= 0 && v.energy <= profile(v.kind).capacity &&
        std::abs(v.position.x) <= 1e9 && std::abs(v.position.y) <= 1e9 && std::isfinite(v.heading);
}

bool VehicleWorld::cargo_matches(EntityId id, const Vehicle& v) const {
    const auto& p = profile(v.kind);
    return inventory_.container(v.trunk) == p.trunk.container(ContainerKind::VehicleTrunk, id)
        && inventory_.container(v.cab) == p.cab.container(ContainerKind::VehicleCab, id);
}

Result VehicleWorld::add_vehicle(EntityId id, Vehicle v) {
    if (!valid(id, v)) return {InvalidArgument};
    if (vehicles_.contains(id)) return {Conflict};
    const auto& p = profile(v.kind);
    auto candidate = vehicles_;
    candidate.emplace(id, v);
    RegisterCargo cargo{id, v.trunk, v.cab, p.trunk, p.cab};
    if (auto r = inventory_.submit(cargo, inventory_.revision()); !r) return r;
    vehicles_.swap(candidate);
    return {};
}

Result VehicleWorld::refuel(EntityId id, ItemId fuel, std::uint64_t revision) {
    auto it = vehicles_.find(id);
    if (it == vehicles_.end()) return {NotFound};
    auto& v = it->second;
    if (v.kind != VehicleKind::CombustionUtility || !cargo_matches(id, v)) return {Conflict};
    constexpr double portion = 10;
    if (v.energy > profile(v.kind).capacity - portion) return {Capacity};
    if (auto r = inventory_.consume_one(fuel, "fuel", revision); !r) return r;
    v.energy += portion;
    return {};
}

Result VehicleWorld::recharge(EntityId id, ChargeSource source, double seconds) {
    if (!(seconds > 0 && seconds <= 86400) ||
        (source != ChargeSource::Solar && source != ChargeSource::Generator)) return {InvalidArgument};
    auto it = vehicles_.find(id);
    if (it == vehicles_.end()) return {NotFound};
    auto& v = it->second;
    if (v.kind != VehicleKind::QuietEv || !cargo_matches(id, v)) return {Conflict};
    const double rate = source == ChargeSource::Solar ? 0.01 : 0.1;
    const double after = std::min(profile(v.kind).capacity, v.energy + rate * seconds);
    if (after == v.energy) return {Capacity};
    v.energy = after;
    return {};
}

Result VehicleWorld::drive_step(EntityId id, double speed, double heading, Simulation& simulation) {
    auto it = vehicles_.find(id);
    if (it == vehicles_.end()) return {NotFound};
    auto v = it->second;
    const auto& p = profile(v.kind);
    if (!(speed > 0 && speed <= p.top_speed && std::isfinite(heading))) return {InvalidArgument};
    if (!cargo_matches(id, v)) return {Conflict};
    const double grams = static_cast<double>(inventory_.load(v.trunk)->weight_grams)
                       + inventory_.load(v.cab)->weight_grams;
    const double load = grams / (p.trunk.grams + p.cab.grams);
    if (v.kind == VehicleKind::Bicycle && speed > p.top_speed * (1 - 0.35 * load))
        return {Capacity};
    const double distance = speed * Simulation::step_sec;
    const double cost = distance * p.units_per_metre * (1 + 0.001 * speed * speed + 0.5 * load);
    if (v.energy < cost) return {Exhausted};
    if (v.kind != VehicleKind::Bicycle && v.energy - cost == v.energy) return {InvalidArgument};
    v.energy -= cost;
    v.heading = heading;
    v.position.x += std::cos(heading) * distance;
    v.position.y += std::sin(heading) * distance;
    if (v.position == it->second.position || !valid(id, v)) return {InvalidArgument};
    if (auto r = simulation.emit_sound({v.position, vehicle_noise_db(v.kind, speed), NoiseKind::Vehicle}); !r) return r;
    it->second = v;
    return {};
}

} // namespace survival_core
