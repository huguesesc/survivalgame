# Tablet, inventory and UI
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q013 | Starting tablet | P | Lean yes; justify it diegetically via starting narrative; avoid arbitrary iPad appearance. |
| Q014 | Tablet models | P | Explore different device capabilities; wants suggestions. |
| Q015 | Solar charging | C | Solar integrated; simplified daytime replenishment/night energy concerns, not strict engineering simulation. |
| Q016 | Energy use | P | Electronics energy matters but not paralyzing; tablet should be relatively low-dependency. |
| Q017 | Screen glow | C | Illuminate face subtly; other players can notice, should not flood room or invariably alert infected. |
| Q018 | Dim stealth mode | C/P | Yes; could be better-device feature or trade-off, mechanic TBD. |
| Q019 | Environmental damage | P | Prefer robust devices, no punishing environmental vulnerability; playable approaches open. |
| Q020 | GPS vs physical map | C/P | GPS desirable, sometimes physical map/compass; depends on device/starting system. |
| Q021 | Journal | C | Paper journal, animated discoveries/sketches, notes. |
| Q022 | Mark/share locations | C/P | Coordinates via GPS/tablet, not world-space HUD; optional AR glasses/NVG visualization later. |
| Q023 | Communication | C | Future multiplayer tablet communications; proximity voice with possible voice loudness effects. |
| Q024 | Offline camera | C | Photograph places/items and later share with others. |
| Q025 | Electricity-free inventory | C | Always accessible even if tablet dead; one consistent physical inventory interface in both contexts, not two different interfaces. Full diegesis optional. |
| Q026 | Nearby storage | P | Prefer contextual interaction opening own and selected container; vehicle cabin/trunk/roof or bike storage distinct, access by context/position. |
| Q027 | Auto organization | C/P | Auto-fit newly picked items efficiently into free space; don't silently reorder existing personal storage. Evaluate optional explicit sort. |
| Q028 | Quick access customization | C | Assign preferred food, heal, large weapon and other frequent items; categories/shortcuts. |

Additional direction: dedicated key; inventory default, health prominently readable; contextual terminal opening can suggest health/vehicle after events but never override deliberate user intent; settings secondary yet discoverable; interact with beds and objects; noise/light readout may be a discoverable tool; watch or other diegetic readout; no overt conventional HUD. 
## R: proposed design
Revised recommendation: one canonical inventory view, independent of the tablet's power and physical presentation. The powered terminal may frame or visually transition into that same overlay; when unavailable, show exactly the same inventory layout and actions. Disable only truly electronic apps, not core inventory. Avoid two duplicated physical inventory UIs. Default opens last user-selected or inventory tab, context suggestion is a visible shortcut rather than auto-tab theft; dedicated health and vehicle shortcuts. Basic rugged starter device (inventory presentation, offline map, journal index), later field terminal upgrades (larger battery, better dim mode, offline cameras/comms). Core UI always readable and availability-independent. Dim mode universally available at basic level, upgrades improve display usability/battery rather than gate stealth. Battery warnings well before depletion. Test at monitor and TV viewing distances.

Q221 (O) — What should the single inventory's on-screen presentation be (plain readable overlay, tablet-inspired frame, physical animation transition)? Owner explicitly defers exact appearance until later. Mock up alternatives, keep model/view/command contract identical; one consistent layout regardless of tablet availability.

## Package 3 experiment · 2026-12-18

Q025/Q221 · The detached inventory projection compares equal at 0% and 100% power apart from power metadata. Visual presentation and task completion remain untested. [Linux evidence](../../roadmap/KPI_SCORECARD.md).

## Package 4 experiment · 2026-12-18

Q025/Q221 · The [browser mockup](../../tools/graybox_viewer/README.md) uses one dialog across power levels. Tab opens it only from the focused map canvas. The I shortcut leaves form fields and editable text alone. [Linux checks](../../roadmap/KPI_SCORECARD.md) cover keyboard focus and a zero-power transfer. Final presentation and game bindings remain open.
