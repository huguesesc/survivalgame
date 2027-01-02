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

Since Package 16, weapon condition changes spread and jams (Q072 stays C/P). Tire damage does not change driving yet.

### D-008 in both views

The director reports attacks and downed infected for tests and telemetry. They must not reach the HUD. `test_ue_contract` rejects marker names in every UE source and in the camera interface. It also checks that the camera files never name an impact, projectile or strike.

### What the 60-minute run showed

Seven shots opened a door at the abbey, and the noise drew in nearby groups. In 64 shots the survivor put down ten infected, took one wound and dressed it. With a longer stay in the same place, the scripted survivor died. That fits Q069, but one script is not a balance test.

### Gaps

- Infected can be shot through the coordinator since Package 16. UE still has no infected pawn to aim at.
- Infected do not damage barricades (Q152). Melee (Q080) is not started.

## Package 16 · Ballistics, attachments and weapon handling · 2026-12-25

Code: [ballistics](../../core/survival_core/include/survival_core/ballistics.hpp) · [tests](../../core/survival_core/tests/test_ballistics_attachments.cpp) · [UE view](../../unreal/Source/SurvivalGame/Public/SurvivalCombatComponent.h). All numbers are R. No question or decision status changed.

**What changed from the earlier recommendation.** The note under the question table advised fictional interaction types instead of ballistic tables. Hugues's Package 16 brief asks for named calibers with speed, drop and energy. The names are now familiar, but the values are game tuning chosen to feel different from each other. They are not measurements and must not be used as reference data. D-008 and Q071 still apply.

### Rounds

Speed falls by `exp(−drag × metres)`. Drop is solved exactly for a nearly level shot. Damage and penetration follow energy, so both fall with speed squared.

| Round | Muzzle m/s | Energy J at 0 / 100 / 300 m | Drop cm at 100 / 300 m | Damage at 0 / 100 m | Penetration at 0 / 100 m |
|---|---:|---:|---:|---:|---:|
| 9x19mm | 360 | 518 / 285 / 86 | 47 / 683 | 40 / 22 | 100 / 55 |
| 5.56x45mm | 900 | 1,620 / 1,313 / 863 | 7 / 68 | 55 / 45 | 260 / 211 |
| 7.62x39mm | 715 | 2,045 / 1,577 / 937 | 11 / 114 | 62 / 48 | 300 / 231 |
| 12-gauge buckshot, per pellet of 9 | 400 | 280 / 84 / 8 | 48 / 1,362 | 16 / 5 | 45 / 14 |
| 12-gauge slug | 480 | 3,226 / 1,842 / 601 | 26 / 365 | 90 / 51 | 220 / 126 |
| .308 Win | 830 | 3,272 / 2,845 / 2,150 | 8 / 74 | 85 / 74 | 480 / 417 |

The 9 mm sidearm keeps the damage and penetration it had before. All nine pellets land on a person up to 12 m, two at 25 m and one beyond that.

### Penetration (Q075)

Penetration uses the existing material rule: thickness × resistance is subtracted from the round's penetration value. Resistance per unit is glass 5, wood 18, sheet metal 42, stone 75, concrete 100. What is left carries on with less damage.

| Barrier | Cost | Stops at close range | Lets through |
|---|---:|---|---|
| Interior door, wood 2 | 36 | Nothing | Everything, weakened |
| Sheet metal 5 | 210 | 9 mm, buckshot | Rifles, and a slug only just |
| Concrete 2 | 200 | 9 mm, buckshot | Rifles, and a slug only just. Not 5.56 at 300 m |
| Soft armor | 130 | 9 mm, buckshot | Slug, rifles |
| Plate | 280 | Also slug and 5.56 | 7.62x39 up to about 25 m, .308 |
| Heavy plate | 500 | All six | None |

