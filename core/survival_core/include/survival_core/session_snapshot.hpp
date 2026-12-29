#pragma once

#include "ai_tactics.hpp"
#include "crafting.hpp"
#include "loot.hpp"
#include "vehicles.hpp"
#include "weather.hpp"
#include "world_ledger.hpp"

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
    // Saves before schema 4 restore the ledger idle.
    WorldLedger world_ledger;
    std::uint64_t generation{};

    CraftContext workshop() { return {simulation, shelters, combat, physiology, weapons}; }
    LedgerContext surroundings() { return {simulation, inventory, loot, shelters, vehicles, combat}; }

    Result tick(EntityId site = {});
    Result sleep(EntityId site, unsigned game_hours);

private:
    Result advance(EntityId site, bool sleeping);
};

// Writes schema 4. Reads schema 3, which predates the world ledger, schema 2, which also predates
// weapons and tactics, and schema 1, which also predates weather, loot, crafting and the director.
struct SessionSnapshot {
    static std::string save(const Session& session, std::uint64_t generation);
    static std::string save(const Session& session) { return save(session, session.generation); }
    static Result load(std::string_view bytes, std::unique_ptr<Session>& destination);
};

} // namespace survival_core
