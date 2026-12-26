#include "check.hpp"
#include "survival_core/json.hpp"
#include "survival_core/replication.hpp"
#include "survival_core/session_snapshot.hpp"
#include "survival_persistence/atomic_save.hpp"

#include <chrono>
#include <cmath>

using namespace survival_core;
using enum ErrorCode;
namespace fs = std::filesystem;

namespace {
constexpr EntityId player{1}, region{1}, near_cache{10}, far_cache{11}, home{20}, ruin{21}, truck{30}, ev{31},
    tire{40}, engine{41}, spare{42}, survivor{50}, faction{51}, errand{60}, watch{61}, delivery{62},
    plain{70}, coded{71}, storm_call{72}, codebook{80}, diary{81}, cellar{90}, hollow{91};
constexpr ContainerId pack{1}, near_box{2}, far_box{3}, home_box{4}, cellar_box{5}, hollow_box{6};
constexpr unsigned steps_per_minute = 100; // 120-minute day: one game minute is 5 s.

void stand(Session& s, Vec2 at) { CHECK(s.simulation.set_actor({player, at})); }
void minutes(Session& s, std::uint64_t n) {
    for (std::uint64_t i = 0; i < n * steps_per_minute; ++i) CHECK(s.tick());
}

std::unique_ptr<Session> world() {
    auto s = std::make_unique<Session>();
    PhysicalInventory inv;
    inv.definitions = world_items();
    inv.containers[pack] = {ContainerKind::PlayerRig, 60000, 90000, 40};
    for (auto id : {near_box, far_box, home_box, cellar_box, hollow_box})
        inv.containers[id] = {ContainerKind::WorldContainer, 200000, 300000, 60};
    inv.items = {{{1}, {"plank", home_box, 10}}, {{2}, {"fuel", home_box, 5}}, {{3}, {"bandage", pack, 6}},
                 {{4}, {"bandage", pack, 3}}, {{5}, {"saline", cellar_box, 2}}};
    CHECK(InventoryWorld::create(std::move(inv), s->inventory));
    stand(*s, {});
    CHECK(s->combat.add_patient(player));
    CHECK(s->loot.start(9) && s->loot.add_zone(region, {30, 30, 30, 30, 30, 30}));
    CHECK(s->loot.add_cache(near_cache, {region, Archetype::Residential, near_box, {0, 0}, 2}));
    CHECK(s->loot.add_cache(far_cache, {region, Archetype::RuralAgricultural, far_box, {1000, 0}, 2}));
    ShelterSite site{ShelterKind::OccupiedBuilding, home_box, {}, 10, 1, 2, {200, 500, 100, true, false}};
    site.openings[{1}] = {Opening::Door};
    site.openings[{2}] = {Opening::Window, 100};
    CHECK(s->shelters.add_site(home, site));
    CHECK(s->vehicles.add_vehicle(truck, {VehicleKind::CombustionUtility, {100}, {101}, 40, {5, 0}}));
    CHECK(s->vehicles.add_vehicle(ev, {VehicleKind::QuietEv, {102}, {103}, 70, {-5, 0}}));
    CHECK(s->combat.add_component(tire, ComponentKind::VehicleTire, Material::SheetMetal, 1));
    CHECK(s->combat.add_component(engine, ComponentKind::VehicleEngine, Material::SheetMetal, 5));
    CHECK(s->combat.add_component(spare, ComponentKind::Door, Material::Wood, 2));
    return s;
}

// Placeholder content. No story is implied.
void stories(Session& s) {
    auto& l = s.world_ledger;
    CHECK(l.mark_building(ruin, {500, 0}, Occupancy::Infested));
    CHECK(l.add_cache(cellar, {{40, 0}, cellar_box}, s.inventory) && l.add_cache(hollow, {{60, 0}, hollow_box}, s.inventory));
    CHECK(l.add_note(codebook, {"note_codebook", "sketch_dial", {10, 0}}));
    CHECK(l.add_note(diary, {"note_diary", "sketch_cellar", {20, 0}, {cellar}}));
    CHECK(l.add_contact(survivor, {ContactKind::Survivor, "contact_survivor"}));
    CHECK(l.add_contact(faction, {ContactKind::Faction, "contact_faction", -15}));
    const auto now = l.minute();
    CHECK(l.add_contract(errand, {survivor, "lead_errand", Goal::Visit, {100, 0}, {}, {}, {}, 0, now + 600, 120, 20, 10, hollow}, s.inventory));
    CHECK(l.add_contract(watch, {faction, "lead_secure", Goal::Secure, {}, ruin, {}, {}, 0, 0, 0, 40, 0}, s.inventory));
    CHECK(l.add_contract(delivery, {faction, "lead_deliver", Goal::Deliver, {}, {}, home_box, "bandage", 8, 0, 60, 30, 25}, s.inventory));
    CHECK(l.add_signal(plain, {SignalKind::Distress, "radio_plain", 88100, {1000, 0}, 1500, 0, now + 1000, {}, survivor, errand}));
    CHECK(l.add_signal(coded, {SignalKind::Supply, "radio_coded", 121500, {0, 500}, 2000, 0, 0, codebook, faction, watch, {hollow}}));
    CHECK(l.add_signal(storm_call, {SignalKind::Broadcast, "radio_faint", 88103, {0, 900}, 1000, now + 30, 0, {}, faction, delivery}));
}

void loot(Session& s, EntityId cache) {
    stand(s, s.loot.caches().at(cache).position);
    CHECK(s.loot.search(cache, s.simulation));
    while (s.loot.searching()) CHECK(s.tick());
    CHECK(s.loot.last_outcome());
}
void empty(Session& s, ContainerId box) {
    std::vector<ItemId> found;
    for (const auto& [id, item] : s.inventory.physical().items) if (item.location == box) found.push_back(id);
    for (auto id : found) CHECK(s.inventory.transfer_item(id, box, pack));
}

void test_setup_rules() {
    auto s = world();
    auto& l = s->world_ledger;
    const auto w = s->surroundings();
    CHECK(s->tick() && l.buildings().empty() && l.minute() == 0); // Idle by default.
    CHECK(l.add_contact(survivor, {ContactKind::Survivor, "x"}).error == Conflict);
    CHECK(l.start(w, {true, 0}).error == InvalidArgument && l.start(w, {true, 7, 101}).error == InvalidArgument);
    CHECK(l.start(w, {true, 7, 10, -1}).error == InvalidArgument && l.start(w) && l.start(w).error == Conflict);
    CHECK(l.minute() == 720 && l.vehicles().size() == 2 && l.buildings().size() == 1 && l.containers().size() == 2);

    CHECK(l.add_cache(cellar, {{}, pack}, s->inventory).error == InvalidArgument);
    CHECK(l.add_cache(cellar, {{}, cellar_box}, s->inventory) && l.add_cache(hollow, {{}, cellar_box}, s->inventory).error == Conflict);
    CHECK(l.add_note(diary, {"", "", {}}).error == InvalidArgument && l.add_note(diary, {"a\xff", "", {}}).error == InvalidArgument);
    CHECK(l.add_note(diary, {std::string(65, 'a'), "", {}}).error == InvalidArgument);
    CHECK(l.add_note(diary, {"a", "", {NAN, 0}}).error == InvalidArgument && l.add_note(diary, {"a", "", {}, {hollow}}).error == NotFound);
    CHECK(l.add_contact(survivor, {ContactKind::Survivor, "x", 101}).error == InvalidArgument);
    CHECK(l.add_contact(survivor, {ContactKind::Survivor, "x"}));
    const auto contract = [&](Contract c) { return l.add_contract(errand, std::move(c), s->inventory).error; };
    CHECK(contract({faction, "x"}) == NotFound && contract({survivor, "x", Goal::Secure}) == InvalidArgument);
    CHECK(contract({survivor, "x", Goal::Secure, {}, ruin}) == NotFound);
    CHECK(contract({survivor, "x", Goal::Deliver, {}, {}, home_box, "nothing", 1}) == NotFound);
    CHECK(contract({survivor, "x", Goal::Visit, {}, {}, home_box, "plank", 1}) == InvalidArgument);
    CHECK(contract({survivor, "x", Goal::Visit, {}, {}, {}, {}, 0, 0, 0, -1}) == InvalidArgument);
    CHECK(l.add_signal(plain, {SignalKind::Broadcast, "x", 50, {}, 10}).error == InvalidArgument);
    CHECK(l.add_signal(plain, {SignalKind::Broadcast, "x", 500, {}, 0}).error == InvalidArgument);
    CHECK(l.add_signal(plain, {SignalKind::Broadcast, "x", 500, {}, 10, 5, 5}).error == InvalidArgument);
    CHECK(l.add_signal(plain, {SignalKind::Broadcast, "x", 500, {}, 10, 0, 0, diary}).error == NotFound);

    CHECK(l.claim_building(ruin, player, "x").error == NotFound && l.mark_building(ruin, {9, 9}, Occupancy::Infested));
    CHECK(l.claim_building(ruin, player, "x").error == Conflict && l.release_building(ruin).error == Conflict);
    CHECK(l.mark_building(ruin, {9, 9}, Occupancy::Cleared) && l.claim_building(ruin, player, "attic"));
    CHECK(l.claim_building(ruin, survivor, "x").error == Conflict && l.mark_building(ruin, {}, Occupancy::Unknown).error == Conflict);
    CHECK(l.release_building(ruin) && l.buildings().at(ruin).stash_tag.empty() && l.buildings().at(ruin).status == Occupancy::Cleared);
    CHECK(l.link_parts(truck, {spare}, w).error == InvalidArgument && l.link_parts(truck, {{99}}, w).error == NotFound);
    CHECK(l.link_parts(truck, {tire, tire}, w).error == Conflict && l.link_parts({99}, {tire}, w).error == NotFound);
    CHECK(l.link_parts(truck, {tire}, w) && l.link_parts(ev, {tire}, w).error == Conflict);
}

// Nine game days, saved to disk and replaced by the copy twice a day. An uninterrupted run matches.
std::unique_ptr<Session> play(const fs::path& slot, bool reload) {
    auto s = world();
    const auto ledger = [&]() -> const WorldLedger& { return s->world_ledger; };
    CHECK(s->weather.start(4, WeatherState::Clear, s->simulation));
    CHECK(s->world_ledger.start(s->surroundings(), {true, 3, 10, 200}));
    CHECK(s->world_ledger.link_parts(truck, {engine, tire}, s->surroundings()));
    CHECK(s->world_ledger.claim_building(home, player, "tools and planks"));
    CHECK(s->world_ledger.mark_building(ruin, {500, 0}, Occupancy::Cleared));
    CHECK(!ledger().buildings().at(home).secured());
    CHECK(s->shelters.fortify(home, {1}, {1}, s->inventory.revision()));
    CHECK(s->shelters.refuel(home, {2}, s->inventory.revision()));
    CHECK(s->tick() && ledger().buildings().at(home).generator);

    for (int i = 0; i < 200; ++i) CHECK(s->vehicles.drive_step(truck, 10, 0.5, s->simulation) && s->tick());
    Impact hit;
    CHECK(s->combat.strike(tire, {300, 10}, 0, hit) && s->combat.strike(engine, {300, 40}, 0, hit));
    CHECK(s->tick());
    const auto parked = ledger().vehicles().at(truck);
    const auto& live = s->vehicles.vehicles().at(truck);
    CHECK(parked.position == live.position && parked.heading == 0.5 && parked.fuel == live.energy && parked.fuel < 40);
    CHECK(parked.battery == 0 && ledger().vehicles().at(ev).battery == 70 && ledger().vehicles().at(ev).fuel == 0);
    CHECK(parked.tire_damage > 0 && parked.engine_damage > 0 && parked.trunk == ContainerId{100});

    loot(*s, near_cache);
    loot(*s, far_cache);
    CHECK(s->inventory.load(near_box)->slots && s->inventory.load(far_box)->slots);
    CHECK(ledger().containers().at(near_cache).state == Depletion::Partial);
    empty(*s, far_box);
    stand(*s, {});
    CHECK(s->tick() && ledger().containers().at(far_cache).state == Depletion::Emptied);
    const auto emptied = ledger().containers().at(far_cache).last_looted;
    const auto stock = s->loot.zones().at(region).remaining;

    for (int half = 1; half <= 18; ++half) {
        minutes(*s, minutes_per_day / 2);
        CHECK(survival_persistence::save(slot, *s));
        if (reload) {
            std::unique_ptr<Session> copy;
            CHECK(survival_persistence::load(slot, copy) && SessionSnapshot::save(*copy) == SessionSnapshot::save(*s));
            s = std::move(copy);
        }
        const auto& home_now = ledger().buildings().at(home);
        CHECK(home_now.secured() && home_now.owner == player && home_now.stash_tag == "tools and planks" && home_now.stash == home_box);
        CHECK(!home_now.generator && home_now.wear_ppm > 0 && home_now.wear_ppm < ledger().buildings().at(ruin).wear_ppm);
        const auto& still = ledger().vehicles().at(truck);
        CHECK(still.position == parked.position && still.heading == parked.heading && still.fuel == parked.fuel);
        CHECK(still.tire_damage == parked.tire_damage && still.engine_damage == parked.engine_damage && still.parked_since == parked.parked_since);
        // The near place still holds something and the player is there. It never refills.
        CHECK(ledger().containers().at(near_cache).state == Depletion::Partial && s->loot.caches().at(near_cache).searched);
        const bool refilled = !s->loot.caches().at(far_cache).searched;
        CHECK(refilled == (ledger().minute() >= emptied + 3 * minutes_per_day));
        CHECK(refilled == (ledger().containers().at(far_cache).state == Depletion::Untouched));
        for (std::size_t i = 0; i < loot_categories; ++i)
            CHECK(s->loot.zones().at(region).remaining[i] == (refilled ? std::min<Quantity>(30, stock[i] + 3) : stock[i]));
    }
    // The reopened place can be searched again, once.
    CHECK(s->loot.caches().at(far_cache).restocks == 1);
    loot(*s, far_cache);
    CHECK(s->tick() && ledger().containers().at(far_cache).state != Depletion::Untouched);
    CHECK(s->loot.search(far_cache, s->simulation).error == Exhausted);
    CHECK(fs::remove(slot) && fs::remove(fs::path(slot) += ".bak"));
    return s;
}

void test_multi_day(const fs::path& dir) {
    const auto reloaded = play(dir / "a.json", true), straight = play(dir / "b.json", false);
    CHECK(SessionSnapshot::save(*reloaded) == SessionSnapshot::save(*straight));
}

void test_scarcity_rules() {
    const auto run = [](ScarcityRules rules, Vec2 wait) {
        auto s = world();
        CHECK(s->world_ledger.start(s->surroundings(), rules));
        loot(*s, far_cache);
        empty(*s, far_box);
        stand(*s, wait);
        minutes(*s, minutes_per_day + 5);
        return !s->loot.caches().at(far_cache).searched;
    };
    CHECK(run({true, 1}, {}));
    CHECK(!run({true, 1}, {950, 0})); // Too close.
    CHECK(!run({true, 2}, {}) && !run({false, 1}, {}) && !run({}, {}));

    auto s = world(); // Taking more starts the wait again. A container in use never refills.
    CHECK(s->loot.restock(far_cache, 10).error == Conflict && s->loot.restock({99}, 10).error == NotFound);
    CHECK(s->loot.restock(far_cache, 0).error == InvalidArgument && s->world_ledger.start(s->surroundings(), {true, 1}));
    loot(*s, far_cache);
    stand(*s, {});
    CHECK(s->tick());
    const auto first = s->world_ledger.containers().at(far_cache).last_looted;
    minutes(*s, 60);
    CHECK(s->loot.restock(far_cache, 10).error == Conflict);
    empty(*s, far_box);
    CHECK(s->tick() && s->world_ledger.containers().at(far_cache).last_looted >= first + 60);
}

void test_radio_and_notes() {
    auto s = world();
    CHECK(s->world_ledger.start(s->surroundings()));
    stories(*s);
    auto& l = s->world_ledger;
    CHECK(l.tune(100000, s->simulation).error == NotFound && l.journal().empty());
    CHECK(l.accept(errand).error == NotFound && !l.known_position(cellar)); // Nothing leaks before discovery.

    CHECK(l.tune(88100, s->simulation)); // The faint station starts later.
    CHECK(l.signals().at(plain).decoded && !l.signals().at(storm_call).heard && l.contacts().at(survivor).met);
    CHECK(l.contracts().at(errand).state == ContractState::Offered && l.journal().size() == 2);
    CHECK(l.tune(88100, s->simulation) && l.journal().size() == 2); // No duplicates.

    CHECK(l.tune(121495, s->simulation) && l.signals().at(coded).heard && !l.signals().at(coded).decoded);
    CHECK(!l.contacts().at(faction).met && !l.known_position(hollow) && l.contracts().at(watch).state == ContractState::Hidden);
    CHECK(l.read_note(codebook, s->simulation).error == Conflict); // Out of reach.
    stand(*s, {10, 0});
    CHECK(l.read_note(codebook, s->simulation) && l.signals().at(coded).decoded); // Old recordings make sense now.
    CHECK(l.known_position(hollow) == Vec2{60, 0} && l.contracts().at(watch).state == ContractState::Offered);
    const auto count = l.journal().size();
    CHECK(count == 6 && l.read_note(codebook, s->simulation) && l.journal().size() == count);

    stand(*s, {20, 0});
    CHECK(l.read_note(diary, s->simulation) && l.known_position(cellar) == Vec2{40, 0} && l.journal().size() == count + 2);
    CHECK(l.open_cache(cellar, s->simulation).error == Conflict);
    stand(*s, {40, 0});
    CHECK(l.open_cache(cellar, s->simulation) && l.open_cache(cellar, s->simulation).error == Exhausted);
    CHECK(l.journal().size() == count + 2 && s->inventory.load(cellar_box)->slots == 1);

    // Storms halve the range. The station 900 m away is lost until they pass.
    minutes(*s, 31);
    CHECK(s->simulation.set_weather(WeatherState::Storm) && l.tune(88103, s->simulation).error == NotFound);
    CHECK(s->simulation.set_weather(WeatherState::Clear) && l.tune(88103, s->simulation) && l.signals().at(storm_call).heard);
    s->simulation.clear_actor();
    CHECK(l.tune(88103, s->simulation).error == Conflict);

    auto lucky = world(); // A cache found without any clue.
    CHECK(lucky->world_ledger.start(lucky->surroundings()));
    stories(*lucky);
    stand(*lucky, {60, 0});
    CHECK(lucky->world_ledger.open_cache(hollow, lucky->simulation) && lucky->world_ledger.known_position(hollow));
    CHECK(lucky->world_ledger.journal() == std::vector<JournalEntry>{{JournalKind::Cache, hollow, 720}});
}

void test_contracts() {
    CHECK(standing_band(-60) == Standing::Hostile && standing_band(-20) == Standing::Wary && standing_band(0) == Standing::Neutral);
    CHECK(standing_band(20) == Standing::Friendly && standing_band(60) == Standing::Trusted);
    const auto ready = [] {
        auto s = world();
        CHECK(s->world_ledger.start(s->surroundings()));
        stories(*s);
        minutes(*s, 31);
        CHECK(s->world_ledger.tune(88101, s->simulation));
        stand(*s, {10, 0});
        CHECK(s->world_ledger.read_note(codebook, s->simulation) && s->world_ledger.tune(121500, s->simulation));
        return s;
    };
    const auto state = [](const Session& s, EntityId id) { return s.world_ledger.contracts().at(id).state; };
    const auto standing = [](const Session& s, EntityId id) { return s.world_ledger.contacts().at(id).standing; };
    using enum ContractState;

    auto s = ready();
    auto& l = s->world_ledger;
    CHECK(l.complete(errand, s->surroundings()).error == Conflict); // Not accepted.
    CHECK(l.accept(errand) && l.accept(errand).error == Conflict && l.complete(errand, s->surroundings()).error == Conflict);
    stand(*s, {95, 0});
    CHECK(l.complete(errand, s->surroundings()) && standing(*s, survivor) == 20 && standing_band(20) == Standing::Friendly);
    CHECK(l.complete(errand, s->surroundings()).error == Conflict && standing(*s, survivor) == 20);

    CHECK(l.accept(watch) && l.complete(watch, s->surroundings()).error == Conflict);
    CHECK(l.mark_building(ruin, {500, 0}, Occupancy::Cleared) && l.complete(watch, s->surroundings()));
    CHECK(standing(*s, faction) == 25);

    CHECK(l.accept(delivery));
    stand(*s, {});
    CHECK(l.complete(delivery, s->surroundings()).error == Exhausted && s->inventory.find_item({3})->count == 6);
    CHECK(s->inventory.transfer_item({3}, pack, home_box) && s->inventory.transfer_item({4}, pack, home_box));
    CHECK(l.complete(delivery, s->surroundings()) && standing_band(standing(*s, faction)) == Standing::Friendly);
    CHECK(!s->inventory.find_item({3}) && s->inventory.find_item({4})->count == 1);

    s = ready(); // Accepted work that runs out costs standing, once. An ignored offer costs nothing.
    CHECK(s->world_ledger.accept(delivery));
    minutes(*s, 59);
    CHECK(state(*s, delivery) == Accepted);
    minutes(*s, 2);
    CHECK(state(*s, delivery) == Failed && standing(*s, faction) == -40);
    minutes(*s, 600);
    CHECK(state(*s, errand) == Lapsed && standing(*s, survivor) == 0 && standing(*s, faction) == -40);
    CHECK(s->world_ledger.accept(errand).error == Conflict && state(*s, watch) == Offered);
    CHECK(s->world_ledger.adjust_standing(faction, -20) && s->world_ledger.accept(watch).error == Conflict); // Hostile.
    CHECK(s->world_ledger.adjust_standing(faction, -200) && standing(*s, faction) == -100);

    s = ready(); // Declining is free, before or after accepting.
    CHECK(s->world_ledger.accept(delivery) && s->world_ledger.decline(delivery) && s->world_ledger.decline(errand));
    CHECK(s->world_ledger.decline(errand).error == Conflict);
    minutes(*s, 100);
    CHECK(state(*s, delivery) == Declined && standing(*s, faction) == -15 && standing(*s, survivor) == 0);

    s = world(); // An offer that ended before anyone heard it never surfaces.
    CHECK(s->world_ledger.start(s->surroundings()));
    stories(*s);
    minutes(*s, 601);
    CHECK(s->world_ledger.tune(88100, s->simulation) && state(*s, errand) == Hidden && s->world_ledger.accept(errand).error == NotFound);
}

std::uint64_t checksum(const json::Value& payload) {
    std::uint64_t sum = 14695981039346656037ULL;
    for (unsigned char c : json::serialize(payload)) sum = (sum ^ c) * 1099511628211ULL;
    return sum;
}

void test_save() {
    auto s = world();
    CHECK(s->world_ledger.start(s->surroundings()) && s->world_ledger.link_parts(truck, {tire, engine}, s->surroundings()));
    stories(*s);
    auto& l = s->world_ledger;
    CHECK(l.claim_building(home, player, "réserve") && l.tune(88100, s->simulation) && l.tune(121500, s->simulation) && l.accept(errand));
    stand(*s, {20, 0});
    CHECK(l.read_note(diary, s->simulation));

    // Commands after the last step are part of the save. Both sessions then continue alike.
    std::unique_ptr<Session> copy;
    CHECK(SessionSnapshot::load(SessionSnapshot::save(*s), copy) && SessionSnapshot::save(*copy) == SessionSnapshot::save(*s));
    for (auto* each : {s.get(), copy.get()}) {
        minutes(*each, 130);
        stand(*each, {10, 0});
        CHECK(each->world_ledger.read_note(codebook, each->simulation));
    }
    CHECK(l.contracts().at(errand).state == ContractState::Failed && SessionSnapshot::save(*copy) == SessionSnapshot::save(*s));
    CHECK(l.accept(delivery).error == NotFound && l.accept(watch));

    // The co-op record split carries the ledger to a trusted replica.
    ReplicationAuthority authority;
    ReplicaState remote;
    CHECK(apply_delta(encode_delta({}, authority.full(*s)), remote) && restore_session(remote, copy));
    CHECK(SessionSnapshot::save(*copy) == SessionSnapshot::save(*s));

    const auto good = LedgerSave::save(l);
    WorldLedger target = l;
    CHECK(LedgerSave::load(good, target, s->surroundings()) && LedgerSave::save(target) == good);
    using json::Array;
    using json::Object;
    const auto reject = [&](auto edit, ErrorCode expected = InvalidSave) {
        auto root = json::parse(good).as<Object>();
        edit(root);
        CHECK(LedgerSave::load(json::serialize(root), target, s->surroundings()).error == expected && LedgerSave::save(target) == good);
    };
    const auto field = [&](const char* list, std::size_t index, const char* key, json::Value value) {
        reject([&](Object& o) {
            auto& r = std::get<Object>(std::get<Array>(o.at(list).data).at(index).data);
            CHECK(r.contains(key));
            r[key] = value;
        });
    };
    reject([](Object& o) { o["schema_version"] = 2; }, UnsupportedVersion);
    reject([](Object& o) { o["active"] = false; }); // Idle, yet full.
    reject([](Object& o) { o["extra"] = 1; });
    reject([](Object& o) { o["minute"] = ~0ULL; });
    reject([](Object& o) { std::get<Object>(o["rules"].data)["quiet_days"] = 0; });
    for (const char* list : {"containers", "buildings", "vehicles", "caches", "notes", "contacts", "contracts", "signals", "journal"}) {
        reject([&](Object& o) { auto& a = std::get<Array>(o.at(list).data); a.push_back(a.front()); }); // Duplicate.
        reject([&](Object& o) { std::get<Array>(o.at(list).data).emplace_back(Object{{"id", 5}}); });
        reject([&](Object& o) { o[list] = nullptr; });
    }
    reject([](Object& o) { std::get<Array>(o["journal"].data).pop_back(); }); // A discovery went missing.
    reject([](Object& o) { std::get<Array>(o["journal"].data)[0] = Array{0, codebook.value, ~0ULL}; });
    field("containers", 0, "id", 999);
    field("containers", 0, "state", 3);
    field("containers", 0, "last_looted", 1000000);
    field("buildings", 0, "wear_ppm", 1000001);
    field("buildings", 0, "stash", 6);
    field("buildings", 0, "stash_tag", std::string(65, 'a'));
    field("buildings", 0, "openings", Array{Array{1, 0, 101, 0, 0}});
    field("buildings", 1, "charge_wh", 5.0); // No live site there.
    field("vehicles", 0, "trunk", 102);
    field("vehicles", 0, "fuel", -1.0);
    field("vehicles", 0, "tire_damage", 101.0);
    field("vehicles", 0, "parts", Array{spare.value});
    field("vehicles", 1, "parts", Array{tire.value}); // Already on the truck.
    field("caches", 0, "position", Array{1e10, 0.0});
    field("caches", 0, "revealed", false);
    field("notes", 0, "read", false);
    field("notes", 1, "reveals", Array{1234});
    field("contacts", 0, "standing", -101);
    field("contacts", 0, "standing", 0.5);
    field("contracts", 0, "state", 7);
    field("contracts", 1, "deadline", 5);
    field("contracts", 2, "item", "nothing");
    field("signals", 0, "decoded", false);
    field("signals", 0, "khz", 1);
}

// Older snapshots load with an idle ledger that can then be started.
void test_schemas() {
    auto s = world();
    minutes(*s, 1);
    auto root = json::parse(SessionSnapshot::save(*s)).as<json::Object>();
    CHECK(root.at("schema_version").uint() == 4);
    auto& payload = std::get<json::Object>(root.at("payload").data);
    const auto as_schema = [&](unsigned version, std::initializer_list<const char*> missing) {
        for (const char* name : missing) CHECK(payload.erase(name) == 1);
        root["schema_version"] = version;
        root["checksum"] = checksum(payload);
        return json::serialize(root);
    };
    const auto idle = [&](const std::string& bytes, std::size_t places) {
        std::unique_ptr<Session> old;
        CHECK(SessionSnapshot::load(bytes, old) && !old->world_ledger.active());
        CHECK(old->world_ledger.start(old->surroundings()) && old->tick());
        CHECK(old->world_ledger.containers().size() == places && old->world_ledger.vehicles().size() == 2);
        std::unique_ptr<Session> again;
        CHECK(SessionSnapshot::load(SessionSnapshot::save(*old), again) && SessionSnapshot::save(*again) == SessionSnapshot::save(*old));
    };
    std::unique_ptr<Session> out;
    const auto mislabelled = as_schema(3, {});
    CHECK(SessionSnapshot::load(mislabelled, out).error == InvalidSave); // Schema 3 has no ledger.
    idle(as_schema(3, {"world_ledger"}), 2);
    CHECK(SessionSnapshot::load(as_schema(4, {}), out).error == InvalidSave);
    idle(as_schema(2, {"weapons", "tactics"}), 2);
    idle(as_schema(1, {"weather", "loot", "crafting", "director"}), 0);
    CHECK(SessionSnapshot::load(as_schema(5, {}), out).error == UnsupportedVersion);
}
} // namespace

int main() {
    const auto dir = fs::current_path() / ("ledger-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(fs::create_directory(dir));
    test_setup_rules();
    test_multi_day(dir);
    test_scarcity_rules();
    test_radio_and_notes();
    test_contracts();
    test_save();
    test_schemas();
    CHECK(fs::remove(dir));
}
