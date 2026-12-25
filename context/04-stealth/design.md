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

Q041–054 · Scripted tests compare quiet darkness in rain against light and noise. The 2D experiment uses distance and cone checks. Occlusion, runtime surface effects, eye adaptation and rendered gameplay lighting remain open. [Linux evidence](../../roadmap/KPI_SCORECARD.md).

## Package 14 · Ground contact

Q052–054 · [Seven outdoor material classes](../01-world/design.md) now have a [constant-time lookup](../../tools/world_compiler/ecology.py). **R for K10** Compare forest floor and gravel at fixed pace, listener distance and weather, then vary rain. Have the host emit one event per contact and let audio select a matching cue. Keep footwear, acoustic levels and track lifetime tunable. The grid includes no sounds or detection probabilities.

## Package 15 · Viewer experiment

Q054 · [Ground Surface](../../tools/graybox_viewer/README.md) displays the outdoor class and illustrative dB offset relative to asphalt. The readout samples the same player position in Walk and Chase. It is a review aid. Actual sound levels, footwear, authored floor overrides and a host event per contact remain untested.
