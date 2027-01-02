#include "check.hpp"
#include "survival_core/replication.hpp"
#include "survival_core/slice.hpp"

#include <chrono>
#include <cmath>
#include <limits>

using namespace survival_core;

namespace {
constexpr EntityId host = slice_player, guest{2}, home{1000}, truck{1001}, cache{1002}, zone{1};
constexpr ContainerId host_rig = slice_rig, guest_rig{4}, store = container_for(home), hidden = container_for(cache);
constexpr double sprint = 4.5 * Simulation::step_sec;

// A busy world: weather, loot, a truck, a powered home, infected nearby and far away.
struct World {
    std::unique_ptr<Session> s;
    ReplicationAuthority authority;
    std::map<EntityId, std::uint64_t> seq;

    World() {
        auto seed = starter_seed();
        seed.inventory.containers[guest_rig] = {ContainerKind::PlayerRig, 45000, 60000, 14};
        seed.inventory.items[{7}] = {"bandage", guest_rig, 3};
        Placement power{.id = home, .kind = InteractableKind::ShelterPower};
        power.shelter = {ShelterKind::OccupiedBuilding, {}, {}, 10, 1, 2, {400, 600, 60, true, true}, {}};
        seed.placements = {power, {.id = truck, .kind = InteractableKind::Vehicle, .position = {30, 0}},
                           {.id = cache, .kind = InteractableKind::LootContainer, .position = {400, 0}}};
        seed.inventory.items[{8}] = {"plank", store, 4};
        CHECK(build_session(std::move(seed), s));
        CHECK(s->weather.start(5, WeatherState::Rain, s->simulation) && s->loot.start(5));
        CHECK(s->loot.add_zone(zone, {9, 9, 9, 9, 9, 9}));
        CHECK(s->loot.add_cache(cache, {zone, Archetype::Residential, hidden, {400, 0}}));
        CHECK(s->director.start(5, 1000) && s->director.add_cluster({60, 0}, 6) && s->director.add_cluster({-900, 0}, 9));
        CHECK(authority.join(*s, host, host_rig, {}) && authority.join(*s, guest, guest_rig, {2, 0}));
    }
    CommandEnvelope next(EntityId player, CommandPayload payload) const {
        return {player, authority.next_seq(player), authority.ticks(), std::move(payload)};
    }
    // Every accepted path also crosses the wire format.
    Verdict send(EntityId player, CommandPayload payload) {
        const auto envelope = next(player, std::move(payload));
        std::string bytes;
        CommandEnvelope decoded;
        CHECK(encode_command(envelope, bytes) && decode_command(bytes, decoded));
        return authority.submit(*s, decoded).verdict;
    }
    Verdict move(EntityId player, Vec2 by, Stance stance = Stance::Standing) {
        const auto p = *authority.position(*s, player);
        return send(player, MoveCommand{{p.x + by.x, p.y + by.y}, stance});
    }
    Verdict item(EntityId player, InventoryCommand command) { return send(player, ItemCommand{command, s->inventory.revision()}); }
    void tick(unsigned n = 1) { while (n--) CHECK(authority.tick(*s)); }
};

void test_ordering() {
    World w;
    w.tick(30);
    const auto before = state_digest(*w.s);
    const auto first = w.next(guest, MoveCommand{{2.1, 0}});
    const auto verdict = [&](CommandEnvelope e) { return w.authority.submit(*w.s, e).verdict; };
    auto e = first;
    e.player_id = {99};
    CHECK(verdict(e) == Verdict::UnknownPlayer);
    e = first; e.seq = 0;
    CHECK(verdict(e) == Verdict::Replayed);
    e = first; ++e.seq;
    CHECK(verdict(e) == Verdict::OutOfOrder);
    e = first; ++e.tick;
    CHECK(verdict(e) == Verdict::FutureTick);
    e = first; e.tick -= ReplicationAuthority::max_tick_age + 1;
    CHECK(verdict(e) == Verdict::StaleTick);
    CHECK(w.authority.next_seq(guest) == 1 && w.authority.position(*w.s, guest) == Vec2{2, 0});
    CHECK(verdict(first) == Verdict::Accepted && verdict(first) == Verdict::Replayed);
    e = w.next(guest, MoveCommand{{2.2, 0}}); --e.tick; // Ticks may not run backwards between commands.
    CHECK(verdict(e) == Verdict::StaleTick);
    CHECK(verdict(first) == Verdict::Replayed && verdict(first) == Verdict::RateLimited);
    CHECK(state_digest(*w.s) == before); // One quiet 10 cm step. No refusal left a mark.

    // An envelope recorded before a disconnect stays a replay afterwards.
    CHECK(w.authority.leave(guest) && verdict(first) == Verdict::UnknownPlayer);
    CHECK(w.authority.join(*w.s, guest, host_rig, {}).error == ErrorCode::Conflict);
    CHECK(w.authority.join(*w.s, guest, guest_rig, {500, 500}) && w.authority.position(*w.s, guest) == Vec2{2.1, 0});
    w.tick();
    CHECK(verdict(first) == Verdict::Replayed);

    CHECK(w.authority.join(*w.s, {3}, guest_rig, {}).error == ErrorCode::Conflict);
    CHECK(w.authority.join(*w.s, {3}, store, {}).error == ErrorCode::InvalidArgument);
    CHECK(w.authority.join(*w.s, {DirectorWorld::first_agent}, {77}, {}).error == ErrorCode::InvalidArgument);
}

void test_movement() {
    for (auto player : {host, guest}) {
        World w;
        const auto start = *w.authority.position(*w.s, player);
        for (int i = 0; i < 200; ++i) { // Honest sprint away from the infected.
            w.tick();
            CHECK(w.move(player, {0, sprint}) == Verdict::Accepted);
        }
        CHECK(std::abs(w.authority.position(*w.s, player)->y - start.y - 45) < 1e-6);

        const auto held = *w.authority.position(*w.s, player);
        CHECK(w.move(player, {50, 0}) == Verdict::TooFast);
        for (double bad : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), 1e300})
            CHECK(w.authority.submit(*w.s, w.next(player, MoveCommand{{bad, 0}})).verdict == Verdict::TooFast);
        CHECK(w.authority.position(*w.s, player) == held);

