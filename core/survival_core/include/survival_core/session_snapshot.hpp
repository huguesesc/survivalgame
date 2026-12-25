#pragma once

#include "combat.hpp"
#include "physiology.hpp"
#include "vehicles.hpp"

#include <memory>

namespace survival_core {

// Restore by replacing one owning pointer so the inventory bindings never move.
struct Session {
    InventoryWorld inventory;
    Simulation simulation;
    CombatWorld combat;
    VehicleWorld vehicles{inventory};
    ShelterWorld shelters{inventory};
    PhysiologyWorld physiology{inventory};
    std::uint64_t generation{};

    Result tick(EntityId site = {});
    Result sleep(EntityId site, unsigned game_hours);

private:
    Result advance(EntityId site, bool sleeping);
};

struct SessionSnapshot {
    static std::string save(const Session& session, std::uint64_t generation);
    static std::string save(const Session& session) { return save(session, session.generation); }
    static Result load(std::string_view bytes, std::unique_ptr<Session>& destination);
};

} // namespace survival_core
