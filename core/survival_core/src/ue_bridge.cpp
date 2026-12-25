#include "survival_core/slice.hpp"

namespace survival_core {

void CoopBridge::bind(Session& session) {
    channels_.clear();
    authority_ = {};
    session_ = &session;
    // Reserve the local identity and rig even before the first guest arrives.
    (void)authority_.join(session, slice_player, slice_rig, session.simulation.actor()->position);
}

Result CoopBridge::join(EntityId guest, ContainerId rig, Vec2 spawn) {
    if (!session_ || guest == slice_player || rig == slice_rig) return {ErrorCode::InvalidArgument};
    if (auto result = authority_.join(*session_, guest, rig, spawn); !result) return result;
    channels_.try_emplace(guest);
    return {};
}

Result CoopBridge::leave(EntityId guest) {
    if (!channels_.erase(guest)) return {ErrorCode::NotFound};
    return authority_.leave(guest);
}

CommandResult CoopBridge::receive(EntityId authenticated, std::string_view packet) {
    if (!channels_.contains(authenticated)) return {Verdict::UnknownPlayer};
    CommandEnvelope envelope{};
    if (auto result = decode_command(packet, envelope); !result) return {Verdict::Refused, result};
    if (envelope.player_id != authenticated) return {Verdict::Unauthorized};
    return authority_.submit(*session_, envelope);
}

std::optional<std::string> CoopBridge::snapshot(EntityId guest, bool reset) {
    auto it = channels_.find(guest);
    if (it == channels_.end()) return std::nullopt;
    auto& channel = it->second;
    if (reset) channel = {};
    if (!channel.pending) channel.pending = authority_.view(*session_, guest);
    return encode_delta(channel.base, *channel.pending);
}

bool CoopBridge::acknowledge(EntityId guest, std::uint64_t digest) {
    auto it = channels_.find(guest);
    if (it == channels_.end()) return false;
    auto& channel = it->second;
    if (!channel.pending || channel.pending->digest() != digest) return false;
    channel.base = std::move(*channel.pending);
    channel.pending.reset();
    return true;
}

std::optional<std::uint64_t> GuestReplica::receive(EntityId viewer, std::string_view packet, bool reset) {
    if (!viewer || packet.empty()) return {};
    const RecordKey own{RecordKind::Viewer, viewer.value};
    if (!reset && packet == last_packet_ && state_.records.contains(own)) return state_.digest();
    auto next = reset ? ReplicaState{} : state_;
    if (!apply_delta(packet, next) || !next.records.contains(own) || (!reset && next.tick < state_.tick))
        return {};
    state_ = std::move(next);
    last_packet_ = packet;
    return state_.digest();
}

Surface pilot_surface(std::string_view tag) {
    if (tag == "gravel_trail" || tag == "limestone_scree") return Surface::Gravel;
    if (tag == "pine_garrigue" || tag == "grass") return Surface::Grass;
    if (tag == "forest_floor") return Surface::ForestFloor;
    if (tag == "interior_wood") return Surface::InteriorWood;
    if (tag == "interior_stone") return Surface::InteriorStone;
    if (tag == "stream_bank" || tag == "puddle") return Surface::Puddle;
    return Surface::Asphalt; // asphalt, urban_paved and untagged ground
}

SoundDescriptor route_audio(const AudioEvent& event, Vec2 listener, WeatherEffects weather, double wall_loss_db) {
    const auto sound = audio_cue(event, listener, weather.acoustic_masking_db, wall_loss_db);
    std::string key(sound.cue);
    if (event.kind == AudioEventKind::Footstep || event.kind == AudioEventKind::VehicleTire) {
        static constexpr std::array suffix{".asphalt", ".gravel", ".grass", ".forest_floor",
                                            ".interior_wood", ".interior_stone", ".puddle"};
        key += suffix.at(static_cast<std::size_t>(event.surface));
    }
    return {std::move(key), sound.origin.x * 100, sound.origin.y * 100, sound.attenuation_radius_m * 100,
            sound.volume, sound.low_pass_hz, sound.looping};
}

} // namespace survival_core
