#include "survival_core/world_ledger.hpp"
#include "utf8.hpp"

#include <algorithm>
#include <cmath>

namespace survival_core {
namespace {
using enum ErrorCode;
constexpr std::uint64_t max_minutes = 1000000000 * minutes_per_day;
constexpr unsigned ruined_ppm = 1000000;

bool valid(Vec2 p) { return std::abs(p.x) <= 1e9 && std::abs(p.y) <= 1e9; }
bool label(std::string_view s) { return s.size() <= WorldLedger::max_text && valid_utf8(s); }
bool key(std::string_view s) { return !s.empty() && label(s); }
bool world_container(const InventoryWorld& inventory, ContainerId id) {
    const auto c = inventory.container(id);
    return c && c->kind == ContainerKind::WorldContainer;
}
bool near(const Simulation& simulation, Vec2 at, double reach) {
    const auto& actor = simulation.actor();
    return actor && std::hypot(actor->position.x - at.x, actor->position.y - at.y) <= reach;
}
} // namespace

std::uint64_t game_minute(const Simulation& simulation) {
    const auto& clock = simulation.clock();
    const auto minute = std::min(static_cast<std::uint64_t>(clock.hour() * 60), minutes_per_day - 1);
    return std::min<std::uint64_t>(clock.days(), 999999999) * minutes_per_day + minute;
}

Standing standing_band(int s) {
    using enum Standing;
    return s <= -60 ? Hostile : s <= -20 ? Wary : s < 20 ? Neutral : s < 60 ? Friendly : Trusted;
}

bool BuildingRecord::secured() const {
    return !openings.empty() && std::ranges::all_of(openings, [](const auto& o) { return o.second.durability > 0; });
}

Result WorldLedger::start(const LedgerContext& world, ScarcityRules rules) {
    if (active_) return {Conflict};
    if (!rules.quiet_days || rules.quiet_days > 3650 || !rules.percent || rules.percent > 100 ||
        !(rules.clear_m >= 0 && rules.clear_m <= 10000)) return {InvalidArgument};
    active_ = true;
    rules_ = rules;
    minute_ = game_minute(world.simulation);
    observe(world);
    return {};
}

// ---- Content ------------------------------------------------------------------------------------

bool WorldLedger::known_caches(const std::vector<EntityId>& ids) const {
    return std::ranges::all_of(ids, [&](EntityId id) { return caches_.contains(id); });
}

Result WorldLedger::add_cache(EntityId id, HiddenCache c, const InventoryWorld& inventory) {
    if (!active_) return {Conflict};
    if (!id || !valid(c.position) || !world_container(inventory, c.storage)) return {InvalidArgument};
    for (const auto& [other, cache] : caches_) if (cache.storage == c.storage) return {Conflict};
    c.revealed = c.opened = false;
    return caches_.emplace(id, c).second ? Result{} : Result{Conflict};
}

Result WorldLedger::add_note(EntityId id, FieldNote n) {
    if (!active_) return {Conflict};
    if (!id || !valid(n.position) || !key(n.content) || !label(n.sketch)) return {InvalidArgument};
    if (!known_caches(n.reveals)) return {NotFound};
    n.read = false;
    return notes_.emplace(id, std::move(n)).second ? Result{} : Result{Conflict};
}

Result WorldLedger::add_contact(EntityId id, Contact c) {
    if (!active_) return {Conflict};
    if (!id || c.kind < ContactKind::Survivor || c.kind > ContactKind::Faction || !key(c.content) ||
        c.standing < -100 || c.standing > 100) return {InvalidArgument};
    return contacts_.emplace(id, std::move(c)).second ? Result{} : Result{Conflict};
}

Result WorldLedger::add_contract(EntityId id, Contract c, const InventoryWorld& inventory) {
    if (!active_) return {Conflict};
    if (!id || !key(c.content) || c.goal < Goal::Visit || c.goal > Goal::Secure || !valid(c.place) ||
        c.offer_until > max_minutes || c.duration > max_minutes || c.reward < 0 || c.reward > 100 ||
        c.penalty < 0 || c.penalty > 100) return {InvalidArgument};
    // Fields of another goal must stay empty, so a typo cannot hide in one.
    if ((c.goal == Goal::Deliver) != (c.drop && !c.item.empty() && c.count) ||
        (c.goal != Goal::Deliver && (c.drop || !c.item.empty() || c.count)) ||
        (c.goal == Goal::Secure) != bool(c.building) || c.count > 10000) return {InvalidArgument};
    if (c.goal == Goal::Deliver && (!world_container(inventory, c.drop) ||
        !inventory.physical().definitions.contains(c.item))) return {NotFound};
    if (!contacts_.contains(c.contact) || (c.building && !buildings_.contains(c.building)) ||
        (c.cache && !caches_.contains(c.cache))) return {NotFound};
    c.state = ContractState::Hidden;
    c.deadline = 0;
    return contracts_.emplace(id, std::move(c)).second ? Result{} : Result{Conflict};
}

Result WorldLedger::add_signal(EntityId id, RadioSignal s) {
    if (!active_) return {Conflict};
    if (!id || s.kind < SignalKind::Broadcast || s.kind > SignalKind::Supply || !key(s.content) ||
        s.khz < 100 || s.khz > 1000000 || !valid(s.position) || !(s.range_m > 0 && s.range_m <= 1e6) ||
        s.from > max_minutes || s.until > max_minutes || (s.until && s.until <= s.from)) return {InvalidArgument};
    if ((s.key && !notes_.contains(s.key)) || (s.contact && !contacts_.contains(s.contact)) ||
        (s.contract && !contracts_.contains(s.contract)) || !known_caches(s.reveals)) return {NotFound};
    s.heard = s.decoded = false;
    return signals_.emplace(id, std::move(s)).second ? Result{} : Result{Conflict};
}

// ---- Host reports -------------------------------------------------------------------------------

Result WorldLedger::mark_building(EntityId id, Vec2 position, Occupancy status) {
    if (!active_) return {Conflict};
    if (!id || !valid(position) || status < Occupancy::Unknown || status > Occupancy::Occupied) return {InvalidArgument};
    auto& b = buildings_[id];
    if (b.owner && status == Occupancy::Unknown) return {Conflict}; // Release it first.
    b.position = position;
    b.status = status;
    return {};
}

Result WorldLedger::claim_building(EntityId id, EntityId owner, std::string tag) {
    if (!owner || !label(tag)) return {InvalidArgument};
    const auto it = buildings_.find(id);
    if (it == buildings_.end()) return {NotFound};
    auto& b = it->second;
    if (b.status == Occupancy::Infested || (b.owner && b.owner != owner)) return {Conflict};
    b.status = Occupancy::Occupied;
    b.owner = owner;
    b.stash_tag = std::move(tag);
    return {};
}

Result WorldLedger::release_building(EntityId id) {
    const auto it = buildings_.find(id);
    if (it == buildings_.end()) return {NotFound};
    if (!it->second.owner) return {Conflict};
    it->second.owner = {};
    it->second.stash_tag.clear();
    if (it->second.status == Occupancy::Occupied) it->second.status = Occupancy::Cleared;
    return {};
}

Result WorldLedger::link_parts(EntityId vehicle, std::vector<EntityId> parts, const LedgerContext& world) {
    if (!active_) return {Conflict};
    if (!world.vehicles.vehicles().contains(vehicle)) return {NotFound};
    std::ranges::sort(parts);
    if (std::ranges::adjacent_find(parts) != parts.end()) return {Conflict};
    for (const auto part : parts) {
        const auto it = world.combat.components().find(part);
        if (it == world.combat.components().end()) return {NotFound};
        if (it->second.kind != ComponentKind::VehicleTire && it->second.kind != ComponentKind::VehicleEngine)
            return {InvalidArgument};
        for (const auto& [id, v] : vehicles_)
            if (id != vehicle && std::ranges::binary_search(v.parts, part)) return {Conflict};
    }
    observe(world); // The vehicle may be newer than the last step.
    vehicles_.at(vehicle).parts = std::move(parts);
    observe(world);
    return {};
}

Result WorldLedger::adjust_standing(EntityId contact, int delta) {
    if (delta < -200 || delta > 200) return {InvalidArgument};
    const auto it = contacts_.find(contact);
    if (it == contacts_.end()) return {NotFound};
    it->second.standing = std::clamp(it->second.standing + delta, -100, 100);
    return {};
}

// ---- Discovery ----------------------------------------------------------------------------------

void WorldLedger::record(JournalKind kind, EntityId subject) {
    if (std::ranges::none_of(journal_, [&](const auto& e) { return e.kind == kind && e.subject == subject; }))
        journal_.push_back({kind, subject, minute_});
}

void WorldLedger::reveal(EntityId id) {
    caches_.at(id).revealed = true;
    record(JournalKind::Cache, id);
}

void WorldLedger::decode(EntityId id) {
    auto& s = signals_.at(id);
    if (s.decoded || (s.key && !notes_.at(s.key).read)) return;
    s.decoded = true;
    if (s.contact) contacts_.at(s.contact).met = true;
    for (const auto cache : s.reveals) reveal(cache);
    if (!s.contract) return;
    auto& c = contracts_.at(s.contract);
    if (c.state != ContractState::Hidden || (c.offer_until && minute_ >= c.offer_until)) return;
    c.state = ContractState::Offered;
    contacts_.at(c.contact).met = true;
    record(JournalKind::Contract, s.contract);
}

Result WorldLedger::tune(unsigned khz, const Simulation& simulation) {
    if (!active_ || !simulation.actor()) return {Conflict};
    const double reception = simulation.weather() == WeatherState::Storm ? 0.5 : 1;
    bool heard = false;
    for (auto& [id, s] : signals_) {
        const auto off = khz > s.khz ? khz - s.khz : s.khz - khz;
        if (off > tuning_khz || minute_ < s.from || (s.until && minute_ >= s.until) ||
            !near(simulation, s.position, s.range_m * reception)) continue;
        heard = s.heard = true;
        record(JournalKind::Signal, id);
        decode(id);
    }
    return heard ? Result{} : Result{NotFound};
}

Result WorldLedger::read_note(EntityId id, const Simulation& simulation) {
    const auto it = notes_.find(id);
    if (it == notes_.end()) return {NotFound};
    if (!near(simulation, it->second.position, reach_m)) return {Conflict};
    it->second.read = true;
    record(JournalKind::Note, id);
    for (const auto cache : it->second.reveals) reveal(cache);
    for (const auto& [signal, s] : signals_) if (s.heard && s.key == id) decode(signal);
    return {};
}

Result WorldLedger::open_cache(EntityId id, const Simulation& simulation) {
    const auto it = caches_.find(id);
    if (it == caches_.end()) return {NotFound};
    if (it->second.opened) return {Exhausted};
    if (!near(simulation, it->second.position, reach_m)) return {Conflict};
    it->second.opened = true;
    reveal(id); // Stumbling on it without a clue also counts.
    return {};
}

std::optional<Vec2> WorldLedger::known_position(EntityId id) const {
    const auto it = caches_.find(id);
    if (it == caches_.end() || !it->second.revealed) return std::nullopt;
    return it->second.position;
}

// ---- Contracts ----------------------------------------------------------------------------------

Result WorldLedger::accept(EntityId id) {
    const auto it = contracts_.find(id);
    if (it == contracts_.end() || it->second.state == ContractState::Hidden) return {NotFound};
    auto& c = it->second;
    if (c.state != ContractState::Offered ||
        standing_band(contacts_.at(c.contact).standing) == Standing::Hostile) return {Conflict};
    c.state = ContractState::Accepted;
    c.deadline = c.duration ? minute_ + c.duration : 0;
    return {};
}

Result WorldLedger::decline(EntityId id) {
    const auto it = contracts_.find(id);
    if (it == contracts_.end() || it->second.state == ContractState::Hidden) return {NotFound};
    auto& c = it->second;
    if (c.state != ContractState::Offered && c.state != ContractState::Accepted) return {Conflict};
    c.state = ContractState::Declined;
    c.deadline = 0;
    return {};
}

Result WorldLedger::complete(EntityId id, const LedgerContext& world) {
    const auto it = contracts_.find(id);
    if (it == contracts_.end() || it->second.state == ContractState::Hidden) return {NotFound};
    auto& c = it->second;
    if (c.state != ContractState::Accepted) return {Conflict};
    if (c.goal == Goal::Secure) {
        if (buildings_.at(c.building).status < Occupancy::Cleared) return {Conflict};
    } else if (!near(world.simulation, c.place, visit_m)) return {Conflict};
    if (c.goal == Goal::Deliver) {
        Exchange handover{c.drop};
        auto left = c.count;
        for (const auto& [item, entry] : world.inventory.physical().items) {
            if (entry.location != c.drop || entry.definition != c.item || entry.container_id) continue;
            const auto part = std::min(left, entry.count);
            handover.take.push_back({item, part});
            if (!(left -= part)) break;
        }
        if (left) return {Exhausted};
        if (auto r = world.inventory.submit(std::move(handover), world.inventory.revision()); !r) return r;
    }
    c.state = ContractState::Completed;
    c.deadline = 0;
    (void)adjust_standing(c.contact, c.reward);
    if (c.cache) reveal(c.cache);
    return {};
}

void WorldLedger::expire() {
    for (auto& [id, c] : contracts_) {
        if (c.state == ContractState::Offered && c.offer_until && minute_ >= c.offer_until) {
            c.state = ContractState::Lapsed;
        } else if (c.state == ContractState::Accepted && c.deadline && minute_ >= c.deadline) {
            c.state = ContractState::Failed;
            c.deadline = 0;
            (void)adjust_standing(c.contact, -c.penalty);
        }
    }
}

// ---- Time ---------------------------------------------------------------------------------------

void WorldLedger::observe(const LedgerContext& world) {
    for (const auto& [id, c] : world.loot.caches()) {
        auto& r = containers_[id];
        const auto load = *world.inventory.load(c.storage);
        // Taking anything restarts the quiet period. Adding does not.
        if (c.searched && (r.state == Depletion::Untouched || load.weight_grams < r.grams)) r.last_looted = minute_;
        r.state = !c.searched ? Depletion::Untouched : load.slots ? Depletion::Partial : Depletion::Emptied;
        r.grams = load.weight_grams;
    }
    for (const auto& [id, s] : world.shelters.sites()) {
        const auto [it, added] = buildings_.try_emplace(id);
        auto& b = it->second;
        if (added) b.status = Occupancy::Occupied;
        b.position = s.position;
        b.stash = s.storage;
        if (b.openings != s.openings) b.openings = s.openings;
        b.supply = s.grid.supply;
        b.generator = s.grid.fuel_steps > 0;
        b.charge_wh = s.grid.charge_wh;
    }
    for (const auto& [id, v] : world.vehicles.vehicles()) {
        const auto [it, added] = vehicles_.try_emplace(id);
        auto& r = it->second;
        if (added || r.position != v.position) r.parked_since = minute_;
        r.kind = v.kind;
        r.position = v.position;
        r.heading = v.heading;
        r.fuel = v.kind == VehicleKind::CombustionUtility ? v.energy : 0;
        r.battery = v.kind == VehicleKind::QuietEv ? v.energy : 0;
        r.trunk = v.trunk;
        r.cab = v.cab;
        r.tire_damage = r.engine_damage = 0;
        for (const auto part : r.parts) {
            const auto& c = world.combat.components().at(part);
            auto& damage = c.kind == ComponentKind::VehicleTire ? r.tire_damage : r.engine_damage;
            damage = std::max(damage, 100 - c.health);
        }
    }
}

void WorldLedger::refill(const LedgerContext& world) {
    if (!rules_.refill) return;
    for (auto& [id, r] : containers_) {
        if (r.state != Depletion::Emptied || minute_ - r.last_looted < rules_.quiet_days * minutes_per_day ||
            near(world.simulation, world.loot.caches().at(id).position, rules_.clear_m)) continue;
        if (world.loot.restock(id, rules_.percent)) r.state = Depletion::Untouched;
    }
}

void WorldLedger::tick(const LedgerContext& world) {
    if (!active_) return;
    const auto before = minute_;
    minute_ = std::max(before, game_minute(world.simulation)); // A host may set the clock back.
    observe(world);
    if (minute_ == before) return;
    expire();
    refill(world);
    const auto hours = minute_ / 60 - before / 60;
    if (!hours) return;
    const std::uint64_t rate = world.simulation.weather() == WeatherState::Storm ? 200 : 20;
    for (auto& [id, b] : buildings_) // Upkeep by an owner halves it.
        b.wear_ppm = static_cast<unsigned>(std::min<std::uint64_t>(ruined_ppm, b.wear_ppm + hours * rate / (b.owner ? 2 : 1)));
}

} // namespace survival_core
