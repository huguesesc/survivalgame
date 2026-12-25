# First-person movement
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
