#include "check.hpp"
#include "survival_core/combat.hpp"
#include "survival_core/json.hpp"

#include <cmath>
#include <limits>

using namespace survival_core;
namespace {
constexpr EntityId player{1};
constexpr double nan_value = std::numeric_limits<double>::quiet_NaN();

void ballistics() {
    constexpr Projectile shot{100, 50};
    constexpr std::array costs{18.,75.,100.,42.,5.};
    for (unsigned i = 0; i < costs.size(); ++i) {
        const auto m = static_cast<Material>(i);
        Impact near, far, stopped;
        CHECK(penetrate(shot,0,m,0.5,near));
        CHECK(near.penetrated());
        CHECK(std::abs(near.residual.energy() - (100 - costs[i] / 2)) < 1e-10);
        CHECK(std::abs(near.residual.damage - near.residual.energy()/2) < 1e-10);
        CHECK(penetrate(shot,100,m,0.5,far));
        CHECK(far.incident.velocity < shot.velocity && far.incident.energy() < shot.energy());
        CHECK(far.residual.velocity > 0 && far.residual.velocity < near.residual.velocity);
        CHECK(far.residual.damage > 0 && far.residual.damage < near.residual.damage);
        CHECK(penetrate(shot,0,m,100 / costs[i],stopped));
        CHECK(!stopped.penetrated() && stopped.residual.damage == 0);
        CHECK(penetrate(shot,0,m,50,stopped) && !stopped.penetrated());
        CHECK(!penetrate(shot,0,m,0,stopped));
        CHECK(!penetrate(shot,-1,m,1,stopped));
    }
    Impact hit;
    CHECK(!penetrate({0,10},0,Material::Glass,1,hit));
    CHECK(!penetrate({100,nan_value},0,Material::Glass,1,hit));
    CHECK(!penetrate(shot,0,static_cast<Material>(5),1,hit));
    CHECK(!penetrate(shot,0,Material::Glass,nan_value,hit));
}

void components() {
    const InventoryWorld items;
    CombatWorld w;
    CHECK(w.add_patient(player));
    for (unsigned i = 0; i < 5; ++i) {
        EntityId id{10+i};
        auto kind = static_cast<ComponentKind>(i);
        auto material = static_cast<Material>(i);
        CHECK(w.add_component(id,kind,material,1));
        CHECK(!w.add_component(id,kind,material,1));
        const auto& part = w.components().at(id);
        CHECK(part.state() == ComponentState::Intact);
        Impact hit;
        CHECK(!w.strike(id,{100,20},nan_value,hit));
        CHECK(part.health == 100);
        CHECK(w.strike(id,{100,20},0,hit));
        CHECK(part.state() == ComponentState::Damaged);
        if (i == 0) {
            CHECK(w.wound(player,BodyZone::Torso,hit.residual));
            CHECK(w.patients().at(player).zones[1].trauma == hit.residual.damage);
        }
        CombatWorld restored;
        CHECK(CombatSave::load(CombatSave::save(w,items),restored,items));
        CHECK(restored.components().at(id).health == part.health);
        for (int j = 0; j < 100 && part.health > 0; ++j)
            CHECK(w.strike(id,{100,20},0,hit));
        CHECK(part.state() == ComponentState::Breached);
        CHECK(w.strike(id,{100,20},10,hit));
        CHECK(hit.residual.velocity == hit.incident.velocity && hit.residual.damage == hit.incident.damage);
        CHECK(CombatSave::load(CombatSave::save(w,items),restored,items));
        CHECK(CombatSave::save(restored,items) == CombatSave::save(w,items));
    }
}

InventoryWorld supplies() {
    PhysicalInventory state;
    state.containers[{1}] = {ContainerKind::PlayerRig,1000,1000,10};
    state.containers[{2}] = {ContainerKind::Pouch,500,500,5};
    state.definitions["bag"] = {20,20};
    state.items[{10}] = {"bag",{1},1,ContainerId{2}};
    Quantity id = 0;
    for (auto key : {"bandage","tourniquet","splint","saline","painkiller"}) {
        state.definitions[key] = {10,10,true,5};
        state.items[{++id}] = {key,{2},2};
    }
    state.quick_slots[{{1},1}] = {1};
    InventoryWorld items;
    CHECK(InventoryWorld::create(state,items));
    return items;
}

void medical() {
    using enum BodyZone;
    using enum Treatment;
    auto items = supplies();
    CombatWorld w;
    CHECK(w.add_patient(player));
    CHECK(w.add_patient({2}));
    auto treat = [&](BodyZone zone, Treatment action, ItemId item, bool success, bool stale = false) {
        auto before = items.view(0);
        const auto previous = w;
        auto next = items.next_item_id();
        CHECK(bool(w.treat({player,zone,action,item,before.revision + stale},items)) == success);
        CHECK(items.next_item_id() == next);
        // Compare both medical states at the same inventory revision.
        CHECK((CombatSave::save(w,items) != CombatSave::save(previous,items)) == success);
        if (success) {
            auto& count = before.physical.items.at(item).count;
            if (--count == 0) {
                before.physical.items.erase(item);
                if (item == ItemId{1}) before.physical.quick_slots.clear();
            }
        } else {
            CHECK(before.loads == items.view(0).loads);
        }
        CHECK(items.revision() == before.revision + success);
        CHECK(items.view(0).physical == before.physical);
    };
    treat(LeftArm,Bandage,{1},false);
    treat(LeftArm,static_cast<Treatment>(-1),{1},false);
    treat(Head,Painkiller,{5},false);
    treat(Torso,Saline,{4},false);
    CHECK(!w.wound(player,static_cast<BodyZone>(6),{100,80}));
    CHECK(!w.wound(player,Head,{}));
    CHECK(w.wound(player,LeftArm,{100,50}));
    CHECK(w.wound(player,Torso,{100,20}));
    auto& p = w.patients().at(player);
    CHECK(p.zones[2].fractured && !p.zones[3].fractured);
    CHECK(!w.tick_seconds(-1) && !w.tick_seconds(nan_value));
    CHECK(w.tick_seconds(10));
    CHECK(p.blood_volume == 93 && p.shock == 24.5);
    CHECK(w.patients().at({2}).blood_volume == 100);
    treat(Torso,Tourniquet,{2},false);
    treat(RightArm,Splint,{3},false);
    treat(LeftArm,Splint,{1},false);
    treat(LeftArm,Bandage,{99},false);
    auto nested = items.view(0).physical;
    nested.definitions.at("bandage") = {10,10};
    nested.items.at({10}).definition = "bandage";
    nested.items.at({1}).count = 1;
    InventoryWorld container_item;
    CHECK(InventoryWorld::create(nested,container_item));
    auto injured = CombatSave::save(w,container_item);
    CHECK(!w.treat({player,LeftArm,Bandage,{10},0},container_item));
    CHECK(container_item.view(0).physical == nested && CombatSave::save(w,container_item) == injured);
    treat(LeftArm,Bandage,{1},false,true);
    treat(LeftArm,Bandage,{1},true);
    CHECK(p.zones[2].bleeding_per_second == 0.2 && items.load({1})->weight_grams == 110);
    treat(LeftArm,Splint,{3},true);
    CHECK(p.zones[2].splinted);
    treat(LeftArm,Splint,{3},false);
    treat(LeftArm,Tourniquet,{2},true);
    treat(LeftArm,Tourniquet,{2},false);
    treat(Torso,Bandage,{1},true);
    CHECK(items.view(0).physical.quick_slots.empty());
    CHECK(w.tick_seconds(60) && p.blood_volume == 93);
    treat(Torso,Saline,{4},true);
    treat(LeftArm,Painkiller,{5},true);
    CHECK(p.blood_volume == 100 && p.shock == 9.5);
    for (auto zone : {Head,RightArm,LeftLeg,RightLeg}) CHECK(w.wound(player,zone,{50,10}));
    CHECK(p.zones[0].trauma == 20 && p.zones[5].trauma == 10);
    treat(RightLeg,Bandage,{1},false);
    CombatWorld restored;
    InventoryWorld loaded;
    CHECK(InventorySave::load(InventorySave::save(items),loaded));
    CHECK(CombatSave::load(CombatSave::save(w,items),restored,loaded));
    CHECK(InventorySave::save(loaded) == InventorySave::save(items));
    CHECK(w.tick_seconds(5) && restored.tick_seconds(2) && restored.tick_seconds(3));
    CHECK(CombatSave::save(restored,loaded) == CombatSave::save(w,items));
    CHECK(w.tick_seconds(86400) && p.blood_volume == 0 && p.shock == 100);
}

void mismatched_inventory() {
    auto items = supplies();
    CombatWorld w;
    CHECK(w.add_patient(player));
    CHECK(w.wound(player,BodyZone::LeftArm,{100,50}));
    const auto injured = CombatSave::save(w,items);
    const auto stocked = InventorySave::save(items);
    CHECK(w.treat({player,BodyZone::LeftArm,Treatment::Bandage,{1},items.revision()},items));
    const auto treated = CombatSave::save(w,items);
    const auto depleted = InventorySave::save(items);
    CHECK(json::parse(treated).at("inventory_revision").uint() == items.revision());

    CHECK(CombatSave::load(injured,w,items).error == ErrorCode::InvalidSave);
    CHECK(CombatSave::save(w,items) == treated && InventorySave::save(items) == depleted);
    CHECK(InventorySave::load(stocked,items));
    CHECK(CombatSave::load(injured,w,items));
    CHECK(CombatSave::load(treated,w,items).error == ErrorCode::InvalidSave);
    CHECK(CombatSave::save(w,items) == injured && InventorySave::save(items) == stocked);
}

void corruption() {
    using namespace json;
    const InventoryWorld items;
    CombatWorld w;
    CHECK(w.add_patient(player));
    CHECK(w.add_component({2},ComponentKind::Door,Material::Wood,1));
    CHECK(w.wound(player,BodyZone::Head,{10,20}));
    const auto bytes = CombatSave::save(w,items);
    auto reject = [&](std::string bad) {
        CHECK(!CombatSave::load(bad,w,items));
        CHECK(CombatSave::save(w,items) == bytes);
    };
    reject(bytes.substr(0,bytes.size()-1));
    auto root = parse(bytes).as<Object>();
    auto& patients = std::get<Array>(root.at("patients").data);
    auto& person = std::get<Object>(patients[0].data);
    auto& zones = std::get<Array>(person.at("zones").data);
    auto& wound = std::get<Object>(zones[0].data);
    auto& parts = std::get<Array>(root.at("components").data);
    auto& part = std::get<Object>(parts[0].data);
    auto corrupt = [&](Value& field, Value bad) {
        auto original = field;
        field = bad;
        reject(serialize(root));
        field = original;
    };
    corrupt(root.at("schema_version"),2);
    corrupt(root.at("inventory_revision"),-1);
    corrupt(part.at("id"),0);
    corrupt(part.at("material"),5);
    corrupt(part.at("kind"),-1);
    corrupt(part.at("health"),101);
    corrupt(part.at("thickness"),0);
    corrupt(person.at("shock"),-0.1);
    corrupt(person.at("blood_volume"),101);
    corrupt(wound.at("trauma"),-1);
    corrupt(wound.at("bleeding_per_second"),11);
    corrupt(wound.at("fractured"),1);
    corrupt(wound.at("splinted"),true);
    zones.pop_back();
    reject(serialize(root));
    root = parse(bytes).as<Object>();
    auto& entries = std::get<Array>(root.at("components").data);
    entries.push_back(entries.front());
    reject(serialize(root));
}
} // namespace

int main() {
    ballistics();
    components();
    medical();
    mismatched_inventory();
    corruption();
}