        const auto speed = [&](double metres, Stance stance) { // Sustained speed the authority lets through.
            const auto from = *w.authority.position(*w.s, player);
            for (int i = 0; i < 400; ++i) {
                w.tick();
                (void)w.move(player, {0, metres}, stance);
            }
            return (w.authority.position(*w.s, player)->y - from.y) / 20;
        };
        CHECK(speed(3 * sprint, Stance::Standing) < 4.5 * 1.1 + 0.2);
        CHECK(speed(sprint, Stance::Crouching) < 0.9 * 1.1 + 0.2); // No sprinting while crouched.
    }
    // Saved-up time is capped, so waiting does not buy a dash.
    World w;
    w.tick(400);
    CHECK(w.move(guest, {0, 4.5 * 1.1 * 0.5 + 0.01}) == Verdict::TooFast && w.move(guest, {0, 2.4}) == Verdict::Accepted);
    // The authority produces the footstep.
    CHECK(w.s->simulation.noises().size() == 1 && w.s->simulation.noises()[0].origin == Vec2{2, 2.4});
}

void test_items() {
    World w;
    const auto before = w.s->inventory.revision(); // Food ages with time, so compare commands.
    const auto ledger = w.s->inventory.ledger().size();
    const auto raw = [&](InventoryCommand c) {
        w.tick();
        const auto e = w.next(guest, ItemCommand{c, w.s->inventory.revision()});
        std::string bytes;
        CHECK(!encode_command(e, bytes)); // Not expressible on the wire, and refused in process too.
        return w.authority.submit(*w.s, e).verdict;
    };
    CHECK(raw(Exchange{guest_rig, {}, {}, {{"ammo", 50}}}) == Verdict::Unauthorized);
    CHECK(raw(ConsumeOne{{7}}) == Verdict::Unauthorized);
    CHECK(raw(RegisterCargo{{9}, {90}, {91}, {1, 1, 1}, {1, 1, 1}}) == Verdict::Unauthorized);
    CHECK(w.item(guest, Transfer{{4}, host_rig, guest_rig}) == Verdict::Unauthorized);  // Another player's rig.
    CHECK(w.item(guest, Transfer{{3}, {2}, guest_rig}) == Verdict::Unauthorized);       // Their backpack.
    CHECK(w.item(guest, Transfer{{7}, guest_rig, hidden}) == Verdict::Unauthorized);    // 400 m away.
    CHECK(w.item(guest, Transfer{{7}, guest_rig, container_for(truck)}) == Verdict::Unauthorized);
    CHECK(w.item(guest, Equip{host_rig, 1, {7}}) == Verdict::Unauthorized);
    w.tick();
    CHECK(w.send(guest, ItemCommand{Split{{7}, 1}, w.s->inventory.revision() + 1}) == Verdict::StaleRevision);
    CHECK(w.s->inventory.revision() == before && w.s->inventory.ledger().size() == ledger);

    CHECK(w.item(guest, Transfer{{4}, guest_rig, store}) == Verdict::Refused); // Lies about where the item is.
    CHECK(w.item(guest, Transfer{{8}, store, guest_rig}) == Verdict::Accepted);
    CHECK(w.item(guest, Split{{7}, 1}) == Verdict::Accepted && w.item(guest, Equip{guest_rig, 1, {7}}) == Verdict::Accepted);

    // Care needs a real wound, a supply in hand and reach.
    CHECK(w.s->combat.wound(host, BodyZone::LeftArm, {100, 20}));
    w.tick();
    const auto care = [&](EntityId patient, ItemId item) {
        return w.send(guest, Treat{patient, BodyZone::LeftArm, Treatment::Bandage, item, w.s->inventory.revision()});
    };
    CHECK(care({DirectorWorld::first_agent}, {7}) == Verdict::Unauthorized && care(host, {4}) == Verdict::Unauthorized);
    CHECK(care(host, {7}) == Verdict::Accepted && w.s->combat.patients().at(host).zones[2].bleeding_per_second == 0);
    for (int i = 0; i < 20; ++i) { w.tick(); CHECK(w.move(guest, {sprint, 0}) == Verdict::Accepted); }
    CHECK(care(host, {7}) == Verdict::OutOfReach);
}

