#include "survival_core/replication.hpp"

#include "save_fields.hpp"
#include "survival_core/audio_events.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <span>

namespace survival_core {
namespace {
using namespace fields;
using enum ErrorCode;

double distance(Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.y - b.y); }

// ---- Binary framing. Integers are LEB128, digests and doubles eight little-endian bytes.

struct Writer {
    std::string out;
    void byte(unsigned value) { out += static_cast<char>(value); }
    void fixed(std::uint64_t value) { for (int i = 0; i < 8; ++i, value >>= 8) byte(value & 255); }
    void number(double value) { fixed(std::bit_cast<std::uint64_t>(value)); }
    void uint(std::uint64_t value) {
        for (; value >= 128; value >>= 7) byte(128 | (value & 127));
        byte(static_cast<unsigned>(value));
    }
};

struct Reader { // Throws json::Error on malformed input, like the save codecs.
    std::string_view in;
    unsigned byte() {
        check(!in.empty());
        const auto value = static_cast<unsigned char>(in.front());
        in.remove_prefix(1);
        return value;
    }
    std::uint64_t fixed() {
        std::uint64_t value = 0;
        for (int i = 0; i < 8; ++i) value |= std::uint64_t{byte()} << (8 * i);
        return value;
    }
    double number() { return std::bit_cast<double>(fixed()); }
    std::uint64_t uint() {
        std::uint64_t value = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            const unsigned next = byte();
            check(shift < 63 || next <= 1);
            value |= std::uint64_t{next & 127} << shift;
            if (next < 128) return value;
        }
        throw json::Error("integer too long");
    }
    unsigned upto(unsigned last) {
        const unsigned value = byte();
        check(value <= last);
        return value;
    }
    std::string_view bytes(std::uint64_t size) {
        check(size <= in.size());
        const auto value = in.substr(0, static_cast<std::size_t>(size));
        in.remove_prefix(value.size());
        return value;
    }
};

constexpr unsigned command_version = 0xC1, delta_version = 0xD1;
enum Op : unsigned { MoveOp, TreatOp, TransferOp, SplitOp, MergeOp, EquipOp, UnequipOp, DropOp };

// ---- How a session save splits into records.

struct Collection {
    RecordKind kind;
    const char *world, *field;
    bool indexed; // No ID of its own, so its position is the key.
    std::vector<std::string_view> open{}; // Fields a nearby client may see. Empty means never sent as is.
};
const std::vector<Collection>& collections() {
    static const std::vector<Collection> all{
        {RecordKind::Container, "inventory", "containers", false},
        {RecordKind::Item, "inventory", "items", false},
        {RecordKind::Ledger, "inventory", "ledger", true},
        {RecordKind::Infected, "simulation", "agents", false, {"id", "position", "heading", "speed", "state"}},
        {RecordKind::Track, "simulation", "tracks", true, {"position", "heading"}},
        {RecordKind::Patient, "combat", "patients", false},
        {RecordKind::Component, "combat", "components", false},
        {RecordKind::Vehicle, "vehicles", "vehicles", false, {"id", "kind", "position", "heading", "trunk", "cab"}},
        {RecordKind::Site, "shelters", "sites", false, {"id", "kind", "x", "y", "storage", "openings"}},
        {RecordKind::Zone, "loot", "zones", false},
        {RecordKind::Cache, "loot", "caches", false, {"id", "position", "archetype", "storage", "searched"}},
        {RecordKind::Cluster, "director", "clusters", false},
        {RecordKind::Heat, "director", "heat", true}};
    return all;
}
// World record IDs. Zero holds the save envelope.
constexpr const char* worlds[]{"inventory", "simulation", "combat", "vehicles", "shelters", "physiology",
                               "weather", "loot", "crafting", "director", "weapons", "tactics", "world_ledger"};
constexpr std::uint64_t world_id(std::string_view name) {
    std::uint64_t id = 1;
    for (const std::string_view world : worlds) {
        if (world == name) return id;
        ++id;
    }
    return 0;
}

Object& object(Value& value) {
    check(std::holds_alternative<Object>(value.data));
    return std::get<Object>(value.data);
}
Value& member(Value& value, std::string_view key) {
    auto& o = object(value);
    const auto it = o.find(key);
    check(it != o.end());
    return it->second;
}

