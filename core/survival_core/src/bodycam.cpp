#include "survival_core/bodycam.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace survival_core {
namespace {
double bounded(double v, double low, double high) {
    return std::isfinite(v) ? std::clamp(v, low, high) : 0;
}
double wave(double cycles) { return std::sin(2 * std::numbers::pi * cycles); }
} // namespace

BodycamStrain bodycam_strain(const Vitals& v, const MedicalState* medical) {
    double tremor = 0.25 * bounded((36 - v.body_c) / 4, 0, 1);
    if (medical) tremor += 0.6 * medical->shock / 100 + 0.5 * (100 - medical->blood_volume) / 100;
    return {bounded(tremor, 0, 1), bounded(v.fatigue + 0.3 * v.thirst, 0, 1)};
}

const BodycamPose& BodycamSolver::step(double seconds, const BodycamFrame& f, const BodycamTuning& t) {
    const double dt = bounded(seconds, 0, 0.1);
    if (dt == 0) return pose_;
    const auto approach = [dt](double& value, double target, double rate) {
        value += (target - value) * (1 - std::exp(-rate * dt));
    };
    const double comfort = bounded(t.motion, 0, 1);
    const double speed = bounded(f.speed_mps, 0, 12);
    const bool prone = f.stance == Stance::Prone;
    const bool crouched = f.stance == Stance::Crouching;

    time_ += dt;
    stride_ = std::fmod(stride_ + speed * dt / 1.5, 1.0); // Two steps per 1.5 m stride.
    approach(gait_, std::min(speed / 1.8, 1.5) * (prone ? 0.3 : crouched ? 0.6 : 1), 8);
    approach(lag_yaw_, bounded(-f.yaw_rate * 0.012, -3, 3), 10);
    approach(lag_pitch_, bounded(-f.pitch_rate * 0.012, -2, 2), 10);
    approach(lean_, prone ? 0 : bounded(f.lean, -1, 1) * bounded(f.lean_clearance, 0, 1), 9);
    approach(sprint_, f.sprinting && speed > 2 ? 1 : 0, 5);
    approach(eye_, prone ? 0.4 : crouched ? 1.1 : 1.65, 10);
    approach(strain_.tremor, bounded(f.strain.tremor, 0, 1), 2);
    approach(strain_.sway, bounded(f.strain.sway, 0, 1), 2);
    if (f.mode == CameraMode::ThirdPersonChase) {
        // Extend quickly on toggle, more gently when recovering from a wall.
        approach(boom_, 1, boom_ < chase_ ? 10 : 18);
        approach(chase_, 1, 18);
    } else {
        chase_ = boom_ = 0; // Put the view at the eye on the first frame.
    }
    if (f.freelook) {
        free_yaw_ = std::clamp(free_yaw_ + bounded(f.freelook_yaw, -180, 180), -90., 90.);
        free_pitch_ = std::clamp(free_pitch_ + bounded(f.freelook_pitch, -180, 180), -45., 45.);
    } else {
        approach(free_yaw_, 0, 12);
        approach(free_pitch_, 0, 12);
    }

    // Incommensurate frequencies avoid a visible loop without random state.
    const double breath = 0.08 + 0.6 * strain_.sway, shake = 0.35 * strain_.tremor;
    const auto field = [](double v, double fallback) { return std::isfinite(v) ? std::clamp(v, 70., 110.) : fallback; };
    const double fov = std::lerp(field(t.fov_degrees, 90), field(t.chase_fov_degrees, 80), chase_);
    // Body-worn motion, lens and lean belong to the bodycam. They fade out in chase view.
    const double worn = 1 - chase_, motion = comfort * worn;
    pose_.right_m = worn * 0.28 * lean_ + motion * gait_ * 0.014 * wave(stride_);
    pose_.eye_height_m = eye_ - worn * 0.05 * std::abs(lean_) + motion * gait_ * 0.022 * wave(2 * stride_);
    pose_.pitch = free_pitch_ + motion * (lag_pitch_ + breath * wave(0.23 * time_) + shake * wave(7.3 * time_));
    pose_.yaw = free_yaw_ + motion * (lag_yaw_ + 0.7 * breath * wave(0.17 * time_) + shake * wave(6.1 * time_));
    pose_.roll = motion * (9 * lean_ + 0.4 * gait_ * wave(stride_) - 0.4 * lag_yaw_);
    pose_.fov_degrees = fov + 4 * comfort * sprint_;
    pose_.vignette = 0.25 * worn + 0.3 * strain_.tremor;
    pose_.distortion = -0.06 * motion;
    arm_ = std::isfinite(t.arm_m) ? std::clamp(t.arm_m, 1.5, 4.) : 2.4;
    shoulder_ = bounded(t.shoulder_m, -0.8, 0.8);
    extend();
    return pose_;
}

const BodycamPose& BodycamSolver::collide(double clear_fraction) {
    boom_ *= bounded(clear_fraction, 0, 1);
    extend();
    return pose_;
}

void BodycamSolver::extend() {
    pose_.arm_m = boom_ * arm_;
    pose_.shoulder_m = boom_ * shoulder_;
}

} // namespace survival_core