// Two clients reach for the same stacks at the same revision.
void test_contested_transfers() {
    World w;
    const auto count = [&] {
        Quantity n = 0;
        for (const auto& [id, item] : w.s->inventory.physical().items) if (item.definition == "plank") n += item.count;
        return n;
    };
    unsigned won = 0, lost = 0;
    for (int round = 0; round < 100; ++round) {
        w.tick();
        const auto revision = w.s->inventory.revision();
        const auto from = w.s->inventory.find_item({8})->location;
        for (int i = 0; i < 2; ++i) {
            const auto player = (round + i) % 2 ? host : guest;
            const auto to = from == store ? (player == host ? host_rig : guest_rig) : store;
            const auto v = w.send(player, ItemCommand{Transfer{{8}, from, to}, revision});
            if (v == Verdict::Accepted) ++won; else ++lost;
        }
        CHECK(count() == 4 && w.s->inventory.physical().items.size() == 8);
    }
    CHECK(won == 100 && lost == 100);
}

void test_convergence() {
    World w;
    ReplicaState remote, view, sent_view;
    CHECK(apply_delta(encode_delta({}, w.authority.full(*w.s)), remote));
    const auto full_bytes = encode_delta({}, w.authority.full(*w.s)).size();
    std::size_t bytes = 0, view_bytes = 0, view_full = 0, frames = 0;
    double micros = 0;
    SplitMix64 loss(3);
    unsigned dropped = 0;
    ReplicaState acknowledged = remote;
    CHECK(w.s->loot.search(cache, w.s->simulation).error == ErrorCode::Conflict);
    for (int step = 1; step <= 1200; ++step) { // One minute with weather, wounds, infected and both players moving.
        w.tick();
        CHECK(w.move(host, {std::cos(step * 0.01) * 0.08, std::sin(step * 0.01) * 0.08}) == Verdict::Accepted);
        CHECK(w.move(guest, {-0.15, 0.05}) == Verdict::Accepted);
        if (step % 200 == 0) CHECK(w.item(host, Split{{3}, 1}) == Verdict::Accepted);
        if (step == 300) CHECK(w.s->combat.wound(guest, BodyZone::Torso, {100, 8}));
        if (step % 2) continue;
        const auto now = w.authority.full(*w.s);
        const auto delta = encode_delta(acknowledged, now);
        bytes += delta.size();
        ++frames;
        if (loss.unit() < 0.2) ++dropped; // The next frame starts again from the last acknowledged state.
        else {
            CHECK(apply_delta(delta, remote));
            CHECK(remote == now && remote.digest() == now.digest());
            acknowledged = now;
        }
        const auto began = std::chrono::steady_clock::now();
        const auto mine = w.authority.view(*w.s, guest);
        const auto update = encode_delta(sent_view, mine);
        micros += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - began).count();
        CHECK(apply_delta(update, view) && view == mine);
        if (sent_view.records.empty()) view_full = update.size(); else view_bytes += update.size();
        sent_view = mine;
    }
    CHECK(dropped > 50 && !w.s->director.agents().empty() && !w.s->simulation.tracks().empty());
    const auto now = w.authority.full(*w.s);
    CHECK(apply_delta(encode_delta(remote, now), remote) && remote == now);

    // The unfiltered replica holds the whole session, bit for bit, and keeps evolving identically.
    std::unique_ptr<Session> copy;
    CHECK(restore_session(remote, copy) && SessionSnapshot::save(*copy) == SessionSnapshot::save(*w.s));
    CHECK(state_digest(*copy) == state_digest(*w.s));
    for (int i = 0; i < 400; ++i) CHECK(copy->tick() && w.s->tick());
    CHECK(state_digest(*copy) == state_digest(*w.s));
    remote.records.erase({RecordKind::Item, 1});
    CHECK(restore_session(remote, copy).error == ErrorCode::InvalidSave);

    std::cout << "full frame " << full_bytes << " B, full delta " << bytes / frames << " B, first view " << view_full
              << " B, view delta " << view_bytes / (frames - 1) << " B, view+encode " << micros / static_cast<double>(frames)
              << " us, " << dropped << '/' << frames << " frames lost\n";
}

