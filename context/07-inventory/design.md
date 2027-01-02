# Loot, inventory and logistics
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q083 | Physical visible loot | C | Shelves, drawers, ground, accessible world objects. |
| Q084 | Everyday object usefulness | C | As many as feasible, through crafting, salvage or direct use. |
| Q085 | Search methods | C | Both visible loot and individual cupboards/containers. |
| Q086 | Respawn/depletion | D | Mechanics first, policy later. |
| Q087 | Regional specializations | P | Different loot/resources and risk by area. |
| Q088 | Large objects in hands | C | Carry physically, drop when needed; no implausible backpack fit. |
| Q089 | Weight and volume | C | Backpacks and clothing both constraints; generous enough to encourage exploration. |
| Q090 | Nested backpacks | C | Keep contents when stored in car, swap purpose-built packs. |
| Q091 | Repair/salvage/recycling | C | Reuse objects and clothing, e.g. abstract bandage/salvage crafting. |
| Q092 | Food expiry | C | Depends on food type. |
| Q093 | Liquid transfers | C | Compatible containers, conservation of quantities. |
| Q094 | Container labels | C | Rename and label. |
| Q095 | Auto-sort | P | Auto-fit free space; explicit sort optional; do not silently rearrange. |
| Q096 | Loadout presets | P | Real prepared backpacks may function as presets. |
| Q097 | Weight curve | O | Needs experimentation, no arbitrary debilitating limits. |

R: shared nested container transaction layer for inventory, storage, cargo, pockets, hands. Model dimensions/capacity, weight, identity, condition and fill; additional details only on inspect. Soft weight curves (stamina/recovery first, modest movement effect), not a steep punitive cutoff. Test heavy objects with hands outside slots, accessible auto-fit, deliberate sorting, exact conservation on transfers, no cycles or duplication. Loot/respawn rules configurable but not chosen.

## Package 3 experiment · 2026-12-18

Q089–090/Q097 · A proposed transaction model now checks nested weight, volume and slots. Its soft movement curve is experimental. Q097 still requires playtesting. [Linux evidence](../../roadmap/KPI_SCORECARD.md).

## Package 5 experiment · 2026-12-18

Q089–090/Q093 · Treatments and fuel use one M2 unit per successful command. Under D-002 the host must check proximity and ownership for both actions. Vehicle registration creates paired cargo roots for the existing nested transfer engine. Partial liquid transfers and Q097 weight feel remain open. [Linux evidence](../../roadmap/KPI_SCORECARD.md).

## Package 9 contract · 2026-12-25

Code: [interaction rules](../../core/survival_core/include/survival_core/interaction.hpp) · [coordinator](../../core/survival_core/src/slice.cpp) · [actors](../../unreal/Source/SurvivalGame/Public/SurvivalInteractableActors.h). M2 is still the only owner of items. No Q or D status changes.

### Access rules

Package 5 left proximity and ownership to the host. The coordinator now enforces them for the solo player.

- UI commands may touch only the rig tree and the one opened container. A container in reach but not opened is refused.
- Opening needs the actor within the placement's reach, 2.5 m by default and 5 m at most. Vehicles are measured from their live pose.
- `ConsumeOne` and `RegisterCargo` are refused from the UI. Eating, treatment, fuel and boards use their own paths.
- Loot, repairs and stations all conserve quantities. Water and medical stations are finite containers, not infinite taps.

### Interactables

| Placement | Offer | Requires | Effect |
|---|---|---|---|
| Loot container | OpenContainer | Reach | Second panel. With a shelter ID it opens that shelter's shared storage |
| Door | OpenDoor / CloseDoor | Not boarded, not breached | Sound, then pose change |
| Barricade | Fortify | One carried plank | 30 s build or 10 s repair |
| Shelter power | RefuelGenerator | One carried fuel, generator idle | 120 s of power and noise |
| Workbench | UseWorkbench | Full bench power | Permission only. The core has [recipes](../10-survival/design.md) since Package 10, but the coordinator has no craft command |
| Vehicle | OpenCargo | Reach | Trunk panel. EnterExitVehicle takes the seat |
| Water station | Drink | Thirst and stock | Uses one station unit |
| Medical station | TreatWounds | A useful treatment in stock | Uses one station unit |

The offer drives the prompt, and `interact` recomputes the same offer before acting. A prompt therefore cannot promise something the command refuses.

### Items in use

- A quick slot eats, drinks or treats. QuickHeal picks a tourniquet for a heavy limb bleed, then bandage, splint, antiseptic, antibiotics, saline at 80 blood or less, and painkiller at 15 shock or more. The two medicines apply only when the [infection rule](../10-survival/design.md) is on.
- Armor directly in the rig is worn. In a bag it is only carried. See [combat](../06-combat/design.md).
- The sidearm owns a small pouch as its magazine. Reload moves `ammo` with ordinary M2 commands and firing consumes one unit. Loaded rounds are conserved and saved with no new save field. This is fictional tuning.
- Reloading part of a stack needs one free slot beside it. Otherwise it is refused and nothing is lost.
- Starting gear and the item table come from `starter_seed`. They are test content.

### IDs

Placed actors use a permanent `StableId` of 1000 or more. Their containers are `2 × ID` and `2 × ID + 1`. Changing an ID breaks existing saves. Initial stock applies only to a new session.

### Open

- **Q224 (O)** — Where do items dropped on open ground live? Drop works only into an opened container. The core cannot create a ground pile at a position, which Q083 and Q088 will need.
- Partial liquid transfers (Q093), labels (Q094), explicit sort (Q095) and hand carrying (Q088) remain unimplemented. Q097 weight feel still needs play.

## Package 16 · Weapons as containers · 2026-12-25

A weapon's container now holds its rounds and up to four attachments. `weapon_permits` is one extra check inside `player_may`, so solo and co-op share it: attachments may go in when their slot is free, rounds may only come out. The older limit of twelve rounds by weight is replaced by the weapon's own capacity. Reloading moves rounds in one command and no longer needs a free slot. Details are in [combat](../06-combat/design.md).

## Package 14 · From candidates to inventory

Q083–090/Q097 · The [3,004 indoor loot anchors](../15-technical/animation-and-geodata.md) are separate from the [20 water nodes and three forage pockets](../10-survival/design.md). None creates an item on load. **R** Compare the same return trip with supplies in a nested pack and in vehicle cargo. Check the root load after each transfer before judging [weight feel](../OPEN_QUESTIONS_ANALYSIS.md). Q086 remains deferred.
