#pragma once

#include "audio_events.hpp"
#include "replication.hpp"

namespace survival_core {

// One transient channel per connected guest. Only the coordinator advances the world.
class CoopBridge {
public:
    CoopBridge() = default;
    CoopBridge(const CoopBridge&) = delete;
    CoopBridge& operator=(const CoopBridge&) = delete;

    Result join(EntityId guest, ContainerId rig, Vec2 spawn);
    Result leave(EntityId guest);
    CommandResult receive(EntityId authenticated, std::string_view packet);
    // One frame in flight. Retry returns the same bytes. Request a fresh baseline after desync.
    std::optional<std::string> snapshot(EntityId guest, bool reset = false);
    bool acknowledge(EntityId guest, std::uint64_t digest);
    std::uint64_t ticks() const { return authority_.ticks(); }

private:
    friend class SliceCoordinator;
    void bind(Session& session);
    Result step(EntityId site) { return authority_.tick(*session_, site); }

    struct Channel {
        ReplicaState base;
        std::optional<ReplicaState> pending;
    };
    Session* session_{};
    ReplicationAuthority authority_;
    std::map<EntityId, Channel> channels_;
};

// The client has records only, no Session. Repeated packets can be acknowledged again.
class GuestReplica {
public:
    std::optional<std::uint64_t> receive(EntityId viewer, std::string_view packet, bool reset = false);
    const ReplicaState& state() const { return state_; }

private:
    ReplicaState state_;
    std::string last_packet_;
};

// Presentation only. Planar UE coordinates and attenuation in centimetres.
struct SoundDescriptor {
    std::string cue;
    double x_cm, y_cm, radius_cm, gain, low_pass_hz;
    bool looping;
    bool operator==(const SoundDescriptor&) const = default;
};
SoundDescriptor route_audio(const AudioEvent& event, Vec2 listener, WeatherEffects weather,
                            double wall_loss_db = 0);
Surface pilot_surface(std::string_view tag);

} // namespace survival_core
