#include "check.hpp"
#include "soak_24h.hpp"
#include "survival_persistence/atomic_save.hpp"

#include <chrono>

using namespace survival_core;
namespace fs = std::filesystem;

int main() {
    const auto dir = fs::current_path() / ("soak-" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(fs::create_directory(dir));
    const auto played = soak::run(dir / "a.json", true), reference = soak::run(dir / "b.json", false);
    for (const auto* r : {&played, &reference}) {
        if (!r->failure.empty()) std::cerr << r->failure << '\n';
        CHECK(r->failure.empty() && r->steps == 1728000 && r->digests.size() == 48);
    }
    CHECK(played.digests == reference.digests && played.final_state == reference.final_state);
    CHECK(json::serialize(played.summary) == json::serialize(reference.summary));
    std::unique_ptr<Session> last;
    CHECK(survival_persistence::load(dir / "a.json", last) && SessionSnapshot::save(*last) == played.final_state);
    fs::remove_all(dir);

    // The day only proves stability if every system kept working.
    const auto& sum = played.summary;
    const auto number = [&](const char* key) { return sum.at(key).number(); };
    std::cout << json::serialize(sum) << '\n';
    CHECK(number("game_days") == 12 && number("weather_states") == 5 && number("audits") == 289);
    const auto& air = sum.at("air_c").as<json::Array>();
    const auto& light = sum.at("light").as<json::Array>();
    CHECK(air[1].number() - air[0].number() > 10 && light[0].number() < 0.05 && light[1].number() > 0.9);
    const auto& actions = sum.at("actions").as<json::Object>();
    const std::pair<const char*, unsigned> least[]{{"search", 48}, {"truck_trip", 12}, {"refuel_generator", 8}, {"fortify", 12},
        {"barricade_damaged", 12}, {"reinforce", 6}, {"boil_water", 6}, {"bandage", 6}, {"clean_weapon", 2}, {"mend_clothing", 3},
        {"patch_tire", 2}, {"treatment", 12}, {"shot", 20}, {"stealth_unseen", 6}, {"slept_hour", 40}, {"eat", 6}, {"drink", 12}};
    for (const auto& [name, n] : least) {
        if (!actions.contains(name) || actions.at(name).uint() < n) std::cerr << "too few: " << name << '\n';
        CHECK(actions.contains(name) && actions.at(name).uint() >= n);
    }
    CHECK(number("infected_down") > 0 && number("driven_m") > 10000);
    // The command ledger has no cap in the core. This bounds what one day adds to it.
    CHECK(number("ledger_entries") < 5000 && number("item_records") < 500 && number("final_save_bytes") < 1e6);
}
