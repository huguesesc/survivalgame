#pragma once

#include "combat.hpp"
#include "loot.hpp"
#include "shelter.hpp"
#include "vehicles.hpp"

namespace survival_core {

// The worlds the ledger reads. It changes them only through LootWorld::restock and item delivery.
struct LedgerContext {
    const Simulation& simulation;
    InventoryWorld& inventory;
    LootWorld& loot;
    const ShelterWorld& shelters;
    const VehicleWorld& vehicles;
    const CombatWorld& combat;
};

inline constexpr std::uint64_t minutes_per_day = 1440;
// Whole game minutes since the first midnight. Every ledger timestamp uses this unit.
std::uint64_t game_minute(const Simulation& simulation);

// ---- Places and vehicles ------------------------------------------------------------------------

// Experimental values. Loot return is still deferred by the owner (Q086, Q174, Q230).
struct ScarcityRules {
    bool refill{true};
    unsigned quiet_days{7}; // Full game days without looting before a place can refill.
    unsigned percent{10};   // Share of the region's opening stock that comes back with it.
    double clear_m{200};    // The player must be at least this far away.
    bool operator==(const ScarcityRules&) const = default;
};

enum class Depletion { Untouched, Partial, Emptied };
struct ContainerRecord { // Keyed by loot cache.
    Depletion state{};
    Quantity grams{};
    std::uint64_t last_looted{}; // Meaningful once state leaves Untouched.
};

enum class Occupancy { Unknown, Infested, Cleared, Occupied };
struct BuildingRecord { // A live shelter shares its ID and refreshes everything but the first block.
    Occupancy status{};
    EntityId owner{}; // Player or contact. Zero when unclaimed.
    std::string stash_tag{};
    unsigned wear_ppm{}; // Structural wear, 0 sound to 1,000,000 ruined. Recorded only.

    Vec2 position{};
    ContainerId stash{};
    std::map<EntityId, Barricade> openings{};
    Supply supply{Supply::Blackout};
    bool generator{};
    double charge_wh{};
    bool secured() const; // Every opening is boarded up.
};

struct VehicleRecord { // Refreshed from the live vehicle and its linked parts.
    VehicleKind kind{};
    Vec2 position{};
    double heading{};
    double fuel{}, battery{}; // The vehicle's energy, by kind. Starter batteries are not modelled.
    ContainerId trunk{}, cab{};
    std::vector<EntityId> parts{}; // Combat components: tires and engine.
    double tire_damage{}, engine_damage{}; // 0..100, worst part of each kind.
    std::uint64_t parked_since{};
};

// ---- Contacts, radio, contracts and clues -------------------------------------------------------

enum class ContactKind { Survivor, Faction };
enum class Standing { Hostile, Wary, Neutral, Friendly, Trusted };
Standing standing_band(int standing);
struct Contact {
    ContactKind kind{};
    std::string content; // Key of host text, never shown as is.
    int standing{}; // -100..100
    bool met{};
};

struct HiddenCache {
    Vec2 position{};
    ContainerId storage{}; // Existing WorldContainer, stocked by the host.
    bool revealed{}, opened{};
};

struct FieldNote {
    std::string content, sketch; // Keys of the text and of the journal drawing. No sketch if empty.
    Vec2 position{};
    std::vector<EntityId> reveals{}; // Hidden caches.
    bool read{};
};

enum class Goal { Visit, Deliver, Secure };
enum class ContractState { Hidden, Offered, Accepted, Completed, Failed, Lapsed, Declined };
struct Contract {
    EntityId contact;
    std::string content;
    Goal goal{};
    Vec2 place{};                     // Visit and Deliver: where to stand.
    EntityId building{};              // Secure: must be recorded as cleared or occupied.
    ContainerId drop{};               // Deliver: items are taken from here.
    std::string item{};
    Quantity count{};
    std::uint64_t offer_until{};      // Zero: stays open.
    std::uint64_t duration{};         // Minutes allowed after accepting. Zero: no deadline.
    int reward{}, penalty{};          // Standing. The penalty applies only to accepted work that runs out.
    EntityId cache{};                 // Hidden cache revealed on completion.
    ContractState state{};
    std::uint64_t deadline{};
};

enum class SignalKind { Broadcast, Distress, Supply };
struct RadioSignal {
    SignalKind kind{};
    std::string content;
    unsigned khz{};
    Vec2 position{};
    double range_m{};
    std::uint64_t from{}, until{};    // Until zero: never ends.
    EntityId key{};                   // Note needed to make sense of it.
    EntityId contact{}, contract{};
    std::vector<EntityId> reveals{};  // Hidden caches.
    bool heard{}, decoded{};
};

enum class JournalKind { Note, Signal, Contract, Cache };
struct JournalEntry {
    JournalKind kind;
    EntityId subject;
    std::uint64_t minute;
    bool operator==(const JournalEntry&) const = default;
};

// World memory across sessions. Live worlds stay the authority: records copy them after each step.
// Off until the host starts it.
class WorldLedger {
public:
    static constexpr double reach_m = 2.5, visit_m = 10;
    static constexpr unsigned tuning_khz = 5;
    static constexpr std::size_t max_text = 64;

