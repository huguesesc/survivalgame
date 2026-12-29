#include "survival_core/inventory.hpp"
#include "utf8.hpp"

#include <algorithm>
#include <set>

namespace survival_core {
namespace {

using enum ErrorCode;
using Loads = std::map<ContainerId, Load>;

// Bound before multiplying or adding, including when a parent is already full.
bool add(Quantity& used, Quantity unit, Quantity n, Quantity limit) {
    if (unit && n > (limit - used) / unit) return false;
    used += unit * n;
    return true;
}

bool accumulate(Load& load, const Container& c, Quantity grams, Quantity ml, Quantity n) {
    return add(load.weight_grams, grams, n, c.max_weight_grams)
        && add(load.volume_ml, ml, n, c.max_volume_ml);
}

struct Node {
    ContainerId parent{}, root{};
    std::vector<ContainerId> children;
};

// Work only on private candidates. Compute roots iteratively so deep saves do
// not consume the call stack. Reverse traversal then bills each subtree once.
Result validate(PhysicalInventory& state, Loads& loads, bool clear_displaced) {
    for (const auto& [name, def] : state.definitions) {
        if (name.empty() || !valid_utf8(name) || !def.max_stack || (!def.stackable && def.max_stack != 1))
            return {InvalidArgument};
    }
    std::map<ContainerId, Node> nodes;
    std::set<EntityId> trunks, cabs;
    for (const auto& [id, c] : state.containers) {
        if (!id || c.kind < ContainerKind::PlayerRig || c.kind > ContainerKind::VehicleCab)
            return {InvalidArgument};
        if (c.kind == ContainerKind::VehicleCab) {
            if (!c.vehicle || !cabs.insert(c.vehicle).second) return {InvalidArgument};
        } else if (c.vehicle && (c.kind != ContainerKind::VehicleTrunk ||
                                 !trunks.insert(c.vehicle).second)) return {InvalidArgument};
        nodes.try_emplace(id);
        loads.try_emplace(id);
    }
    if (trunks != cabs) return {InvalidArgument};
    for (const auto& [id, item] : state.items) {
        if (!id || !nodes.contains(item.location) || !state.definitions.contains(item.definition))
            return {InvalidArgument};
        const auto& def = state.definitions.at(item.definition);
        if (!(item.spoilage >= 0 && item.spoilage <= 1) || (item.spoilage && !item.perishable()))
            return {InvalidArgument};
        if (!(item.condition >= 0 && item.condition <= 1) || (item.condition != 1 && def.stackable))
            return {InvalidArgument};
        if (!item.count || item.count > def.max_stack) return {InvalidStack};
        if (item.container_id) {
            auto child = *item.container_id;
            if (def.stackable || !nodes.contains(child) || nodes.at(child).parent)
                return {InvalidArgument};
            nodes.at(child).parent = item.location;
            nodes.at(item.location).children.push_back(child);
        }
        auto& load = loads.at(item.location);
        const auto& c = state.containers.at(item.location);
        if (++load.slots > c.max_slots ||
            !accumulate(load, c, def.weight_grams, def.volume_ml, item.count))
            return {Capacity};
    }
    std::vector<ContainerId> order;
    for (auto& [id, node] : nodes) {
        const auto kind = state.containers.at(id).kind;
        const bool portable = kind == ContainerKind::Backpack || kind == ContainerKind::Pouch;
        if (portable != bool(node.parent)) return {InvalidArgument};
        if (!node.parent) {
            node.root = id;
            order.push_back(id);
        }
    }
    for (std::size_t i = 0; i < order.size(); ++i) {
        const auto& node = nodes.at(order[i]);
        for (auto child : node.children) {
            nodes.at(child).root = node.root;
            order.push_back(child);
        }
    }
    if (order.size() != nodes.size()) return {Cycle};
    for (auto it = order.rbegin(); it != order.rend(); ++it) {
        if (auto parent = nodes.at(*it).parent) {
            const auto& sub = loads.at(*it);
            if (!accumulate(loads.at(parent), state.containers.at(parent),
                            sub.weight_grams, sub.volume_ml, 1)) return {Capacity};
        }
    }
    std::set<ItemId> assigned;
    for (auto it = state.quick_slots.begin(); it != state.quick_slots.end();) {
        auto [rig, slot] = it->first;
        auto item = state.items.find(it->second);
        if (item == state.items.end() || nodes.at(item->second.location).root != rig) {
            if (!clear_displaced) return {InvalidSlot};
            it = state.quick_slots.erase(it);
            continue;
        }
        if (slot < 1 || slot > 4 || state.containers.at(rig).kind != ContainerKind::PlayerRig
            || !assigned.insert(it->second).second) return {InvalidSlot};
        ++it;
    }
    return {};
}

struct Apply {
    PhysicalInventory& state;
    ItemId& next;

