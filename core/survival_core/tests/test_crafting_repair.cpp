#include "check.hpp"
#include "survival_core/json.hpp"
#include "survival_core/loot.hpp"
#include "survival_core/session_snapshot.hpp"

#include <cmath>

using namespace survival_core;
using enum ErrorCode;
using enum RecipeId;

namespace {
constexpr EntityId home{1}, window{1}, door{2}, tire{50}, glass{51};
constexpr ContainerId store{1}, rig{2};
constexpr ItemId weapon{20}, tool{21}, kit{22};

struct Shop {
    std::unique_ptr<Session> s = std::make_unique<Session>();
    explicit Shop(double charge_wh = 500) {
        PhysicalInventory inv;
        inv.definitions = world_items();
        inv.containers[store] = {ContainerKind::WorldContainer, 200000, 300000, 60};
        inv.containers[rig] = {ContainerKind::PlayerRig, 40000, 60000, 20};
        inv.items = {{{1}, {"cloth", rig, 3}}, {{2}, {"cloth", store, 10}}, {{3}, {"plank", store, 6}},
                     {{4}, {"dirty_water", rig, 3}}, {{5}, {"purification_tablet", store, 2}},
                     {{6}, {"scrap_metal", store, 4}}, {{7}, {"duct_tape", store, 3}}, {{8}, {"nails", store, 40}},
                     {{9}, {"rubber_patch", rig, 2}}, {weapon, {"sidearm", rig, 1, {}, 0, 0.5}},
                     {tool, {"multitool", rig, 1, {}, 0, 0.5}}, {kit, {"cleaning_kit", rig}}};
        CHECK(InventoryWorld::create(std::move(inv), s->inventory));
        CHECK(s->simulation.configure_clock(120, 0) && s->simulation.set_actor({{1}, {}})); // Night, no solar.
        ShelterSite site{ShelterKind::OccupiedBuilding, store, {}, 12, 1, 2, {0, 500, charge_wh, false, true}};
        site.openings[window] = {Opening::Window, 100};
        site.openings[door] = {Opening::Door};
        CHECK(s->shelters.add_site(home, site));
        CHECK(s->combat.add_component(tire, ComponentKind::VehicleTire, Material::SheetMetal, 1));
        CHECK(s->combat.add_component(glass, ComponentKind::VehicleGlass, Material::Glass, 1));
        CHECK(s->tick(home));
    }
    Quantity total(std::string_view name) const {
        Quantity n = 0;
        for (const auto& [id, item] : s->inventory.physical().items) if (item.definition == name) n += item.count;
        return n;
    }
    ErrorCode start(CraftRequest r) const { return s->crafting.start(r, s->workshop()).error; }
    unsigned finish(EntityId site = home) const {
        unsigned n = 0;
        while (s->crafting.job()) {
            CHECK(s->tick(site) && ++n < 5000);
        }
        return n;
    }
    void make(CraftRequest r) const {
        CHECK(start(r) == Ok);
        CHECK(finish() == recipes()[static_cast<std::size_t>(r.recipe)].seconds * 20);
        CHECK(s->crafting.last_outcome());
    }
};

void test_catalog() {
    const auto items = world_items();
    for (std::size_t i = 0; i < recipe_count; ++i) {
        const auto& r = recipes()[i];
        CHECK(static_cast<std::size_t>(r.id) == i && r.seconds > 0 && !r.name.empty());
        for (const auto& need : r.ingredients) CHECK(!need.count || items.contains(std::string(need.definition)));
        for (auto name : {r.tool, r.output}) CHECK(name.empty() || items.contains(std::string(name)));
    }
}

void test_field_recipes() {
    Shop shop;
    shop.make({Bandage, rig});
    CHECK(shop.total("bandage") == 1 && shop.total("cloth") == 11);
    CHECK(shop.s->inventory.find_item({1})->count == 1); // The rig is spent before the storage.
    shop.make({Splint, rig, home});
    CHECK(shop.total("splint") == 1 && shop.total("plank") == 5 && shop.total("cloth") == 10);
    CHECK(std::abs(shop.s->inventory.find_item(tool)->condition - 0.48) < 1e-9);
    shop.make({PurifyWater, rig, home});
    CHECK(shop.total("water") == 1 && shop.total("dirty_water") == 2 && shop.total("purification_tablet") == 1);
    CHECK(shop.start({PurifyWater, rig}) == NotFound); // Outdoors, the storage is out of reach.
    CHECK(shop.start({Bandage, store}) == InvalidArgument && shop.start({static_cast<RecipeId>(99), rig}) == InvalidArgument);
    CHECK(shop.start({Bandage, rig, {9}}) == NotFound);
}

void test_repairs() {
    Shop shop;
    auto& s = *shop.s;
    CHECK(shop.start({CleanWeapon, rig, {}, tool}) == Conflict && shop.start({CleanWeapon, rig, {}, {99}}) == NotFound);
    shop.make({CleanWeapon, rig, home, weapon});
    CHECK(std::abs(s.inventory.find_item(weapon)->condition - 0.85) < 1e-9);
    CHECK(std::abs(s.inventory.find_item(kit)->condition - 0.9) < 1e-9);
    shop.make({CleanWeapon, rig, home, weapon});
    CHECK(s.inventory.find_item(weapon)->condition == 1 && shop.start({CleanWeapon, rig, home, weapon}) == Conflict);

    CHECK(s.physiology.wear(0.5, 0.4));
    shop.make({MendClothing, rig, home});
    CHECK(s.physiology.inspect().condition > 0.69 && shop.total("duct_tape") == 2);

    Impact impact;
    CHECK(shop.start({PatchTire, rig, home, {}, tire}) == Conflict); // Sound tire.
    CHECK(shop.start({PatchTire, rig, home, {}, {99}}) == NotFound);
    CHECK(s.combat.strike(tire, {100, 40}, 0, impact) && s.combat.strike(glass, {100, 5}, 0, impact));
    CHECK(shop.start({PatchTire, rig, home, {}, glass}) == Conflict);
    const double before = s.combat.components().at(tire).health;
    CHECK(before < 100);
    shop.make({PatchTire, rig, home, {}, tire});
    CHECK(s.combat.components().at(tire).health == std::min(100., before + CraftingWorld::tire_repair));

    CHECK(shop.start({ReinforceBarricade, rig, home, {}, door}) == Conflict); // Not boarded yet.
    CHECK(shop.start({ReinforceBarricade, rig, {}, {}, window}) == Conflict);
    shop.make({ReinforceBarricade, rig, home, {}, window});
    CHECK(s.shelters.sites().at(home).openings.at(window).reinforcement == ShelterWorld::reinforced);
    CHECK(shop.start({ReinforceBarricade, rig, home, {}, window}) == Conflict && shop.total("nails") == 34);
    CHECK(s.shelters.damage(home, window, DamageSource::Environment, 60)); // The extra layer goes first.
    const auto& wall = s.shelters.sites().at(home).openings.at(window);
    CHECK(wall.reinforcement == 0 && wall.durability == 90);
}

void test_stations() {
    Shop shop;
    CHECK(shop.start({ImproviseTool, rig}) == Conflict); // Needs the workbench.
    shop.make({ImproviseTool, rig, home});
    CHECK(shop.total("multitool") == 2 && shop.total("scrap_metal") == 2);
    shop.make({BoilWater, rig, home});
    CHECK(shop.total("water") == 1);

    Shop dark(0);
    CHECK(dark.start({BoilWater, rig, home}) == Exhausted && dark.start({ImproviseTool, rig, home}) == Ok);

    // 300 W drains one watt-hour in twelve seconds. The job pauses with its progress intact.
    Shop fading(1);
    CHECK(fading.start({BoilWater, rig, home}) == Ok);
    for (int i = 0; i < 600; ++i) CHECK(fading.s->tick(home));
    const auto left = fading.s->crafting.job()->remaining_steps;
    CHECK(left > 600 && left < 900 && fading.total("dirty_water") == 3);
    for (int i = 0; i < 200; ++i) CHECK(fading.s->tick(home));
    CHECK(fading.s->crafting.job()->remaining_steps == left);
}

void test_interruption_costs_nothing() {
    Shop shop;
    auto& s = *shop.s;
    const auto stock = s.inventory.physical();
    CHECK(shop.start({Splint, rig, home}) == Ok && shop.start({Bandage, rig}) == Conflict);
    for (int i = 0; i < 100; ++i) CHECK(s.tick(home));
    s.crafting.cancel();
    CHECK(!s.crafting.job() && s.inventory.physical() == stock);
    CHECK(shop.start({Splint, rig, home}) == Ok);
    CHECK(s.simulation.set_actor({{1}, {20, 0}}) && s.tick());
    CHECK(!s.crafting.job() && s.crafting.last_outcome().error == Conflict && s.inventory.physical() == stock);
    CHECK(s.simulation.set_actor({{1}, {}}));

    CHECK(shop.start({Splint, rig, home}) == Ok); // Supplies leave while the job runs.
    CHECK(s.inventory.drop_to_world(tool, rig, store) && s.tick(home) && s.crafting.job()); // Still in the shelter.
    CHECK(s.inventory.submit(Exchange{store, {{{3}, 6}}}, s.inventory.revision()));
    CHECK(s.tick(home) && !s.crafting.job() && s.crafting.last_outcome().error == NotFound);

    Shop worn; // A tool without enough condition left cannot be used.
    CHECK(worn.s->inventory.submit(Exchange{rig, {}, {{tool, -0.49}}}, worn.s->inventory.revision()));
    CHECK(worn.start({Splint, rig, home}) == NotFound);
}

void test_exchange_is_atomic() {
    Shop shop;
    auto& inv = shop.s->inventory;
    const auto before = inv.physical();
    const auto revision = inv.revision();
    const auto rejects = [&](Exchange e, ErrorCode error) {
        CHECK(inv.submit(std::move(e), revision).error == error && inv.physical() == before && inv.revision() == revision);
    };
    rejects({rig, {{{2}, 4}}, {}, {{"unknown", 1}}}, NotFound);
    rejects({rig, {{{2}, 11}}}, InvalidStack);
    rejects({rig, {{{2}, 0}}}, InvalidStack);
    rejects({rig, {}, {{tool, 2}}}, InvalidArgument);
    rejects({rig, {}, {{{99}, 0.1}}}, NotFound);
    rejects({rig, {{{2}, 1}}, {}, {{"plank", 100}}}, Capacity); // The take is rolled back.
    rejects({{99}, {}, {}, {{"cloth", 1}}}, NotFound);
}

void test_save() {
    Shop shop;
    CHECK(shop.start({ReinforceBarricade, rig, home, {}, window}) == Ok);
    for (int i = 0; i < 250; ++i) CHECK(shop.s->tick(home));
    std::unique_ptr<Session> copy;
    CHECK(SessionSnapshot::load(SessionSnapshot::save(*shop.s), copy) && copy->crafting.job()->remaining_steps == 350);
    for (int i = 0; i < 400; ++i) CHECK(shop.s->tick(home) && copy->tick(home));
    CHECK(SessionSnapshot::save(*copy) == SessionSnapshot::save(*shop.s));
    CHECK(copy->shelters.sites().at(home).openings.at(window).reinforcement == ShelterWorld::reinforced);

    CHECK(shop.start({CleanWeapon, rig, {}, weapon}) == Ok);
    const auto good = CraftingSave::save(shop.s->crafting);
    CraftingWorld w(shop.s->inventory);
    CHECK(CraftingSave::load(good, w) && CraftingSave::save(w) == good);
    for (const auto& [key, value] : {std::pair{"recipe", 9}, {"remaining_steps", 0}, {"remaining_steps", 801}}) {
        auto root = json::parse(good).as<json::Object>();
        std::get<json::Object>(root["job"].data)[key] = value;
        CHECK(!CraftingSave::load(json::serialize(root), w) && CraftingSave::save(w) == good);
    }
}
} // namespace

int main() {
    test_catalog();
    test_field_recipes();
    test_repairs();
    test_stations();
    test_interruption_costs_nothing();
    test_exchange_is_atomic();
    test_save();
}
