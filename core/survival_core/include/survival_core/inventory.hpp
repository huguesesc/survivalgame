#pragma once

#include "authority.hpp"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace survival_core {

using Quantity = std::uint64_t;
struct ItemDefinition {
    Quantity weight_grams, volume_ml;
    bool stackable{false};
    Quantity max_stack{1};
    bool operator==(const ItemDefinition&) const = default;
};

struct ItemInstance {
    std::string definition;
    ContainerId location;
    Quantity count{1};
    std::optional<ContainerId> container_id{};
    double spoilage{}; // 0..1 for raw_food and cooked_food
    double condition{1}; // 0 broken to 1 sound. Only unstackable items wear.
    bool perishable() const { return definition == "raw_food" || definition == "cooked_food"; }
    bool operator==(const ItemInstance&) const = default;
};

enum class ContainerKind { PlayerRig, Backpack, Pouch, WorldContainer, VehicleTrunk, VehicleCab };
struct Container {
    ContainerKind kind;
    Quantity max_weight_grams, max_volume_ml, max_slots;
    EntityId vehicle{}; // Unassigned for legacy trunks.
    bool operator==(const Container&) const = default;
};

struct PhysicalInventory {
    std::map<std::string, ItemDefinition> definitions;
    std::map<ContainerId, Container> containers;
    std::map<ItemId, ItemInstance> items;
    // Only assigned slots are stored. References never own or duplicate items.
    std::map<std::pair<ContainerId, unsigned>, ItemId> quick_slots;
    bool operator==(const PhysicalInventory&) const = default;
};

struct Load {
    Quantity weight_grams{}, volume_ml{}, slots{};
    double movement_multiplier(Quantity comfortable_grams) const;
    bool operator==(const Load&) const = default;
};

struct InventoryViewSnapshot {
    PhysicalInventory physical;
    std::map<ContainerId, Load> loads;
    std::uint64_t revision;
    const unsigned tablet_power_pct;
};

struct Transfer { ItemId item; ContainerId from, to; };
struct Split { ItemId item; Quantity count; };
struct Merge { ItemId source, target; };
struct Equip { ContainerId rig; unsigned slot; ItemId item; };
struct Unequip { ContainerId rig; unsigned slot; };
struct Drop { ItemId item; ContainerId from, world; };
struct ConsumeOne { ItemId item; };
struct CargoCapacity {
    Quantity grams, ml, slots;
    Container container(ContainerKind kind, EntityId owner) const { return {kind, grams, ml, slots, owner}; }
};
struct RegisterCargo {
    EntityId vehicle;
    ContainerId trunk, cab;
    CargoCapacity trunk_capacity, cab_capacity;
};
// Trusted output of loot and crafting rules. Everything applies or nothing does.
struct Exchange {
    struct Take { ItemId item; Quantity count; };
    struct Wear { ItemId item; double delta; }; // Clamped to 0..1.
    struct Give { std::string definition; Quantity count; double condition{1}; };
    ContainerId to; // Receives every Give.
    std::vector<Take> take{};
    std::vector<Wear> wear{};
    std::vector<Give> give{};
};
using InventoryCommand = std::variant<Transfer, Split, Merge, Equip, Unequip, Drop,
                                      ConsumeOne, RegisterCargo, Exchange>;
using InventoryTransaction = Transaction<InventoryCommand>;

class InventoryWorld {
public:
    // Trusted bootstrap. Replaces destination only on success.
    static Result create(PhysicalInventory initial, InventoryWorld& destination);
    InventoryViewSnapshot view(unsigned tablet_power_pct) const;
    const auto& ledger() const { return ledger_; }
    std::uint64_t revision() const { return revision_; }
    ItemId next_item_id() const { return next_; }

    const PhysicalInventory& physical() const { return state_; }

    // Authority queries avoid copying a UI snapshot for each simulation step.
    std::size_t vehicle_count() const;
    std::optional<Container> container(ContainerId id) const;
    std::optional<Load> load(ContainerId id) const;
    const ItemInstance* find_item(ItemId id) const {
        auto it = state_.items.find(id);
        return it == state_.items.end() ? nullptr : &it->second;
    }
    Result consume_one(ItemId item, std::string_view required_definition,
                       std::uint64_t expected_revision);
    Result submit(InventoryCommand command, std::uint64_t expected_revision);
    Result transfer_item(ItemId item, ContainerId from, ContainerId to);
    Result split_stack(ItemId item, Quantity count);
    Result merge_stack(ItemId source, ItemId target);
    Result equip_quick_slot(ContainerId rig, unsigned slot, ItemId item);
    Result unequip_quick_slot(ContainerId rig, unsigned slot);
    Result drop_to_world(ItemId item, ContainerId from, ContainerId world);

private:
    friend struct InventorySave;
    friend class ShelterWorld;
    PhysicalInventory state_;
    std::map<ContainerId, Load> loads_;
    ItemId next_{1}; // Zero indicates exhaustion.
    std::uint64_t revision_{};
    std::vector<InventoryTransaction> ledger_;
};

struct InventorySave {
    static std::string save(const InventoryWorld& world);
    static Result load(std::string_view bytes, InventoryWorld& destination);
};

} // namespace survival_core