void split(const Session& session, std::map<RecordKey, std::string>& records) {
    auto root = json::parse(SessionSnapshot::save(session));
    auto& payload = member(root, "payload");
    for (const auto& c : collections()) {
        const Value taken = std::exchange(member(member(payload, c.world), c.field), nullptr);
        std::uint64_t index = 0;
        for (const auto& entry : taken.as<Array>()) {
            ++index;
            records[{c.kind, c.indexed ? index : entry.at("id").uint()}] = json::serialize(entry);
        }
    }
    for (const auto* name : worlds)
        records[{RecordKind::World, world_id(name)}] = json::serialize(std::exchange(member(payload, name), nullptr));
    records[{RecordKind::World, 0}] = json::serialize(root);
}

Vec2 point(const Value& v) {
    if (v.as<Object>().contains("x")) return {v.at("x").number(), v.at("y").number()};
    const auto& p = v.at("position").as<Array>();
    return {p.at(0).number(), p.at(1).number()};
}
} // namespace

// ---- Commands -----------------------------------------------------------------------------------

Result encode_command(const CommandEnvelope& e, std::string& bytes) {
    Writer w;
    w.byte(command_version);
    w.uint(e.player_id.value);
    w.uint(e.seq);
    w.uint(e.tick);
    const auto op = [&](Op code, auto... values) {
        w.byte(code);
        (w.uint(values), ...);
    };
    if (const auto* m = std::get_if<MoveCommand>(&e.payload)) {
        op(MoveOp);
        w.number(m->position.x);
        w.number(m->position.y);
        w.byte(code(m->stance));
        w.byte((m->flashlight ? 1u : 0u) | (m->tablet_glow ? 2u : 0u));
    } else if (const auto* t = std::get_if<Treat>(&e.payload)) {
        op(TreatOp, t->patient.value);
        w.byte(code(t->zone));
        w.byte(code(t->treatment));
        w.uint(t->item.value);
        w.uint(t->inventory_revision);
    } else {
        const auto& item = std::get<ItemCommand>(e.payload);
        if (const auto* c = std::get_if<Transfer>(&item.command)) op(TransferOp, c->item.value, c->from.value, c->to.value);
        else if (const auto* s = std::get_if<Split>(&item.command)) op(SplitOp, s->item.value, s->count);
        else if (const auto* g = std::get_if<Merge>(&item.command)) op(MergeOp, g->source.value, g->target.value);
        else if (const auto* q = std::get_if<Equip>(&item.command)) op(EquipOp, q->rig.value, q->slot, q->item.value);
        else if (const auto* u = std::get_if<Unequip>(&item.command)) op(UnequipOp, u->rig.value, u->slot);
        else if (const auto* d = std::get_if<Drop>(&item.command)) op(DropOp, d->item.value, d->from.value, d->world.value);
        else return {InvalidArgument};
        w.uint(item.revision);
    }
    bytes = std::move(w.out);
    return {};
}

Result decode_command(std::string_view bytes, CommandEnvelope& envelope) {
    try {
        Reader r{bytes};
        check(r.byte() == command_version);
        // Braced initializers evaluate left to right, which is the wire order.
        CommandEnvelope e{{r.uint()}, r.uint(), r.uint(), {}};
        const auto slot = [&] {
            const auto value = r.uint();
            check(value <= 255);
            return static_cast<unsigned>(value);
        };
        const auto item = [&](InventoryCommand command) { e.payload = ItemCommand{std::move(command), r.uint()}; };
        switch (r.byte()) {
        case MoveOp: {
            MoveCommand m{{r.number(), r.number()}, static_cast<Stance>(r.upto(code(Stance::Prone)))};
            check(std::isfinite(m.position.x) && std::isfinite(m.position.y));
            const unsigned flags = r.upto(3);
            m.flashlight = flags & 1;
            m.tablet_glow = flags & 2;
            e.payload = m;
            break;
        }
        case TreatOp:
            e.payload = Treat{{r.uint()}, static_cast<BodyZone>(r.upto(code(BodyZone::RightLeg))),
                              static_cast<Treatment>(r.upto(code(Treatment::Antibiotics))), {r.uint()}, r.uint()};
            break;
        case TransferOp: item(Transfer{{r.uint()}, {r.uint()}, {r.uint()}}); break;
        case SplitOp: item(Split{{r.uint()}, r.uint()}); break;
        case MergeOp: item(Merge{{r.uint()}, {r.uint()}}); break;
        case EquipOp: item(Equip{{r.uint()}, slot(), {r.uint()}}); break;
        case UnequipOp: item(Unequip{{r.uint()}, slot()}); break;
        case DropOp: item(Drop{{r.uint()}, {r.uint()}, {r.uint()}}); break;
        default: check(false);
        }
        check(r.in.empty());
        envelope = std::move(e);
        return {};
    } catch (const json::Error&) {
        return {InvalidArgument};
    }
}

