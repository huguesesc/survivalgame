#include "session_fixture.hpp"
#include "survival_core/json.hpp"
#include "survival_persistence/atomic_save.hpp"

#include <chrono>
#include <fstream>

using namespace survival_core;
namespace fs = std::filesystem;
namespace disk = survival_persistence;

void write_bytes(const fs::path& path, std::string_view bytes) {
    std::ofstream out(path, std::ios::binary);
    out << bytes;
    out.close();
    CHECK(out);
}

std::uint64_t checksum(const json::Value& payload) {
    std::uint64_t sum = 14695981039346656037ULL;
    for (unsigned char c : json::serialize(payload)) sum = (sum ^ c) * 1099511628211ULL;
    return sum;
}

// Every Package 10 world busy at once, saved to disk and continued by a second session.
void test_world_systems(const fs::path& slot) {
    Session s;
    PhysicalInventory inv;
    inv.definitions = world_items();
    inv.containers = {{{1}, {ContainerKind::WorldContainer, 200000, 300000, 60}},
                      {{2}, {ContainerKind::PlayerRig, 40000, 60000, 20}},
                      {{3}, {ContainerKind::WorldContainer, 200000, 300000, 60}}};
    inv.items = {{{1}, {"plank", {1}, 5}}, {{2}, {"nails", {1}, 20}}, {{3}, {"multitool", {2}, 1, {}, 0, 0.7}}};
    CHECK(InventoryWorld::create(std::move(inv), s.inventory));
    CHECK(s.simulation.set_actor({{1}, {}}) && s.combat.add_patient({1}));
    ShelterSite site{ShelterKind::OccupiedBuilding, {1}, {}, 12, 1, 2, {500, 100, 50, true, true}};
    site.openings[{1}] = {Opening::Window, 100};
    CHECK(s.shelters.add_site({1}, site));
    CHECK(s.weather.start(8, WeatherState::Rain, s.simulation) && s.loot.start(8));
    CHECK(s.loot.add_zone({1}, {9, 9, 9, 9, 9, 9}) && s.loot.add_cache({1}, {{1}, Archetype::RuralAgricultural, {3}, {1, 0}, 20}));
    CHECK(s.director.start(8, 1000) && s.director.add_cluster({50, 0}, 6) && s.director.add_cluster({400, 0}, 9));
    CHECK(s.loot.search({1}, s.simulation));
    CHECK(s.tactics.start(8) && s.tactics.add_cover({{30, 5}, 3.14}) && s.tactics.add_wall({{10, 10}, {20, 10}}));
    AgentId guard;
    CHECK(s.tactics.add_hostile({.position = {60, 20}, .route = {{60, 20}, {60, -20}}}, s.combat, guard));
    CHECK(s.crafting.start({RecipeId::ReinforceBarricade, {2}, {1}, {}, {1}}, s.workshop()));
    CHECK(s.world_ledger.start(s.surroundings()) && s.world_ledger.claim_building({1}, {1}, "home"));
    CHECK(s.world_ledger.add_note({1}, {"note_test", "", {}}));
    std::unique_ptr<Session> copy;
    for (int i = 0; i < 20; ++i) {
        if (i == 10) CHECK(s.world_ledger.read_note({1}, s.simulation));
        steps(s, 47, {1});
        CHECK(disk::save(slot, s) && disk::load(slot, copy));
        CHECK(SessionSnapshot::save(*copy) == SessionSnapshot::save(s));
        if (i == 5) CHECK(copy->loot.searching() && copy->crafting.job() && copy->director.agents().size() == 6);
        CHECK(s.tick({1}) && copy->tick({1}));
        CHECK(SessionSnapshot::save(*copy) == SessionSnapshot::save(s));
    }
    CHECK(s.loot.caches().at({1}).searched && !s.crafting.job());
    CHECK(s.shelters.sites().at({1}).openings.at({1}).reinforcement == ShelterWorld::reinforced);
    CHECK(copy->world_ledger.buildings().at({1}).openings == s.shelters.sites().at({1}).openings);
    CHECK(copy->world_ledger.containers().at({1}).state != Depletion::Untouched && copy->world_ledger.journal().size() == 1);

    // One damaged world rejects the whole snapshot, even under a valid checksum.
    const auto good = SessionSnapshot::save(s);
    for (const char* world : {"weather", "loot", "crafting", "director", "weapons", "tactics", "world_ledger"}) {
        auto root = json::parse(good).as<json::Object>();
        auto& payload = std::get<json::Object>(root.at("payload").data);
        payload[world] = json::Object{{"schema_version", 1}};
        root["checksum"] = checksum(payload);
        CHECK(SessionSnapshot::load(json::serialize(root), copy).error == ErrorCode::InvalidSave);
        payload.erase(world);
        root["checksum"] = checksum(payload);
        CHECK(SessionSnapshot::load(json::serialize(root), copy).error == ErrorCode::InvalidSave);
    }
}

