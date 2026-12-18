// Package 7 / M6: headless 60-minute solo survival vertical-slice stress harness.
// One authoritative loop drives M1 (input), M2 (inventory), M3 (simulation),
// M4 (combat/medical) and M5 (vehicles) on the real Gemenos-Saint-Pons pilot
// bundle, with ten save/reload round-trips and per-tick invariants.
#include "survival_core/combat.hpp"
#include "survival_core/input.hpp"
#include "survival_core/json.hpp"
#include "survival_core/vehicles.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace survival_core;
namespace fs = std::filesystem;

namespace {

// One M3 step per tick: drive_step is defined over exactly one 50 ms interval.
constexpr double dt = Simulation::step_sec;
constexpr std::uint64_t ticks = 3600 * 1000 / Simulation::step_ms;       // 72,000
constexpr std::uint64_t reload_every = 360 * 1000 / Simulation::step_ms; // 6 simulated minutes
constexpr std::uint64_t infected_count = 32;

struct Failure : std::runtime_error { using std::runtime_error::runtime_error; };

void require(bool condition, const std::string& what) {
    if (!condition) throw Failure(what);
}
void ok(Result r, const std::string& what) {
    require(bool(r), what + " failed with error " + std::to_string(static_cast<int>(r.error)));
}
bool finite(Vec2 p) { return std::isfinite(p.x) && std::isfinite(p.y); }
double distance(Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.y - b.y); }
bool within(double v, double lo, double hi) { return std::isfinite(v) && v >= lo && v <= hi; }

// ---------------------------------------------------------------- pilot data

struct Place {
    std::string id, name, kind;
    Vec2 xy;
};

struct Pilot {
    Vec2 min, max; // manifest surround bbox, local metres from the manifest origin
    std::map<std::string, std::array<double, 4>> templates; // length, width, floors, storey m
    std::vector<Place> landmarks, buildings;
    bool contains(Vec2 p) const {
        return finite(p) && p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y;
    }
};

json::Value read_json(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open " + path.string());
    std::ostringstream text;
    text << in.rdbuf();
    return json::parse(text.str());
}

Vec2 point(const json::Value& v) {
    const auto& a = v.as<json::Array>();
    if (a.size() != 2) throw json::Error("expected [x, y]");
    return {a[0].number(), a[1].number()};
}

std::string optional_string(const json::Value& object, std::string_view key) {
    const auto& o = object.as<json::Object>();
    auto it = o.find(key);
    return it == o.end() || it->second.is_null() ? std::string{} : it->second.as<std::string>();
}

Pilot load_pilot(const fs::path& dir) {
    const auto manifest = read_json(dir / "manifest.json");
    const auto& origin = manifest.at("transforms").at("subtract_origin_m").as<json::Array>();
    const auto& box = manifest.at("aoi").at("surround").at("bbox_2154").as<json::Array>();
    if (origin.size() != 2 || box.size() != 4) throw json::Error("bad manifest extent");
    Pilot p;
    p.min = {box[0].number() - origin[0].number(), box[1].number() - origin[1].number()};
    p.max = {box[2].number() - origin[0].number(), box[3].number() - origin[1].number()};
    if (!(p.min.x < p.max.x && p.min.y < p.max.y)) throw json::Error("empty manifest extent");
    for (const auto& [name, t] : manifest.at("templates").as<json::Object>()) {
        const auto& a = t.as<json::Array>();
        if (a.size() != 4) throw json::Error("bad template " + name);
        p.templates[name] = {a[0].number(), a[1].number(), a[2].number(), a[3].number()};
    }
    const auto landmarks = read_json(dir / "landmarks.geojson"); // keep alive across the loop
    for (const auto& f : landmarks.at("features").as<json::Array>()) {
        const auto& props = f.at("properties");
        p.landmarks.push_back({props.at("id").as<std::string>(), optional_string(props, "name"),
                               "landmark", point(props.at("xy"))});
    }
    const auto buildings = read_json(dir / "buildings.json");
    for (const auto& b : buildings.as<json::Array>()) {
        p.buildings.push_back({b.at("id").as<std::string>(), optional_string(b, "name"),
                               b.at("template_id").as<std::string>(), point(b.at("xy"))});
        if (!p.templates.contains(p.buildings.back().kind))
            throw json::Error("unknown template " + p.buildings.back().kind);
    }
    const auto& counts = manifest.at("feature_counts");
    if (counts.at("landmarks").uint() != p.landmarks.size() ||
        counts.at("buildings").uint() != p.buildings.size())
        throw json::Error("feature counts differ from manifest");
    for (const auto* list : {&p.landmarks, &p.buildings})
        for (const auto& place : *list)
            if (!p.contains(place.xy)) throw json::Error(place.id + " lies outside the pilot extent");
    return p;
}

// ------------------------------------------------------------ game content

struct Def { const char* name; Quantity grams, ml, max_stack; };
constexpr std::array<Def, 13> defs{{
    {"rifle", 3600, 4500, 1}, {"ammo", 12, 8, 30}, {"bandage", 30, 60, 10},
    {"tourniquet", 90, 150, 4}, {"splint", 180, 600, 2}, {"saline", 550, 600, 4},
    {"painkiller", 5, 5, 20}, {"fuel", 4200, 5000, 4}, {"food", 400, 500, 6},
    {"water", 1000, 1000, 4}, {"scrap", 800, 900, 1}, {"backpack", 1400, 2000, 1},
    {"pouch", 250, 400, 1}}};

const Def& def(std::string_view name) {
    for (const auto& d : defs)
        if (name == d.name) return d;
    throw Failure("unknown definition");
}
bool is_medical(std::string_view d) {
    return d == "bandage" || d == "tourniquet" || d == "splint" || d == "saline" || d == "painkiller";
}
bool is_haul(std::string_view d) { return d == "fuel" || d == "food" || d == "water" || d == "scrap"; }

constexpr EntityId player{1};
constexpr ContainerId rig{1}, pack{2}, pouch{3}, cache{4};
const std::vector<ContainerId> carried{rig, pack, pouch};

struct Ride {
    VehicleKind kind;
    EntityId id;
    ContainerId trunk, cab;
    double energy, capacity, cruise_mps;
    const char* name;
};
constexpr std::array<Ride, 3> rides{{
    {VehicleKind::Bicycle, {10}, {20}, {21}, 0, 0, 6, "bicycle"},
    {VehicleKind::QuietEv, {11}, {22}, {23}, 70, 100, 12, "quiet_ev"},
    {VehicleKind::CombustionUtility, {12}, {24}, {25}, 40, 80, 14, "combustion_utility"}}};

struct Site {
    std::size_t building;
    ContainerId box;
    EntityId door, window;
    bool looted{};
};

enum class Step { Walk, WalkToVehicle, Enter, Drive, Exit, Ambush, Loot, Shoot, Stash, Unload, Restock, Service };
constexpr std::size_t on_foot = 3; // ride index meaning "no vehicle"
struct Order {
    Step step;
    Vec2 target{};
    std::size_t site{};
    std::size_t ride{on_foot};
};