// ---- State and deltas ---------------------------------------------------------------------------

std::uint64_t ReplicaState::digest() const {
    Writer head;
    head.fixed(tick);
    auto value = fnv1a(head.out);
    for (const auto& [key, bytes] : records) {
        head.out.clear();
        head.byte(code(key.kind));
        head.fixed(key.id);
        head.fixed(bytes.size());
        value = fnv1a(bytes, fnv1a(head.out, value));
    }
    return value;
}

std::uint64_t state_digest(const Session& session) { return fnv1a(SessionSnapshot::save(session)); }

std::string encode_delta(const ReplicaState& base, const ReplicaState& target) {
    Writer removed, changed;
    std::uint64_t removals = 0, changes = 0;
    const auto key = [](Writer& w, RecordKey k) {
        w.byte(code(k.kind));
        w.uint(k.id);
    };
    for (const auto& [k, bytes] : base.records)
        if (!target.records.contains(k)) {
            key(removed, k);
            ++removals;
        }
    for (const auto& [k, bytes] : target.records) {
        const auto it = base.records.find(k);
        const std::string_view now = bytes, before = it == base.records.end() ? std::string_view{} : it->second;
        if (it != base.records.end() && now == before) continue;
        const auto prefix = static_cast<std::size_t>(std::ranges::mismatch(now, before).in1 - now.begin());
        const auto limit = std::min(now.size(), before.size()) - prefix;
        std::size_t suffix = 0;
        while (suffix < limit && now[now.size() - 1 - suffix] == before[before.size() - 1 - suffix]) ++suffix;
        const auto middle = now.substr(prefix, now.size() - prefix - suffix);
        key(changed, k);
        changed.uint(prefix);
        changed.uint(suffix);
        changed.uint(middle.size());
        changed.out += middle;
        ++changes;
    }
    Writer w;
    w.byte(delta_version);
    w.fixed(base.digest());
    w.fixed(target.digest());
    w.uint(target.tick);
    w.uint(removals);
    w.out += removed.out;
    w.uint(changes);
    return w.out + changed.out;
}

Result apply_delta(std::string_view bytes, ReplicaState& replica) {
    try {
        Reader r{bytes};
        check(r.byte() == delta_version);
        if (r.fixed() != replica.digest()) return {Conflict};
        const auto expected = r.fixed();
        auto next = replica;
        next.tick = r.uint();
        const auto key = [&] {
            const auto kind = static_cast<RecordKind>(r.upto(code(RecordKind::Viewer)));
            return RecordKey{kind, r.uint()};
        };
        for (auto left = r.uint(); left; --left) check(next.records.erase(key()) == 1);
        for (auto left = r.uint(); left; --left) {
            auto& record = next.records[key()];
            const auto prefix = r.uint(), suffix = r.uint();
            check(prefix <= record.size() && suffix <= record.size() - prefix);
            const auto middle = r.bytes(r.uint());
            record.replace(static_cast<std::size_t>(prefix), record.size() - static_cast<std::size_t>(prefix + suffix), middle);
        }
        check(r.in.empty() && next.digest() == expected);
        replica = std::move(next);
        return {};
    } catch (const json::Error&) {
        return {InvalidArgument};
    }
}

