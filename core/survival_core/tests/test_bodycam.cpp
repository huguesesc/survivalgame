#include "check.hpp"
#include "survival_core/bodycam.hpp"

#include <cmath>
#include <limits>

using namespace survival_core;

namespace {
BodycamPose run(double hz, double seconds, const BodycamFrame& frame, const BodycamTuning& tuning = {}) {
    BodycamSolver solver;
    const int count = static_cast<int>(std::lround(hz * seconds));
    for (int i = 0; i < count; ++i) solver.step(1 / hz, frame, tuning);
    return solver.pose();
}
bool close(const BodycamPose& a, const BodycamPose& b) {
    const auto near_to = [](double x, double y) { return std::abs(x - y) < 1e-6; };
    return near_to(a.right_m, b.right_m) && near_to(a.eye_height_m, b.eye_height_m) &&
        near_to(a.pitch, b.pitch) && near_to(a.yaw, b.yaw) && near_to(a.roll, b.roll) &&
        near_to(a.fov_degrees, b.fov_degrees) && near_to(a.vignette, b.vignette) &&
        near_to(a.arm_m, b.arm_m) && near_to(a.shoulder_m, b.shoulder_m);
}
double peak_pitch(const BodycamStrain& strain) {
    BodycamSolver solver;
    double peak = 0;
    BodycamFrame frame;
    frame.strain = strain;
    for (int i = 0; i < 1200; ++i) peak = std::max(peak, std::abs(solver.step(1. / 60, frame, {}).pitch));
    return peak;
}

void test_chase() { // D-025
    BodycamFrame walk;
    walk.speed_mps = 1.8;
    walk.lean = 1;
    walk.strain = {0.5, 0.5};
    const auto first = run(60, 2, walk);
    CHECK(first.arm_m == 0 && first.shoulder_m == 0);
    walk.mode = CameraMode::ThirdPersonChase;
    const auto chase = run(240, 2, walk);
    for (double hz : {30., 60., 144.}) CHECK(close(run(hz, 2, walk), chase));
    CHECK(std::abs(chase.arm_m - 2.4) < 1e-6 && std::abs(chase.shoulder_m - 0.45) < 1e-6);
    CHECK(std::abs(chase.fov_degrees - 80) < 1e-6);
    // Lean, bob, sway, roll and lens effects stay with the bodycam.
    for (double v : {chase.right_m, chase.pitch, chase.yaw, chase.roll, chase.distortion}) CHECK(std::abs(v) < 1e-6);
    walk.sprinting = true;
    walk.speed_mps = 4.5;
    CHECK(run(60, 3, walk).fov_degrees > 83.9 && run(60, 3, walk, {90, 0}).fov_degrees < 80 + 1e-6);

    // Spring-arm settings are bounded, whatever the host supplies.
    const auto rig = [&](double arm, double shoulder, double fov) { return run(60, 3, {.mode = walk.mode}, {90, 1, arm, shoulder, fov}); };
    const auto low = rig(0, -9, 10), high = rig(99, 9, 200), bad = rig(std::nan(""), std::nan(""), std::nan(""));
    CHECK(std::abs(low.arm_m - 1.5) < 1e-6 && std::abs(low.shoulder_m + 0.8) < 1e-6 && std::abs(low.fov_degrees - 70) < 1e-6);
    CHECK(std::abs(high.arm_m - 4) < 1e-6 && std::abs(high.shoulder_m - 0.8) < 1e-6 && std::abs(high.fov_degrees - 110) < 1e-6);
    CHECK(std::abs(bad.arm_m - 2.4) < 1e-6 && bad.shoulder_m == 0 && std::abs(bad.fov_degrees - 80) < 1e-6);

    // A wall one metre behind the eye. Pull-in is immediate, holds, and releases without a jump.
    BodycamSolver solver;
    const BodycamFrame frame{.mode = CameraMode::ThirdPersonChase};
    const auto wall = [&](double limit) {
        const double arm = solver.step(1. / 60, frame, {}).arm_m;
        return solver.collide(arm > limit ? limit / arm : 1);
    };
    for (int i = 0; i < 120; ++i) CHECK(wall(1).arm_m <= 1 + 1e-9);
    const auto held = solver.pose();
    CHECK(std::abs(held.arm_m - 1) < 1e-9 && std::abs(held.shoulder_m / held.arm_m - 0.45 / 2.4) < 1e-9);
    CHECK(std::abs(held.fov_degrees - 80) < 1e-6 && held.distortion > -1e-6); // Still the chase look.
    const double freed = wall(99).arm_m;
    CHECK(freed > 1 && freed < 1.3);
    for (int i = 0; i < 120; ++i) wall(99);
    CHECK(std::abs(solver.pose().arm_m - 2.4) < 1e-6);
    CHECK(solver.collide(5).arm_m <= 2.4 && solver.collide(std::nan("")).arm_m == 0);
    solver.step(1. / 60, frame, {});
    CHECK(solver.collide(-1).arm_m == 0 && solver.pose().shoulder_m == 0);

    // A single toggle frame clears the boom and shoulder even at high FPS.
    for (int i = 0; i < 120; ++i) solver.step(1. / 60, frame, {});
    solver.step(1. / 144, {}, {});
    CHECK(solver.pose().arm_m == 0 && solver.pose().shoulder_m == 0 && solver.pose().fov_degrees == 90);
    CHECK(solver.step(.1, frame, {}).arm_m > 2.0);
    solver.collide(.2);
    CHECK(solver.step(1. / 60, {}, {}).arm_m == 0 && solver.pose().shoulder_m == 0);
}
} // namespace

