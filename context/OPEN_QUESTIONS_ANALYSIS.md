# Open Questions & Engineering Trade-Off Analysis

2026-12-25 · Package 14 · For Hugues. **All defaults below are recommendations (R) for reversible trials.** The [register](DECISION_REGISTER.md) and linked owner answers retain their statuses. Start with the route and the retreat interaction. Those choices determine what M1 has to make playable. Device art, the larger map and public server rules can wait.

## Q001–004 · Which journey should the first map prove?

[World ledger](01-world/design.md) · D-010/D-018 C/P. Gémenos is accepted as the pilot. The polygon and eventual world remain open.

- **Keep the proposed core.** It fits the abbey, one high-tier shelter, 16 water nodes and 60 exposed ridge sites. It misses the named spring by 15.457 m east and has zero urban-paved cells. It can test a wilderness trip with few shelter choices. Town density needs a separate check.
- **Move west or add a village comparison cell.** Moving west loses eastern landmarks. A second small cell isolates streaming and street navigation costs while keeping the same reference route. The surround contains 2,148 footprints against 42 core centroids.
- **Expand continuously or connect regions later.** Continuous streaming preserves travel and pursuit across boundaries. Separate regions simplify memory budgets but require explicit transfers of vehicles, followers and saved state. Montréal would test a different source pipeline and density at extra conversion cost.

**R** Keep both [review squares](01-world/geodata-feasibility.md) and use original modular shells over the source geometry. In M1 time a ten-minute valley loop and inspect a village block separately. In M5–M6 compare trips per useful shelter and cargo detour time. Before M7 expansion compare K02–K04/K18–K19 by cell, including a save across a seam. Revisit the boundary if the route lacks a meaningful town/woods choice. No acreage commitment.

## Q013–020 · How should a device earn its place?

[Interface ledger](02-interface/design.md) · D-013 P, D-004/D-021 C. Q015 solar charging and Q017 subtle glow stand. Q185 leaves starting supplies provisional.

| Choice | Alternatives and cost | Recommended trial (R) |
|---|---|---|
| Q013–014 origin and tiers | A found device rewards discovery but delays app teaching. Multiple starter models multiply UI and save cases. | Give the solo test character one worn field terminal with a prior owner's map note. Compare a found version on the same route before writing Q180. Make upgrades capability flags. |
| Q015–016 charge | Idle drain creates pressure while exploring. Per-app drain ties loss to visible use. | Try a 100-unit meter, +2 per exposed daylight game hour, −10 per active screen game hour, zero idle draw. Six hours of sun fund 72 game minutes of use. Clamp at both ends and warn at 20. Test a night trip without charging. |
| Q017–019 stealth and durability | Brighter screens aid reading but reveal the face. Breakage adds a repair loop and can strand navigation. | Offer dim on the starter, try half drain and reduced glow. Keep the prototype robust. Compare readability and detection at equal distance in dark and lit scenes. |
| Q020 navigation | Always-on positioning weakens landmarks. Paper alone makes route recovery harder. | Test powered GPS alongside paper bearings and the Q021 journal. Cut power mid-route and measure wrong turns. |

M2 needs one physical view and explicit app actions. M3 should drive drain, recharge and glow from the same simulated clock, including sleep. M5 can compare shelter charging with solar. In M6 compare night app use, depletion and wayfinding across Q166 presets before tuning. The [viewer slider](../tools/graybox_viewer/inventory_hud.js) and [actor glow flag](../core/survival_core/include/survival_core/simulation.hpp) do not yet implement this economy.

## Q062 · Can I back away while interacting?

[Movement ledger](05-movement/design.md) · O. A hard lock keeps hands aligned but traps a retreat. Unrestricted movement lets players finish a remote transfer. Cancelling on any stick motion also punishes controller drift.

