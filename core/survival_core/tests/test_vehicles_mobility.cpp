#include "check.hpp"
#include "survival_core/vehicles.hpp"
#include "survival_core/json.hpp"

#include <array>
#include <cmath>
#include <limits>
#include <numbers>

using namespace survival_core;
namespace {
using enum VehicleKind;
constexpr EntityId bike{1}, ev{2}, truck{3};
constexpr ContainerId rig{1}, pack{2}, trunk{30}, cab{31};
constexpr ItemId bag{1}, fuel{2};
constexpr double invalid = std::numeric_limits<double>::quiet_NaN();

InventoryWorld inventory() {
    PhysicalInventory state;
    state.containers[rig] = {ContainerKind::PlayerRig,100000,100000,32};
    state.containers[pack] = {ContainerKind::Backpack,30000,30000,10};
    state.definitions = {{"bag",{500,500}}, {"fuel",{1000,1000,true,10}}, {"tool",{1500,1000}}};
    state.items[bag] = {"bag",rig,1,pack};
    state.items[fuel] = {"fuel",pack,2};
    for (Quantity i = 3; i <= 20; ++i) state.items[{i}] = {"tool",rig};
    InventoryWorld items;
    CHECK(InventoryWorld::create(state,items));
    return items;
}

void populate(VehicleWorld& fleet) {
    CHECK(fleet.add_vehicle(bike,{Bicycle,{10},{11}}));
    CHECK(fleet.add_vehicle(ev,{QuietEv,{20},{21},50}));
    CHECK(fleet.add_vehicle(truck,{CombustionUtility,trunk,cab,70}));
}

void cargo() {
    auto items = inventory();
    VehicleWorld fleet(items);
    populate(fleet);
    auto before = items.view(0);
    CHECK(!fleet.add_vehicle(ev,{QuietEv,{40},{41}}));
    CHECK(!fleet.add_vehicle({4},{Bicycle,{40},rig}));
    CHECK(!fleet.add_vehicle({4},{Bicycle,{40},{40}}));
    CHECK(!fleet.add_vehicle({4},{Bicycle,{40},{41},1}));
    CHECK(!fleet.add_vehicle({4},{QuietEv,{40},{41},invalid}));
    CHECK(!fleet.add_vehicle({4},{static_cast<VehicleKind>(-1),{40},{41}}));
    CHECK(fleet.vehicles().size() == 3 && items.view(0).physical == before.physical);
    CHECK(items.revision() == before.revision && items.vehicle_count() == 3);
    CHECK(items.container(trunk)->vehicle == truck && items.container(cab)->vehicle == truck);
    CHECK(!items.transfer_item(bag,rig,{11}));
    CHECK(!items.transfer_item(bag,rig,pack));
    CHECK(items.transfer_item(bag,rig,trunk));
    CHECK(items.load(trunk)->weight_grams == 2500);
    CHECK(!items.submit(Transfer{bag,trunk,rig},before.revision));

    auto expected = items.view(0).physical;
    const auto revision = items.revision();
    constexpr std::array<ContainerId,8> locations{rig,pack,ContainerId{10},ContainerId{11},
                                                 ContainerId{20},ContainerId{21},trunk,cab};
    SplitMix64 rng(0xcab);
    unsigned moved = 0, rejected = 0;
    while (moved < 1000) {
        CHECK(moved + rejected < 10000);
        ItemId id{1 + rng.next() % 20};
        auto& item = expected.items.at(id);
        const auto to = locations[rng.next() % locations.size()];
        auto result = items.transfer_item(id,item.location,to);
        if (result) {
            item.location = to;
            ++moved;
        } else {
            CHECK(result.error == ErrorCode::Conflict || result.error == ErrorCode::Capacity ||
                  result.error == ErrorCode::Cycle);
            ++rejected;
        }
        auto view = items.view(0);
        CHECK(view.physical == expected && view.revision == revision + moved);
        Quantity grams = 0;
        for (auto [loc,load] : view.loads)
            if (loc != pack) grams += load.weight_grams;
        CHECK(grams == 29500);
    }
    CHECK(rejected > 0);
    InventoryWorld restored;
    VehicleWorld loaded(restored);
    auto bytes = InventorySave::save(items);
    CHECK(InventorySave::load(bytes,restored) && InventorySave::save(restored) == bytes);
    CHECK(VehicleSave::load(VehicleSave::save(fleet),loaded));
    CHECK(VehicleSave::save(loaded) == VehicleSave::save(fleet));
    std::cout << moved << " randomized cargo transfers, " << rejected
              << " rejections, 29500 g conserved\n";
}

void economy() {
    auto items = inventory();
    VehicleWorld fleet(items);
    populate(fleet);
    Simulation simulation;
    auto& vehicles = fleet.vehicles();
    auto before = items.view(0);
    CHECK(!fleet.refuel(ev,fuel,items.revision()));
    CHECK(!fleet.refuel(bike,fuel,items.revision()));
    CHECK(!fleet.refuel(truck,{3},items.revision()));
    CHECK(!fleet.refuel(truck,{99},items.revision()));
    CHECK(!fleet.refuel(truck,fuel,items.revision()-1));
    CHECK(items.revision() == before.revision && items.view(0).physical == before.physical);
    CHECK(vehicles.at(truck).energy == 70);
    CHECK(fleet.refuel(truck,fuel,items.revision()));
    CHECK(vehicles.at(truck).energy == 80);
    CHECK(!fleet.refuel(truck,fuel,items.revision()));
    CHECK(items.view(0).physical.items.at(fuel).count == 1 && items.load(pack)->weight_grams == 1000);
    CHECK(!fleet.recharge(truck,ChargeSource::Solar,1));
    CHECK(!fleet.recharge(ev,ChargeSource::Solar,-1));
    CHECK(!fleet.recharge(ev,ChargeSource::Generator,invalid));
    CHECK(!fleet.recharge(ev,static_cast<ChargeSource>(9),10));
    CHECK(fleet.recharge(ev,ChargeSource::Solar,100) && vehicles.at(ev).energy == 51);
    CHECK(fleet.recharge(ev,ChargeSource::Generator,100) && vehicles.at(ev).energy == 61);
    CHECK(fleet.recharge(ev,ChargeSource::Solar,86400) && vehicles.at(ev).energy == 100);
    CHECK(!fleet.recharge(ev,ChargeSource::Solar,1));

    for (auto id : {ev,truck}) {
        auto cost = [&](double speed) {
            const double start = vehicles.at(id).energy;
            CHECK(fleet.drive_step(id,speed,0,simulation));
            return (start - vehicles.at(id).energy) / (speed * Simulation::step_sec);
        };
        auto slow = cost(5);
        CHECK(slow > 0 && cost(20) > slow);
        CHECK(items.transfer_item(bag,rig,vehicles.at(id).trunk));
        CHECK(cost(5) > slow);
        CHECK(items.transfer_item(bag,vehicles.at(id).trunk,vehicles.at(id).cab));
        CHECK(cost(5) > slow);
        CHECK(items.transfer_item(bag,vehicles.at(id).cab,rig));
    }
    CHECK(fleet.drive_step(bike,12,0,simulation));
    CHECK(items.transfer_item(bag,rig,{10}));
    CHECK(!fleet.drive_step(bike,12,0,simulation));
    CHECK(fleet.add_vehicle({4},{QuietEv,{40},{41}}));
    const auto saved = VehicleSave::save(fleet);
    const auto queued = SimulationSave::save(simulation);
    CHECK(fleet.drive_step({4},5,0,simulation).error == ErrorCode::Exhausted);
    CHECK(!fleet.drive_step(ev,invalid,0,simulation));
    CHECK(!fleet.drive_step({4},std::numeric_limits<double>::denorm_min(),0,simulation));
    CHECK(!fleet.drive_step(truck,5,invalid,simulation));
    CHECK(!fleet.drive_step(bike,-1,0,simulation));
    CHECK(VehicleSave::save(fleet) == saved && SimulationSave::save(simulation) == queued);
    Simulation full;
    for (unsigned i = 0; i < Simulation::max_noises; ++i)
        CHECK(full.emit_sound({{},10,NoiseKind::Door}));
    CHECK(fleet.drive_step(truck,5,0,full).error == ErrorCode::Capacity);
    CHECK(VehicleSave::save(fleet) == saved);
}

void position_bounds() {
    auto items = inventory();
    VehicleWorld fleet(items);
    Simulation simulation;
    CHECK(fleet.add_vehicle(truck,{CombustionUtility,trunk,cab,70,{1e9 - 1,-1e9}}));
    CHECK(fleet.drive_step(truck,20,0,simulation));
    CHECK(fleet.vehicles().at(truck).position == Vec2{1e9,-1e9});
    const auto saved = VehicleSave::save(fleet);
    const auto queued = SimulationSave::save(simulation);
    for (double heading : {0.0, -std::numbers::pi / 2}) {
        CHECK(fleet.drive_step(truck,20,heading,simulation).error == ErrorCode::InvalidArgument);
        CHECK(VehicleSave::save(fleet) == saved && SimulationSave::save(simulation) == queued);
    }
    VehicleWorld restored(items);
    CHECK(VehicleSave::load(saved,restored) && VehicleSave::save(restored) == saved);
}

void hearing() {
    auto items = inventory();
    VehicleWorld fleet(items);
    populate(fleet);
    for (auto id : {bike,ev,truck}) {
        Simulation sim;
        InfectedAgent listener{};
        listener.id = {1};
        listener.home_anchor = listener.position = {0.25,10};
        listener.speed = 0;
        CHECK(sim.add_agent(listener));
        CHECK(fleet.drive_step(id,5,0,sim));
        auto sound = json::parse(SimulationSave::save(sim)).at("noises").as<json::Array>().at(0);
        CHECK(sound.at("kind").uint() == static_cast<unsigned>(NoiseKind::Vehicle));
        CHECK(sim.tick(Simulation::step_sec));
        const auto& agent = sim.agents().at({1});
        const auto expected = id == bike ? InfectedState::Idle :
                              id == ev ? InfectedState::Investigate : InfectedState::Alert;
        CHECK(agent.state == expected);
        if (id == bike) CHECK(!agent.last_known);
        else CHECK(agent.last_known == Vec2{0.25,0});
        CHECK(fleet.drive_step(id,10,0,sim));
        auto faster = json::parse(SimulationSave::save(sim)).at("noises").as<json::Array>().at(0);
        CHECK(faster.at("source_db").number() > sound.at("source_db").number());
        CHECK(sim.tick(Simulation::step_sec));
        if (id == truck) CHECK(agent.state == InfectedState::Hunt);
    }
}

void restarts() {
    for (unsigned i = 0; i < 20; ++i) {
        auto items = inventory();
        VehicleWorld fleet(items);
        Simulation sim;
        CHECK(fleet.add_vehicle(truck,{CombustionUtility,trunk,cab,double(i)}));
        const auto hold = i % 2 ? cab : trunk;
        CHECK(items.transfer_item(bag,rig,hold));
        CHECK(fleet.refuel(truck,fuel,items.revision()));
        CHECK(fleet.drive_step(truck,i+1,0.2*i,sim));
        const auto data = InventorySave::save(items);
        const auto vehicles = VehicleSave::save(fleet);
        InventoryWorld copy;
        VehicleWorld restored(copy);
        CHECK(!VehicleSave::load(vehicles,restored));
        CHECK(InventorySave::load(data,copy));
        CHECK(VehicleSave::load(vehicles,restored));
        CHECK(InventorySave::save(copy) == data && VehicleSave::save(restored) == vehicles);
        CHECK(copy.transfer_item(bag,hold,rig));
        CHECK(!VehicleSave::load(vehicles,restored)); // Same roots, stale revision.
        CHECK(copy.load(hold)->weight_grams == 0 && copy.load(rig)->weight_grams == 28500);
        const double speed = i+1;
        const double used = speed * 0.05 * 0.005 * (1 + 0.001 * speed * speed + 0.5 * 1500/815000);
        CHECK(std::abs(restored.vehicles().at(truck).energy + used - (i+10)) < 1e-12);
        CHECK(restored.refuel(truck,fuel,copy.revision()));
        CHECK(!copy.view(0).physical.items.contains(fuel));
        CHECK(!restored.refuel(truck,fuel,copy.revision()));
        CHECK(std::abs(restored.vehicles().at(truck).energy + used - (i+20)) < 1e-12);
    }
    std::cout << "20 cargo, refuel, drive, restore, unload scenarios\n";
}

void corruption() {
    using namespace json;
    auto items = inventory();
    VehicleWorld fleet(items);
    populate(fleet);
    const auto bytes = VehicleSave::save(fleet);
    const auto inv = InventorySave::save(items);
    auto reject = [&](std::string bad) {
        CHECK(!VehicleSave::load(bad,fleet));
        CHECK(VehicleSave::save(fleet) == bytes && InventorySave::save(items) == inv);
    };
    reject(bytes.substr(1));
    auto root = parse(bytes).as<Object>();
    auto& entries = std::get<Array>(root.at("vehicles").data);
    auto& last = std::get<Object>(entries.back().data);
    auto corrupt = [&](Value& field, Value bad) {
        auto original = field;
        field = bad;
        reject(serialize(root));
        field = original;
    };
    corrupt(root.at("schema_version"),0);
    corrupt(root.at("inventory_revision"),0);
    corrupt(last.at("energy"),81);
    corrupt(last.at("energy"),-1);
    corrupt(last.at("trunk"),cab.value);
    corrupt(last.at("cab"),rig.value);
    corrupt(last.at("cab"),21);
    corrupt(last.at("trunk"),99);
    corrupt(last.at("kind"),3);
    corrupt(last.at("kind"),1);
    corrupt(last.at("heading"),true);
    corrupt(last.at("position"),Array{0,1e10});
    corrupt(last.at("id"),0);
    entries.back() = entries.front();
    reject(serialize(root));
    entries.pop_back();
    reject(serialize(root));
    auto snapshot = parse(inv).as<Object>();
    auto& containers = std::get<Array>(snapshot.at("containers").data);
    std::get<Object>(containers.back().data)["vehicle"] = bike.value;
    CHECK(!InventorySave::load(serialize(snapshot),items));
    CHECK(InventorySave::save(items) == inv);
}
} // namespace

int main() {
    cargo();
    economy();
    position_bounds();
    hearing();
    restarts();
    corruption();
}