    Result start(const LedgerContext& world, ScarcityRules rules = {});
    bool active() const { return active_; }
    std::uint64_t minute() const { return minute_; } // As of the last finished step.
    const auto& rules() const { return rules_; }

    // Host content. Referenced records must exist first.
    Result add_cache(EntityId id, HiddenCache cache, const InventoryWorld& inventory);
    Result add_note(EntityId id, FieldNote note);
    Result add_contact(EntityId id, Contact contact);
    Result add_contract(EntityId id, Contract contract, const InventoryWorld& inventory);
    Result add_signal(EntityId id, RadioSignal signal);

    // Host reports.
    Result mark_building(EntityId id, Vec2 position, Occupancy status);
    Result claim_building(EntityId id, EntityId owner, std::string stash_tag);
    Result release_building(EntityId id);
    Result link_parts(EntityId vehicle, std::vector<EntityId> parts, const LedgerContext& world);
    Result adjust_standing(EntityId contact, int delta);

    // Player actions. Ignoring or declining any of them costs nothing.
    Result tune(unsigned khz, const Simulation& simulation); // NotFound: only static.
    Result read_note(EntityId id, const Simulation& simulation);
    Result open_cache(EntityId id, const Simulation& simulation);
    Result accept(EntityId contract);
    Result decline(EntityId contract); // Also drops accepted work.
    Result complete(EntityId contract, const LedgerContext& world);

    const auto& containers() const { return containers_; }
    const auto& buildings() const { return buildings_; }
    const auto& vehicles() const { return vehicles_; }
    const auto& caches() const { return caches_; }
    const auto& notes() const { return notes_; }
    const auto& contacts() const { return contacts_; }
    const auto& contracts() const { return contracts_; }
    const auto& signals() const { return signals_; }
    const auto& journal() const { return journal_; }
    std::optional<Vec2> known_position(EntityId cache) const; // Empty until revealed.

private:
    friend struct LedgerSave;
    friend struct Session;
    void tick(const LedgerContext& world);
    void observe(const LedgerContext& world);
    void refill(const LedgerContext& world);
    void expire();
    void record(JournalKind kind, EntityId subject);
    void reveal(EntityId cache);
    void decode(EntityId signal);
    bool known_caches(const std::vector<EntityId>& ids) const;

    bool active_{};
    std::uint64_t minute_{};
    ScarcityRules rules_;
    std::map<EntityId, ContainerRecord> containers_;
    std::map<EntityId, BuildingRecord> buildings_;
    std::map<EntityId, VehicleRecord> vehicles_;
    std::map<EntityId, HiddenCache> caches_;
    std::map<EntityId, FieldNote> notes_;
    std::map<EntityId, Contact> contacts_;
    std::map<EntityId, Contract> contracts_;
    std::map<EntityId, RadioSignal> signals_;
    std::vector<JournalEntry> journal_; // In order of discovery, one entry per subject.
};

struct LedgerSave {
    static std::string save(const WorldLedger& ledger);
    static Result load(std::string_view bytes, WorldLedger& destination, const LedgerContext& world);
};

} // namespace survival_core