struct Counters {
    std::uint64_t inventory_transfers{}, transfer_rejections{}, stack_merges{}, quick_slot_equips{},
        medical_treatments{}, treatment_rejections{}, treatment_shortages{}, wounds{}, shots_fired{},
        component_strikes{}, destructibles_damaged{}, refuels{}, buildings_looted{}, items_looted{},
        d021_checks{}, invariant_checks{}, inventory_audits{}, glyph_switches{}, deadzone_checks{},
        button_events{}, weather_changes{}, flashlight_toggles{}, peak_hunting{}, peak_tracks{},
        save_reloads{}, stranded{}, tasks{}, inventory_revision{}, ledger_entries{}, clock_days{};
    std::array<std::uint64_t, 3> trips{};
    std::array<double, 3> drive_m{}, final_energy{};
    double walked_m{}, min_light{1}, final_hour{}, min_blood{100}, solar_recharge_s{}, battery_pct{};
    bool operator==(const Counters&) const = default;
};

struct Report {
    Counters c;
    std::array<std::string, 4> saves;
    std::uint64_t hash{};
    std::vector<double> tick_ms;
    double wall_ms{}, reload_ms_max{};
    std::string base;
};

std::uint64_t fnv1a(const std::array<std::string, 4>& parts) {
    std::uint64_t h = 0xcbf29ce484222325ULL;
    for (const auto& s : parts) {
        for (unsigned char ch : s) h = (h ^ ch) * 0x100000001b3ULL;
        h = (h ^ 0xff) * 0x100000001b3ULL;
    }
    return h;
}

// -------------------------------------------------------------- the slice

class Slice {
public:
    Slice(const Pilot& pilot, std::uint64_t seed) : pilot_(pilot), rng_(seed) { setup(); }
    Report run();

private:
    struct Stack { ItemId id; Quantity count; std::string definition; ContainerId location; };

    std::uint64_t roll(std::uint64_t n) { return rng_.next() % n; }
    double uniform() { return static_cast<double>(rng_.next() >> 11) * 0x1.0p-53; }
    std::vector<std::size_t> buildings_near(Vec2 centre, double radius) const;
    void setup();
    void build_inventory();
    void add_agents();

    // M1
    InputDevice device() const { return c_.tasks % 2 ? InputDevice::Gamepad : InputDevice::KeyboardMouse; }
    void note_device();
    ActionEvent press(Action action);
    std::optional<Vec2> steer(Vec2 from, Vec2 to);

    // M2
    InventoryViewSnapshot view() const { return inventory_->view(battery_pct()); }
    std::vector<Stack> stacks(const std::vector<ContainerId>& where) const;
    std::optional<Stack> find(std::string_view definition, const std::vector<ContainerId>& where) const;
    Quantity units(std::string_view definition, const std::vector<ContainerId>& where) const;
    bool transfer(const Stack& s, std::initializer_list<ContainerId> destinations);
    void consumed(const Stack& s);
    void consolidate();
    void requip();
    void open_inventory();
    void d021();

    // Controller
    void plan_task();
    void control(std::uint64_t n);
    bool walk(Vec2 target);
    bool drive(const Order& o);
    bool fire();
    void loot(Site& site);
    void shoot(Site& site);
    void stash(const Ride& ride);
    void unload(std::optional<std::size_t> ride);
    void restock();
    void service(const Ride& ride);
    void strand();

    // World
    void environment(std::uint64_t n);
    void medical(std::uint64_t n);
    bool needs_care() const;
    void contacts(std::uint64_t n);
    void invariants();
    void audit();
    std::array<std::string, 4> saves() const;
    void save_reload();
    unsigned battery_pct() const { return static_cast<unsigned>(std::lround(battery_)); }
    const Vehicle& vehicle(const Ride& r) const { return fleet_->vehicles().at(r.id); }

    const Pilot& pilot_;
    SplitMix64 rng_;
    std::unique_ptr<InventoryWorld> inventory_ = std::make_unique<InventoryWorld>();
    Simulation sim_;
    CombatWorld combat_;
    std::unique_ptr<VehicleWorld> fleet_;
    InputRouter router_;
    InputDevice last_device_{InputDevice::KeyboardMouse};

    Vec2 base_{}, pos_{};
    std::string base_name_;
    Stance stance_{Stance::Standing};
    bool sprint_{}, crouched_{}, flashlight_{};
    double battery_{100};
    std::uint64_t glow_until_{}, next_treat_{}, next_bite_{}, next_fire_{}, now_{};
    std::optional<std::size_t> riding_;
    std::deque<Order> plan_;
    std::vector<Site> sites_;
    std::size_t foot_sites_{};
    std::array<std::vector<std::size_t>, 3> destinations_; // site indices per vehicle class
    std::array<std::size_t, 3> next_destination_{};
    std::vector<ContainerId> roots_;
    std::size_t foot_tasks_{};

    std::map<std::string, Quantity> expect_units_;
    std::set<ItemId> expect_ids_;
    Quantity expect_grams_{};
    std::uint64_t audited_revision_{~0ULL};
    ItemId rifle_{};
    Counters c_;
    double reload_ms_max_{};
    std::uint64_t footstep_ticks_{};
};

std::vector<std::size_t> Slice::buildings_near(Vec2 centre, double radius) const {
    std::vector<std::size_t> out;
    std::size_t nearest = 0;
    for (std::size_t i = 0; i < pilot_.buildings.size(); ++i) {
        const double d = distance(centre, pilot_.buildings[i].xy);
        if (d <= radius) out.push_back(i);
        if (d < distance(centre, pilot_.buildings[nearest].xy)) nearest = i;
    }
    if (out.empty()) out.push_back(nearest);
    return out;
}

