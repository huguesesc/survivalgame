#include "survival_core/world_ledger.hpp"
#include "save_fields.hpp"
#include "utf8.hpp"

#include <algorithm>
#include <cmath>

namespace survival_core {
namespace {
using namespace fields;

Value point(Vec2 p) { return Array{p.x, p.y}; }
Vec2 read_point(const Value& v) {
    const auto& a = v.as<Array>();
    check(a.size() == 2);
    const Vec2 p{a[0].number(), a[1].number()};
    check(std::abs(p.x) <= 1e9 && std::abs(p.y) <= 1e9);
    return p;
}
double within(const Value& v, double maximum) {
    const double n = v.number();
    check(n >= 0 && n <= maximum);
    return n;
}
int whole(const Value& v) {
    const double n = v.number();
    check(n >= -100 && n <= 100 && n == std::trunc(n));
    return static_cast<int>(n);
}
Array encode(const std::vector<EntityId>& ids) {
    Array out;
    for (const auto id : ids) out.emplace_back(id.value);
    return out;
}
std::vector<EntityId> read_ids(const Value& v) {
    std::vector<EntityId> out;
    for (const auto& id : v.as<Array>()) out.push_back({id.uint()});
    return out;
}
EntityId ref(const Value& v, const char* key) { return {v.at(key).uint()}; }
const std::string& text(const Value& v, const char* key) { return v.at(key).as<std::string>(); }
bool flag(const Value& v, const char* key) { return v.at(key).as<bool>(); }

template<class Records, class Encode>
Array list(const Records& records, Encode encode_record) {
    Array out;
    for (const auto& [id, r] : records) {
        Object o = encode_record(r);
        o["id"] = id.value;
        out.emplace_back(std::move(o));
    }
    return out;
}
// Calls read(id, record) for each record of exactly `fields` fields.
template<class Read>
void each(const Value& root, const char* key, std::size_t fields, Read read) {
    for (const auto& v : root.at(key).as<Array>()) {
        check(v.as<Object>().size() == fields);
        read(ref(v, "id"), v);
    }
}
} // namespace

std::string LedgerSave::save(const WorldLedger& w) {
    Array journal;
    for (const auto& e : w.journal_) journal.emplace_back(Array{code(e.kind), e.subject.value, e.minute});
    return json::serialize(Object{{"schema_version",1}, {"active",w.active_}, {"minute",w.minute_},
        {"rules",Object{{"refill",w.rules_.refill}, {"quiet_days",w.rules_.quiet_days},
                        {"percent",w.rules_.percent}, {"clear_m",w.rules_.clear_m}}},
        {"containers",list(w.containers_, [](const ContainerRecord& r) {
            return Object{{"state",code(r.state)}, {"grams",r.grams}, {"last_looted",r.last_looted}};
        })},
        {"buildings",list(w.buildings_, [](const BuildingRecord& r) {
            Array openings;
            for (const auto& [id, b] : r.openings)
                openings.emplace_back(Array{id.value, code(b.opening), b.durability, b.work_steps, b.reinforcement});
            return Object{{"status",code(r.status)}, {"owner",r.owner.value}, {"stash_tag",r.stash_tag},
                {"wear_ppm",r.wear_ppm}, {"position",point(r.position)}, {"stash",r.stash.value},
                {"openings",std::move(openings)}, {"supply",code(r.supply)}, {"generator",r.generator},
                {"charge_wh",r.charge_wh}};
        })},
        {"vehicles",list(w.vehicles_, [](const VehicleRecord& r) {
            return Object{{"kind",code(r.kind)}, {"position",point(r.position)}, {"heading",r.heading},
                {"fuel",r.fuel}, {"battery",r.battery}, {"trunk",r.trunk.value}, {"cab",r.cab.value},
                {"parts",encode(r.parts)}, {"tire_damage",r.tire_damage}, {"engine_damage",r.engine_damage},
                {"parked_since",r.parked_since}};
        })},
        {"caches",list(w.caches_, [](const HiddenCache& r) {
            return Object{{"position",point(r.position)}, {"storage",r.storage.value},
                {"revealed",r.revealed}, {"opened",r.opened}};
        })},
        {"notes",list(w.notes_, [](const FieldNote& r) {
            return Object{{"content",r.content}, {"sketch",r.sketch}, {"position",point(r.position)},
                {"reveals",encode(r.reveals)}, {"read",r.read}};
        })},
        {"contacts",list(w.contacts_, [](const Contact& r) {
            return Object{{"kind",code(r.kind)}, {"content",r.content}, {"standing",r.standing}, {"met",r.met}};
        })},
        {"contracts",list(w.contracts_, [](const Contract& r) {
            return Object{{"contact",r.contact.value}, {"content",r.content}, {"goal",code(r.goal)},
                {"place",point(r.place)}, {"building",r.building.value}, {"drop",r.drop.value}, {"item",r.item},
                {"count",r.count}, {"offer_until",r.offer_until}, {"duration",r.duration}, {"reward",r.reward},
                {"penalty",r.penalty}, {"cache",r.cache.value}, {"state",code(r.state)}, {"deadline",r.deadline}};
        })},
        {"signals",list(w.signals_, [](const RadioSignal& r) {
            return Object{{"kind",code(r.kind)}, {"content",r.content}, {"khz",r.khz}, {"position",point(r.position)},
                {"range_m",r.range_m}, {"from",r.from}, {"until",r.until}, {"key",r.key.value},
                {"contact",r.contact.value}, {"contract",r.contract.value}, {"reveals",encode(r.reveals)},
                {"heard",r.heard}, {"decoded",r.decoded}};
        })},
        {"journal",std::move(journal)}});
}

Result LedgerSave::load(std::string_view bytes, WorldLedger& destination, const LedgerContext& world) {
    try {
        const auto root = json::parse(bytes);
        if (root.at("schema_version").uint() != 1) return {ErrorCode::UnsupportedVersion};
        check(root.as<Object>().size() == 13);
        if (!flag(root, "active")) { // An idle ledger holds nothing.
            check(bytes == save(WorldLedger{}));
            destination = {};
            return {};
        }
        const auto& rules = root.at("rules");
        check(rules.as<Object>().size() == 4);
        // Start against empty worlds. Every record comes from the save.
        InventoryWorld no_items;
        LootWorld no_loot(no_items);
        WorldLedger w;
        check(bool(w.start({world.simulation, no_items, no_loot, ShelterWorld(no_items), VehicleWorld(no_items), {}},
            {flag(rules, "refill"), small(rules.at("quiet_days")), small(rules.at("percent")), rules.at("clear_m").number()})));
        w.minute_ = root.at("minute").uint();
        check(w.minute_ < 1000000000 * minutes_per_day);
        const auto past = [&](const Value& v) {
            check(v.uint() <= w.minute_);
            return v.uint();
        };

        each(root, "containers", 4, [&](EntityId id, const Value& v) {
            const ContainerRecord r{enumeration(v.at("state"), Depletion::Emptied), v.at("grams").uint(), past(v.at("last_looted"))};
            check(world.loot.caches().contains(id) && w.containers_.emplace(id, r).second);
        });
        each(root, "buildings", 11, [&](EntityId id, const Value& v) {
            BuildingRecord r{enumeration(v.at("status"), Occupancy::Occupied), ref(v, "owner"), text(v, "stash_tag"),
                small(v.at("wear_ppm")), read_point(v.at("position")), {v.at("stash").uint()}, {},
                enumeration(v.at("supply"), Supply::Online), flag(v, "generator"), within(v.at("charge_wh"), 1e6)};
            for (const auto& o : v.at("openings").as<Array>()) {
                const auto& a = o.as<Array>();
                check(a.size() == 5);
                const Barricade b{enumeration(a[1], Opening::Window), small(a[2]), small(a[3]), small(a[4])};
                check(b.durability <= 100 && b.reinforcement <= ShelterWorld::reinforced &&
                      b.remaining_seconds() <= ShelterWorld::build_seconds);
                check(a[0].uint() && r.openings.emplace(EntityId{a[0].uint()}, b).second);
            }
            check(id && r.wear_ppm <= 1000000 && r.stash_tag.size() <= WorldLedger::max_text && valid_utf8(r.stash_tag));
            check((r.owner || r.stash_tag.empty()) && (!r.owner || r.status != Occupancy::Unknown));
            const auto site = world.shelters.sites().find(id);
            check(site == world.shelters.sites().end() ? !r.stash && r.openings.empty() && !r.generator && !r.charge_wh && r.supply == Supply::Blackout
                                                       : !r.stash || r.stash == site->second.storage);
            check(w.buildings_.emplace(id, std::move(r)).second);
        });
        each(root, "vehicles", 12, [&](EntityId id, const Value& v) {
            const VehicleRecord r{enumeration(v.at("kind"), VehicleKind::CombustionUtility), read_point(v.at("position")),
                v.at("heading").number(), within(v.at("fuel"), 1e6), within(v.at("battery"), 1e6), {v.at("trunk").uint()},
                {v.at("cab").uint()}, {}, within(v.at("tire_damage"), 100), within(v.at("engine_damage"), 100),
                past(v.at("parked_since"))};
            const auto live = world.vehicles.vehicles().find(id);
            check(live != world.vehicles.vehicles().end() && live->second.kind == r.kind &&
                  live->second.trunk == r.trunk && live->second.cab == r.cab);
            check(w.vehicles_.emplace(id, r).second);
        });
        // Parts need every vehicle present to rule out sharing. link_parts refreshes the copies, so
        // it runs on a scratch ledger and only the links are kept.
        auto scratch = w;
        each(root, "vehicles", 12, [&](EntityId id, const Value& v) {
            const auto parts = read_ids(v.at("parts"));
            check(std::ranges::is_sorted(parts) && bool(scratch.link_parts(id, parts, world)));
            w.vehicles_.at(id).parts = parts;
        });

        std::size_t discoveries = 0;
        each(root, "caches", 5, [&](EntityId id, const Value& v) {
            check(bool(w.add_cache(id, {read_point(v.at("position")), {v.at("storage").uint()}}, world.inventory)));
            auto& r = w.caches_.at(id);
            r.revealed = flag(v, "revealed");
            r.opened = flag(v, "opened");
            check(r.revealed || !r.opened);
            discoveries += r.revealed;
        });
        each(root, "notes", 6, [&](EntityId id, const Value& v) {
            check(bool(w.add_note(id, {text(v, "content"), text(v, "sketch"), read_point(v.at("position")), read_ids(v.at("reveals"))})));
            const bool read = w.notes_.at(id).read = flag(v, "read");
            discoveries += read;
        });
        each(root, "contacts", 5, [&](EntityId id, const Value& v) {
            check(bool(w.add_contact(id, {enumeration(v.at("kind"), ContactKind::Faction), text(v, "content"),
                                          whole(v.at("standing")), flag(v, "met")})));
        });
        each(root, "contracts", 16, [&](EntityId id, const Value& v) {
            check(bool(w.add_contract(id, {ref(v, "contact"), text(v, "content"), enumeration(v.at("goal"), Goal::Secure),
                read_point(v.at("place")), ref(v, "building"), {v.at("drop").uint()}, text(v, "item"), v.at("count").uint(),
                v.at("offer_until").uint(), v.at("duration").uint(), whole(v.at("reward")), whole(v.at("penalty")),
                ref(v, "cache")}, world.inventory)));
            auto& r = w.contracts_.at(id);
            r.state = enumeration(v.at("state"), ContractState::Declined);
            r.deadline = v.at("deadline").uint();
            check(r.state == ContractState::Accepted && r.duration
                      ? r.deadline > w.minute_ && r.deadline <= w.minute_ + r.duration : !r.deadline);
            discoveries += r.state != ContractState::Hidden;
        });
        each(root, "signals", 14, [&](EntityId id, const Value& v) {
            check(bool(w.add_signal(id, {enumeration(v.at("kind"), SignalKind::Supply), text(v, "content"), small(v.at("khz")),
                read_point(v.at("position")), v.at("range_m").number(), v.at("from").uint(), v.at("until").uint(),
                ref(v, "key"), ref(v, "contact"), ref(v, "contract"), read_ids(v.at("reveals"))})));
            auto& r = w.signals_.at(id);
            r.heard = flag(v, "heard");
            r.decoded = flag(v, "decoded");
            check(r.decoded == (r.heard && (!r.key || w.notes_.at(r.key).read)));
            discoveries += r.heard;
        });

        // The journal lists every discovery exactly once, in order.
        const auto known = [&](const JournalEntry& e) {
            const auto found = [&](const auto& records, auto discovered) {
                const auto it = records.find(e.subject);
                return it != records.end() && discovered(it->second);
            };
            switch (e.kind) {
            case JournalKind::Note: return found(w.notes_, [](const auto& r) { return r.read; });
            case JournalKind::Signal: return found(w.signals_, [](const auto& r) { return r.heard; });
            case JournalKind::Contract: return found(w.contracts_, [](const auto& r) { return r.state != ContractState::Hidden; });
            case JournalKind::Cache: return found(w.caches_, [](const auto& r) { return r.revealed; });
            }
            return false;
        };
        std::uint64_t previous = 0;
        for (const auto& v : root.at("journal").as<Array>()) {
            const auto& a = v.as<Array>();
            check(a.size() == 3);
            const JournalEntry e{enumeration(a[0], JournalKind::Cache), {a[1].uint()}, past(a[2])};
            check(known(e) && e.minute >= previous);
            previous = e.minute;
            const auto size = w.journal_.size();
            w.record(e.kind, e.subject);
            check(w.journal_.size() == size + 1);
            w.journal_.back().minute = e.minute;
        }
        check(w.journal_.size() == discoveries);
        destination = std::move(w);
        return {};
    } catch (const json::Error&) {
        return {ErrorCode::InvalidSave};
    }
}

} // namespace survival_core
