#include "session_fixture.hpp"
#include "survival_core/json.hpp"
#include "survival_persistence/atomic_save.hpp"

#include <chrono>
#include <fstream>

using namespace survival_core;
namespace fs = std::filesystem;
namespace disk = survival_persistence;

void write_bytes(const fs::path& path, std::string_view bytes) {
    std::ofstream out(path, std::ios::binary);
    out << bytes;
    out.close();
    CHECK(out);
}

int main() {
    auto dir = fs::current_path() / ("slot-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(fs::create_directory(dir));
    const auto slot = dir / "shelter.json";
    const auto backup = dir / "shelter.json.bak";
    const auto tmp = dir / "shelter.json.tmp";

    Session s;
    populate(s);
    CHECK(s.combat.add_patient({1}));
    CHECK(s.combat.wound({1},BodyZone::LeftArm,{50,20}));
    CHECK(s.vehicles.add_vehicle({2},{VehicleKind::QuietEv,{4},{5},50}));
    CHECK(s.shelters.fortify({1},{1},{1},s.inventory.revision()));
    CHECK(s.shelters.refuel({1},{2},s.inventory.revision()));
    CHECK(s.simulation.tick(0.017));
    std::unique_ptr<Session> loaded, stale;
    CHECK(disk::load(slot, loaded).error == ErrorCode::NotFound);
    for (int i = 0; i < 20; ++i) {
        steps(s, 5, {1});
        CHECK(disk::save(slot,s));
        CHECK(disk::load(slot,loaded));
        CHECK(SessionSnapshot::save(*loaded) == SessionSnapshot::save(s));
        CHECK(loaded->tick({1}) && s.tick({1}));
        CHECK(SessionSnapshot::save(*loaded) == SessionSnapshot::save(s));
        if (i == 0) CHECK(disk::load(slot,stale));
    }
    CHECK(s.generation == 20 && !fs::exists(tmp));
    CHECK(disk::save(slot,*stale).error == ErrorCode::Conflict);
    Session older;
    older.generation = 20;
    CHECK(disk::save(slot,older).error == ErrorCode::Conflict);

    const auto intact = SessionSnapshot::save(*loaded);
    auto root = json::parse(intact).as<json::Object>();
    auto& payload = std::get<json::Object>(root.at("payload").data);
    payload["generation"] = 21;
    const auto corrupted = json::serialize(root);
    CHECK(!SessionSnapshot::load(corrupted, loaded)); // Valid data with a stale checksum.
    payload["generation"] = 20;
    auto& physiology = std::get<json::Object>(payload.at("physiology").data);
    physiology["inventory_revision"] = 99;
    std::uint64_t sum = 14695981039346656037ULL;
    for (unsigned char c : json::serialize(payload)) sum = (sum ^ c) * 1099511628211ULL;
    root["checksum"] = sum;
    CHECK(!SessionSnapshot::load(json::serialize(root), loaded));
    CHECK(SessionSnapshot::save(*loaded) == intact);

    CHECK(disk::load(slot, loaded));
    const auto latest = SessionSnapshot::save(*loaded);
    CHECK(fs::create_directory(tmp));
    CHECK(!disk::save(slot,s) && s.generation == 20);
    CHECK(fs::remove(tmp));
    CHECK(disk::load(slot,loaded) && SessionSnapshot::save(*loaded) == latest);
    write_bytes(tmp, "interrupted");
    CHECK(disk::save(slot,s));
    write_bytes(slot, "{");
    CHECK(disk::load(slot,loaded) && SessionSnapshot::save(*loaded) == latest);
    CHECK(disk::save(slot,*loaded)); // Never rotate the truncated primary over the good backup.
    write_bytes(slot, corrupted);
    CHECK(disk::load(slot,loaded) && SessionSnapshot::save(*loaded) == latest);
    write_bytes(backup, "bad");
    CHECK(!disk::load(slot,loaded) && SessionSnapshot::save(*loaded) == latest);
    CHECK(!disk::save(slot,*loaded));
    CHECK(fs::remove(slot) && fs::remove(backup) && fs::remove(dir));
}
