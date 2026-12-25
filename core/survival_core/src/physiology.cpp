#include "survival_core/physiology.hpp"

#include <algorithm>

namespace survival_core {
namespace {
double unit(double v) { return std::clamp(v, 0.0, 1.0); }
NeedBand band(double v) {
    return v < 0.4 ? NeedBand::Comfortable : v < 0.8 ? NeedBand::Elevated : NeedBand::Critical;
}
} // namespace

SurvivalStatus PhysiologyWorld::status() const {
    const auto& v = vitals_;
    return {band(v.hunger), band(v.thirst), band(v.fatigue), band(v.wetness),
            v.body_c < 36 ? ThermalBand::Cold : v.body_c > 38 ? ThermalBand::Hot : ThermalBand::Normal};
}

Result PhysiologyWorld::wear(double insulation, double condition) {
    if (!(insulation >= 0 && insulation <= 1 && condition >= 0 && condition <= 1))
        return {ErrorCode::InvalidArgument};
    vitals_.insulation = insulation;
    vitals_.condition = condition;
    return {};
}

Result PhysiologyWorld::damage_clothing(double amount) {
    if (!(amount > 0 && amount <= 1)) return {ErrorCode::InvalidArgument};
    vitals_.condition = unit(vitals_.condition - amount);
    return {};
}

Result PhysiologyWorld::mend_clothing(double amount) {
    if (!(amount > 0 && amount <= 1)) return {ErrorCode::InvalidArgument};
    if (vitals_.condition == 1) return {ErrorCode::Conflict};
    vitals_.condition = unit(vitals_.condition + amount);
    return {};
}

ThermalLoad PhysiologyWorld::thermal(const Simulation& simulation, const ShelterSite* shelter) const {
    const auto& v = vitals_;
    const auto climate = simulation.climate();
    const double exposure = shelter ? 1 - shelter->rain_protection : 1;
    const double warmth = 14 * v.insulation * v.condition * (1 - 0.7 * v.wetness);
    const double felt = climate.ambient_c + (shelter ? shelter->warmth_c : 0) + warmth
                        - climate.wind_mps * exposure * 0.5 - 8 * v.wetness;
    return {felt, unit((16 - felt) / 20), unit((36.5 - v.body_c) / 3)};
}

Result PhysiologyWorld::consume(ItemId id, std::uint64_t revision) {
    const auto* item = inventory_.find_item(id);
    if (!item) return {ErrorCode::NotFound};
    const bool drink = item->definition == "water";
    if (!drink && (item->definition != "cooked_food" || item->spoilage >= 1))
        return {ErrorCode::InvalidArgument};
    auto& need = drink ? vitals_.thirst : vitals_.hunger;
    if (!need) return {ErrorCode::Conflict};
    if (auto r = inventory_.consume_one(id, drink ? "water" : "cooked_food", revision); !r) return r;
    need = unit(need - (drink ? 0.5 : 0.4));
    return {};
}

void PhysiologyWorld::tick(const Simulation& simulation, const ShelterSite* shelter, bool sleeping) {
    auto& v = vitals_;
    const double days = Simulation::step_sec / (60 * simulation.clock().day_minutes());
    const auto climate = simulation.climate();
    const double exposure = shelter ? 1 - shelter->rain_protection : 1;
    const double rain = climate.rain * exposure;
    v.wetness = unit(v.wetness + days * (24 * rain - 6 * climate.drying * (1 - rain)));
    v.condition = unit(v.condition - days * (0.01 + 0.03 * v.wetness));
    const double felt = thermal(simulation, shelter).felt_c;
    const double target = std::clamp(37 + (std::min(0.0, felt - 16) +
                                           std::max(0.0, felt - 26)) * 0.2, 30.0, 43.0);
    v.body_c += (target - v.body_c) * (days * 24);
    v.hunger = unit(v.hunger + days);
    v.thirst = unit(v.thirst + days * (v.body_c > 38 ? 2 : 1.5));
    v.fatigue = unit(v.fatigue + days * (sleeping ? -3 : 1.5));
}

} // namespace survival_core