Armor that stops a round still passes on 15% of its damage as a bruise (Q069). Since [Package 20](#package-20--armor-and-aim-detail--2026-12-26) the player can wear armor.

### Ricochet

Chance = material share × (1 − angle ÷ critical angle). The angle is measured from the surface. A steeper hit never skips.

| Material | Critical angle | Highest chance |
|---|---:|---:|
| Sheet metal | 28° | 90% |
| Stone | 25° | 80% |
| Concrete | 22° | 75% |
| Glass | 10° | 20% |
| Wood | 8° | 40% |

The round leaves flatter than it arrived, with 35–75% of its energy. One seeded roll decides both whether it skips and how, so the same shot always gives the same result. The host supplies the angle because the core has no surfaces.

### Weapons and attachments (Q073)

| Weapon | Round | Capacity | Spread mrad | Recoil ° | Reload, round chambered / empty |
|---|---|---:|---:|---:|---:|
| Sidearm | 9x19mm | 12 | 6 | 2.2 | 1.8 / 2.4 s |
| Carbine | 5.56x45mm | 30 | 2 | 1.4 | 2.4 / 3.2 s |
| Battle rifle | 7.62x39mm | 30 | 3 | 2.2 | 2.6 / 3.4 s |
| Shotgun, pump | 12-gauge | 6 | 4 plus pellets | 5 | 0.7 s per shell, plus 0.6 s if empty |
| Hunting rifle, bolt | .308 Win | 5 | 1 | 4.5 | 2.8 / 3.8 s |

| Slot | Attachment | Gain | Price |
|---|---|---|---|
| Optic | Red dot | Spread −15% | 120 g |
| Optic | 4x scope | Spread −40%, 4x view | Recoil +10%, 450 g |
| Muzzle | Suppressor | −32 dB, recoil −10%, spread −5% | Fouls 60% faster, 2% slower round, 400 g |
| Muzzle | Compensator | Recoil −30% | +3 dB |
| Magazine | Extended magazine | +50% rounds | Reload 25% slower, recoil +5% |
| Underbarrel | Foregrip | Recoil −20%, spread −5% | Uses the slot |
| Underbarrel | Weapon light | Light on the weapon | Uses the slot. No grip |

Attachments are ordinary items stored inside the weapon, next to its rounds. Their weight, saving and transfer therefore use the inventory that already exists, and they appear in the one inventory view (D-021). There is no second attachment screen. Rules for players:

- One attachment per slot. A pump shotgun takes no magazine.
- Rounds go in by reloading only. They can be taken out by hand.
- An extended magazine holding more than the weapon's normal load must be emptied before it comes off.

A worn weapon spreads up to twice as wide and a filthy one half as wide again.

**Not in the loot tables.** Only the sidearm and 9 mm rounds can be found. Q070 is still open, so the other weapons and all attachments exist for tests and level seeds only.

### Sound

The shot level feeds the existing sound path, so one number decides what the player, infected and hostiles hear. Distances are for a distant group in still air.

| Round | Level | Loud | Suppressed |
|---|---:|---:|---:|
| 9x19mm | 130 dB | 1,320 m | 522 m |
| 5.56x45mm, 7.62x39mm | 134 dB | 1,430 m | 610 m |
| 12-gauge | 135 dB | 1,458 m | 633 m |
| .308 Win | 137 dB | 1,513 m | 679 m |

A suppressor makes a shot local. It does not make it silent.

### Condition, dirt and jams (Q072)

- Each shot costs 0.04% condition and adds 0.4% dirt. Full rain doubles the dirt. Indoors, weather adds none.
- Above 90% condition and below 20% dirt a weapon **never** jams. That is about 250 shots of wear, and 50 shots of dirt in dry weather or 25 in full rain.
- Beyond that, `chance = (0.3 × worn² + 0.15 × dirty²) × (1 + weather)`, capped at 35%. Pump and bolt weapons jam less. A sidearm at half condition and half dirt jams on about 6% of shots, or 12% in a storm.
- The clean-weapon job now removes all dirt as well as restoring 35% condition, and works on any weapon.

| Jam | Share | Cure | Time, sidearm |
|---|---:|---|---:|
| Failure to feed | 40% | Tap and rack | 1.0 s |
| Stovepipe | 40%, and always on the last round | Tap and rack | 1.0 s |
| Double feed | 20% | Strip and clear. Tapping wastes the time and does not help | 3.6 s |

Clearing never loses a round. In a test, a ruined sidearm fired 1,200 shots with 389 jams. A sound one cleaned every 30 shots in wet weather fired 200 without any.

### Reload stages

`remove magazine → insert magazine → work the bolt (only if the chamber was empty)`

- Reloading with a round chambered is quicker, because the last stage is skipped.
- Rounds move in one inventory command when the magazine goes in. Stopping before that costs nothing. Stopping after it leaves a loaded weapon that must be racked.
- Shotgun shells go in one at a time. Firing breaks off the reload if a shell is chambered.
- Pump and bolt weapons need 0.6 and 1.1 s between shots.
- Entering a vehicle, or moving the weapon out of the player's gear, stops the work.
- Capacity counts the chambered round. There is no "plus one".
- One button does it all: Reload reloads, racks or clears, whichever the weapon needs. Final layout stays deferred (D-024).

### Feedback without markers (D-008)

- Firing reports only that a round was spent. Hitting, missing, wounding or downing gives the same answer.
- The UE weapon view shows the player's own weapon: rounds, jam, stage, condition. It has no field for a target.
- Rounds passing **the player** add tremor, muffled hearing and a vignette, fading within about three seconds. This only tells them they are under fire.
- The two new cues, `bullet.crack` and `bullet.whiz`, describe a round going past. A crack means faster than sound.
- A jam should be seen and heard on the weapon itself. No text prompt is planned.

`test_ue_contract` now rejects marker names in the ballistics, tactics and audio headers, and checks that the UE combat component never touches wounds, blood or shock.

### Gaps

- The coordinator applies spread, drop and ricochet since Package 20, but only when the host describes what its trace met. UE does not do that yet.
- Recoil and magnification are reported but nothing in UE uses them.
- `near_miss_sound` is not played yet, and reload and clearing sounds still do not reach enemies.
- A sidearm from an older save has a one-slot container, so it works but takes no attachments.
- By default the 60-minute and 24-hour scripts still shoot through the older direct path. The Package 20 scenarios use these weapons.
- Melee (Q080) is not started.

### Open question

- **Q228 (O)** — How much weapon handling should the player do? The trial uses one button that always picks the right action. The alternative is a separate clear action, which is tenser but needs another binding and more teaching.

## Package 20 · Armor and aim detail · 2026-12-26

Code: [ballistics](../../core/survival_core/include/survival_core/ballistics.hpp) · [coordinator](../../core/survival_core/include/survival_core/slice.hpp) · [tests](../../core/survival_core/tests/test_medical_recovery_and_armor.cpp). All numbers are R. No question or decision status changed.

### Wearing armor (Q069)

| Item | Covers | Weight | Condition lost: stopped hit / pierced |
|---|---|---:|---:|
| Soft vest | Torso | 2.5 kg | up to 6% / 25% |
| Plate carrier | Torso | 8 kg | up to 4% / 15% |
| Helmet, soft level | Head | 1.4 kg | up to 10% / 40% |

- Armor lying directly in the player's rig is worn. In a backpack it is only carried. There is no separate equipment screen (D-021).
- Protection falls with condition. At zero the item does nothing.
- The strongest piece over a zone counts. Two vests do not add up.
- A stopped hit still hurts for 15% of its damage. It leaves a bruise that does not bleed or get dirty. A round that pierces never hurts less than that bruise. Before this package, one that only just got through did.
- A weak stopped hit wears armor less than a strong one.
- Bullets from hostiles and claws from infected both go through this one rule. Limbs are never covered.

How many hits each piece stops at 10 m, starting new:

| Round | Soft vest | Plate carrier | Helmet |
|---|---:|---:|---:|
| 9x19mm | 7 | 50 | 4 |
| 12-gauge slug | 0 | 9 | 0 |
| 5.56x45mm | 0 | 3 | 0 |
| 7.62x39mm, .308 Win | 0 | 0 | 0 |

A stopped 9 mm hit to the torso costs 5.7 injury instead of 37.7.

### What the host can tell the coordinator

`set_aim(struck, distance, zone)` works as before. `set_aim(AimTrace)` adds two optional details:

| Detail | Effect |
|---|---|
| Half-width of the target | Each round is placed using weapon spread and drop. Sights are zeroed at 50 m. Rounds outside the width miss |
| Surface material and angle, and who stands beyond | Shallow hits may skip off. Skipped rounds strike whoever is beyond with the energy left |

Without these details nothing changes. A miss, a skip and a hit all give the same answer to the player (D-008). Jams were already part of firing.

### Gaps

- Armor cannot be found or repaired yet (Q235, Q236). It exists for tests and level seeds.
- Hostiles wear no armor, and their rounds do not ricochet.
- A round that goes through a door does not continue to a person behind it.
- A shotgun blast wears armor once, whatever the number of pellets.
- UE passes only the short form of `set_aim`, so spread, drop and ricochet are off there.
- Changing armor is instant.

### Open question

- **Q236 (O)** — How should wearing armor feel? Today a piece takes one rig slot, goes on instantly and cannot be repaired. Alternatives are a time cost, a fixed slot per body part, and repair with cloth, tape or spare plates.

## Package 14 · Material boundaries

Q075–078 · [Combat materials](../../core/survival_core/include/survival_core/combat.hpp) describe wood, stone, concrete, sheet metal and glass on a component. The [outdoor grid](../01-world/design.md) describes foot contact. A gravel cell under a window says nothing about the window's resistance. For M4 bind a reviewed component to the D-022 site and opening, then check its damaged state after reload. Sharing damage with an added barricade remains provisional.