void Slice::setup() {
    // Base camp: the Gémenos village landmark when present.
    const auto& marks = pilot_.landmarks;
    auto base = std::find_if(marks.begin(), marks.end(), [](const Place& p) { return p.name == "Gémenos"; });
    if (base == marks.end()) base = marks.begin();
    require(base != marks.end(), "pilot has no landmarks");
    base_ = pos_ = base->xy;
    base_name_ = base->name;

    // Foot sites: the 36 buildings closest to base. Vehicle destinations: the
    // nearest building to landmarks banded by distance for each vehicle class.
    std::vector<std::size_t> order(pilot_.buildings.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return distance(base_, pilot_.buildings[a].xy) < distance(base_, pilot_.buildings[b].xy);
    });
    std::map<std::size_t, std::size_t> site_of;
    auto add_site = [&](std::size_t building) {
        auto [it, fresh] = site_of.try_emplace(building, sites_.size());
        if (fresh) {
            const std::uint64_t k = sites_.size();
            sites_.push_back({building, {100 + k}, {1000 + 2 * k}, {1001 + 2 * k}});
        }
        return it->second;
    };
    for (std::size_t i = 0; i < std::min<std::size_t>(36, order.size()); ++i) add_site(order[i]);
    foot_sites_ = sites_.size();
    std::vector<std::size_t> landmarks(marks.size());
    for (std::size_t i = 0; i < landmarks.size(); ++i) landmarks[i] = i;
    std::stable_sort(landmarks.begin(), landmarks.end(), [&](std::size_t a, std::size_t b) {
        return distance(base_, marks[a].xy) < distance(base_, marks[b].xy);
    });
    constexpr std::array<double, 4> bands{300, 1000, 2000, 3200};
    for (std::size_t k = 0; k < 3; ++k) {
        for (auto i : landmarks) {
            const double d = distance(base_, marks[i].xy);
            if (d > bands[k] && d <= bands[k + 1] && destinations_[k].size() < 3)
                destinations_[k].push_back(add_site(buildings_near(marks[i].xy, 0).front()));
        }
    }
    for (std::size_t k = 0; k < 3; ++k) // fall back to any band rather than idling a vehicle
        if (destinations_[k].empty())
            for (const auto& band : destinations_)
                if (!band.empty()) { destinations_[k] = band; break; }
    require(!destinations_[0].empty(), "no landmark destinations within 3.2 km of base");

    build_inventory();
    fleet_ = std::make_unique<VehicleWorld>(*inventory_);
    for (std::size_t k = 0; k < rides.size(); ++k) {
        const auto& r = rides[k];
        const double angle = static_cast<double>(k) * std::numbers::pi / 2;
        Vehicle v{r.kind, r.trunk, r.cab, r.energy, {base_.x + 4 * std::cos(angle), base_.y + 4 * std::sin(angle)}, 0};
        ok(fleet_->add_vehicle(r.id, v), "add_vehicle");
        roots_.push_back(r.trunk);
        roots_.push_back(r.cab);
        ok(combat_.add_component({3000 + 2 * k}, ComponentKind::VehicleTire, Material::Wood, 2), "tire");
        ok(combat_.add_component({3001 + 2 * k}, ComponentKind::VehicleGlass, Material::Glass, 0.5), "glass");
    }
    // Pre-load one fuel stack into the utility trunk.
    if (auto fuel = find("fuel", {cache})) transfer(*fuel, {rides[2].trunk});

    ok(combat_.add_patient(player), "add_patient");
    for (const auto& s : sites_) {
        const auto& kind = pilot_.buildings[s.building].kind;
        const bool rural = kind == "shed_outbuilding" || kind == "barn_or_warehouse";
        ok(combat_.add_component(s.door, ComponentKind::Door, Material::Wood, 4), "door");
        ok(rural ? combat_.add_component(s.window, ComponentKind::Shutter, Material::SheetMetal, 0.4)
                 : combat_.add_component(s.window, ComponentKind::Window, Material::Glass, 0.6), "window");
    }
    // D-019 R: 120-minute test day from noon, so the hour spans noon to midnight.
    ok(sim_.configure_clock(120, 12.0), "configure_clock");
    add_agents();
    ok(inventory_->equip_quick_slot(rig, 1, rifle_), "equip rifle");
    ++c_.quick_slot_equips;
    requip();
}

void Slice::build_inventory() {
    PhysicalInventory s;
    for (const auto& d : defs) s.definitions[d.name] = {d.grams, d.ml, d.max_stack > 1, d.max_stack};
    s.containers[rig] = {ContainerKind::PlayerRig, 40000, 50000, 12};
    s.containers[pack] = {ContainerKind::Backpack, 28000, 45000, 24};
    s.containers[pouch] = {ContainerKind::Pouch, 4000, 5000, 8};
    s.containers[cache] = {ContainerKind::WorldContainer, 2000000, 3000000, 800};
    roots_ = {rig, cache};
    std::uint64_t next = 1;
    auto put = [&](const char* d, ContainerId at, Quantity n, std::optional<ContainerId> owns = {}) {
        ItemId id{next++};
        s.items[id] = {d, at, n, owns};
        return id;
    };
    put("backpack", rig, 1, pack);
    put("pouch", rig, 1, pouch);
    rifle_ = put("rifle", rig, 1);
    put("ammo", rig, 30);
    put("ammo", pack, 30);
    put("bandage", pouch, 6);
    put("tourniquet", pouch, 2);
    put("painkiller", pouch, 10);
    put("splint", pack, 1);
    put("saline", pack, 1);
    put("food", pack, 2);
    put("water", pack, 1);
    for (auto [d, n] : std::initializer_list<std::pair<const char*, Quantity>>{
             {"fuel", 4}, {"fuel", 4}, {"fuel", 3}, {"bandage", 10}, {"tourniquet", 3}, {"saline", 3},
             {"splint", 2}, {"painkiller", 20}, {"ammo", 30}, {"ammo", 30}, {"ammo", 30}, {"food", 6}})
        put(d, cache, n);

    // Building containers: capacity follows the manifest template footprint.
    const std::map<std::string, std::vector<const char*>> tables{
        {"shed_outbuilding", {"fuel", "scrap", "water"}},
        {"barn_or_warehouse", {"fuel", "scrap", "ammo", "tourniquet"}},
        {"civic_or_abbey", {"bandage", "saline", "splint", "painkiller", "tourniquet"}}};
    const std::vector<const char*> house{"food", "water", "bandage", "painkiller", "ammo", "saline"};
    for (const auto& site : sites_) {
        const auto& b = pilot_.buildings[site.building];
        const auto& t = pilot_.templates.at(b.kind);
        const double area = t[0] * t[1] * std::max(1.0, t[2]);
        s.containers[site.box] = {ContainerKind::WorldContainer, static_cast<Quantity>(area * 800),
                                  static_cast<Quantity>(area * 1200), 6 + 2 * static_cast<Quantity>(t[2])};
        roots_.push_back(site.box);
        auto table = tables.find(b.kind);
        const auto& pool = table == tables.end() ? house : table->second;
        for (std::uint64_t i = 0, n = 2 + roll(3); i < n; ++i) {
            const auto& d = def(pool[roll(pool.size())]);
            put(d.name, site.box, d.max_stack > 1 ? 1 + roll(std::max<Quantity>(1, d.max_stack / 3)) : 1);
        }
    }
    for (const auto& [id, item] : s.items) {
        expect_ids_.insert(id);
        expect_units_[item.definition] += item.count;
        expect_grams_ += s.definitions.at(item.definition).weight_grams * item.count;
    }
    ok(InventoryWorld::create(std::move(s), *inventory_), "InventoryWorld::create");
}

void Slice::add_agents() {
    std::vector<Vec2> centres;
    for (const auto& band : destinations_)
        for (auto site : band) centres.push_back(pilot_.buildings[sites_[site].building].xy);
    for (std::uint64_t i = 0; i < infected_count; ++i) {
        const bool village = i < 20 || centres.empty();
        const Vec2 centre = village ? base_ : centres[i % centres.size()];
        const auto homes = buildings_near(centre, village ? 450 : 300);
        InfectedAgent a;
        a.id = {i + 1};
        a.home_anchor = a.position = pilot_.buildings[homes[roll(homes.size())]].xy;
        a.heading = uniform() * 2 * std::numbers::pi - std::numbers::pi;
        a.speed = 1.0 + 0.3 * uniform();
        a.state = InfectedState::Patrol;
        const auto route = buildings_near(a.home_anchor, 220);
        a.waypoints.push_back(a.home_anchor);
        for (int w = 0; w < 3; ++w) a.waypoints.push_back(pilot_.buildings[route[roll(route.size())]].xy);
        ok(sim_.add_agent(std::move(a)), "add_agent");
    }
}

// --------------------------------------------------------------------- M1

void Slice::note_device() {
    if (router_.active_device() != last_device_) {
        last_device_ = router_.active_device();
        ++c_.glyph_switches;
    }
}

