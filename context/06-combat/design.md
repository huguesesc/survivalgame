# Fictional combat and environmental materials
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q069 | Lethality | C/P | Unforgiving fictional damage, armor provides survivability and recovery; head hits generally lethal in game; balance later. |
| Q070 | Firearm availability | O | Explore scarcity/balance. |
| Q071 | Ammunition scarcity | C/P | Important; later abstract game crafting/recovery economy, no real-world instructions. |
| Q072 | Weapon condition | C/P | Regular maintenance/cleanliness indicator, reliability and readable animations; avoid tedious consumables. |
| Q073 | Customization | C | Extensive functional customization; grounded visual changes, no flashy arcade skins. |
| Q074 | Aim UI | C | Primarily physical sights, minimal interface. |
| Q075 | Materials and impacts | C | Fictional material profiles differ; some objects conceal but do not protect; viable cover must exist. |
| Q076 | Visible damage | C | Persist meaningful indicators on doors, walls, furniture. |
| Q077 | Destructible components | C | Breakable windows and some doors/objects; avoid indestructible fragile items. |
| Q078 | Shared structure damage | P | Explore consistent interaction of constructed and pre-existing structures. |
| Q079 | Full building destruction | D | Later, not initial development. |
| Q080 | Melee | C | Viable early when equipment scarce. |
| Q081 | Incapacitation | C/P | Nonlethal incapacitation, restraints/interaction and nonverbal gestures; tune ethically and safely within fictional play. |
| Q082 | Interface feedback | C | No hit/kill markers or damage numbers; audio/animation feedback instead. |

R: modular abstract game-material classes, balance-driven projectile/damage rules, readable objects and persistent state. Prototype a few fictional interaction types, not real ballistic tables. Keep full structural collapse outside initial slice.

## Package 5 experiment · 2026-12-18

Q075–077/Q082 · The core tests range loss, resistance and residual damage for five fictional materials. Doors, shutters, windows, vehicle tires and vehicle glass retain damage across in-memory reloads. No marker UI. Tuning and feedback remain open, Q078 stays P and Q079 stays D. [Linux evidence](../../roadmap/KPI_SCORECARD.md).

## Package 14 · Material boundaries

Q075–078 · [Combat materials](../../core/survival_core/include/survival_core/combat.hpp) describe wood, stone, concrete, sheet metal and glass on a component. The [outdoor grid](../01-world/design.md) describes foot contact. A gravel cell under a window says nothing about the window's resistance. For M4 bind a reviewed component to the D-022 site and opening, then check its damaged state after reload. Sharing damage with an added barricade remains provisional.
