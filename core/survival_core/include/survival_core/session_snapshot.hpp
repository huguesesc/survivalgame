#pragma once

#include "ai_director.hpp"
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
    std::uint64_t generation{};

    CraftContext workshop() { return {simulation, shelters, combat, physiology}; }

    Result tick(EntityId site = {});
    Result sleep(EntityId site, unsigned game_hours);

private:
    Result advance(EntityId site, bool sleeping);
};

// Writes schema 2. Reads schema 1, which predates weather, loot, crafting and the director.
struct SessionSnapshot {
    static std::string save(const Session& session, std::uint64_t generation);
    static std::string save(const Session& session) { return save(session, session.generation); }
    static Result load(std::string_view bytes, std::unique_ptr<Session>& destination);
};

} // namespace survival_core
