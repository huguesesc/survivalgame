#pragma once

#include "ai_tactics.hpp"
#include "crafting.hpp"
#include "loot.hpp"
#include "vehicles.hpp"
#include "weather.hpp"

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
    // Idle until the host starts or fills them. Schema 1 saves restore them idle.
    WeatherWorld weather;
    LootWorld loot{inventory};
    CraftingWorld crafting{inventory};
    DirectorWorld director;
    // Schema 1 and 2 saves restore weapons clean and tactics idle.
    WeaponWorld weapons{inventory};
    TacticsWorld tactics;
    std::uint64_t generation{};

    CraftContext workshop() { return {simulation, shelters, combat, physiology, weapons}; }

    Result tick(EntityId site = {});
    Result sleep(EntityId site, unsigned game_hours);

private:
    Result advance(EntityId site, bool sleeping);
};

// Writes schema 3. Reads schema 2, which predates weapons and tactics, and schema 1, which also
// predates weather, loot, crafting and the director.
struct SessionSnapshot {
    static std::string save(const Session& session, std::uint64_t generation);
    static std::string save(const Session& session) { return save(session, session.generation); }
    static Result load(std::string_view bytes, std::unique_ptr<Session>& destination);
};

} // namespace survival_core