ActionEvent Slice::press(Action action) {
    const auto dev = device();
    const auto down = router_.button(dev, action, true);
    const auto up = router_.button(dev, action, false);
    require(down == ActionEvent{action, 1.0} && up == ActionEvent{action, 0.0}, "button routing");
    require(router_.active_device() == dev, "pressed device owns glyphs");
    const auto hint = router_.prompt(std::nullopt, action);
    require(hint && hint->suggestion == action && hint->glyphs == dev, "context hint glyphs");
    const auto explicit_hint = router_.prompt(down, Action::Interact);
    require(explicit_hint && explicit_hint->suggestion == action, "explicit action outranks suggestion");
    note_device();
    ++c_.button_events;
    return down;
}

// Converts a desired direction into routed movement axes. Returns the unit
// direction and throttle the authority will apply, or nothing when idle.
std::optional<Vec2> Slice::steer(Vec2 from, Vec2 to) {
    const double d = distance(from, to);
    if (d == 0) return std::nullopt;
    const Vec2 u{(to.x - from.x) / d, (to.y - from.y) / d};
    const auto dev = device();
    const double stick = dev == InputDevice::Gamepad ? 0.95 : 1.0;
    const auto axes = router_.axes(dev, false, u.x * stick, u.y * stick);
    require(axes[0].action == Action::MoveX && axes[1].action == Action::MoveY, "movement axes");
    require(router_.active_device() == dev, "moving device owns glyphs");
    note_device();
    const Vec2 v{axes[0].value, axes[1].value};
    const double magnitude = std::hypot(v.x, v.y);
    require(std::isfinite(magnitude) && magnitude > 0 && magnitude <= 1 + 1e-9, "axis magnitude");
    if (dev == InputDevice::Gamepad)
        require(std::abs(magnitude - (0.95 - 0.18) / (1 - 0.18)) < 1e-9, "radial deadzone remap");
    return Vec2{v.x / magnitude * std::min(magnitude, 1.0), v.y / magnitude * std::min(magnitude, 1.0)};
}

// --------------------------------------------------------------------- M2

std::vector<Slice::Stack> Slice::stacks(const std::vector<ContainerId>& where) const {
    std::vector<Stack> out;
    for (const auto& [id, item] : inventory_->view(battery_pct()).physical.items)
        if (!item.container_id && std::find(where.begin(), where.end(), item.location) != where.end())
            out.push_back({id, item.count, item.definition, item.location});
    return out;
}

std::optional<Slice::Stack> Slice::find(std::string_view definition, const std::vector<ContainerId>& where) const {
    for (const auto& s : stacks(where))
        if (s.definition == definition) return s;
    return std::nullopt;
}

Quantity Slice::units(std::string_view definition, const std::vector<ContainerId>& where) const {
    Quantity n = 0;
    for (const auto& s : stacks(where))
        if (s.definition == definition) n += s.count;
    return n;
}

bool Slice::transfer(const Stack& s, std::initializer_list<ContainerId> destinations) {
    for (auto to : destinations) {
        if (to == s.location) continue;
        // Moves into world storage use the M2 Drop command; others use Transfer.
        const bool world = inventory_->container(to)->kind == ContainerKind::WorldContainer;
        const auto r = world ? inventory_->drop_to_world(s.id, s.location, to)
                             : inventory_->transfer_item(s.id, s.location, to);
        if (r) {
            ++c_.inventory_transfers;
            return true;
        }
        ++c_.transfer_rejections;
    }
    return false;
}

void Slice::consumed(const Stack& s) {
    --expect_units_[s.definition];
    expect_grams_ -= def(s.definition).grams;
    if (s.count == 1) expect_ids_.erase(s.id);
}

void Slice::consolidate() {
    for (int pass = 0; pass < 16; ++pass) {
        bool merged = false;
        const auto all = stacks(carried);
        for (std::size_t i = 0; i < all.size() && !merged; ++i)
            for (std::size_t j = 0; j < all.size() && !merged; ++j) {
                const auto &a = all[i], &b = all[j];
                if (i == j || a.definition != b.definition || a.count > b.count ||
                    a.count + b.count > def(a.definition).max_stack || def(a.definition).max_stack == 1)
                    continue;
                if (inventory_->merge_stack(a.id, b.id)) {
                    expect_ids_.erase(a.id);
                    ++c_.stack_merges;
                    merged = true;
                } else {
                    ++c_.transfer_rejections;
                }
            }
        if (!merged) return;
    }
}

void Slice::requip() {
    constexpr std::array<std::pair<unsigned, const char*>, 3> slots{{{2, "bandage"}, {3, "tourniquet"}, {4, "painkiller"}}};
    for (auto [slot, d] : slots) {
        if (view().physical.quick_slots.contains({rig, slot})) continue;
        if (auto s = find(d, carried)) {
            ok(inventory_->equip_quick_slot(rig, slot, s->id), "equip quick slot");
            ++c_.quick_slot_equips;
        }
    }
}

// D-021: the same physical inventory, loads and revision are visible at any
// tablet charge. Power is metadata only.
void Slice::d021() {
    const auto full = inventory_->view(100), empty = inventory_->view(0), live = view();
    require(full.tablet_power_pct == 100 && empty.tablet_power_pct == 0, "D-021 power metadata");
    for (const auto* other : {&empty, &live})
        require(other->physical == full.physical && other->loads == full.loads &&
                other->revision == full.revision, "D-021 battery parity");
    ++c_.d021_checks;
}

void Slice::open_inventory() {
    press(Action::ToggleInventory);
    press(Action::ToggleTablet);
    glow_until_ = now_ + 60;
    d021();
    press(Action::ToggleInventory);
}

// -------------------------------------------------------------- controller

void Slice::plan_task() {
    ++c_.tasks;
    // Task cycle: foot, bicycle, crouched foot, EV, sprint foot, utility.
    const auto slot = c_.tasks % 6;
    std::optional<std::size_t> ride;
    if (slot == 1) ride = 0;
    if (slot == 3) ride = 1;
    if (slot == 5) ride = 2;
    if (ride) {
        const auto& v = vehicle(rides[*ride]);
        const bool fuel = units("fuel", {cache, rides[2].trunk, rides[2].cab}) > 0;
        if ((*ride == 1 && v.energy < 8) || (*ride == 2 && v.energy < 8 && !fuel)) ride.reset();
    }
    if (!ride) {
        stance_ = slot == 2 ? Stance::Crouching : Stance::Standing;
        sprint_ = slot == 4;
        std::optional<std::size_t> pick;
        for (std::size_t i = 0; i < foot_sites_ && !pick; ++i)
            if (!sites_[i].looted) pick = i;
        const std::size_t site = pick.value_or(foot_tasks_ % foot_sites_);
        ++foot_tasks_;
        const Vec2 xy = pilot_.buildings[sites_[site].building].xy;
        plan_ = {{Step::Walk, xy}, {Step::Loot, {}, site}, {Step::Shoot, {}, site},
                 {Step::Walk, base_}, {Step::Unload}, {Step::Restock}};
        return;
    }
    stance_ = Stance::Standing;
    sprint_ = false;
    const auto k = *ride;
    const auto& band = destinations_[k];
    const std::size_t site = band[next_destination_[k]++ % band.size()];
    const Vec2 xy = pilot_.buildings[sites_[site].building].xy;
    const double angle = static_cast<double>(k) * std::numbers::pi / 2;
    const Vec2 park{base_.x + 4 * std::cos(angle), base_.y + 4 * std::sin(angle)};
    plan_ = {{Step::WalkToVehicle, {}, 0, k}, {Step::Enter, {}, 0, k}, {Step::Drive, xy, 0, k},
             {Step::Exit, {}, 0, k}, {Step::Ambush, {}, 0, k}, {Step::Loot, {}, site, k},
             {Step::Shoot, {}, site, k}, {Step::Stash, {}, 0, k}, {Step::Enter, {}, 0, k},
             {Step::Drive, park, 0, k}, {Step::Exit, {}, 0, k}, {Step::Unload, {}, 0, k},
             {Step::Restock}, {Step::Service, {}, 0, k}};
}

