#include "session_fixture.hpp"

#include <cmath>

using namespace survival_core;

int main() {
    Session s;
    populate(s);
    auto& p = s.physiology;
    const auto& v = p.inspect();
    CHECK(!p.wear(2) && !p.damage_clothing(-1));
    CHECK(s.simulation.configure_clock(1, 0));
    CHECK(s.simulation.set_weather(WeatherState::Storm));
    steps(s, 250);
    CHECK(v.wetness == 1 && p.status().temperature == ThermalBand::Cold);
    CHECK(std::abs(v.hunger - 5.0/24) < 1e-10 && v.thirst > v.hunger);
    CHECK(v.fatigue > 0.3 && v.condition < 1);
    const auto before = SessionSnapshot::save(s);
    CHECK(!s.sleep({}, 2) && !s.sleep({9}, 2) && !s.sleep({1}, 0) && !s.sleep({1}, 25));
    CHECK(SessionSnapshot::save(s) == before);
    CHECK(s.simulation.set_actor({{1},{6,0}}));
    CHECK(!s.sleep({1}, 2));
    CHECK(s.simulation.set_actor({{1},{}}));
    CHECK(s.sleep({1}, 4));
    CHECK(s.simulation.clock().hour() == 9 && v.fatigue == 0 && v.wetness < 1e-10);
    CHECK(v.hunger > 0.37 && p.status().thirst == NeedBand::Elevated);
    const auto bytes = PhysiologySave::save(p);
    PhysiologyWorld copy(s.inventory);
    CHECK(PhysiologySave::load(bytes, copy) && PhysiologySave::save(copy) == bytes);
    CHECK(!p.consume({5},0)); // Raw.
    CHECK(!p.consume({3},1) && !p.consume({1},0));
    CHECK(PhysiologySave::save(p) == bytes && s.inventory.revision() == 0);
    CHECK(p.consume({3},0) && v.thirst < 0.1);
    CHECK(!PhysiologySave::load(bytes, copy));
    CHECK(p.consume({4},1) && v.hunger == 0 && s.inventory.find_item({4})->count == 1);
    CHECK(s.simulation.set_weather(WeatherState::Clear));
    CHECK(p.wear(1));
    steps(s, 150);
    CHECK(p.status().temperature == ThermalBand::Hot);
    CHECK(p.damage_clothing(1) && v.condition == 0);
    steps(s, 1200);
    CHECK(v.hunger == 1 && v.thirst == 1 && v.fatigue == 1);
    CHECK(!p.consume({6},2) && s.inventory.revision() == 2);
    CHECK(s.simulation.clock().days() == 1);

    Session warm, worn;
    populate(warm);
    populate(worn);
    CHECK(warm.simulation.configure_clock(1,0) && worn.simulation.configure_clock(2,0));
    CHECK(warm.physiology.wear(1) && worn.physiology.wear(1,0));
    steps(warm, 150);
    steps(worn, 300);
    CHECK(std::abs(warm.physiology.inspect().hunger - worn.physiology.inspect().hunger) < 1e-10);
    CHECK(warm.physiology.inspect().body_c > worn.physiology.inspect().body_c);
    CHECK(warm.simulation.configure_clock(1,23) && warm.sleep({1},2));
    CHECK(warm.simulation.clock().days() == 1 && warm.simulation.clock().hour() == 1);

    InfectedAgent threat{};
    threat.id = {1};
    CHECK(warm.simulation.add_agent(threat));
    CHECK(!warm.sleep({1},1));
    CHECK(warm.simulation.clock().hour() > 1 && warm.simulation.clock().hour() < 2);
    CHECK(warm.simulation.agents().at({1}).state >= InfectedState::Alert);
}
