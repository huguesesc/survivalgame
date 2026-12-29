#include "survival_core/combat.hpp"

#include <algorithm>
#include <cmath>

namespace survival_core {
namespace {
using enum ErrorCode;
constexpr std::array resistance{18., 75., 100., 42., 5.};
constexpr double fracture_trauma = 35, sprain_trauma = 15; // In one hit. CombatSave checks the same limits.
constexpr std::array fragility{1., 1.25, 4., 2., 3., 0.5};

bool valid(Projectile p) {
    return p.velocity > 0 && p.velocity <= 10000 && p.damage > 0 && p.damage <= 10000
        && p.energy() > 0;
}

bool valid(BodyZone zone) {
    return zone >= BodyZone::Head && zone <= BodyZone::RightLeg;
}

bool valid(Material material, double thickness) {
    return material >= Material::Wood && material <= Material::Glass
        && thickness > 0 && thickness <= 10000;
}

Projectile travel(Projectile shot, double distance) {
    const double factor = std::exp(-distance / 500);
    return {shot.velocity * factor, shot.damage * factor * factor};
}
} // namespace

Result penetrate(Projectile shot, double distance, Material material, double thickness, Impact& out) {
    if (!valid(shot) || !valid(material, thickness) || !(distance >= 0 && distance <= 1e9))
        return {InvalidArgument};
    out = {travel(shot, distance), {}};
    const double energy = out.incident.energy();
    const double cost = thickness * resistance[static_cast<unsigned>(material)];
    if (energy > cost) {
        const double fraction = (energy - cost) / energy;
        out.residual = {out.incident.velocity * std::sqrt(fraction), out.incident.damage * fraction};
    }
    return {};
}

ComponentState Destructible::state() const {
    if (health == 0) return ComponentState::Breached;
    return health == 100 ? ComponentState::Intact : ComponentState::Damaged;
}

Result CombatWorld::add_component(EntityId id, ComponentKind kind, Material material, double thickness) {
    if (!id || kind < ComponentKind::Door || kind > ComponentKind::VehicleEngine ||
        !valid(material, thickness)) return {InvalidArgument};
    if (!components_.emplace(id, Destructible{kind, material, thickness}).second) return {Conflict};
    return {};
}

Result CombatWorld::strike(EntityId id, Projectile shot, double distance, Impact& out) {
    auto it = components_.find(id);
    if (it == components_.end()) return {NotFound};
    auto& part = it->second;
    if (auto r = penetrate(shot, distance, part.material, part.thickness, out); !r) return r;
    if (part.state() == ComponentState::Breached) {
        out.residual = out.incident;
    } else {
        const double deposited = out.incident.damage - out.residual.damage;
        part.health = std::max(0., part.health - deposited * fragility[static_cast<unsigned>(part.kind)]);
    }
    return {};
}

Result CombatWorld::add_patient(EntityId id) {
    if (!id) return {InvalidArgument};
    if (!patients_.try_emplace(id).second) return {Conflict};
    return {};
}

Result CombatWorld::remove_patient(EntityId id) {
    return patients_.erase(id) ? Result{} : Result{NotFound};
}

bool downed(const MedicalState& state) {
    const auto trauma = [&](BodyZone zone) { return state.zones[static_cast<unsigned>(zone)].trauma; };
    return trauma(BodyZone::Head) >= 80 || trauma(BodyZone::Torso) >= 100 ||
           state.blood_volume == 0 || state.shock == 100;
}

Result CombatWorld::repair(EntityId id, double amount) {
    if (!(amount > 0 && amount <= 100)) return {InvalidArgument};
    auto it = components_.find(id);
    if (it == components_.end()) return {NotFound};
    if (it->second.health == 100) return {Conflict};
    it->second.health = std::min(100., it->second.health + amount);
    return {};
}

Result CombatWorld::wound(EntityId id, BodyZone zone, Projectile incident, WoundSource source) {
    if (!valid(zone) || !valid(incident) || source < WoundSource::Round || source > WoundSource::Blunt) return {InvalidArgument};
    auto it = patients_.find(id);
    if (it == patients_.end()) return {NotFound};
    auto& patient = it->second;
    auto& w = patient.zones[static_cast<unsigned>(zone)];
    const double trauma = incident.damage * (zone == BodyZone::Head ? 2 : 1);
    w.trauma = std::min(100., w.trauma + trauma);
    if (source != WoundSource::Blunt) {
        w.bleeding_per_second = std::min(10., w.bleeding_per_second + trauma / 100);
        if (rules_.infection) w.dirt = std::max(w.dirt, source == WoundSource::Claw ? 0.8 : 0.3);
    }
    const bool sprain = rules_.recovery != RecoveryPolicy::None && zone >= BodyZone::LeftArm &&
                        trauma >= sprain_trauma && !w.fractured;
    if (trauma >= fracture_trauma || sprain) {
        w.fractured = trauma >= fracture_trauma;
        w.sprained = !w.fractured;
        w.splinted = false;
        w.knit = 0;
    }
    patient.shock = std::min(100., patient.shock + trauma / 4);
    return {};
}

Result CombatWorld::tick_seconds(double seconds) {
    if (!(seconds >= 0 && seconds <= 86400)) return {InvalidArgument};
    for (auto& [id, patient] : patients_) {
        double rate = 0;
        for (const auto& w : patient.zones) rate += w.bleeding_per_second;
        const double lost = std::min(patient.blood_volume, rate * seconds);
        patient.blood_volume -= lost;
        patient.shock = std::min(100., patient.shock + lost);
    }
    return {};
}

double worst_infection(const MedicalState& state) {
    return std::ranges::max(state.zones, {}, &Wound::infection).infection;
}

Result CombatWorld::set_medical_rules(MedicalRules rules) {
    if (rules.recovery < RecoveryPolicy::None || rules.recovery > RecoveryPolicy::SlowPassive) return {InvalidArgument};
    rules_ = rules;
    return {};
}

// Rates are per game day and are experiments (R).
Result CombatWorld::recover(EntityId id, const Convalescence& step) {
    if (!(step.game_days >= 0 && step.game_days <= 1 && step.rest >= 0 && step.rest <= 1)) return {InvalidArgument};
    const auto it = patients_.find(id);
    if (it == patients_.end()) return {NotFound};
    auto& p = it->second;
    if (rules_ == MedicalRules{} || downed(p)) return {}; // Nobody gets up by waiting.
    const double days = step.game_days;
    const bool sound = step.nourished && step.warm;

    if (rules_.infection) {
        const double defence = (sound ? 0.2 : 0) + (p.antibiotic_days > 0 ? 1 : 0);
        for (auto& w : p.zones) {
            const bool open = w.bleeding_per_second > 0;
            w.infection = std::clamp(w.infection + days * (w.dirt * (open ? 1.2 : 0.6) - defence), 0., 1.);
            if (!open && sound) w.dirt = std::max(0., w.dirt - 0.15 * days);
        }
        p.antibiotic_days = std::max(0., p.antibiotic_days - days);
    }
    const double infection = rules_.infection ? worst_infection(p) : 0;
    if (infection >= septic_at) p.shock = std::min(100., p.shock + 80 * infection * days);
    if (rules_.recovery == RecoveryPolicy::None) return {};

    if (std::ranges::all_of(p.zones, [](const Wound& w) { return w.bleeding_per_second == 0; })) {
        if (step.nourished) p.blood_volume = std::min(100., p.blood_volume + 15 * days);
        if (infection < septic_at) p.shock = std::max(0., p.shock - 40 * days);
    }
    const double pace = days * (rules_.recovery == RecoveryPolicy::SlowPassive ? 1. / 6 : sound ? step.rest : 0);
    for (auto& w : p.zones) {
        if (w.trauma == 0 || w.bleeding_per_second > 0 || w.infection > 0) continue; // Treat it first.
        if (w.fractured || w.sprained) {
            w.knit += pace * (w.splinted ? 0.5 : 0.125) * (w.sprained ? 3 : 1);
            if (w.knit >= 1) {
                w.fractured = w.sprained = w.splinted = false;
                w.knit = 0;
            }
        }
        // A bone that has not mended keeps the zone hurt.
        const double least = w.fractured ? fracture_trauma : w.sprained ? sprain_trauma : 0;
        w.trauma = std::max(least, w.trauma - 30 * pace);
        if (w.trauma == 0) w = {};
    }
    return {};
}

Result CombatWorld::treat(Treat c, InventoryWorld& inventory) {
    if (!valid(c.zone)) return {InvalidArgument};
    auto it = patients_.find(c.patient);
    if (it == patients_.end()) return {NotFound};
    auto candidate = it->second;
    auto& w = candidate.zones[static_cast<unsigned>(c.zone)];
    std::string_view required;
    switch (c.treatment) {
    case Treatment::Bandage:
        if (w.bleeding_per_second == 0) return {Conflict};
        required = "bandage";
        w.bleeding_per_second -= 0.3;
        if (w.bleeding_per_second < 1e-12) w.bleeding_per_second = 0;
        break;
    case Treatment::Tourniquet:
        if (c.zone < BodyZone::LeftArm || w.bleeding_per_second == 0) return {Conflict};
        required = "tourniquet";
        w.bleeding_per_second = 0;
        break;
    case Treatment::Splint:
        if (c.zone < BodyZone::LeftArm || !(w.fractured || w.sprained) || w.splinted) return {Conflict};
        required = "splint";
        w.splinted = true;
        break;
    case Treatment::Saline:
        if (candidate.blood_volume == 100) return {Conflict};
        required = "saline";
        candidate.blood_volume = std::min(100., candidate.blood_volume + 20);
        break;
    case Treatment::Painkiller:
        if (candidate.shock == 0) return {Conflict};
        required = "painkiller";
        candidate.shock = std::max(0., candidate.shock - 15);
        break;
    case Treatment::Antiseptic:
        if (w.dirt == 0) return {Conflict};
        required = "antiseptic";
        w.dirt = 0;
        break;
    case Treatment::Antibiotics:
        if (candidate.antibiotic_days > 0 || worst_infection(candidate) == 0) return {Conflict};
        required = "antibiotics";
        candidate.antibiotic_days = 2;
        break;
    default: return {InvalidArgument};
    }
    if (auto r = inventory.consume_one(c.item, required, c.inventory_revision); !r) return r;
    it->second = candidate; // No fallible work after inventory publication.
    return {};
}

} // namespace survival_core