bool Slice::walk(Vec2 target) {
    if (distance(pos_, target) < 0.75) return true;
    const auto dir = steer(pos_, target);
    if (!dir) return true;
    const double base = sprint_ ? 3.4 : stance_ == Stance::Crouching ? 0.8 : 1.6;
    const double speed = base * inventory_->load(rig)->movement_multiplier(18000) * std::hypot(dir->x, dir->y);
    const double step = std::min(distance(pos_, target), speed * dt);
    const double norm = std::hypot(dir->x, dir->y);
    pos_ = {pos_.x + dir->x / norm * step, pos_.y + dir->y / norm * step};
    c_.walked_m += step;
    if (++footstep_ticks_ % 10 == 0) {
        const double db = sprint_ ? 55 : stance_ == Stance::Crouching ? 22 : 38;
        ok(sim_.emit_sound({pos_, db, sprint_ ? NoiseKind::FootstepSprint : NoiseKind::FootstepWalk}), "footstep");
    }
    return false;
}

bool Slice::drive(const Order& o) {
    const auto& r = rides[o.ride];
    const auto& v = vehicle(r);
    const double d = distance(v.position, o.target);
    if (d < 0.5) return true;
    const auto dir = steer(v.position, o.target);
    const double throttle = std::hypot(dir->x, dir->y);
    const double speed = std::min(r.cruise_mps * throttle, d / Simulation::step_sec);
    const auto result = fleet_->drive_step(r.id, speed, std::atan2(dir->y, dir->x), sim_);
    if (result.error == ErrorCode::Exhausted) {
        strand();
        return false;
    }
    ok(result, std::string("drive_step ") + r.name);
    c_.drive_m[o.ride] += speed * Simulation::step_sec;
    pos_ = vehicle(r).position;
    return false;
}

// Out of energy: get off and continue the plan on foot.
void Slice::strand() {
    ++c_.stranded;
    riding_.reset();
    std::deque<Order> rest;
    for (auto o : plan_) {
        if (o.step == Step::Drive) o.step = Step::Walk;
        if (o.step != Step::Enter && o.step != Step::Exit && o.step != Step::Stash) rest.push_back(o);
    }
    plan_ = std::move(rest);
}

bool Slice::fire() {
    auto ammo = find("ammo", carried);
    if (!ammo) return false;
    press(Action::QuickSlot1);
    press(Action::PrimaryAction);
    ok(inventory_->consume_one(ammo->id, "ammo", inventory_->revision()), "consume ammo");
    consumed(*ammo);
    ok(sim_.emit_sound({pos_, 120, NoiseKind::Gunshot}), "gunshot");
    ++c_.shots_fired;
    return true;
}

void Slice::loot(Site& site) {
    press(Action::Interact);
    ok(sim_.emit_sound({pos_, 50, NoiseKind::Door}), "door");
    if (!site.looted) {
        for (const auto& s : stacks({site.box})) {
            const bool keep = is_medical(s.definition) || s.definition == "ammo";
            if (keep ? transfer(s, {pouch, pack, rig}) : transfer(s, {pack, rig})) ++c_.items_looted;
        }
        site.looted = true;
        ++c_.buildings_looted;
        consolidate();
        requip();
    }
    // A glass cut while forcing entry keeps M4 care exercised deterministically.
    if (roll(3) == 0) {
        ok(combat_.wound(player, roll(2) ? BodyZone::LeftArm : BodyZone::RightArm,
                         {20, 10 + static_cast<double>(roll(30))}), "glass wound");
        ++c_.wounds;
    }
    open_inventory();
}

void Slice::shoot(Site& site) {
    if (!fire()) return;
    Impact door{}, pane{};
    ok(combat_.strike(site.door, {420, 90}, 8, door), "strike door");
    ++c_.component_strikes;
    if (door.penetrated()) {
        ok(combat_.strike(site.window, door.residual, 0, pane), "strike window");
        ++c_.component_strikes;
    }
}

void Slice::stash(const Ride& r) {
    require(distance(pos_, vehicle(r).position) < 3, "stash needs proximity to the vehicle");
    press(Action::Interact);
    for (const auto& s : stacks(carried))
        if (is_haul(s.definition)) transfer(s, {r.trunk, r.cab});
    open_inventory();
}

void Slice::unload(std::optional<std::size_t> ride) {
    press(Action::Interact);
    for (const auto& s : stacks(carried))
        if (is_haul(s.definition)) transfer(s, {cache});
    if (ride && distance(vehicle(rides[*ride]).position, base_) < 8)
        for (const auto& s : stacks({rides[*ride].trunk, rides[*ride].cab})) transfer(s, {cache});
    open_inventory();
}

void Slice::restock() {
    constexpr std::array<std::pair<const char*, Quantity>, 6> wants{{
        {"bandage", 8}, {"tourniquet", 2}, {"painkiller", 10}, {"splint", 1}, {"saline", 2}, {"ammo", 60}}};
    for (auto [d, want] : wants) {
        while (units(d, carried) < want) {
            auto s = find(d, {cache});
            const bool small = std::string_view(d) != "splint" && std::string_view(d) != "saline" &&
                               std::string_view(d) != "ammo";
            if (!s || !(small ? transfer(*s, {pouch, pack}) : transfer(*s, {pack, rig}))) break;
        }
    }
    consolidate();
    requip();
}

void Slice::service(const Ride& r) {
    if (r.kind != VehicleKind::CombustionUtility || distance(vehicle(r).position, base_) > 8) return;
    while (vehicle(r).energy <= 70) {
        auto fuel = find("fuel", {cache, r.trunk, r.cab});
        if (!fuel) return;
        press(Action::Interact);
        ok(fleet_->refuel(r.id, fuel->id, inventory_->revision()), "refuel");
        consumed(*fuel);
        ++c_.refuels;
    }
}

