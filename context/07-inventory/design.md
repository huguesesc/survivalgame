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

## Package 14 · From candidates to inventory

Q083–090/Q097 · The [3,004 indoor loot anchors](../15-technical/animation-and-geodata.md) are separate from the [20 water nodes and three forage pockets](../10-survival/design.md). None creates an item on load. **R** Compare the same return trip with supplies in a nested pack and in vehicle cargo. Check the root load after each transfer before judging [weight feel](../OPEN_QUESTIONS_ANALYSIS.md). Q086 remains deferred.