int main() {
    test_chase();
    BodycamFrame busy;
    busy.speed_mps = 4.5;
    busy.yaw_rate = 90;
    busy.pitch_rate = -40;
    busy.lean = 1;
    busy.sprinting = true;
    busy.strain = {0.8, 0.7};
    const auto reference = run(240, 3, busy);
    for (double hz : {30., 60., 144.}) CHECK(close(run(hz, 3, busy), reference));

    // Lean is mirrored, wall-limited and unavailable prone.
    BodycamFrame lean;
    lean.lean = 1;
    const BodycamTuning still{90, 0};
    const auto right = run(60, 2, lean, still);
    CHECK(std::abs(right.right_m - 0.28) < 1e-6 && right.roll == 0);
    CHECK(run(60, 2, lean).roll > 8);
    lean.lean = -1;
    CHECK(std::abs(run(60, 2, lean, still).right_m + right.right_m) < 1e-9);
    lean.lean_clearance = 0;
    CHECK(run(60, 2, lean, still).right_m == 0);
    lean.lean_clearance = 1;
    lean.stance = Stance::Prone;
    CHECK(run(60, 2, lean, still).right_m == 0);

    // Comfort zero removes every involuntary rotation and FOV change (Q068).
    busy.lean = 0;
    const auto calm = run(60, 3, busy, still);
    CHECK(calm.pitch == 0 && calm.yaw == 0 && calm.roll == 0 && calm.right_m == 0);
    CHECK(calm.fov_degrees == 90 && calm.distortion == 0);
    CHECK(run(60, 3, busy).fov_degrees > 93);
    CHECK(run(60, 1, {}, {500, 0}).fov_degrees == 110 && run(60, 1, {}, {1, 0}).fov_degrees == 70);

    CHECK(run(60, 2, {.stance = Stance::Crouching}, still).eye_height_m < 1.11);

    // Freelook accumulates to its limits, then recentres.
    BodycamSolver neck;
    BodycamFrame look;
    look.freelook = true;
    look.freelook_yaw = 40;
    look.freelook_pitch = -40;
    for (int i = 0; i < 5; ++i) neck.step(0.02, look, still);
    CHECK(neck.pose().yaw == 90 && neck.pose().pitch == -45);
    look.freelook = false;
    for (int i = 0; i < 120; ++i) neck.step(0.02, look, still);
    CHECK(std::abs(neck.pose().yaw) < 1e-6);

    // The player's own condition drives tremor and sway.
    Vitals vitals;
    MedicalState medical;
    CHECK(bodycam_strain(vitals, nullptr).tremor == 0 && bodycam_strain(vitals, &medical).sway == 0);
    medical.shock = 60;
    medical.blood_volume = 70;
    vitals.fatigue = 0.8;
    const auto hurt = bodycam_strain(vitals, &medical);
    CHECK(hurt.tremor > 0.5 && hurt.sway == 0.8);
    vitals.body_c = 32;
    CHECK(bodycam_strain(vitals, &medical).tremor > hurt.tremor);
    CHECK(peak_pitch({0, 0.8}) > peak_pitch({}) && peak_pitch({0.8, 0}) > peak_pitch({}));
    CHECK(run(60, 3, busy).vignette > run(60, 3, {}).vignette);

    // Bad host values never reach the camera.
    const double nan = std::numeric_limits<double>::quiet_NaN();
    BodycamFrame bad{nan, nan, HUGE_VAL, nan, nan, true, nan, nan, true, Stance::Standing, {nan, HUGE_VAL},
                     CameraMode::ThirdPersonChase};
    BodycamSolver solver;
    const auto rest = solver.pose();
    CHECK(solver.step(nan, bad, {}) == rest && solver.step(-1, bad, {}) == rest && solver.step(0, bad, {}) == rest);
    for (int i = 0; i < 100; ++i) {
        const auto& p = solver.step(i % 2 ? 10 : 0.016, bad, {nan, nan});
        for (double v : {p.right_m, p.eye_height_m, p.pitch, p.yaw, p.roll, p.fov_degrees, p.vignette, p.distortion, p.arm_m, p.shoulder_m})
            CHECK(std::isfinite(v));
    }
}
