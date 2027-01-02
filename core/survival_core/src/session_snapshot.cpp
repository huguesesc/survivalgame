#include "survival_core/session_snapshot.hpp"
#include "save_fields.hpp"

#include <algorithm>
#include <cmath>

namespace survival_core {
using namespace fields;

Result Session::advance(EntityId site, bool sleeping) {
    const ShelterSite* shelter = nullptr;
    if (site) {
        const auto it = shelters.sites().find(site);
        if (it == shelters.sites().end()) return {ErrorCode::NotFound};
        shelter = &it->second;
        const auto& actor = simulation.actor();
        if (!actor || std::hypot(actor->position.x - shelter->position.x,
                                 actor->position.y - shelter->position.y) > 5)
            return {ErrorCode::Conflict};
    }
    if (auto r = simulation.can_tick(Simulation::step_sec); !r) return r;
    if (auto r = shelters.tick(simulation); !r) return r;
    // Nothing below can reject the step, so a refused step leaves every world untouched.
    const bool walled = shelter && shelter->kind == ShelterKind::OccupiedBuilding;
    if ((director.active() || tactics.active()) && simulation.actor()) {
        auto actor = *simulation.actor();
        actor.indoors = walled;
        (void)simulation.set_actor(actor);
    }
    tactics.tick(simulation, combat, inventory); // Its shots must reach the director in the same step.
    director.listen(simulation, shelters);
    physiology.tick(simulation, shelter, sleeping);
    loot.tick(simulation, physiology);
    crafting.tick(workshop());
    weapons.tick();
    (void)combat.tick_seconds(Simulation::step_sec);
    if (simulation.actor()) { // Hosts may run without a patient for the actor.
        const auto needs = physiology.status();
        (void)combat.recover(simulation.actor()->id, {Simulation::step_sec / (60 * simulation.clock().day_minutes()),
            needs.hunger != NeedBand::Critical && needs.thirst != NeedBand::Critical,
            needs.temperature != ThermalBand::Cold, sleeping ? 1 : shelter ? 0.5 : 0});
    }
    (void)simulation.tick(Simulation::step_sec);
    director.tick(simulation, combat, physiology, inventory, walled);
    weather.tick(simulation); // Publishes conditions for the next step.
    world_ledger.tick(surroundings()); // Last, so it records the finished step.
    return {};
}

Result Session::tick(EntityId site) { return advance(site, false); }

Result Session::sleep(EntityId site, unsigned game_hours) {
    if (!site || !game_hours || game_hours > 24) return {ErrorCode::InvalidArgument};
    const auto steps = simulation.clock().day_minutes() * game_hours * 2500ULL / Simulation::step_ms;
    if (auto r = simulation.can_tick(static_cast<double>(steps) * Simulation::step_sec); !r) return r;
    for (std::uint64_t i = 0; i < steps; ++i) {
        const auto& agents = simulation.agents();
        if (std::any_of(agents.begin(), agents.end(), [](const auto& entry) {
                return entry.second.state >= InfectedState::Alert;
            }) || tactics.threatened()) return {ErrorCode::Conflict}; // Wake with elapsed steps intact.
        if (auto r = advance(site, true); !r) return r;
    }
    return {};
}

std::string SessionSnapshot::save(const Session& s, std::uint64_t generation) {
    Object payload{{"generation",generation}, {"inventory_revision",s.inventory.revision()},
        {"inventory",json::parse(InventorySave::save(s.inventory))},
        {"simulation",json::parse(SimulationSave::save(s.simulation))},
        {"combat",json::parse(CombatSave::save(s.combat, s.inventory))},
        {"vehicles",json::parse(VehicleSave::save(s.vehicles))},
        {"shelters",json::parse(ShelterSave::save(s.shelters))},
        {"physiology",json::parse(PhysiologySave::save(s.physiology))},
        {"weather",json::parse(WeatherSave::save(s.weather))},
        {"loot",json::parse(LootSave::save(s.loot))},
        {"crafting",json::parse(CraftingSave::save(s.crafting))},
        {"director",json::parse(DirectorSave::save(s.director))},
        {"weapons",json::parse(WeaponSave::save(s.weapons))},
        {"tactics",json::parse(TacticsSave::save(s.tactics, s.simulation))},
        {"world_ledger",json::parse(LedgerSave::save(s.world_ledger))}};
    const auto sum = fnv1a(json::serialize(payload));
    return json::serialize(Object{{"schema_version",4}, {"checksum",sum}, {"payload",std::move(payload)}});
}

Result SessionSnapshot::load(std::string_view bytes, std::unique_ptr<Session>& destination) {
    try {
        const auto root = json::parse(bytes);
        const auto version = root.at("schema_version").uint();
        if (version < 1 || version > 4) return {ErrorCode::UnsupportedVersion};
        const auto& p = root.at("payload");
        check(root.as<Object>().size() == 3 && p.as<Object>().size() == (version == 1 ? 8u : version == 2 ? 12u : version == 3 ? 14u : 15u));
        check(root.at("checksum").uint() == fnv1a(json::serialize(p)));
        auto s = std::make_unique<Session>();
        s->generation = p.at("generation").uint();
        auto document = [&](const char* key) { return json::serialize(p.at(key)); };
        check(bool(InventorySave::load(document("inventory"), s->inventory)));
        check(s->inventory.revision() == p.at("inventory_revision").uint());
        check(bool(SimulationSave::load(document("simulation"), s->simulation)));
        check(bool(CombatSave::load(document("combat"), s->combat, s->inventory)));
        check(bool(VehicleSave::load(document("vehicles"), s->vehicles)));
        check(bool(ShelterSave::load(document("shelters"), s->shelters)));
        check(bool(PhysiologySave::load(document("physiology"), s->physiology)));
        if (version >= 2) {
            check(bool(WeatherSave::load(document("weather"), s->weather, s->simulation)));
            check(bool(LootSave::load(document("loot"), s->loot)));
            check(bool(CraftingSave::load(document("crafting"), s->crafting)));
            check(bool(DirectorSave::load(document("director"), s->director, s->simulation, s->combat)));
        }
        if (version >= 3) {
            check(bool(WeaponSave::load(document("weapons"), s->weapons)));
            check(bool(TacticsSave::load(document("tactics"), s->tactics, s->simulation, s->combat)));
        }
        if (version == 4) check(bool(LedgerSave::load(document("world_ledger"), s->world_ledger, s->surroundings())));
        destination = std::move(s);
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