// Schema 3 has no world ledger. Schema 2 also lacks weapons and tactics. Schema 1 also lacks weather, loot, crafting and the director.
// All load with the missing worlds idle.
void test_older_schemas() {
    Session s;
    populate(s);
    steps(s, 30, {1});
    auto root = json::parse(SessionSnapshot::save(s)).as<json::Object>();
    auto& payload = std::get<json::Object>(root.at("payload").data);
    std::unique_ptr<Session> previous, old;
    CHECK(payload.erase("world_ledger") == 1);
    root["schema_version"] = 3;
    root["checksum"] = checksum(payload);
    CHECK(SessionSnapshot::load(json::serialize(root), previous) && !previous->world_ledger.active());
    CHECK(SessionSnapshot::save(*previous) == SessionSnapshot::save(s));
    for (const char* world : {"weapons", "tactics"}) CHECK(payload.erase(world) == 1);
    root["schema_version"] = 2;
    root["checksum"] = checksum(payload);
    CHECK(SessionSnapshot::load(json::serialize(root), previous) && !previous->tactics.active());
    CHECK(SessionSnapshot::save(*previous) == SessionSnapshot::save(s));
    for (const char* world : {"weather", "loot", "crafting", "director"}) CHECK(payload.erase(world) == 1);
    root["schema_version"] = 1;
    root["checksum"] = checksum(payload);
    CHECK(SessionSnapshot::load(json::serialize(root), old));
    CHECK(!old->weather.active() && !old->director.active() && old->loot.caches().empty() && !old->crafting.job());
    steps(s, 30, {1});
    steps(*old, 30, {1});
    CHECK(SessionSnapshot::save(*old) == SessionSnapshot::save(s));
    root["schema_version"] = 5;
    CHECK(SessionSnapshot::load(json::serialize(root), old).error == ErrorCode::UnsupportedVersion);
}

int main() {
    auto dir = fs::current_path() / ("slot-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(fs::create_directory(dir));
    const auto slot = dir / "shelter.json";
    const auto backup = dir / "shelter.json.bak";
    const auto tmp = dir / "shelter.json.tmp";
    test_world_systems(dir / "world.json");
    CHECK(fs::remove(dir / "world.json") && fs::remove(dir / "world.json.bak"));
    test_older_schemas();

    Session s;
    populate(s);
    CHECK(s.combat.add_patient({1}));
    CHECK(s.combat.wound({1},BodyZone::LeftArm,{50,20}));
    CHECK(s.vehicles.add_vehicle({2},{VehicleKind::QuietEv,{4},{5},50}));
    CHECK(s.shelters.fortify({1},{1},{1},s.inventory.revision()));
    CHECK(s.shelters.refuel({1},{2},s.inventory.revision()));
    CHECK(s.simulation.tick(0.017));
    std::unique_ptr<Session> loaded, stale;
    CHECK(disk::load(slot, loaded).error == ErrorCode::NotFound);
    for (int i = 0; i < 20; ++i) {
        steps(s, 5, {1});
        CHECK(disk::save(slot,s));
        CHECK(disk::load(slot,loaded));
        CHECK(SessionSnapshot::save(*loaded) == SessionSnapshot::save(s));
        CHECK(loaded->tick({1}) && s.tick({1}));
        CHECK(SessionSnapshot::save(*loaded) == SessionSnapshot::save(s));
        if (i == 0) CHECK(disk::load(slot,stale));
    }
    CHECK(s.generation == 20 && !fs::exists(tmp));
    CHECK(disk::save(slot,*stale).error == ErrorCode::Conflict);
    Session older;
    older.generation = 20;
    CHECK(disk::save(slot,older).error == ErrorCode::Conflict);

    const auto intact = SessionSnapshot::save(*loaded);
    auto root = json::parse(intact).as<json::Object>();
    auto& payload = std::get<json::Object>(root.at("payload").data);
    payload["generation"] = 21;
    const auto corrupted = json::serialize(root);
    CHECK(!SessionSnapshot::load(corrupted, loaded)); // Valid data with a stale checksum.
    payload["generation"] = 20;
    auto& physiology = std::get<json::Object>(payload.at("physiology").data);
    physiology["inventory_revision"] = 99;
    root["checksum"] = checksum(payload);
    CHECK(!SessionSnapshot::load(json::serialize(root), loaded));
    CHECK(SessionSnapshot::save(*loaded) == intact);

    CHECK(disk::load(slot, loaded));
    const auto latest = SessionSnapshot::save(*loaded);
    CHECK(fs::create_directory(tmp));
    CHECK(!disk::save(slot,s) && s.generation == 20);
    CHECK(fs::remove(tmp));
    CHECK(disk::load(slot,loaded) && SessionSnapshot::save(*loaded) == latest);
    write_bytes(tmp, "interrupted");
    CHECK(disk::save(slot,s));
    write_bytes(slot, "{");
    CHECK(disk::load(slot,loaded) && SessionSnapshot::save(*loaded) == latest);
    CHECK(disk::save(slot,*loaded)); // Never rotate the truncated primary over the good backup.
    write_bytes(slot, corrupted);
    CHECK(disk::load(slot,loaded) && SessionSnapshot::save(*loaded) == latest);
    write_bytes(backup, "bad");
    CHECK(!disk::load(slot,loaded) && SessionSnapshot::save(*loaded) == latest);
    CHECK(!disk::save(slot,*loaded));
    CHECK(fs::remove(slot) && fs::remove(backup) && fs::remove(dir));
}
