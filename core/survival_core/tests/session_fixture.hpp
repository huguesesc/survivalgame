#pragma once

#include "check.hpp"
#include "survival_core/session_snapshot.hpp"

namespace survival_core {

inline void populate(Session& s) {
    PhysicalInventory inv;
    inv.containers[{1}] = {ContainerKind::WorldContainer, 10000, 10000, 20};
    inv.containers[{2}] = {ContainerKind::PlayerRig, 10000, 10000, 20};
    inv.containers[{3}] = {ContainerKind::WorldContainer, 10000, 10000, 20};
    for (auto key : {"plank", "fuel", "water", "cooked_food", "raw_food"})
        inv.definitions[key] = {100, 100, true, 10};
    inv.items[{1}] = {"plank", {1}, 4};
    inv.items[{2}] = {"fuel", {1}, 2};
    inv.items[{3}] = {"water", {2}, 2};
    inv.items[{4}] = {"cooked_food", {1}, 2};
    inv.items[{5}] = {"raw_food", {1}};
    inv.items[{6}] = {"cooked_food", {2}};
    CHECK(InventoryWorld::create(std::move(inv), s.inventory));
    CHECK(s.simulation.set_actor({{1}, {}}));
    ShelterSite site{ShelterKind::OccupiedBuilding, {1}, {}, 12, 1, 2, {500, 2, 0, true, true}};
    site.openings[{1}] = {Opening::Door};
    site.openings[{2}] = {Opening::Window};
    CHECK(s.shelters.add_site({1}, site));
}

inline void steps(Session& s, unsigned count, EntityId site = {}) {
    for (unsigned i = 0; i < count; ++i) CHECK(s.tick(site));
}

} // namespace survival_core
