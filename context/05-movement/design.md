# Movement and camera
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q057 | Movement pace | C/P | Grounded and relatively slow, not unplayably sluggish; explore own feel. |
| Q058 | Sprint fatigue | C | Stamina, but long-distance travel not annoying; some indication e.g. diegetic/status. |
| Q059 | Vault/climb | C | Fences, walls, roofs and suitably sized open/broken windows; realistic limits, no superhuman jump. |
| Q060 | Weight and climbing | C/P | Ordinary climbing not heavily load-gated; specialized climbing could impose sensible restrictions. |
| Q061 | Stances | C | Crouch, prone, lean, crawl. |
| Q062 | Backwards while interacting | O | Wants rationale. |
| Q063 | Doors | C | Quick or slow quiet open; balance noise. |
| Q064 | Furniture movement | D/P | Explore later; not base game requirement. |
| Q065 | Visible hands | C | Physical interaction animations. |
| Q066 | Injury movement | C | Injuries affect movement/animation. |
| Q067 | Swim/dive/rivers | C/P | Yes; currents and carried weight matter somewhat. |
| Q068 | Motion comfort | C | Adjustable camera shake and motion-sickness settings. |

R: allow interruptible backward movement for lightweight interactions, but lock in place only for actions that clearly need both hands. Never trap player in long interaction animation. Test camera stabilization, FOV, motion blur/off, head bob and controller responsiveness. Physical grounding beats extreme camera distortion.

## D-025 camera revision · 2027-01-02

Wave 1 caught the player’s head during the switch to first person. Wave 2 snaps to the eye, extends into chase at 18/s and retains 10/s recovery after obstruction. The owner sees the body only in chase with at least 85 cm of boom. A short boom never activates first-person hands. Check rapid toggles near walls on keyboard and gamepad in the rebuilt pilot. Q226 remains open.

## Package 9 contract · 2026-12-25

Code: [solver](../../core/survival_core/src/bodycam.cpp) · [camera component](../../unreal/Source/SurvivalGame/Public/SurvivalBodycamComponent.h) · [character](../../unreal/Source/SurvivalGame/Public/SurvivalCharacter.h). Every number is an experimental default (R). Comfort and feel need Hugues in a running build.

### Who owns what

UE character movement resolves collision. The character then reports position, speed and achieved stance to the core, which computes the allowed speed. The camera only presents the result. Interaction and aim traces follow the control rotation, so shake and freelook never move the aim.

### Ground speed

`speed = base × load × leg injury`

| Term | Value |
|---|---|
| Base | Walk 1.8 m/s · sprint 4.5 · crouch 0.9 |
| Load | Existing M2 curve, 1 up to 10 kg, falling towards 0.75 (Q097 open) |
| Each fractured leg | 0.6 · 0.85 once splinted (Q066) |
| Sprint | Needs a standing stance and fatigue below 0.95 |

A step sound is queued every 0.75 m at 42 dB walking, 58 sprinting and 28 crouched. Doors make 60 dB, or 35 when crouched (Q063).

### Camera solver

Smoothed terms use `value += (target − value) × (1 − e^(−rate × dt))`. Constant input therefore gives the same pose at 30, 60, 144 and 240 Hz, tested to 1e-6. `m` is the comfort scale from 0 to 1.

| Term | Target or formula | Rate /s |
|---|---|---:|
| Gait | min(speed / 1.8, 1.5) × 1, 0.6 crouched or 0.3 prone | 8 |
| Head bob | Vertical 22 mm × gait at two cycles per 1.5 m stride, lateral 14 mm at one cycle, × m | — |
| Inertia | −0.012 s × turn rate, limited to ±3° yaw and ±2° pitch, × m | 10 |
| Lean | 0.28 m sideways × free path, 5 cm lower. Roll 9° × m | 9 |
| Eye height | 1.65 m standing, 1.10 crouched, 0.40 prone | 10 |
| Breathing sway | (0.08 + 0.6 × sway)° at 0.23 Hz pitch and 0.17 Hz yaw, × m | 2 |
| Tremor | 0.35° × tremor at 7.3 Hz pitch and 6.1 Hz yaw, × m | 2 |
| Freelook | Up to ±90° yaw and ±45° pitch, recentres on release | 12 |
| Field of view | 90° default, limited to 70–110, plus 4° × m in a sprint | 5 |
| Lens | Vignette 0.25 + 0.3 × tremor. Radial distortion −0.06 × m | — |

`sway = fatigue + 0.3 × thirst`. `tremor = 0.6 × shock + 0.5 × blood lost + 0.25 × cold below 36 °C`. Each input is a fraction and each result is capped at 1.

### Invariants