Result restore_session(const ReplicaState& replica, std::unique_ptr<Session>& destination) {
    try {
        const auto record = [&](std::uint64_t id) {
            const auto it = replica.records.find({RecordKind::World, id});
            check(it != replica.records.end());
            return json::parse(it->second);
        };
        auto root = record(0);
        auto& payload = member(root, "payload");
        for (const auto* name : worlds) member(payload, name) = record(world_id(name));
        for (const auto& c : collections()) {
            Array entries;
            for (auto it = replica.records.lower_bound({c.kind, 0}); it != replica.records.end() && it->first.kind == c.kind; ++it)
                entries.push_back(json::parse(it->second));
            member(member(payload, c.world), c.field) = std::move(entries);
        }
        return SessionSnapshot::load(json::serialize(root), destination); // Verifies the save checksum.
    } catch (const json::Error&) {
        return {InvalidSave};
    }
}

// ---- Interest -----------------------------------------------------------------------------------

InterestCell interest_cell(Vec2 p) {
    return {static_cast<std::int64_t>(std::floor(p.x / interest_cell_m)),
            static_cast<std::int64_t>(std::floor(p.y / interest_cell_m))};
}

bool relevant(RecordKind kind, Vec2 viewer, Vec2 target) {
    const auto a = interest_cell(viewer), b = interest_cell(target);
    if (std::abs(a.x - b.x) > 1 || std::abs(a.y - b.y) > 1) return false;
    return distance(viewer, target) <= (kind == RecordKind::Track ? track_radius_m : interest_radius_m);
}

// ---- Authority ----------------------------------------------------------------------------------

const Actor& ReplicationAuthority::pose(const Session& session, EntityId id, const Peer& peer) {
    const auto& actor = session.simulation.actor();
    return actor && actor->id == id ? *actor : peer.pose;
}

std::optional<Vec2> ReplicationAuthority::position(const Session& session, EntityId player) const {
    const auto it = peers_.find(player);
    if (it == peers_.end()) return std::nullopt;
    return pose(session, player, it->second).position;
}

std::uint64_t ReplicationAuthority::next_seq(EntityId player) const {
    const auto it = peers_.find(player);
    return it == peers_.end() ? 0 : it->second.last_seq + 1;
}

Result ReplicationAuthority::join(Session& session, EntityId player, ContainerId rig, Vec2 spawn) {
    const auto connected = std::ranges::count_if(peers_, [](const auto& p) { return p.second.connected; });
    if (const auto it = peers_.find(player); it != peers_.end()) {
        if (it->second.connected || it->second.rig != rig) return {Conflict};
        if (connected >= static_cast<std::ptrdiff_t>(max_players)) return {Capacity};
        it->second.connected = true;
        return {};
    }
    const auto box = session.inventory.container(rig);
    if (!player || player.value >= DirectorWorld::first_agent || !box || box->kind != ContainerKind::PlayerRig ||
        !(std::abs(spawn.x) <= 1e9 && std::abs(spawn.y) <= 1e9)) return {InvalidArgument};
    if (std::ranges::any_of(peers_, [&](const auto& p) { return p.second.rig == rig; })) return {Conflict};
    if (connected >= static_cast<std::ptrdiff_t>(max_players)) return {Capacity};
    if (!session.combat.patients().contains(player))
        if (auto r = session.combat.add_patient(player); !r) return r;
    peers_.emplace(player, Peer{rig, {player, spawn}, 0, tick_, tick_});
    return {};
}

Result ReplicationAuthority::leave(EntityId player) {
    const auto it = peers_.find(player);
    if (it == peers_.end() || !it->second.connected) return {NotFound};
    it->second.connected = false;
    return {};
}

Result ReplicationAuthority::tick(Session& session, EntityId site) {
    if (auto r = session.tick(site); !r) return r;
    ++tick_;
    for (auto& [id, peer] : peers_) {
        peer.budget_s = std::min(max_move_budget_s, peer.budget_s + Simulation::step_sec);
        peer.commands = 0;
    }
    return {};
}

