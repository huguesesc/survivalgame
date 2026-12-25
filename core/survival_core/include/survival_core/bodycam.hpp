#pragma once

#include "combat.hpp"
#include "physiology.hpp"

namespace survival_core {

enum class CameraMode { FirstPersonBodycam, ThirdPersonChase }; // D-025

// Presentation only. No combat outcome enters or leaves this solver (D-008).
struct BodycamTuning {
    double fov_degrees{90}; // Clamped to 70..110.
    double motion{1};       // 0..1 comfort scale for every involuntary term (Q068).
    double arm_m{2.4};      // Chase boom length behind the eye. Clamped to 1.5..4.
    double shoulder_m{0.45}; // Positive is over the right shoulder. Clamped to -0.8..0.8.
    double chase_fov_degrees{80}; // Clamped to 70..110.
};

struct BodycamStrain {
    double tremor{}, sway{}; // 0..1
};
// The player's own condition. A missing medical state contributes nothing.
BodycamStrain bodycam_strain(const Vitals& vitals, const MedicalState* medical);

struct BodycamFrame {
    double speed_mps{};
    double yaw_rate{}, pitch_rate{}; // Control rotation, degrees per second.
    double lean{};                   // -1 left to 1 right.
    double lean_clearance{1};        // Free fraction of the lean path, from the host sweep.
    bool freelook{};
    double freelook_yaw{}, freelook_pitch{}; // Degrees added this frame while held.
    bool sprinting{};
    Stance stance{Stance::Standing};
    BodycamStrain strain{};
    CameraMode mode{};
};

// Offsets relative to the control rotation. Angles in degrees, distances in metres.
struct BodycamPose {
    double right_m{}, eye_height_m{1.65};
    double pitch{}, yaw{}, roll{};
    double fov_degrees{90};
    double vignette{}, distortion{}; // Lens strength 0..1 and radial k1.
    double arm_m{}, shoulder_m{};    // Boom back and right of the eye, in view space. Zero in first person.
    bool operator==(const BodycamPose&) const = default;
};

class BodycamSolver {
public:
    // Exact exponential responses keep constant input independent of frame rate.
    // Non-finite input counts as zero. Steps are capped at 0.1 seconds.
    const BodycamPose& step(double seconds, const BodycamFrame& frame, const BodycamTuning& tuning);
    // Free fraction of the path from the eye to the boom end, swept by the host after step.
    // Pulls in at once and extends again gradually. Non-finite input counts as blocked.
    const BodycamPose& collide(double clear_fraction);
    const BodycamPose& pose() const { return pose_; }

private:
    void extend();
    double time_{}, stride_{}, gait_{}, lag_yaw_{}, lag_pitch_{}, lean_{};
    double free_yaw_{}, free_pitch_{}, sprint_{}, eye_{1.65}, chase_{}, boom_{}, arm_{}, shoulder_{};
    BodycamStrain strain_{};
    BodycamPose pose_{};
};

} // namespace survival_core