void test_interest() {
    CHECK((interest_cell({0, 249.9}) == InterestCell{0, 0}) && (interest_cell({-0.1, 250}) == InterestCell{-1, 1}));
    SplitMix64 random(11); // The nine cells never hide something inside the radius.
    for (int i = 0; i < 20000; ++i) {
        const Vec2 a{random.unit() * 4000 - 2000, random.unit() * 4000 - 2000};
        const double turn = random.unit() * 6.2831853, reach = random.unit() * 500;
        const Vec2 b{a.x + std::cos(turn) * reach, a.y + std::sin(turn) * reach};
        CHECK(relevant(RecordKind::Infected, a, b) == (std::hypot(a.x - b.x, a.y - b.y) <= interest_radius_m));
        CHECK(!relevant(RecordKind::Track, a, b) || reach <= track_radius_m + 1e-9);
    }

    World w;
    w.tick(20);
    CHECK(!w.s->director.agents().empty() && !w.s->director.clusters().empty());
    const auto has = [](const ReplicaState& v, RecordKind kind) {
        const auto it = v.records.lower_bound({kind, 0});
        return it != v.records.end() && it->first.kind == kind;
    };
    const auto near = w.authority.view(*w.s, guest);
    for (auto kind : {RecordKind::Infected, RecordKind::Vehicle, RecordKind::Site, RecordKind::Environment, RecordKind::Viewer})
        CHECK(has(near, kind));
    for (auto kind : {RecordKind::World, RecordKind::Ledger, RecordKind::Component, RecordKind::Zone, RecordKind::Cluster, RecordKind::Heat})
        CHECK(!has(near, kind));
    CHECK(near.records.contains({RecordKind::Item, 7}) && near.records.contains({RecordKind::Item, 8}));
    CHECK(!near.records.contains({RecordKind::Item, 3}) && !near.records.contains({RecordKind::Cache, cache.value}));
    CHECK(near.records.contains({RecordKind::Patient, host.value}));
    for (const auto& [key, bytes] : near.records) {
        CHECK(key.kind != RecordKind::Patient || key.id < DirectorWorld::first_agent);
        for (const char* secret : {"suspicion", "last_known", "waypoints", "seed", "random", "remaining"})
            CHECK(bytes.find(secret) == bytes.npos);
    }
    CHECK(near.records.at({RecordKind::Viewer, guest.value}).find("needs") == std::string::npos);
    CHECK(w.authority.view(*w.s, host).records.at({RecordKind::Viewer, host.value}).find("hunger") != std::string::npos);
    CHECK(w.authority.view(*w.s, {99}) == ReplicaState{});

    // A guest who starts 380 m out sees the cache there, and nothing from home.
    ReplicationAuthority other;
    CHECK(other.join(*w.s, host, host_rig, {}) && other.join(*w.s, guest, guest_rig, {380, 0}));
    const auto far = other.view(*w.s, guest);
    CHECK(far.records.contains({RecordKind::Cache, cache.value}) && !has(far, RecordKind::Site));
    CHECK(!far.records.contains({RecordKind::Player, host.value}) && far.records.contains({RecordKind::Item, 7}));
    auto replica = near;
    CHECK(apply_delta(encode_delta(near, far), replica) && replica == far); // Leaving an area removes it.
}