void Slice::control(std::uint64_t n) {
    if (plan_.empty()) plan_task();
    // Deadzone probe: idle gamepad drift stays silent; KB/M has no deadzone.
    if (n % 200 == 0) {
        if (device() == InputDevice::Gamepad) {
            const auto before = router_.active_device();
            const auto look = router_.axes(InputDevice::Gamepad, true, 0.1, -0.08);
            require(look[0].value == 0 && look[1].value == 0 && router_.active_device() == before,
                    "gamepad deadzone swallows drift");
        } else {
            const auto look = router_.axes(InputDevice::KeyboardMouse, true, 0.1, 0);
            require(look[0] == ActionEvent{Action::LookX, 0.1}, "KB/M look passes through");
            note_device();
        }
        ++c_.deadzone_checks;
    }
    const bool want_crouch = stance_ == Stance::Crouching;
    if (want_crouch != crouched_) { press(Action::Crouch); crouched_ = want_crouch; }
    if (sprint_ && !riding_ && n % 400 == 0) press(Action::Sprint);

    auto& o = plan_.front();
    bool done = true;
    switch (o.step) {
    case Step::Walk: done = walk(o.target); break;
    case Step::WalkToVehicle: done = distance(pos_, vehicle(rides[o.ride]).position) < 2 ||
                                     walk(vehicle(rides[o.ride]).position); break;
    case Step::Drive: done = drive(o); break;
    case Step::Enter:
        if (needs_care()) { done = false; break; } // treat bleeding before mounting up
        require(distance(pos_, vehicle(rides[o.ride]).position) < 3, "enter needs proximity");
        press(Action::Interact);
        riding_ = o.ride;
        pos_ = vehicle(rides[o.ride]).position;
        ++c_.trips[o.ride];
        break;
    case Step::Exit: press(Action::Interact); riding_.reset(); break;
    case Step::Ambush: {
        Impact smash{};
        ok(combat_.strike({3001 + 2 * o.ride}, {60, 25}, 0.5, smash), "strike vehicle glass");
        ok(combat_.wound(player, roll(2) ? BodyZone::LeftLeg : BodyZone::Torso,
                         {35, 18 + static_cast<double>(roll(20))}), "ambush wound");
        ++c_.component_strikes;
        ++c_.wounds;
        fire();
        break;
    }
    case Step::Loot: loot(sites_[o.site]); break;
    case Step::Shoot: shoot(sites_[o.site]); break;
    case Step::Stash: stash(rides[o.ride]); break;
    case Step::Unload: unload(o.ride == on_foot ? std::nullopt : std::optional{o.ride}); break;
    case Step::Restock: restock(); break;
    case Step::Service: service(rides[o.ride]); break;
    }
    if (done) plan_.pop_front();
}

// -------------------------------------------------------------------- world

void Slice::environment(std::uint64_t n) {
    if (n % 6000 == 0 && n > 0) { // weather front every 5 simulated minutes
        const auto next = static_cast<WeatherState>(roll(5));
        if (next != sim_.weather()) ++c_.weather_changes;
        ok(sim_.set_weather(next), "set_weather");
    }
    const double light = sim_.clock().ambient_light();
    c_.min_light = std::min(c_.min_light, light);
    if ((light < 0.35) != flashlight_) {
        press(Action::ToggleFlashlight);
        flashlight_ = !flashlight_;
        ++c_.flashlight_toggles;
    }
    battery_ = std::max(0.0, 100 - static_cast<double>(n) * dt / 30); // 1 %/30 s, empty at 50 min
}

bool Slice::needs_care() const {
    const auto& m = combat_.patients().at(player);
    const bool bleeding = std::any_of(m.zones.begin(), m.zones.end(),
                                      [](const Wound& w) { return w.bleeding_per_second > 0; });
    return (bleeding && (find("bandage", carried) || find("tourniquet", carried))) ||
           (m.blood_volume < 75 && find("saline", carried));
}

void Slice::medical(std::uint64_t n) {
    if (riding_ || n < next_treat_) return;
    const auto& m = combat_.patients().at(player);
    // Candidate care in priority order; the first one with a carried supply wins.
    std::vector<std::pair<BodyZone, Treatment>> wants;
    for (unsigned z = 0; z < 6; ++z) {
        const auto& w = m.zones[z];
        const auto zone = static_cast<BodyZone>(z);
        const bool limb = zone >= BodyZone::LeftArm;
        if (limb && w.bleeding_per_second >= 0.4) wants.push_back({zone, Treatment::Tourniquet});
        if (w.bleeding_per_second > 0) wants.push_back({zone, Treatment::Bandage});
        if (limb && w.fractured && !w.splinted) wants.push_back({zone, Treatment::Splint});
    }
    if (m.blood_volume < 75) wants.push_back({BodyZone::Torso, Treatment::Saline});
    if (m.shock > 25) wants.push_back({BodyZone::Head, Treatment::Painkiller});
    if (wants.empty()) return;
    next_treat_ = n + 20; // one action per simulated second
    constexpr std::array<const char*, 5> names{"bandage", "tourniquet", "splint", "saline", "painkiller"};
    std::optional<Stack> item;
    BodyZone zone{};
    Treatment treatment{};
    for (auto [z, t] : wants)
        if ((item = find(names[static_cast<unsigned>(t)], carried))) {
            zone = z;
            treatment = t;
            break;
        }
    if (!item) {
        ++c_.treatment_shortages;
        return;
    }
    // Quick slots 2-4 resolve their referenced stack; other care uses SecondaryAction.
    unsigned slot = treatment == Treatment::Bandage ? 2 : treatment == Treatment::Tourniquet ? 3
                  : treatment == Treatment::Painkiller ? 4 : 0;
    if (slot) {
        press(static_cast<Action>(static_cast<unsigned>(Action::QuickSlot1) + slot - 1));
        const auto quick = view().physical.quick_slots;
        if (auto q = quick.find({rig, slot}); q != quick.end()) {
            for (const auto& s : stacks(carried))
                if (s.id == q->second && s.definition == item->definition) item = s;
        }
    } else {
        press(Action::SecondaryAction);
    }
    if (combat_.treat({player, zone, treatment, item->id, inventory_->revision()}, *inventory_)) {
        consumed(*item);
        ++c_.medical_treatments;
        requip();
    } else {
        ++c_.treatment_rejections;
    }
}

void Slice::contacts(std::uint64_t n) {
    std::uint64_t hunting = 0;
    bool threatened = false;
    for (const auto& [id, a] : sim_.agents()) {
        if (a.state == InfectedState::Hunt) ++hunting;
        const double d = distance(a.position, pos_);
        if (riding_) continue;
        if (a.state == InfectedState::Hunt && d < 1.6 && n >= next_bite_) {
            ok(combat_.wound(player, static_cast<BodyZone>(roll(6)), {30, 12 + static_cast<double>(roll(28))}), "bite");
            ++c_.wounds;
            next_bite_ = n + 400;
        }
        threatened |= a.state >= InfectedState::Alert && d < 15;
    }
    if (threatened && n >= next_fire_) {
        fire();
        next_fire_ = n + 100;
    }
    c_.peak_hunting = std::max(c_.peak_hunting, hunting);
}

void Slice::audit() {
    const auto v = view();
    std::map<std::string, Quantity> units;
    std::set<ItemId> ids;
    Quantity grams = 0;
    for (const auto& [id, item] : v.physical.items) {
        ids.insert(id);
        units[item.definition] += item.count;
        grams += v.physical.definitions.at(item.definition).weight_grams * item.count;
    }
    auto expected = expect_units_;
    std::erase_if(expected, [](const auto& e) { return e.second == 0; });
    require(ids == expect_ids_, "item instance conservation");
    require(units == expected, "item unit conservation");
    require(grams == expect_grams_, "item mass conservation");
    Quantity roots = 0;
    for (const auto& [id, cont] : v.physical.containers) {
        const auto& load = v.loads.at(id);
        require(load.weight_grams <= cont.max_weight_grams && load.volume_ml <= cont.max_volume_ml &&
                load.slots <= cont.max_slots, "container capacity bound");
        if (cont.kind != ContainerKind::Backpack && cont.kind != ContainerKind::Pouch) roots += load.weight_grams;
    }
    require(roots == grams, "root loads equal total item mass");
    d021();
    audited_revision_ = v.revision;
    ++c_.inventory_audits;
}