**R** Allow movement within reach. Apply the input dead zone, release a two-handed pose on deliberate retreat and cancel pending work on lost reach, explicit cancel or interruption. The authority checks target, range and revision at the point of effect. Show completion only once. A retreat after an accepted transfer leaves the item moved. A plank already spent by [fortify](../core/survival_core/src/shelter.cpp) stays spent, with work recorded on the site. Decide resumability separately.

M1 run K05 across both inputs, including drift, loss of focus, stance and perspective changes. M2/K08 check stale targets and double submission. M4 test injury during use. M5/K09 reload before and after the material spend. Reject a trial with a trapped player or duplicated item.

## Q097 · When should weight change a trip?

[Inventory ledger](07-inventory/design.md) · O. Hard container limits protect nested capacity. A second hard walking cutoff risks marooning the player. Stamina-first costs preserve pace but can be invisible on short trips.

**R** Compare stamina recovery alone with the existing [soft speed curve](../core/survival_core/src/inventory.cpp). At or below the comfort load, speed is unchanged. Above it the multiplier is `0.75 + 0.25 × comfort / load`, or 87.5% at twice comfort. This is a helper, with no accepted kilogram threshold. Keep ordinary climbing viable under Q060.

M2 replay the same nested transfers at half, equal and double comfort with sufficient pack capacity. M3 measure recovery and retreat time. M5 compare walking, bike and trunk return trips with identical goods. In M6 ask whether unloading felt worthwhile and whether players abandoned exploration. Keep K08/K14 conservation independent of the preferred feel.

## Q166 · How much daylight fits one session?

[Simulation ledger](12-simulation/design.md) · O, D-019 R. The [core clock](../core/survival_core/src/simulation.cpp) has equal daylight and night intervals. For a noon start with no sleep, 60/120/180 real minutes per day give **15/30/45 real minutes to sunset**. Fast days expose the whole cycle but accelerate needs. Slow days give room for detours but some sessions miss darkness.

**R** Start at 120. M3 compare all three over one fixed 45-minute route, logging darkness reached, drinks used and sleep interruptions. Hold weather and gear fixed. Verify K12 at midnight, during interrupted sleep and after reload. Compare M5 delivery and power costs per trip as well as per game day. Choose after M6 owner review. Q165 excludes offline solo progression. M7 season length and public time remain separate.

## Q221 · What should one inventory look like?

[Interface ledger](02-interface/design.md) · O, D-021 C, D-020 R. A plain overlay maximizes usable area. A tablet frame can organize app shortcuts but consumes space. A raise animation risks delaying emergency access.

**R** Compare an immediate two-pane overlay (self and selected container) with a thin frame around the identical controls. Defer a physical transition unless it can be skipped. Preserve focus, item identity, layout and commands through depletion. Let explicit input win over context hints. M2 use the [shared projection](../core/survival_core/include/survival_core/inventory.hpp) for mouse selection and directional focus. Run K06/K07 at 0% and 100% on both inputs, aiming for at least 9/10 tasks each and all essential actions available. Repeat in M5 cab/trunk contexts and M6 under threat. D-024 leaves bindings open.

## Q222 · Is third person fair in public PvP?

[Multiplayer ledger](14-multiplayer/design.md) · O. The [initial perspective switch](05-movement/design.md) is confirmed. Public camera rules are separate. Free chase improves awareness but can expose someone behind cover to a hidden observer. A pulled-in boom handles collision but cannot alone prevent corner peeking. Eye-based visibility filtering adds latency, popping and special cases for shadows and reflections.

**R** Preserve solo switching and trial first-person-only public PvP as a comparison profile. M1 test walls, hills and crouched corners in both views. M3–M4 base detection and action validation on actor pose and sightlines independent of the camera. M6 record comfort and unseen-opponent reveals. Keep M7 occluders consistent across detail levels. Before M8–M9 compare two clients on opposite sides of cover, including switching, latency and rejoin. Reconsider shared chase if it preserves equal information without distracting disappearance. No public restriction is approved.
