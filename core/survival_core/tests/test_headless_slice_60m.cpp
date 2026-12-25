#include "check.hpp"
#include "headless_slice.hpp"
#include "survival_persistence/atomic_save.hpp"

#include <chrono>
#include <cmath>
#include <fstream>
#include <iterator>
#include <set>

using namespace survival_core;
namespace fs = std::filesystem;

namespace {
json::Value document(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    CHECK(in);
    return json::parse(std::string(std::istreambuf_iterator<char>(in), {}));
}

// The scenario copies its anchors from the compiled map. Catch drift between them.
void test_places_match_the_map() {
    const fs::path data = fs::path(REPO_ROOT) / "data/gemenos_pilot";
    const auto buildings = document(data / "buildings.json"), landmarks = document(data / "landmarks.geojson");
    std::map<std::string, const json::Value*> known;
    for (const auto& b : buildings.as<json::Array>()) known[b.at("id").as<std::string>()] = &b;
    for (const auto& f : landmarks.at("features").as<json::Array>())
        known.try_emplace(f.at("properties").at("id").as<std::string>(), &f.at("properties"));
    for (const auto& place : headless::places()) {
        CHECK(known.contains(place.source));
        const auto& record = *known.at(place.source);
        const auto& xy = record.at("xy").as<json::Array>();
        CHECK(std::abs(xy[0].number() - place.at.x) < 0.01 && std::abs(xy[1].number() - place.at.y) < 0.01);
        CHECK(std::abs(record.at("elevation_m").number() - place.z) < 0.01);
    }
}
} // namespace

int main() {
    test_places_match_the_map();
    const auto dir = fs::current_path() / ("hour-" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(fs::create_directory(dir));
    const auto played = headless::run(dir / "a.json", true), reference = headless::run(dir / "b.json", false);
    for (const auto* r : {&played, &reference}) {
        if (!r->failure.empty()) std::cerr << r->failure << '\n';
        CHECK(r->failure.empty() && r->steps == 72000 && r->checkpoints == 20);
    }
    // Twenty disk reloads change nothing, in the final state or anywhere along the way.
    CHECK(played.final_state == reference.final_state);
    const auto text = json::serialize(played.trace);
    CHECK(text == json::serialize(reference.trace));
    std::unique_ptr<Session> last;
    CHECK(survival_persistence::load(dir / "a.json", last) && SessionSnapshot::save(*last) == played.final_state);
    fs::remove_all(dir);

    const auto trace = json::parse(text);
    const auto& samples = trace.at("samples").as<json::Array>();
    const auto& columns = trace.at("columns").as<json::Array>();
    CHECK(samples.size() == headless::duration_s / headless::sample_s + 1);
    std::map<std::string, std::size_t> column;
    for (std::size_t i = 0; i < columns.size(); ++i) column[columns[i].as<std::string>()] = i;
    std::set<std::string> skies, modes;
    double darkest = 1, brightest = 0;
    std::uint64_t expected = 0;
    for (const auto& row : samples) {
        const auto& r = row.as<json::Array>();
        CHECK(r.size() == columns.size() && r[column.at("t_s")].uint() == expected);
        expected += headless::sample_s;
        CHECK(std::abs(r[column.at("x")].number()) <= 1000 && std::abs(r[column.at("y")].number()) <= 1000);
        CHECK(r[column.at("z")].number() > 165 && r[column.at("z")].number() < 662);
        skies.insert(r[column.at("weather")].as<std::string>());
        modes.insert(r[column.at("mode")].as<std::string>());
        darkest = std::min(darkest, r[column.at("light")].number());
        brightest = std::max(brightest, r[column.at("light")].number());
    }
    CHECK(darkest < 0.05 && brightest > 0.5 && skies.size() >= 3 && modes.size() == 4);

    // Every system the hour is meant to exercise left an event behind.
    std::set<std::string> kinds;
    bool crafting = false, searching = false, driving = false, hunted = false; // Seen at some reload.
    for (const auto& e : trace.at("events").as<json::Array>()) {
        kinds.insert(e.at("kind").as<std::string>());
        if (e.at("kind").as<std::string>() != "checkpoint") continue;
        crafting |= e.at("crafting").as<bool>();
        searching |= e.at("searching").as<bool>();
        driving |= e.at("driving").as<bool>();
        hunted |= e.at("infected_near").uint() > 0;
    }
    CHECK(crafting && searching && driving && hunted);
    for (const char* kind : {"search", "craft_clean_weapon", "craft_bandage", "craft_boil_water", "craft_purify_water",
             "craft_splint", "craft_reinforce_barricade", "craft_patch_tire", "craft_mend_clothing", "craft_improvise_tool",
             "refuel_generator", "power_online", "power_lost", "fortify", "storm_damage", "repair_barricade", "drive_start",
             "refuel_truck", "load_trunk", "unload", "eat", "drink", "treat", "first_shot", "stealth_end", "infected_heard",
             "infected_encounter", "infected_attack", "infected_down", "checkpoint"}) {
        if (!kinds.contains(kind)) std::cerr << "missing event: " << kind << '\n';
        CHECK(kinds.contains(kind));
    }
    const auto& summary = trace.at("summary");
    CHECK(summary.at("caches_searched").uint() == 10 && summary.at("driven_m").number() > 2900);
    CHECK(summary.at("stealth_peak_suspicion").number() == 0 && summary.at("infected_down").uint() > 0);
}