void Slice::invariants() {
    const auto& clock = sim_.clock();
    require(within(clock.hour(), 0, 24) && clock.hour() < 24 && within(clock.ambient_light(), 0, 1) &&
            std::isfinite(clock.solar_elevation()), "clock finite");
    require(pilot_.contains(pos_), "player inside pilot extent");
    require(sim_.actor() && sim_.actor()->position == pos_, "actor mirrors player");
    require(sim_.agents().size() == infected_count, "infected persist");
    for (const auto& [id, a] : sim_.agents())
        require(pilot_.contains(a.position) && pilot_.contains(a.home_anchor) && std::isfinite(a.heading) &&
                within(a.suspicion, 0, 1) && (!a.last_known || pilot_.contains(*a.last_known)),
                "infected state finite and in bounds");
    for (const auto& t : sim_.tracks())
        require(pilot_.contains(t.position) && std::isfinite(t.heading) && std::isfinite(t.age_sec) &&
                t.intensity > 0 && t.intensity <= 1, "track finite");
    c_.peak_tracks = std::max<std::uint64_t>(c_.peak_tracks, sim_.tracks().size());
    for (const auto& r : rides) {
        const auto& v = vehicle(r);
        require(pilot_.contains(v.position) && std::isfinite(v.heading) && within(v.energy, 0, r.capacity),
                std::string("vehicle finite: ") + r.name);
    }
    for (const auto& [id, p] : combat_.patients()) {
        require(within(p.blood_volume, 0, 100) && within(p.shock, 0, 100), "patient finite");
        for (const auto& w : p.zones)
            require(within(w.trauma, 0, 100) && within(w.bleeding_per_second, 0, 10), "wound finite");
        c_.min_blood = std::min(c_.min_blood, p.blood_volume);
    }
    for (const auto& [id, part] : combat_.components()) require(within(part.health, 0, 100), "component finite");
    require(within(battery_, 0, 100), "battery finite");
    // Per tick: root subtree masses sum to the conserved total. Full audit on change.
    Quantity grams = 0;
    for (auto id : roots_) grams += inventory_->load(id)->weight_grams;
    require(grams == expect_grams_, "per-tick mass conservation");
    if (inventory_->revision() != audited_revision_) audit();
    ++c_.invariant_checks;
}

std::array<std::string, 4> Slice::saves() const {
    return {InventorySave::save(*inventory_), SimulationSave::save(sim_),
            CombatSave::save(combat_, *inventory_), VehicleSave::save(*fleet_)};
}

void Slice::save_reload() {
    const auto before = saves();
    const auto physical = view().physical;
    // Restore order per README: inventory, then simulation, combat and fleet.
    auto inventory = std::make_unique<InventoryWorld>();
    ok(InventorySave::load(before[0], *inventory), "InventorySave::load");
    Simulation sim;
    ok(SimulationSave::load(before[1], sim), "SimulationSave::load");
    CombatWorld combat;
    ok(CombatSave::load(before[2], combat, *inventory), "CombatSave::load");
    auto fleet = std::make_unique<VehicleWorld>(*inventory);
    ok(VehicleSave::load(before[3], *fleet), "VehicleSave::load");
    require(inventory->revision() == inventory_->revision() && inventory->next_item_id() == inventory_->next_item_id() &&
            inventory->ledger().size() == inventory_->ledger().size(), "revision consistency after reload");
    const std::array<std::string, 4> after{InventorySave::save(*inventory), SimulationSave::save(sim),
                                           CombatSave::save(combat, *inventory), VehicleSave::save(*fleet)};
    for (std::size_t i = 0; i < 4; ++i) require(after[i] == before[i], "byte-identical re-serialization " + std::to_string(i));
    require(inventory->view(battery_pct()).physical == physical, "inventory continuity");
    require(sim.actor() && sim.actor()->position == pos_ && sim.agents().size() == infected_count, "simulation continuity");
    // Publish only after every load succeeded. The fleet goes first: it references the inventory.
    fleet_ = std::move(fleet);
    inventory_ = std::move(inventory);
    sim_ = std::move(sim);
    combat_ = std::move(combat);
    audit();
    ++c_.save_reloads;
}

Report Slice::run() {
    using clock = std::chrono::steady_clock;
    Report out;
    out.tick_ms.reserve(ticks);
    const auto start = clock::now();
    for (std::uint64_t n = 0; n < ticks; ++n) {
        const auto t0 = clock::now();
        now_ = n;
        environment(n);
        control(n);
        medical(n);
        ok(sim_.set_actor({player, pos_, stance_, flashlight_, n < glow_until_}), "set_actor");
        ok(sim_.tick(dt), "Simulation::tick");
        ok(combat_.tick_seconds(dt), "CombatWorld::tick_seconds");
        const auto& ev = rides[1];
        if ((!riding_ || *riding_ != 1) && sim_.clock().ambient_light() > 0.45) {
            const auto r = fleet_->recharge(ev.id, ChargeSource::Solar, dt);
            require(r || r.error == ErrorCode::Capacity, "solar recharge");
            if (r) c_.solar_recharge_s += dt;
        }
        contacts(n);
        invariants();
        if ((n + 1) % reload_every == 0) {
            const auto r0 = clock::now();
            save_reload();
            reload_ms_max_ = std::max(reload_ms_max_, std::chrono::duration<double, std::milli>(clock::now() - r0).count());
            invariants();
        }
        out.tick_ms.push_back(std::chrono::duration<double, std::milli>(clock::now() - t0).count());
    }
    out.wall_ms = std::chrono::duration<double, std::milli>(clock::now() - start).count();
    for (std::size_t k = 0; k < rides.size(); ++k) c_.final_energy[k] = vehicle(rides[k]).energy;
    for (const auto& [id, part] : combat_.components())
        if (part.state() != ComponentState::Intact) ++c_.destructibles_damaged;
    c_.final_hour = sim_.clock().hour();
    c_.clock_days = sim_.clock().days();
    c_.battery_pct = battery_;
    c_.inventory_revision = inventory_->revision();
    c_.ledger_entries = inventory_->ledger().size();
    out.c = c_;
    out.saves = saves();
    out.hash = fnv1a(out.saves);
    out.reload_ms_max = reload_ms_max_;
    out.base = base_name_;
    return out;
}

// --------------------------------------------------------------------- CLI

fs::path find_data_dir(const std::optional<fs::path>& requested) {
    if (requested) return *requested;
    std::vector<fs::path> candidates{"data/gemenos_pilot", "../../data/gemenos_pilot"};
#ifdef SURVIVAL_DEFAULT_DATA_DIR
    candidates.emplace_back(SURVIVAL_DEFAULT_DATA_DIR);
#endif
    for (const auto& c : candidates)
        if (fs::exists(c / "manifest.json")) return c;
    throw std::runtime_error("cannot find data/gemenos_pilot; pass --data-dir");
}

double r3(double v) { return std::round(v * 1e3) / 1e3; }
double r6(double v) { return std::round(v * 1e6) / 1e6; }

} // namespace

