#include "survival_core/session_snapshot.hpp"
#include "save_fields.hpp"

#include <algorithm>
#include <cmath>

namespace survival_core {
namespace {
using namespace fields;

// FNV-1a over canonical JSON. Detects accidental corruption only.
std::uint64_t checksum(std::string_view bytes) {
    std::uint64_t value = 14695981039346656037ULL;
    for (unsigned char c : bytes) value = (value ^ c) * 1099511628211ULL;
    return value;
}
} // namespace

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
    physiology.tick(simulation, shelter, sleeping);
    if (auto r = combat.tick_seconds(Simulation::step_sec); !r) return r;
    return simulation.tick(Simulation::step_sec);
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
            })) return {ErrorCode::Conflict}; // Wake with elapsed steps intact.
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
        {"physiology",json::parse(PhysiologySave::save(s.physiology))}};
    const auto sum = checksum(json::serialize(payload));
    return json::serialize(Object{{"schema_version",1}, {"checksum",sum}, {"payload",std::move(payload)}});
}

Result SessionSnapshot::load(std::string_view bytes, std::unique_ptr<Session>& destination) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        const auto& p = root.at("payload");
        check(root.as<Object>().size() == 3 && p.as<Object>().size() == 8);
        check(root.at("checksum").uint() == checksum(json::serialize(p)));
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
        destination = std::move(s);
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