- No combat outcome enters the solver (D-008). Only the player's own condition affects it.
- `m = 0` removes every involuntary rotation, bob, FOV change and distortion. Lean and freelook still work because the player asked for them (Q068). The vignette remains.
- Bad host values count as zero. Steps are capped at 0.1 s.
- Lean stops at walls through a sphere sweep. Prone disables it.

### Gaps and open questions

- **Q223 (O)** — Should injury and fatigue affect aim as well as the view? They are visual only today, so the comfort setting gives no advantage. An aim penalty would have to live in the core and ignore that setting.
- Q058 confirms stamina, but the core has only slow fatigue. A short-term stamina value is still needed.
- Prone (Q061) works in the solver and simulation, but the UE character has no prone capsule or binding. Vault, climb and visible hands are not started.
- Lean moves the camera only. Infected sight still uses the body position.
- The distortion value needs a post-process material. No material exists.

## Package 10 contract · 2026-12-25

Code: [solver](../../core/survival_core/src/bodycam.cpp) · [camera component](../../unreal/Source/SurvivalGame/Public/SurvivalBodycamComponent.h) · [character](../../unreal/Source/SurvivalGame/Public/SurvivalCharacter.h). The UE side is **uncompiled**. Camera numbers are R.

### Perspective toggle (D-025, C)

Hugues, 2026-12-25: "I'd like in the initial versions to be able to toggle 1st and 3rd person." The existing bodycam is unchanged and remains the default. `CameraMode` is `FirstPersonBodycam` or `ThirdPersonChase`. Speeds, fatigue rules, sounds and collision are the same in both.

### Chase boom

The boom runs from the eye, back and to one side, in view space. It turns with control rotation and freelook.

| Setting | Default | Limits |
|---|---:|---|
| Arm length | 2.4 m | 1.5–4 |
| Shoulder offset | 0.45 m right | −0.8 (left) to 0.8 (right) |
| Field of view | 80° | 70–110, plus 4° × comfort in a sprint |
| Extend and mode change | 10 per second | Same result at 30, 60, 144 and 240 Hz |

Invalid settings fall back to the default arm and field of view, and to no shoulder offset.

### Collision

1. The solver moves the boom towards its target length.
2. UE sweeps a 12 cm sphere from the eye to the solved camera position. It ignores the player and the vehicle they sit in.
3. `collide(fraction)` shortens arm and shoulder together, in the same frame.
4. When the way is clear, the boom extends again gradually.

The camera therefore never waits a frame before leaving a wall. A wall changes only the length. It does not bring back first-person effects or change the field of view.

### What each view keeps

| Effect | First person | Chase |
|---|---|---|
| Head bob, inertia, breathing, tremor, roll | × comfort | None |
| Lens distortion | × comfort | None |
| Vignette | 0.25 + 0.3 × tremor | 0.3 × tremor |
| Lean | 0.28 m | No camera movement |
| Freelook | Head turns | Camera orbits |

### Aim and reach

Both views trace from the eye. In chase view, a first trace finds what the screen centre covers, starting level with the player. The second trace runs from the eye to that point. Chase view adds no reach and cannot shoot around cover the player stands behind.

The character has a placeholder cylinder body. It is hidden from its owner in first person and when the boom is shorter than 80 cm.

### Open

- **Q226 (O)** — Should public multiplayer allow the chase view? It can look over cover. Options include first person only, or a per-server rule. Raised by the agent and not needed for solo. Relates to D-014.
- Shoulder swap, camera distance setting and a separate comfort scale for chase are not requested and not built.
- A real body mesh and animations are needed before the chase view can be judged for feel.

## Package 17 · D-025 rig handoff · 2026-12-25

The [UE spring arm](../../unreal/Source/SurvivalGame/Private/SurvivalSpringArm.cpp) now carries one camera through both poses. The solver retains all interpolation and collision shortening. The arm updates its socket immediately after the sweep with no independent tick. The character samples aim from the capsule-relative eye after that update. Both device paths still share one toggle. Host tests cover mode, collision, aim feedback and inventory parity. Body clipping, controller feel and actual socket timing need a Lenovo Editor run. Q226 remains open.

## Initial camera choice · 2026-12-25

Hugues confirmed switching between first- and third-person views for initial versions. Q057–061/Q068 · The [browser experiment](../../tools/graybox_viewer/README.md) keeps movement, heading and crouch on a shared player state. Walk uses eye height and Chase adds a right-shoulder offset and terrain pull-in. V, field of view, speeds and distances are trial settings. Review comfort on steep ground and near walls in the playable M1 scene. Controller mapping and Q062 remain open.

## Package 14 · Retreat and perspective

[Q062 and Q222 options](../OPEN_QUESTIONS_ANALYSIS.md) separate interruption from camera choice. **R for M1** Repeat the same reach test in both perspectives. Switching the view should preserve the actor's position, target and pending work. Measure reach from the actor to the target. The viewer has no authoritative interaction or wall test.
