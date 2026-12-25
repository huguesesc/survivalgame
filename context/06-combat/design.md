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

## Package 10 experiment · 2026-12-25

Code: [combat](../../core/survival_core/include/survival_core/combat.hpp) · [director](../../core/survival_core/include/survival_core/ai_director.hpp) · [crafting](../../core/survival_core/include/survival_core/crafting.hpp). Fictional game values, all R. No question status changed.

### Infected can now hurt and be hurt

| Rule | Value |
|---|---|
| Attack | Only while hunting, within 1.5 m, once per 1.5 s |
| Effect | 8 trauma to the torso or a limb, bleeding, 2% clothing damage. Never the head |
| Indoors | No attacks through an occupied building's walls (Q152) |
| An infected goes down | Head trauma 80, torso trauma 100, no blood left or shock 100 |
| The player goes down | Same test available. What happens next stays with the host (Q146) |

A downed infected leaves the simulation and the population count. Bodies do not persist.

### Repair

| Job | Cost | Result |
|---|---|---|
| Clean weapon | 1 cloth, 10% of a cleaning kit, 40 s | +0.35 weapon condition |
| Patch tire | 1 rubber patch, 1 duct tape, 5% of a multitool, 60 s | +50 health |

Weapon condition is stored and saved but does not change how a weapon fires (Q072 stays C/P). Tire damage does not change driving yet.

### D-008 in both views

The director reports attacks and downed infected for tests and telemetry. They must not reach the HUD. `test_ue_contract` rejects marker names in every UE source and in the camera interface. It also checks that the camera files never name an impact, projectile or strike.

### What the 60-minute run showed

Seven shots opened a door at the abbey, and the noise drew in nearby groups. In 64 shots the survivor put down ten infected, took one wound and dressed it. With a longer stay in the same place, the scripted survivor died. That fits Q069, but one script is not a balance test.

### Gaps

- `SliceCoordinator::fire` strikes registered components only. Shooting an infected in UE needs an infected target passed through the coordinator.
- Infected do not damage barricades (Q152). Melee (Q080) is not started.
