# Darkness, stealth and energy
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q041 | Dark nights | C | Genuinely difficult without light; beautiful starry sky without light pollution. |
| Q042 | Moon phases | C | Affect usable natural light. |
| Q043 | Dark interiors | C | Windowless rooms, basements remain dark even daytime; small believable light leakage at doors avoids unfair navigation traps. |
| Q044 | Eye adaptation | P | Gradual, not overpowered. |
| Q045 | Flashlight visibility | C | Beam visible to distant players. |
| Q046 | Independent light direction | P | Explore held, backpack-clipped, headlamp and weapon-mounted game lights; wants suggestions. |
| Q047 | Brightness modes | C | Lower mode actually reduces visibility/range; trade-off with visibility to others. |
| Q048 | Batteries | C | Disposable, rechargeable and crankable lights; availability and duration balanced. |
| Q049 | Alternative lights | C/P | Headlamps, lanterns, candles, lighter, portable/crank lights; fire/rain/heating later. |
| Q050 | Appearance and movement visibility | C | Clothing color, silhouette, movement matter. |
| Q051 | Infected light response | C | Reasonable reaction; especially at night, not omniscient; primarily strategic risk for other players. |
| Q052 | Sight vs sound | C | Hearing stronger, vision still meaningful close by; stealth past unaware infected viable. |
| Q053 | Weather masks sound | C | Rain, thunder and wind can reduce perceived movement noise. |
| Q054 | Footstep sounds | C/P | Ground surface mandatory; footwear effects worth testing. |
| Q055 | Restore building electricity | C | Power off/on; solar or generator and simple wiring. |
| Q056 | Base electricity | C | Reasonable source and distribution system; avoid overly complex micromanagement. |

Additional: footprints and tire tracks depend on biome, moisture, snow/mud and persistence; vehicle sound and light feed AI perception. Darkness must be mechanically consistent across performance settings; competitive gamma/exposure abuse deferred until multiplayer, accessibility not disabled. 
R: one abstract perception signal system (sound events, visibility score, light emission, environmental masking); no HUD by default. Optional accessible noise/light feedback and discoverable instrument. Prototype distinct flashlight sockets plus independent held light aiming only if it improves control. Fair AI scripted scenarios test quiet dark movement vs noisy/lit movement, never rely on real-world evasion optimization.

## Package 3 experiment · 2026-12-18

Q041–054 · Scripted tests compare quiet darkness in rain against light and noise. The 2D experiment uses distance and cone checks. Occlusion, surfaces, eye adaptation and rendered lighting remain open. [Linux evidence](../../roadmap/KPI_SCORECARD.md).

## Package 10 contract · 2026-12-25

Code: [simulation](../../core/survival_core/include/survival_core/simulation.hpp) · [weather](../../core/survival_core/include/survival_core/weather.hpp) · [director](../../core/survival_core/include/survival_core/ai_director.hpp). All numbers are experimental (R). No question status changed.

### Signals and what changes them

| Signal | Near infected | Distant groups | Weather effect |
|---|---|---|---|
| Sight | Range × visibility, inside a cone | None | Cloud, rain and fog cut visibility and light |
| Sound | Source − 20·log10(distance) − masking, threshold 25 dB | Same, minus 0.03 dB per metre, threshold 28 dB | Rain masks up to 16 dB, wind 0.6 dB per m/s above 3, fog 2 dB |
| Scent | None | Falls with distance, stronger downwind, tripled by bleeding | Rain removes up to 70% |
| Tracks | Recorded, not followed yet | None | Rain fades prints up to 5× faster. Damp ground keeps them up to 100 s instead of 60 |

`visibility = weather × (silhouette × (0.08 + 0.92 × light) + emission)`. Silhouette is 1 standing, 0.7 crouched and 0.42 prone. A flashlight adds 1.0 and tablet glow 0.3.

### Shelter

Inside an occupied building the player's visibility falls to 15% and scent to 30%. Sounds starting within 5 m lose 15 dB times the roof quality. A camp gives none of this. These values apply only while the director is running.

### Light has a cost (Q045, Q047)

Searching in the dark takes up to 2.2 times as long. Tablet glow helps a little and a flashlight helps more, but both make the player easier to see.

### Evidence from the 60-minute run

Before dawn, the survivor crouched unlit past a patrolling infected at 19.7 m, searched the barn and left. Its suspicion stayed at 0. At one or more points on that path, a standing player with a flashlight would have been seen. This is one scripted case, so it does not meet the 90% target in K10.

### Chase view and stealth (D-025)

The simulation never reads the camera mode. Infected see the body, not the camera. The chase camera can still see over cover that hides the player, which is a real advantage. See Q226 in [movement](../05-movement/design.md).

### Gaps

- Walls do not block sight or sound outside the shelter rule. Surfaces and footwear have no effect yet (Q054).
- Moonlight is missing (Q042). Night light sits at a fixed floor of 0.015.

