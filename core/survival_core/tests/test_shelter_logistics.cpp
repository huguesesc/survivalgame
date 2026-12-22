#include "session_fixture.hpp"

#include <limits>

using namespace survival_core;

int main() {
    Session s;
    populate(s);
    auto& base = s.shelters;
    auto& inv = s.inventory;
    const auto& house = base.sites().at({1});
    const auto& door = house.openings.at({1});
    CHECK(!base.add_site({2}, house));
    ShelterSite camp{ShelterKind::Camp, {2}, {}, 3, 0.4, 1};
    camp.openings = house.openings;
    CHECK(!base.add_site({2}, camp)); // Rig is not a storage root.
    camp.storage = {3};
    camp.grid.solar_w = std::numeric_limits<double>::quiet_NaN();
    CHECK(!base.add_site({2}, camp));
    camp.grid = {150, 0, 0, true, true};
    CHECK(base.add_site({2}, camp));
    CHECK(!base.fortify({2},{1},{1},0)); // Support too low for a door.
    CHECK(!base.fortify({1},{1},{2},0));
    CHECK(!base.fortify({1},{1},{1},1));
    CHECK(inv.revision() == 0 && !door.work_steps);
    CHECK(base.fortify({1},{1},{1},0));
    CHECK(!base.fortify({1},{1},{1},1));
    CHECK(base.fortify({2},{2},{1},1));
    CHECK(inv.find_item({1})->count == 2 && door.remaining_seconds() == 30);
    steps(s, 599);
    CHECK(!door.durability && door.work_steps == 1);
    const auto partial = ShelterSave::save(base);
    ShelterWorld restored(inv);
    CHECK(ShelterSave::load(partial, restored));
    CHECK(ShelterSave::save(restored) == partial);
    CHECK(!ShelterSave::load(partial.substr(0, 30), restored));
    CHECK(ShelterSave::save(restored) == partial);
    CHECK(s.tick());
    CHECK(door.durability == 100 && !door.work_steps);
    CHECK(base.damage({1},{1},DamageSource::Infected,40));
    CHECK(door.durability == 60);
    CHECK(base.fortify({1},{1},{1},2));
    CHECK(!ShelterSave::load(partial, restored));
    steps(s, 199);
    CHECK(door.durability == 60);
    CHECK(s.tick() && door.durability == 100);
    CHECK(base.damage({1},{1},DamageSource::Environment,120) && !door.durability);

    const auto& grid = house.grid;
    const auto& small = base.sites().at({2}).grid;
    CHECK(grid.supply == Supply::Online && grid.cooling && grid.bench_powered);
    CHECK(grid.charge_wh > 0 && grid.charge_wh <= grid.capacity_wh);
    CHECK(small.supply == Supply::Brownout && small.cooling && !small.bench_powered);
    CHECK(inv.find_item({4})->spoilage < inv.find_item({6})->spoilage);
    CHECK(inv.split_stack({4},1));
    CHECK(inv.find_item({7})->spoilage == inv.find_item({4})->spoilage);
    const double older = inv.find_item({6})->spoilage;
    CHECK(inv.merge_stack({6},{7}) && inv.find_item({7})->spoilage == older);
    const double charge = grid.charge_wh;
    CHECK(s.simulation.set_weather(WeatherState::Storm) && s.tick());
    CHECK(grid.charge_wh < charge && !small.cooling);
    CHECK(s.simulation.configure_clock(120, 0));
    steps(s, 300);
    CHECK(grid.supply == Supply::Blackout && !grid.cooling && grid.charge_wh == 0);
    CHECK(!base.refuel({1},{2},0));
    CHECK(base.refuel({1},{2},inv.revision()));
    CHECK(!base.refuel({1},{2},inv.revision()) && inv.find_item({2})->count == 1);
    for (std::size_t i = 0; i < Simulation::max_noises; ++i)
        CHECK(s.simulation.emit_sound({{},1,NoiseKind::Door}));
    const auto before = SessionSnapshot::save(s);
    CHECK(s.tick().error == ErrorCode::Capacity && SessionSnapshot::save(s) == before);
    CHECK(s.simulation.tick(Simulation::step_sec));
    s.simulation.clear_actor();
    InfectedAgent listener{};
    listener.id = {1};
    listener.position = listener.home_anchor = {2,0};
    CHECK(s.simulation.add_agent(listener));
    CHECK(s.tick() && s.simulation.agents().at({1}).suspicion > 0);
    CHECK(grid.supply == Supply::Online && grid.fuel_steps == ShelterWorld::fuel_steps - 1);
    steps(s, ShelterWorld::fuel_steps - 1);
    CHECK(!grid.fuel_steps && grid.charge_wh == grid.capacity_wh);
}