bool ReplicationAuthority::accessible(const Session& s, const Actor& actor, ContainerId rig, ContainerId id) {
    const auto& state = s.inventory.physical();
    if (contains(state, rig, id)) return true;
    const auto near = [&](Vec2 at, double reach, ContainerId root) {
        return distance(actor.position, at) <= reach && contains(state, root, id);
    };
    for (const auto& [key, site] : s.shelters.sites()) if (near(site.position, 5, site.storage)) return true;
    for (const auto& [key, v] : s.vehicles.vehicles())
        if (near(v.position, reach_m, v.trunk) || near(v.position, reach_m, v.cab)) return true;
    for (const auto& [key, c] : s.loot.caches()) if (near(c.position, LootWorld::reach_m, c.storage)) return true;
    return false;
}

CommandResult ReplicationAuthority::submit(Session& session, const CommandEnvelope& e) {
    const auto it = peers_.find(e.player_id);
    if (it == peers_.end() || !it->second.connected) return {Verdict::UnknownPlayer};
    auto& peer = it->second;
    if (peer.commands == max_commands_per_tick) return {Verdict::RateLimited};
    ++peer.commands; // Bad envelopes also count, so a flood stays cheap.
    if (e.seq <= peer.last_seq) return {Verdict::Replayed};
    if (e.seq != peer.last_seq + 1) return {Verdict::OutOfOrder};
    if (e.tick > tick_) return {Verdict::FutureTick};
    if (e.tick < peer.last_tick || tick_ - e.tick > max_tick_age) return {Verdict::StaleTick};
    peer.last_seq = e.seq;
    peer.last_tick = e.tick;
    return std::visit([&](const auto& command) { return apply(session, e.player_id, peer, command); }, e.payload);
}

CommandResult ReplicationAuthority::apply(Session& s, EntityId id, Peer& peer, const MoveCommand& c) {
    if (c.stance < Stance::Standing || c.stance > Stance::Prone) return {Verdict::Refused, {InvalidArgument}};
    // Spend time earned on the authority's clock. The client's clock never buys distance.
    const Actor before = pose(s, id, peer);
    const bool low = c.stance != Stance::Standing;
    const double metres = distance(before.position, c.position);
    const double cost = metres / (foot_speed_mps(s, id, peer.rig, low, true) * speed_tolerance);
    if (!(cost <= peer.budget_s)) return {Verdict::TooFast}; // Also catches NaN.
    const Actor after{id, c.position, c.stance, c.flashlight, c.tablet_glow, before.indoors};
    const auto& actor = s.simulation.actor();
    if (actor && actor->id == id) {
        if (auto r = s.simulation.set_actor(after); !r) return {Verdict::Refused, r};
    } else peer.pose = after;
    peer.budget_s -= cost;

    // The authority makes the footsteps, so a client cannot move silently.
    const double seconds = static_cast<double>(std::max<std::uint64_t>(1, tick_ - peer.moved_tick)) * Simulation::step_sec;
    if (metres > 0) peer.moved_tick = tick_;
    if ((peer.stride_m += metres) >= 0.75) {
        peer.stride_m = std::fmod(peer.stride_m, 0.75);
        const auto gait = low ? Gait::Crouch : metres / seconds > 2 ? Gait::Sprint : Gait::Walk;
        // Keep one queue entry per generator, as SliceCoordinator does.
        if (s.simulation.noise_slots() > s.shelters.sites().size())
            (void)emit(s.simulation, footstep(weathered(Surface::Asphalt, s.weather.ground_wetness()), gait,
                                              s.inventory.load(peer.rig)->weight_grams, c.position));
    }
    return {};
}

CommandResult ReplicationAuthority::apply(Session& s, EntityId id, Peer& peer, const ItemCommand& c) {
    // Checked before the inventory sees it, so refused envelopes never grow the ledger.
    if (c.revision != s.inventory.revision()) return {Verdict::StaleRevision};
    if (!player_may(s.inventory, c.command, peer.rig, [&](ContainerId box) {
            return accessible(s, pose(s, id, peer), peer.rig, box); })) return {Verdict::Unauthorized};
    const auto r = s.inventory.submit(c.command, c.revision);
    return {r ? Verdict::Accepted : Verdict::Refused, r};
}