## Package 13 · Sound catalogue and propagation · 2026-12-25

Code: [audio events](../../core/survival_core/include/survival_core/audio_events.hpp) · [tests](../../core/survival_core/tests/test_audio_events.cpp). Levels are fictional game values (R), not measurements. No question status changed. No audio files were added.

### One path for every sound

An event has a kind, a place, a surface and a level. `emit` hands it to the existing sound queue, where nearby infected and the director hear it. `audio_cue` turns the same event into plain data for an engine: cue name, volume, muffling filter, radius and loop flag. The player and the infected therefore respond to the same source level.

`level heard = source − 20·log10(distance) − 0.03·distance − weather masking − walls`

Nearby infected (threshold 25 dB) do not lose the 0.03 dB per metre. Distant groups (threshold 28 dB) do. Weather masking is the existing rain, wind and fog rule. Each occupied building between source and listener removes 15 dB times its roof quality. Two people inside the same building hear each other without loss.

### Footsteps by surface (Q054)

Distances are how far a distant group could hear in still weather, carrying 10 kg.

| Surface | Offset | Crouch 28 dB | Walk 42 dB | Sprint 58 dB |
|---|---:|---:|---:|---:|
| Grass | −5 | under 1 m | 3 m | 17 m |
| Forest floor | −1 | under 1 m | 4 m | 26 m |
| Asphalt | 0 | 1 m | 5 m | 29 m |
| Interior stone | +1 | 1 m | 6 m | 32 m |
| Interior wood | +2 | 1 m | 6 m | 35 m |
| Puddle or soaked hard ground | +5 | 2 m | 9 m | 48 m |
| Gravel | +6 | 2 m | 10 m | 53 m |

Asphalt and gravel become puddle when ground wetness reaches 0.6. Gear rustle starts at 14 dB and rises 0.6 dB per kilogram up to 45 kg. It is added to every step, so a heavy pack matters most when crouching.

### Other sounds

| Sound | Level | Distant group, still | In a storm (−20 dB) |
|---|---:|---:|---:|
| Shot | 130 | 1,320 m | 798 m |
| Shot, suppressed | 98 | 522 m | 174 m |
| Barricade, metal / wood | 78 / 70 | 174 / 92 m | 29 / 12 m |
| Generator | 75 | 139 m | 21 m |
| Utility truck, idle level | 72 + 0.7 per m/s | 109 m | 15 m |
| Door, metal / wood | 68 / 60 | 77 / 35 m | 10 / 4 m |
| Bolt / reload | 54 / 48 | 19 / 10 m | 2 m / none |
| Medical, eating, drinking | 34 / 30 / 28 | 2 m or less | none |

Vehicles and generators already queue their own sound. `emit` refuses those three kinds so they cannot count twice. No cue confirms a hit or a kill (D-008), and a test checks the names.

### In the playable coordinator

`PlayerSample` now has a surface, reported by the host's ground trace. Unset means asphalt, which keeps the earlier levels apart from the small rustle of carried gear. UE does not set it yet.

### Gaps

- Terrain and walls outside shelters still do not block sound. Footwear has no effect.
- Eating, treatment, reload, bolt and barricade sounds are in the catalogue, but the coordinator does not emit them yet. Doing so makes those actions riskier, so review the feel first.
- The unmerged Package 14 and 15 branches use other surface names and viewer offsets, for example gravel +4 and forest floor −4. Choose one table when merging.

## Package 16 · Shots and human hearing · 2026-12-25

- Shot level now depends on the round and the muzzle attachment. The sidearm keeps 130 dB, or 98 dB suppressed. Distances are in [combat](../06-combat/design.md).
- Human hostiles use the same visibility and sound rules as infected, with longer sight (80 m) and a 28 dB hearing threshold. Level walls block their sight. See [population](../11-population/design.md).
- With tactics running, nearby infected can also smell the player close and downwind.

Q041–054 · Scripted tests compare quiet darkness in rain against light and noise. The 2D experiment uses distance and cone checks. Occlusion, runtime surface effects, eye adaptation and rendered gameplay lighting remain open. [Linux evidence](../../roadmap/KPI_SCORECARD.md).

## Package 14 · Ground contact

Q052–054 · [Seven outdoor material classes](../01-world/design.md) now have a [constant-time lookup](../../tools/world_compiler/ecology.py). **R for K10** Compare forest floor and gravel at fixed pace, listener distance and weather, then vary rain. Have the host emit one event per contact and let audio select a matching cue. Keep footwear, acoustic levels and track lifetime tunable. The grid includes no sounds or detection probabilities.

## Package 15 · Viewer experiment

Q054 · [Ground Surface](../../tools/graybox_viewer/README.md) displays the outdoor class and illustrative dB offset relative to asphalt. The readout samples the same player position in Walk and Chase. It is a review aid. Actual sound levels, footwear, authored floor overrides and a host event per contact remain untested.
