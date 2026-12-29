#include "check.hpp"
#include "survival_core/pilot_table.hpp"
#include "survival_core/slice.hpp"

#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

using namespace survival_core;

namespace {
std::unique_ptr<SliceCoordinator> make_slice() {
    auto seed = starter_seed();
    seed.weather_seed = 17;
    seed.inventory.containers[{10}] = seed.inventory.containers.at(slice_rig);
    seed.inventory.containers[{11}] = seed.inventory.containers.at(slice_rig);
    seed.inventory.items[{100}] = {"bandage", {10}, 2};
    seed.placements.push_back({{1000}, InteractableKind::Door, {1, 0}});
    std::unique_ptr<SliceCoordinator> slice;
    PersistenceHooks hooks;
    hooks.load = [seed](auto& out) { return build_session(seed, out); };
    CHECK(SliceCoordinator::create(seed, hooks, slice));
    return slice;
}

void replication() {
    auto slice = make_slice();
    auto& bridge = slice->coop();
    const EntityId a{2}, b{3};
    CHECK(!bridge.join(slice_player, {10}, {}) && !bridge.join(a, slice_rig, {}));
    CHECK(bridge.join(a, {10}, {}) && bridge.join(b, {11}, {250, 0}));
    CHECK(!bridge.join({4}, {10}, {}) && !bridge.snapshot({4}));
    GuestReplica guest;
    ReplicaState client, other;
    const auto first = bridge.snapshot(a);
    CHECK(first && apply_delta(*first, client));
    CHECK(!guest.receive(b, *first) && guest.state().records.empty());
    CHECK(guest.receive(a, *first) == client.digest());
    CHECK(guest.receive(a, *first) == client.digest()); // Lost ACK.
    CHECK(client.records.contains({RecordKind::Player, b.value}));
    CHECK(client.records.contains({RecordKind::Item, 100}));
    CHECK(!client.records.contains({RecordKind::Container, 1}));
    for (const auto& [key, value] : client.records)
        CHECK(key.kind != RecordKind::World && key.kind != RecordKind::Ledger);
    CHECK(apply_delta(bridge.snapshot(b).value(), other));
    CHECK(!other.records.contains({RecordKind::Item, 100}));
    CHECK(!bridge.acknowledge(a, other.digest()));
    CHECK(slice->advance(.1).steps == 2 && bridge.ticks() == 2);
    CHECK(bridge.snapshot(a) == first && bridge.acknowledge(a, client.digest()));

    std::string packet;
    CHECK(encode_command({b, 1, 2, MoveCommand{{250.01, 0}}}, packet));
    CHECK(bridge.receive(a, packet).verdict == Verdict::Unauthorized);
    CHECK(bridge.receive(b, "bad").verdict == Verdict::Refused);
    CHECK(bridge.receive(b, packet));
    CHECK(bridge.receive(b, packet).verdict == Verdict::Replayed);
    const auto delta = bridge.snapshot(a).value();
    const auto before = client;
    CHECK(!apply_delta(delta.substr(1), client) && client == before);
    CHECK(apply_delta(delta, client) && client.tick == 2);
    CHECK(!guest.receive(a, delta.substr(1), true) && guest.state() == before);
    CHECK(guest.receive(a, delta) == client.digest() && guest.state() == client);
    CHECK(!guest.receive(a, *first) && guest.state() == client);
    CHECK(!client.records.contains({RecordKind::Player, b.value}));
    CHECK(bridge.acknowledge(a, client.digest()));
    ReplicaState fresh;
    CHECK(apply_delta(bridge.snapshot(a, true).value(), fresh) && fresh == client);

    CHECK(guest.receive(a, bridge.snapshot(a).value(), true) == client.digest());
    const auto rev = slice->inventory().physical.revision;
    CHECK(encode_command({a, 1, 2, ItemCommand{Transfer{{4}, slice_rig, {10}}, rev}}, packet));
    CHECK(bridge.receive(a, packet).verdict == Verdict::Unauthorized);
    CHECK(encode_command({a, 2, 2, ItemCommand{Split{{100}, 1}, rev}}, packet));
    CHECK(bridge.receive(a, packet) && slice->inventory().physical.revision == rev + 1);
    CHECK(bridge.leave(a) && !bridge.snapshot(a));
    CHECK(bridge.receive(a, packet).verdict == Verdict::UnknownPlayer);
    CHECK(bridge.join(a, {10}, {}) && bridge.receive(a, packet).verdict == Verdict::Replayed);
    CHECK(slice->load() && !bridge.snapshot(a) && !bridge.snapshot(b) && bridge.ticks() == 0);
}

void audio() {
    auto slice = make_slice();
    CHECK(slice->session().weather.active());
    const auto clear = effects(WeatherState::Clear);
    const auto storm = effects(WeatherState::Storm);
    CHECK(pilot_surface("urban_paved") == Surface::Asphalt);
    CHECK(pilot_surface("gravel_trail") == Surface::Gravel);
    CHECK(pilot_surface("forest_floor") == Surface::ForestFloor);
    CHECK(pilot_surface("stream_bank") == Surface::Puddle);
    std::set<std::string> keys;
    for (auto surface : {Surface::Asphalt, Surface::Gravel, Surface::Grass, Surface::ForestFloor,
                         Surface::InteriorWood, Surface::InteriorStone, Surface::Puddle}) {
        const auto event = shoe_step(surface, Gait::Walk, {1, -2});
        const auto cue = route_audio(event, {}, clear);
        CHECK(keys.insert(cue.cue).second && cue.x_cm == 100 && cue.y_cm == -200);
        const auto masked = route_audio(event, {}, storm);
        CHECK(masked.gain < cue.gain && masked.radius_cm < cue.radius_cm);
        CHECK(route_audio(event, {}, clear, 15).low_pass_hz < cue.low_pass_hz);
    }
    CHECK(route_audio(gear_rustle(40000, {}), {}, clear).gain > route_audio(gear_rustle(100, {}), {}, clear).gain);
    CHECK(route_audio(vehicle_tire(Surface::Grass, 3, {}), {}, clear).looping);
    CHECK(route_audio(audio_event(AudioEventKind::ShotSuppressed, {}), {}, clear).radius_cm <
          route_audio(audio_event(AudioEventKind::ShotUnsuppressed, {}), {}, clear).radius_cm);
    CHECK(slice->observe({{}, 5, false, Surface::InteriorWood}));
    CHECK(slice->advance(.15).steps == 3);
    const auto sounds = slice->take_audio();
    CHECK(sounds.size() == 2 && slice->take_audio().empty());
    CHECK(route_audio(sounds[0], {}, clear).cue == "foley.footstep.interior_wood");
    CHECK(sounds[1].kind == AudioEventKind::GearRustle);
    CHECK(sounds[1].source_db == gear_rustle(slice->session().inventory.load(slice_rig)->weight_grams, {}).source_db);
}

void presentation(InputDevice device) {
    auto hit = make_slice(), miss = make_slice();
    CHECK(hit->set_aim({1000}, 1) && miss->set_aim({}, 1));
    BodycamSolver solver;
    for (auto mode : {CameraMode::ThirdPersonChase, CameraMode::FirstPersonBodycam}) {
        for (auto* slice : {hit.get(), miss.get()}) {
            const auto saved = SessionSnapshot::save(slice->session());
            for (bool down : {true, true, false}) CHECK(slice->button(device, Action::TogglePerspective, down));
            CHECK(slice->perspective() == mode && SessionSnapshot::save(slice->session()) == saved);
            slice->set_tablet_power(100);
            const auto powered = slice->inventory();
            slice->set_tablet_power(0);
            const auto dark = slice->inventory();
            CHECK(dark.physical == powered.physical && !dark.physical.panels.empty());
            CHECK(powered.telemetry.front().value && !dark.telemetry.front().value);
            if (mode == CameraMode::ThirdPersonChase) {
                CHECK(slice->button(device, Action::Reload, true));
                CHECK(slice->button(device, Action::Reload, false));
                CHECK(slice->take_audio().at(0).kind == AudioEventKind::Reload);
                for (int i = 0; i < 60; ++i) CHECK(slice->advance(.1).result);
                (void)slice->take_audio();
            }
            CHECK(slice->button(device, Action::PrimaryAction, true));
            CHECK(slice->button(device, Action::PrimaryAction, false));
        }
        BodycamFrame frame;
        frame.mode = hit->perspective();
        for (int i = 0; i < 120; ++i) solver.step(1. / 60, frame, {});
        if (mode == CameraMode::ThirdPersonChase) {
            CHECK(solver.pose().arm_m > 2.39 && solver.pose().shoulder_m > .44);
            CHECK(solver.collide(.25).arm_m <= .6);
        } else CHECK(solver.pose().arm_m == 0 && solver.pose().shoulder_m == 0);
        // This decomposition also rejects added HUD channels at compile time.
        const auto [glyphs, offer, health] = hit->hud();
        CHECK(glyphs == miss->hud().glyphs && !offer && !miss->hud().offer && health == miss->hud().health);
        CHECK(hit->inventory().physical == miss->inventory().physical);
        const auto a = hit->take_audio(), b = miss->take_audio();
        CHECK(a.size() == 1 && b.size() == 1 && a[0].kind == AudioEventKind::ShotUnsuppressed);
        CHECK(route_audio(a[0], {}, {}) == route_audio(b[0], {}, {}));
    }
}

void tables() {
    using enum PilotTable;
    const auto parse = [](PilotTable type, std::string rows) {
        std::istringstream in("\xef\xbb\xbf" + std::string(pilot_header(type)) + "\r\n" + rows);
        return load_pilot_table(type, in);
    };
    auto buildings = parse(Buildings, "B,way/1,-2.5,3,asphalt,4,-50,100,200,300,residential.a,v,residential,a,1,2,1,3,home,4,0.5,low,2.1,True,False\r\n");
    CHECK(buildings && std::get<double>(buildings->at("B").at("XCm")) == -2.5);
    CHECK(std::get<bool>(buildings->at("B").at("GeneratorVentOk")));
    const auto shelters = parse(ShelterClusters, "S,s,1,2,forest_floor,500,2,a|b");
    CHECK(shelters && std::get<std::int32_t>(shelters->at("S").at("BuildingCount")) == 2);
    const auto water = parse(WaterNodes, "W,w,1,2,stream_bank,\"spring, \"\"west\"\"\",r,low,low");
    CHECK(water && std::get<std::string>(water->at("W").at("Kind")) == "spring, \"west\"");
    CHECK(parse(Chokepoints, "C,c,0,0,asphalt,road_cut,True,a|b,,2"));
    for (auto rows : {"A,a,1,2,x,5,1", "A,a,nan,2,x,5,1,a", "A,a,1,2,x,5,2,a", "A,a,1,2,x,5,1x,a",
                      "A,a,1,2,x,5,1,\"a", "A,a,1,2,x,5,1,a\na,b,1,2,x,5,1,b"})
        CHECK(!parse(ShelterClusters, rows));
    CHECK(!parse(Chokepoints, "C,c,0,0,asphalt,road_cut,yes,a|b,,2"));
    std::istringstream bad("Name,SourceId,YCm,XCm,Surface,RadiusCm,BuildingCount,BuildingIds");
    CHECK(!load_pilot_table(ShelterClusters, bad));
}
} // namespace

int main(int argc, char** argv) {
    replication();
    audio();
    for (auto device : {InputDevice::KeyboardMouse, InputDevice::Gamepad}) presentation(device);
    tables();
    if (argc == 2) {
        using enum PilotTable;
        for (const auto& [table, name] : std::map<PilotTable, std::string>{
                 {Buildings, "Buildings"}, {ShelterClusters, "ShelterClusters"},
                 {WaterNodes, "WaterNodes"}, {Chokepoints, "Chokepoints"}}) {
            std::ifstream csv(std::filesystem::path(argv[1]) / ("DT_Gemenos" + name + ".csv"));
            const auto rows = load_pilot_table(table, csv);
            CHECK(rows && !rows->empty());
            std::cout << name << " " << rows->size() << '\n';
        }
    }
}