void test_hostile_bytes() {
    World w;
    const auto base = w.authority.full(*w.s);
    w.tick(20);
    const auto next = w.authority.full(*w.s);
    const auto delta = encode_delta(base, next);
    auto replica = next;
    CHECK(apply_delta(delta, replica).error == ErrorCode::Conflict && replica == next);
    replica = base;
    for (std::size_t n = 0; n < delta.size(); n += 1 + n / 50) CHECK(!apply_delta(delta.substr(0, n), replica));
    CHECK(!apply_delta(delta + '\0', replica));
    SplitMix64 random(17);
    for (int i = 0; i < 2000; ++i) {
        auto bad = delta;
        bad[random.next() % bad.size()] ^= static_cast<char>(1 + random.next() % 255);
        CHECK(!apply_delta(bad, replica));
    }
    CHECK(replica == base && apply_delta(delta, replica) && replica == next);

    std::string bytes;
    CHECK(encode_command(w.next(guest, ItemCommand{Transfer{{7}, guest_rig, store}, 1}), bytes));
    CommandEnvelope out;
    for (std::size_t n = 0; n < bytes.size(); ++n) CHECK(!decode_command(bytes.substr(0, n), out));
    CHECK(decode_command(bytes, out) && !decode_command(bytes + 'x', out));
    for (int i = 0; i < 20000; ++i) { // Random envelopes never crash or change item totals.
        std::string noise = bytes;
        for (auto n = 1 + random.next() % 4; n; --n) noise[random.next() % noise.size()] = static_cast<char>(random.next());
        if (i % 8 == 0) w.tick();
        if (decode_command(noise, out)) (void)w.authority.submit(*w.s, out);
    }
    Quantity bandages = 0;
    for (const auto& [id, item] : w.s->inventory.physical().items) if (item.definition == "bandage") bandages += item.count;
    CHECK(bandages == 5);
}
} // namespace

int main() {
    test_ordering();
    test_movement();
    test_items();
    test_contested_transfers();
    test_convergence();
    test_interest();
    test_hostile_bytes();
}