int main(int argc, char** argv) {
    std::optional<fs::path> data_dir;
    std::uint64_t seed = 4242;
    bool verify = false;
    try {
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--data-dir" && i + 1 < argc) data_dir = argv[++i];
            else if (arg == "--seed" && i + 1 < argc) seed = std::stoull(argv[++i]);
            else if (arg == "--verify-determinism") verify = true;
            else {
                std::cerr << "usage: survival_headless_slice [--data-dir DIR] [--seed N] [--verify-determinism]\n";
                return arg == "--help" || arg == "-h" ? 0 : 2;
            }
        }
    } catch (const std::exception&) {
        std::cerr << "invalid --seed\n";
        return 2;
    }

    Pilot pilot;
    fs::path dir;
    try {
        dir = find_data_dir(data_dir);
        pilot = load_pilot(dir);
    } catch (const std::exception& e) {
        std::cerr << "pilot data error: " << e.what() << '\n';
        return 2;
    }

    Report a, b;
    std::string failure;
    bool deterministic = false;
    try {
        a = Slice(pilot, seed).run();
        if (verify) {
            b = Slice(pilot, seed).run();
            require(a.saves == b.saves && a.hash == b.hash && a.c == b.c, "determinism: second run diverged");
            deterministic = true;
        }
    } catch (const Failure& e) {
        failure = e.what();
    }
    if (!failure.empty()) {
        std::cerr << "INVARIANT FAILURE: " << failure << '\n';
        std::cout << json::serialize(json::Object{{"seed", seed}, {"invariants_passed", false},
                                                  {"error", failure}}) << '\n';
        return 1;
    }

    auto sorted = a.tick_ms;
    std::sort(sorted.begin(), sorted.end());
    const double avg = a.wall_ms / static_cast<double>(ticks);
    const double p95 = sorted[static_cast<std::size_t>(0.95 * static_cast<double>(sorted.size() - 1))];
    const double max = sorted.back();
    const auto& c = a.c;
    std::ostringstream hash;
    hash << std::hex << std::setw(16) << std::setfill('0') << a.hash;

    std::cout << std::fixed << std::setprecision(3)
              << "survival_headless_slice  M6 headless 60-minute solo vertical slice\n"
              << "  pilot       " << dir.string() << ": " << pilot.landmarks.size() << " landmarks, "
              << pilot.buildings.size() << " buildings, extent x[" << pilot.min.x << ", " << pilot.max.x
              << "] y[" << pilot.min.y << ", " << pilot.max.y << "] m\n"
              << "  run         seed " << seed << ", " << ticks << " ticks x " << dt << " s = "
              << static_cast<double>(ticks) * dt << " s from base " << a.base << ", " << c.tasks << " tasks\n"
              << "  timing      wall " << a.wall_ms << " ms, avg " << avg << " ms/tick, p95 " << p95
              << " ms/tick, max " << max << " ms/tick (max reload " << a.reload_ms_max << " ms)\n"
              << "  inventory   " << c.inventory_transfers << " transfers (" << c.transfer_rejections
              << " rejected), " << c.stack_merges << " merges, " << c.buildings_looted << " buildings looted, "
              << c.items_looted << " stacks looted, revision " << c.inventory_revision << '\n'
              << "  combat      " << c.shots_fired << " shots, " << c.component_strikes << " strikes, "
              << c.destructibles_damaged << " components damaged, " << c.wounds << " wounds, "
              << c.medical_treatments << " treatments, min blood " << c.min_blood << '\n'
              << "  vehicles    trips bicycle " << c.trips[0] << " / quiet_ev " << c.trips[1]
              << " / utility " << c.trips[2] << ", driven m " << c.drive_m[0] << " / " << c.drive_m[1]
              << " / " << c.drive_m[2] << ", refuels " << c.refuels << ", solar " << c.solar_recharge_s << " s\n"
              << "  world       " << infected_count << " infected (peak hunting " << c.peak_hunting
              << "), peak tracks " << c.peak_tracks << ", weather changes " << c.weather_changes
              << ", min light " << c.min_light << ", final hour " << c.final_hour << '\n'
              << "  checks      " << c.save_reloads << " save/reloads, " << c.d021_checks << " D-021 checks, "
              << c.inventory_audits << " inventory audits, " << c.invariant_checks << " invariant passes\n"
              << "  determinism " << (verify ? (deterministic ? "verified" : "FAILED") : "not requested")
              << ", state hash " << hash.str() << '\n';

    auto per_ride = [](const auto& values, auto convert) {
        json::Object o;
        for (std::size_t k = 0; k < rides.size(); ++k) o.emplace(rides[k].name, convert(values[k]));
        return o;
    };
    auto same = [](std::uint64_t v) { return json::Value(v); };
    auto metres = [](double v) { return json::Value(r3(v)); };
    std::cout << json::serialize(json::Object{
        {"seed", seed}, {"simulated_seconds", static_cast<double>(ticks) * dt}, {"tick_count", ticks},
        {"dt_seconds", dt}, {"pilot_landmarks_loaded", pilot.landmarks.size()},
        {"pilot_buildings_loaded", pilot.buildings.size()},
        {"pilot_extent_local_m", json::Array{pilot.min.x, pilot.min.y, pilot.max.x, pilot.max.y}},
        {"base_landmark", a.base},
        {"wall_time_ms", r3(a.wall_ms)}, {"avg_ms_per_tick", r6(avg)},
        {"p95_ms_per_tick", r6(p95)}, {"max_ms_per_tick", r3(max)},
        {"max_reload_ms", r3(a.reload_ms_max)},
        {"inventory_transfers", c.inventory_transfers}, {"inventory_rejections", c.transfer_rejections},
        {"stack_merges", c.stack_merges}, {"quick_slot_equips", c.quick_slot_equips},
        {"buildings_looted", c.buildings_looted}, {"medical_treatments", c.medical_treatments},
        {"treatment_shortages", c.treatment_shortages}, {"treatment_rejections", c.treatment_rejections},
        {"min_blood_volume", r3(c.min_blood)}, {"vehicle_stranded", c.stranded},
        {"wounds", c.wounds}, {"shots_fired", c.shots_fired}, {"component_strikes", c.component_strikes},
        {"destructibles_damaged", c.destructibles_damaged},
        {"vehicle_trips", per_ride(c.trips, same)}, {"vehicle_distance_m", per_ride(c.drive_m, metres)},
        {"vehicle_final_energy", per_ride(c.final_energy, metres)}, {"refuels", c.refuels},
        {"solar_recharge_s", r3(c.solar_recharge_s)}, {"infected_count", infected_count},
        {"peak_hunting_infected", c.peak_hunting}, {"peak_tracks", c.peak_tracks},
        {"weather_changes", c.weather_changes}, {"final_clock_hour", r3(c.final_hour)},
        {"glyph_switches", c.glyph_switches}, {"deadzone_checks", c.deadzone_checks},
        {"save_reloads", c.save_reloads}, {"d021_checks", c.d021_checks},
        {"d021_battery_parity_ok", c.d021_checks > 0}, {"tablet_battery_final_pct", r3(c.battery_pct)},
        {"inventory_audits", c.inventory_audits}, {"invariant_checks", c.invariant_checks},
        {"determinism_runs", verify ? 2 : 1}, {"determinism_verified", deterministic},
        {"final_state_hash", hash.str()}, {"invariants_passed", true}}) << '\n';
    return 0;
}
