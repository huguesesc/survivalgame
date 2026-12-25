#include "check.hpp"
#include "survival_core/json.hpp"
#include "survival_core/session_snapshot.hpp"

#include <cmath>
#include <set>

using namespace survival_core;
using enum ErrorCode;

namespace {
constexpr EntityId village{1};

// One cache per entry, 10 m apart along X. Storage and cache share an ID.
std::unique_ptr<Session> region(const std::vector<Archetype>& kinds, LootStock stock, std::uint64_t seed = 5) {
    auto s = std::make_unique<Session>();
    PhysicalInventory inv;
    inv.definitions = world_items();
    for (std::uint64_t i = 1; i <= kinds.size(); ++i)
        inv.containers[{i}] = {ContainerKind::WorldContainer, 200000, 300000, 60};
    CHECK(InventoryWorld::create(std::move(inv), s->inventory));
    CHECK(s->simulation.set_actor({{1}, {}}) && s->loot.start(seed) && s->loot.add_zone(village, stock));
    for (std::uint64_t i = 1; i <= kinds.size(); ++i)
        CHECK(s->loot.add_cache({i}, {village, kinds[i - 1], {i}, {10. * static_cast<double>(i), 0}}));
    return s;
}
void stand(Session& s, double x) { CHECK(s.simulation.set_actor({{1}, {x, 0}})); }
unsigned search(Session& s, std::uint64_t id) {
    stand(s, 10. * static_cast<double>(id));
    CHECK(s.loot.search({id}, s.simulation));
    unsigned steps = 0;
    while (s.loot.searching()) {
        CHECK(s.tick() && ++steps < 5000);
    }
    CHECK(s.loot.last_outcome());
    return steps;
}
Quantity found(const Session& s) {
    Quantity n = 0;
    for (const auto& [id, item] : s.inventory.physical().items) n += item.count;
    return n;
}
Quantity taken(const Session& s) {
    Quantity n = 0;
    const auto& z = s.loot.zones().at(village);
    for (std::size_t i = 0; i < loot_categories; ++i) n += z.initial[i] - z.remaining[i];
    return n;
}

void test_setup_rules() {
    CHECK(archetype_for_template("townhouse_row") == Archetype::Residential);
    CHECK(archetype_for_template("barn_or_warehouse") == Archetype::RuralAgricultural);
    CHECK(archetype_for_template("civic_or_abbey") == Archetype::CivicIndustrial);
    CHECK(archetype_for_template("shed_outbuilding") == Archetype::RuinShed && !archetype_for_template("castle"));

    auto s = region({Archetype::Residential}, {10, 10, 10, 10, 10, 10});
    auto& loot = s->loot;
    CHECK(loot.start(9).error == Conflict); // The seed is fixed once caches exist.
    CHECK(loot.add_zone(village, {}).error == Conflict && loot.add_zone({}, {}).error == InvalidArgument);
    CHECK(loot.add_zone({2}, {~0ULL}).error == InvalidArgument);
    CHECK(loot.add_cache({2}, {village, Archetype::Residential, {1}}).error == Conflict);       // Shared storage.
    CHECK(loot.add_cache({2}, {village, Archetype::Residential, {9}}).error == InvalidArgument); // No storage.
    CHECK(loot.add_cache({2}, {village, static_cast<Archetype>(9), {1}}).error == InvalidArgument);
    CHECK(loot.add_cache({2}, {village, Archetype::Residential, {1}, {}, 0}).error == InvalidArgument);
    CHECK(loot.add_cache({2}, {{8}, Archetype::Residential, {1}}).error == NotFound);
}

void test_search_flow() {
    auto s = region({Archetype::Residential, Archetype::Commercial}, {50, 50, 50, 50, 50, 50});
    CHECK(s->loot.search({9}, s->simulation).error == NotFound);
    CHECK(s->loot.search({1}, s->simulation).error == Conflict); // Out of reach.
    stand(*s, 10);
    CHECK(s->loot.search({1}, s->simulation) && s->loot.search({1}, s->simulation).error == Conflict);
    CHECK(s->tick() && s->loot.searching()->progress > 0);
    stand(*s, 15); // Walking away costs only time.
    CHECK(s->tick() && !s->loot.searching() && s->loot.last_outcome().error == Conflict);
    CHECK(!s->loot.caches().at({1}).searched && found(*s) == 0 && taken(*s) == 0);
    stand(*s, 10);
    CHECK(s->loot.search({1}, s->simulation));
    s->loot.cancel();
    CHECK(!s->loot.searching());

    search(*s, 1);
    CHECK(found(*s) > 0 && found(*s) == taken(*s));
    const auto after = found(*s);
    CHECK(s->loot.search({1}, s->simulation).error == Exhausted && found(*s) == after);
    search(*s, 2);
    CHECK(found(*s) == taken(*s) && found(*s) > after);
}

void test_light_and_fatigue() {
    const LootCache cache{village, Archetype::Residential, {1}};
    Simulation day, night;
    CHECK(day.configure_clock(120, 12) && night.configure_clock(120, 0));
    for (auto* sim : {&day, &night}) CHECK(sim->set_actor({{1}, {}}));
    const auto seconds = [&](const Simulation& sim, double fatigue = 0) {
        Vitals v;
        v.fatigue = fatigue;
        return LootWorld::search_seconds(cache, sim, v);
    };
    CHECK(seconds(night) > seconds(day) && seconds(day, 1) > seconds(day));
    const double dark = seconds(night);
    CHECK(night.set_actor({{1}, {}, Stance::Standing, false, true}));
    const double glow = seconds(night);
    CHECK(night.set_actor({{1}, {}, Stance::Standing, true}));
    CHECK(seconds(night) < glow && glow < dark && seconds(night) > cache.base_seconds);
}

void test_determinism_and_depletion() {
    const std::vector<Archetype> street(40, Archetype::Residential);
    const LootStock scarce{30, 10, 40, 0, 0, 3};
    auto a = region(street, scarce), b = region(street, scarce), c = region(street, scarce, 6);
    for (std::uint64_t i = 1; i <= street.size(); ++i) for (auto* s : {&a, &b, &c}) search(**s, i);
    CHECK(SessionSnapshot::save(*a) == SessionSnapshot::save(*b));
    CHECK(InventorySave::save(a->inventory) != InventorySave::save(c->inventory));
    // Finite stock. Nothing is found beyond it and nothing refills it.
    CHECK(found(*a) == taken(*a) && taken(*a) <= 83);
    const auto& zone = a->loot.zones().at(village);
    CHECK(zone.abundance(LootCategory::Material) < 0.5 && zone.abundance(LootCategory::Fuel) == 0);
    const auto left = zone.remaining;
    for (int i = 0; i < 2000; ++i) CHECK(a->tick());
    CHECK(zone.remaining == left);

    auto rich = region(street, {9999, 9999, 9999, 9999, 9999, 9999});
    for (std::uint64_t i = 1; i <= street.size(); ++i) search(*rich, i);
    CHECK(found(*rich) > found(*a)); // Stripped regions yield less.
}

void test_archetypes() {
    const auto kinds = [](Archetype archetype) {
        auto s = region(std::vector<Archetype>(40, archetype), {9999, 9999, 9999, 9999, 9999, 9999});
        for (std::uint64_t i = 1; i <= 40; ++i) search(*s, i);
        std::set<std::string> out;
        for (const auto& [id, item] : s->inventory.physical().items) {
            out.insert(item.definition);
            CHECK(item.condition > 0 && item.condition <= 1);
        }
        return out;
    };
    const auto home = kinds(Archetype::Residential), farm = kinds(Archetype::RuralAgricultural),
               shop = kinds(Archetype::Commercial), civic = kinds(Archetype::CivicIndustrial), ruin = kinds(Archetype::RuinShed);
    CHECK(home.contains("cooked_food") && !home.contains("fuel") && !home.contains("ammo"));
    CHECK(farm.contains("fuel") && farm.contains("rubber_patch") && !farm.contains("saline"));
    CHECK(shop.contains("saline") && civic.contains("cleaning_kit") && civic.contains("ammo"));
    CHECK(ruin.contains("scrap_metal") && !ruin.contains("cooked_food"));
}

void test_save() {
    auto s = region({Archetype::Residential, Archetype::RuralAgricultural}, {20, 20, 20, 20, 20, 20});
    search(*s, 1);
    stand(*s, 20);
    CHECK(s->loot.search({2}, s->simulation));
    for (int i = 0; i < 50; ++i) CHECK(s->tick());
    std::unique_ptr<Session> copy;
    CHECK(SessionSnapshot::load(SessionSnapshot::save(*s), copy) && copy->loot.searching());
    while (s->loot.searching()) {
        CHECK(s->tick() && copy->tick());
    }
    CHECK(!copy->loot.searching() && SessionSnapshot::save(*copy) == SessionSnapshot::save(*s));
    CHECK(found(*copy) == taken(*copy));

    const auto good = LootSave::save(s->loot);
    LootWorld w(s->inventory);
    CHECK(LootSave::load(good, w) && LootSave::save(w) == good);
    const auto reject = [&](auto edit) {
        auto root = json::parse(good).as<json::Object>();
        edit(root);
        CHECK(!LootSave::load(json::serialize(root), w) && LootSave::save(w) == good);
    };
    reject([](json::Object& o) { o["inventory_revision"] = 99; });
    reject([](json::Object& o) { o["search"] = json::Object{{"cache", 1}, {"progress", 0.5}}; }); // Already searched.
    reject([](json::Object& o) { // More left than the region ever had.
        std::get<json::Object>(std::get<json::Array>(o["zones"].data)[0].data)["remaining"] =
            json::Array{21, 20, 20, 20, 20, 20};
    });
    reject([](json::Object& o) { std::get<json::Object>(std::get<json::Array>(o["caches"].data)[0].data)["zone"] = 7; });
}
} // namespace

int main() {
    test_setup_rules();
    test_search_flow();
    test_light_and_fatigue();
    test_determinism_and_depletion();
    test_archetypes();
    test_save();
}