    Result operator()(Transfer t) const {
        auto it = state.items.find(t.item);
        if (it == state.items.end() || !state.containers.contains(t.to)) return {NotFound};
        if (it->second.location != t.from || t.from == t.to) return {Conflict};
        it->second.location = t.to;
        return {};
    }
    Result operator()(Drop d) const {
        auto it = state.containers.find(d.world);
        if (it == state.containers.end() || it->second.kind != ContainerKind::WorldContainer)
            return {InvalidArgument};
        return (*this)(Transfer{d.item, d.from, d.world});
    }
    Result operator()(Split s) const {
        auto it = state.items.find(s.item);
        if (it == state.items.end()) return {NotFound};
        auto& item = it->second;
        if (!s.count || s.count >= item.count) return {InvalidStack};
        if (!next) return {Exhausted};
        state.items.emplace(next, item).first->second.count = s.count;
        item.count -= s.count;
        ++next.value;
        return {};
    }
    Result operator()(Merge m) const {
        auto src = state.items.find(m.source), dst = state.items.find(m.target);
        if (src == state.items.end() || dst == state.items.end()) return {NotFound};
        const auto& a = src->second;
        auto& b = dst->second;
        if (src == dst || a.definition != b.definition ||
            a.count > state.definitions.at(b.definition).max_stack - b.count)
            return {InvalidStack};
        b.count += a.count;
        b.spoilage = std::max(a.spoilage, b.spoilage);
        state.items.erase(src);
        return {};
    }
    Result operator()(ConsumeOne c) const {
        auto it = state.items.find(c.item);
        if (it == state.items.end()) return {NotFound};
        if (it->second.container_id) return {InvalidArgument};
        if (--it->second.count == 0) state.items.erase(it);
        return {};
    }
    Result operator()(RegisterCargo c) const {
        if (!c.vehicle || !c.trunk || !c.cab) return {InvalidArgument};
        auto trunk = c.trunk_capacity.container(ContainerKind::VehicleTrunk, c.vehicle);
        auto cab = c.cab_capacity.container(ContainerKind::VehicleCab, c.vehicle);
        if (!state.containers.emplace(c.trunk, trunk).second ||
            !state.containers.emplace(c.cab, cab).second)
            return {Conflict};
        return {};
    }
    Result operator()(const Exchange& e) const {
        if (!state.containers.contains(e.to)) return {NotFound};
        for (const auto& t : e.take) {
            auto it = state.items.find(t.item);
            if (it == state.items.end()) return {NotFound};
            if (it->second.container_id) return {InvalidArgument};
            if (!t.count || t.count > it->second.count) return {InvalidStack};
            if ((it->second.count -= t.count) == 0) state.items.erase(it);
        }
        for (const auto& w : e.wear) {
            auto it = state.items.find(w.item);
            if (it == state.items.end()) return {NotFound};
            if (!(w.delta >= -1 && w.delta <= 1)) return {InvalidArgument};
            it->second.condition = std::clamp(it->second.condition + w.delta, 0., 1.);
        }
        for (const auto& g : e.give) if (auto r = give(e.to, g); !r) return r;
        return {};
    }
    Result give(ContainerId to, const Exchange::Give& g) const {
        const auto def = state.definitions.find(g.definition);
        if (def == state.definitions.end()) return {NotFound};
        if (!g.count || g.count > 10000 || !def->second.max_stack) return {InvalidStack};
        auto left = g.count;
        const auto limit = def->second.max_stack;
        if (def->second.stackable)
            for (auto& [id, item] : state.items) {
                if (item.location != to || item.definition != g.definition || item.spoilage ||
                    item.count >= limit) continue;
                const auto part = std::min(left, limit - item.count);
                item.count += part;
                if (!(left -= part)) return {};
            }
        while (left) {
            if (!next) return {Exhausted};
            ItemInstance item{g.definition, to, std::min(left, limit)};
            item.condition = g.condition;
            left -= item.count;
            state.items.emplace(next, std::move(item));
            ++next.value;
        }
        return {};
    }
    Result operator()(Equip e) const {
        if (!state.items.contains(e.item)) return {NotFound};
        state.quick_slots[{e.rig, e.slot}] = e.item;
        return {};
    }
    Result operator()(Unequip e) const {
        return state.quick_slots.erase({e.rig, e.slot}) ? Result{} : Result{InvalidSlot};
    }
};

} // namespace

double Load::movement_multiplier(Quantity comfortable_grams) const {
    if (weight_grams <= comfortable_grams) return 1.0;
    return 0.75 + 0.25 * static_cast<double>(comfortable_grams) / static_cast<double>(weight_grams);
}

Result InventoryWorld::create(PhysicalInventory initial, InventoryWorld& destination) {
    InventoryWorld candidate;
    if (auto r = validate(initial, candidate.loads_, false); !r) return r;
    if (!initial.items.empty()) candidate.next_.value = initial.items.rbegin()->first.value + 1;
    candidate.state_ = std::move(initial);
    destination = std::move(candidate);
    return {};
}

InventoryViewSnapshot InventoryWorld::view(unsigned power) const {
    return {state_, loads_, revision_, std::min(power, 100u)};
}

std::size_t InventoryWorld::vehicle_count() const {
    return std::count_if(state_.containers.begin(), state_.containers.end(),
        [](const auto& entry) { return entry.second.kind == ContainerKind::VehicleCab; });
}

std::optional<Container> InventoryWorld::container(ContainerId id) const {
    auto it = state_.containers.find(id);
    if (it == state_.containers.end()) return std::nullopt;
    return it->second;
}

std::optional<Load> InventoryWorld::load(ContainerId id) const {
    auto it = loads_.find(id);
    if (it == loads_.end()) return std::nullopt;
    return it->second;
}

Result InventoryWorld::consume_one(ItemId id, std::string_view required, std::uint64_t revision) {
    // Preflight under the session's single writer. No untrusted definition
    // strings enter the ledger. Submission rechecks revision and item existence.
    auto it = state_.items.find(id);
    if (it == state_.items.end()) return {NotFound};
    if (it->second.definition != required) return {InvalidArgument};
    return submit(ConsumeOne{id}, revision);
}

Result InventoryWorld::submit(InventoryCommand command, std::uint64_t expected_revision) {
    PhysicalInventory candidate;
    Loads loads;
    auto next = next_;
    Result result{Conflict};
    if (expected_revision == revision_) {
        candidate = state_;
        result = std::visit(Apply{candidate, next}, command);
        if (result) result = validate(candidate, loads, !std::holds_alternative<Equip>(command));
    }
    // Append before publishing. Failed attempts affect only the audit trail.
    ledger_.push_back({TransactionId{ledger_.size() + 1}, expected_revision, command, result});
    if (result) {
        state_ = std::move(candidate);
        loads_ = std::move(loads);
        next_ = next;
        ++revision_;
    }
    return result;
}

Result InventoryWorld::transfer_item(ItemId item, ContainerId from, ContainerId to) {
    return submit(Transfer{item, from, to}, revision_);
}
Result InventoryWorld::split_stack(ItemId item, Quantity count) {
    return submit(Split{item, count}, revision_);
}
Result InventoryWorld::merge_stack(ItemId source, ItemId target) {
    return submit(Merge{source, target}, revision_);
}
Result InventoryWorld::equip_quick_slot(ContainerId rig, unsigned slot, ItemId item) {
    return submit(Equip{rig, slot, item}, revision_);
}
Result InventoryWorld::unequip_quick_slot(ContainerId rig, unsigned slot) {
    return submit(Unequip{rig, slot}, revision_);
}
Result InventoryWorld::drop_to_world(ItemId item, ContainerId from, ContainerId world) {
    return submit(Drop{item, from, world}, revision_);
}

} // namespace survival_core