CommandResult ReplicationAuthority::apply(Session& s, EntityId id, Peer& peer, const Treat& c) {
    if (c.inventory_revision != s.inventory.revision()) return {Verdict::StaleRevision};
    const auto& self = pose(s, id, peer);
    const auto patient = peers_.find(c.patient);
    if (patient == peers_.end() || !patient->second.connected) return {Verdict::Unauthorized}; // Infected are not patients here.
    if (distance(self.position, pose(s, c.patient, patient->second).position) > reach_m) return {Verdict::OutOfReach};
    const auto* item = s.inventory.find_item(c.item);
    if (!item || !accessible(s, self, peer.rig, item->location)) return {Verdict::Unauthorized};
    const auto r = s.combat.treat(c, s.inventory);
    return {r ? Verdict::Accepted : Verdict::Refused, r};
}

ReplicaState ReplicationAuthority::full(const Session& session) const {
    ReplicaState out{tick_, {}};
    split(session, out.records);
    for (const auto& [id, peer] : peers_) {
        if (!peer.connected) continue;
        const auto& a = pose(session, id, peer);
        out.records[{RecordKind::Player, id.value}] = json::serialize(Object{{"id", id.value},
            {"position", Array{a.position.x, a.position.y}}, {"stance", code(a.stance)},
            {"flashlight", a.flashlight}, {"tablet_glow", a.tablet_glow}, {"rig", peer.rig.value}});
    }
    return out;
}

// Allow-list. Anything a later save adds stays private until it is named here.
// shortcut: every view scans all records, add per-cell buckets when player or entity counts grow
ReplicaState ReplicationAuthority::view(const Session& s, EntityId player) const {
    const auto it = peers_.find(player);
    if (it == peers_.end() || !it->second.connected) return {};
    const auto& peer = it->second;
    const Actor& self = pose(s, player, peer);
    const auto all = full(s);
    ReplicaState out{tick_, {}};
    for (const auto& [key, bytes] : all.records) {
        const auto keep = [&] { out.records.emplace(key, bytes); };
        switch (key.kind) {
        case RecordKind::Container:
            if (accessible(s, self, peer.rig, {key.id})) keep();
            break;
        case RecordKind::Item:
            if (accessible(s, self, peer.rig, s.inventory.find_item({key.id})->location)) keep();
            break;
        case RecordKind::Patient: { // Infected health stays hidden (D-008).
            const auto other = peers_.find({key.id});
            if (other != peers_.end() && other->second.connected &&
                distance(self.position, pose(s, other->first, other->second).position) <= reach_m) keep();
            break;
        }
        case RecordKind::Player:
            if (relevant(key.kind, self.position, *position(s, {key.id}))) keep();
            break;
        default: {
            const auto c = std::ranges::find(collections(), key.kind, &Collection::kind);
            if (c == collections().end() || c->open.empty()) break;
            const auto value = json::parse(bytes);
            if (!relevant(key.kind, self.position, point(value))) break;
            Object shown;
            for (const auto field : c->open) shown.emplace(field, value.at(field));
            auto text = json::serialize(shown);
            // Marks have no ID and shift as old ones fade. Their content is a stable name.
            const auto id = key.kind == RecordKind::Track ? fnv1a(text) : key.id;
            out.records.insert_or_assign({key.kind, id}, std::move(text));
        }
        }
    }

    const auto world = [&](std::string_view name) { return json::parse(all.records.at({RecordKind::World, world_id(name)})); };
    const auto weather = world("weather");
    out.records[{RecordKind::Environment, 0}] = json::serialize(Object{{"clock", world("simulation").at("clock")},
        {"state", weather.at("state")}, {"now", weather.at("now")}, {"wind_heading", weather.at("wind_heading")},
        {"ground_wetness", weather.at("ground_wetness")}});
    Array slots;
    for (const auto& [slot, item] : s.inventory.physical().quick_slots)
        if (slot.first == peer.rig) slots.emplace_back(Array{slot.second, item.value});
    Object own{{"next_seq", peer.last_seq + 1}, {"inventory_revision", s.inventory.revision()}, {"quick_slots", std::move(slots)}};
    if (const auto& actor = s.simulation.actor(); actor && actor->id == player) own["needs"] = world("physiology");
    out.records[{RecordKind::Viewer, player.value}] = json::serialize(own);
    return out;
}

} // namespace survival_core
