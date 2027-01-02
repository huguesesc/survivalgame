#pragma once

#include "interaction.hpp"

namespace survival_core {

// Protocol preparation for private co-op (D-002, M8). No sockets, encryption or login here.
// The host authenticates each connection and passes only envelopes that carry its own player_id.

// ---- Client to authority ------------------------------------------------------------------------

struct MoveCommand {
    Vec2 position;
    Stance stance{};
    bool flashlight{}, tablet_glow{};
};
struct ItemCommand {
    InventoryCommand command;
    std::uint64_t revision; // Inventory revision the client saw.
};
using CommandPayload = std::variant<MoveCommand, ItemCommand, Treat>;
struct CommandEnvelope {
    EntityId player_id;
    std::uint64_t seq;  // Starts at next_seq() and rises by one.
    std::uint64_t tick; // Latest authority tick the client had applied.
    CommandPayload payload;
};
// The wire has no code for creating or consuming items, so encoding those fails.
Result encode_command(const CommandEnvelope& envelope, std::string& bytes);
Result decode_command(std::string_view bytes, CommandEnvelope& envelope);

enum class Verdict {
    Accepted, UnknownPlayer, Replayed, OutOfOrder, FutureTick, StaleTick, RateLimited, // Sequence kept.
    TooFast, Unauthorized, OutOfReach, StaleRevision, Refused                          // Sequence used.
};
struct CommandResult {
    Verdict verdict{};
    Result detail{}; // World error behind Refused.
    explicit operator bool() const { return verdict == Verdict::Accepted; }
};

// ---- Authority to client ------------------------------------------------------------------------

enum class RecordKind : std::uint8_t {
    World, Container, Item, Ledger, Infected, Track, Patient, Component, Vehicle, Site, Zone, Cache,
    Cluster, Heat, Player, Environment, Viewer
};
struct RecordKey {
    RecordKind kind{};
    std::uint64_t id{};
    auto operator<=>(const RecordKey&) const = default;
};
// Canonical JSON per record. Equal states always have equal bytes.
struct ReplicaState {
    std::uint64_t tick{};
    std::map<RecordKey, std::string> records;
    std::uint64_t digest() const; // 64-bit FNV-1a. Finds divergence, does not authenticate.
    bool operator==(const ReplicaState&) const = default;
};
std::uint64_t state_digest(const Session& session);

// Changed records only, and only the changed middle of each. An empty base gives a full frame.
std::string encode_delta(const ReplicaState& base, const ReplicaState& target);
// Conflict: the replica is not at the frame's base, so request a full frame.
// InvalidArgument: malformed or corrupt. The replica never changes on failure.
Result apply_delta(std::string_view bytes, ReplicaState& replica);

// Rebuild a session from an unfiltered replica, for host migration tests and desync analysis.
Result restore_session(const ReplicaState& replica, std::unique_ptr<Session>& destination);

// ---- Interest management ------------------------------------------------------------------------

inline constexpr double interest_cell_m = 250, interest_radius_m = 250, track_radius_m = 60;
struct InterestCell {
    std::int64_t x, y;
    bool operator==(const InterestCell&) const = default;
};
InterestCell interest_cell(Vec2 position);
// The viewer's cell and its eight neighbours cover the full radius from anywhere in the cell.
bool relevant(RecordKind kind, Vec2 viewer, Vec2 target);

// ---- Authority ----------------------------------------------------------------------------------

// Validates commands and builds views around one Session, which stays the only simulation.
// The session simulates needs and infected attention for its own actor only. Guests have a pose,
// a rig, wounds and audible footsteps, but infected do not see or attack them yet.
class ReplicationAuthority {
public:
    static constexpr std::size_t max_players = 4;            // K16 test size, not a product limit.
    static constexpr unsigned max_commands_per_tick = 8;
    static constexpr std::uint64_t max_tick_age = 20;        // One second.
    static constexpr double speed_tolerance = 1.1, max_move_budget_s = 0.5, reach_m = 2.5;

    // Rejoining keeps the last pose and sequence, so old envelopes stay replays.
    Result join(Session& session, EntityId player, ContainerId rig, Vec2 spawn);
    Result leave(EntityId player);
    Result tick(Session& session, EntityId site = {});
    CommandResult submit(Session& session, const CommandEnvelope& envelope);

    std::uint64_t ticks() const { return tick_; }
    std::uint64_t next_seq(EntityId player) const; // Zero for an unknown player.
    std::optional<Vec2> position(const Session& session, EntityId player) const;

    ReplicaState full(const Session& session) const; // Trusted peers only. Contains every secret.
    // What one player may know. Empty for an unknown player.
    ReplicaState view(const Session& session, EntityId player) const;

private:
    struct Peer {
        ContainerId rig;
        Actor pose; // Unused for the session's own actor.
        std::uint64_t last_seq{}, last_tick{}, moved_tick{};
        double budget_s{max_move_budget_s}, stride_m{};
        unsigned commands{};
        bool connected{true};
    };
    static const Actor& pose(const Session& session, EntityId id, const Peer& peer);
    static bool accessible(const Session& session, const Actor& actor, ContainerId rig, ContainerId id);
    CommandResult apply(Session& session, EntityId id, Peer& peer, const MoveCommand& command);
    CommandResult apply(Session& session, EntityId id, Peer& peer, const ItemCommand& command);
    CommandResult apply(Session& session, EntityId id, Peer& peer, const Treat& command);

    std::map<EntityId, Peer> peers_;
    std::uint64_t tick_{};
};

} // namespace survival_core
