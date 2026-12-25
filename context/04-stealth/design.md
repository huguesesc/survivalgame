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
