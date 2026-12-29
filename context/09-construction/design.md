# Bases, construction and utilities
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q116 | Existing buildings vs build | C | Occupy existing buildings, remote bases and camps; construction meaningful effort, not spammed across map. |
| Q117 | Movable furniture | D/P | Later experiment. |
| Q118 | Barricades | C | Doors/windows; furniture may be used, not invulnerable. |
| Q119 | Physical material delivery | P | Consistent with logistics; not explicitly finalized. |
| Q120 | Meaningful construction time | C | Yes, not instant arcadey placement. |
| Q121 | Foundation/support | C | Structural support matters. |
| Q122 | Electricity/water/plumbing | C/P | All desirable, plumbing complexity TBD. |
| Q123 | Electrical networks | C | Solar, generators, batteries, appliances, simple connections. |
| Q124 | Refrigeration | C | Food storage/preservation. |
| Q125 | Farming | C | Yes. |
| Q126 | Restoration | P | Explore repair and progressively restoring buildings. |
| Q127 | Workshops | C | At-base repair and vehicle maintenance. |
| Q128 | Weather deterioration | D | Later consideration. |
| Q129 | Settlements | C | Large resource-intensive multi-building groups possible. |
| Q130 | Vulnerability | C | NPCs and environmental effects; public multiplayer no human NPCs, infected may congregate. |

R: start with camp, one barricade type, persistent storage, then support/placement validation and simple power network. The owner wants substantial freedom, limited by effort/materials rather than excessive rules; tune anti-spam later. Save semantic state (not every fragment).

## Package 8 experiment · 2026-12-22

Q116/Q118/Q120–124/Q127/Q130 · The standalone core links a camp or occupied building to a storage root and tests timed barricades, support, damage, repairs, solar power, generator noise, batteries and appliance supply. Damage is host-reported. Direct storage benefits from cooling. Work costs and rates are test parameters. Q119 stays P and Q128 stays D. See [verification](../../roadmap/KPI_SCORECARD.md).

## Package 10 experiment · 2026-12-25

Code: [shelter](../../core/survival_core/include/survival_core/shelter.hpp) · [crafting](../../core/survival_core/include/survival_core/crafting.hpp). Values are R. Q119 stays P and Q128 stays D.

### Barricade layers

| Stage | Cost | Time | Strength |
|---|---|---:|---:|
| Board an opening | 1 plank | 30 s | 100 |
| Repair damage | 1 plank | 10 s | Back to 100 |
| Reinforce a finished barricade | 1 plank, 6 nails, 5% of a multitool | 30 s | +50, lost first |

An 80-point hit on a reinforced window removes the outer layer and leaves the boards at 70. The outer layer can be added again only once the boards are back at 100.

### Workbench and power (Q123, Q127)

| Work | Needs |
|---|---|
| Field jobs: bandage, splint, purify water, clean weapon, mend clothing, patch tire | Nothing, or the listed tool |
| Improvise a multitool | A shelter with a workshop |
| Boil water | A workshop with full power |

If power fails, a powered job pauses and keeps its progress. Supplies come from the player's rig first, then from the shelter's storage when the player is within 5 m. They are spent only when the job finishes, so an interrupted job costs nothing.

### Weather and energy

Solar output now follows sun height, cloud, rain and fog when seeded weather runs. In the 60-minute run, 400 W of panels, a 600 Wh battery and the 400 W load of fridge and workshop lost full power in the morning. The generator brought it back at night for one fuel can, 120 s. The panels and battery are test values, not a recommendation.

### Gaps

- Weather does not damage shelters by itself (Q128 stays D). The storm hit in the run is scripted.
- Fridge and workshop have no on/off switch, so they drain the battery all day.
- Shelter warmth is constant. Combined with a mild afternoon and clothing it pushed body temperature to 39 °C in the run.

## Package 12 · Shelter candidates · 2026-12-25

Q116/Q118/Q120–123/Q130 · The [D-022 taxonomy](../01-world/design.md#package-12--d-022-building-kits-in-gémenos--2026-12-25) supplies static placement candidates for existing buildings. All coefficients below are experimental game parameters. They set no occupation requirement, validate no real structure and provide no real generator or roofing guidance. Q119 stays P and Q128 stays D.

### Ground-floor openings

Let `A` be the rounded net footprint area in m² and `P` the outer ring length in metres. Courtyard boundaries contribute no slots. `barricade_slots.doors` and `.windows` are ordered arrays of `[u,v]` points in kit metres. Their lengths are the counts.

| First matching case | Doors D | Windows W |
|---|---:|---:|
| Variant `ruin` | 0 | 0 |
| Other `ruin_shed` variants | 1 | 0 |
| Other families | 2 if A ≥ 250, else 1 | min(6, floor(P / 10)) |

For `N = D + W` greater than zero, read the first four hex digits of `variation_id` as an integer and divide by 65,536 to get `phase`. Walk the stored exterior ring from its first vertex at distances `P × (i + phase) / N` for `i = 0 … N−1`. Index zero is the first door. With two doors, index `floor(N / 2)` is the second. Windows retain the remaining ring order. Convert to the [local frame](../15-technical/animation-and-geodata.md#package-12--d-022-import-contract--2026-12-25) and round to 0.001 m. QA allows 0.001 m distance from the exterior. Ring order is part of this snapshot.

The pilot has **2,223 doors and 4,342 windows**. Six ruins have no slots, 2,061 buildings have one door and 81 have two. These positions can fall near corners, party walls, tiny slivers or terrain breaks. An author still needs to confirm wall fit, approach space, collision, sill height and navigation before enabling an opening.

### Shelter ranking and utility hints

`shelter_viability` uses `F = estimated_floors`. A roof qualifies in this experiment unless the variant is `ruin`, `greenhouse` or `utility`. Those three receive zero score, low tier, zero solar estimate and both flags false. For all others use the following equations. Brackets are 1 when the condition holds and 0 otherwise.

```text
raw = 0.35 + 0.45 × min(A / 120, 1) + 0.10 × [F > 1] − 0.08 × D − 0.03 × W
score = round(clamp(raw, 0, 1), 3)
solar_roof_kw_est = round(0.05 × A, 2)
generator_vent_ok = A ≥ 60 and D + W ≥ 2
water_catchment_ok = A ≥ 25
```

The score rewards usable area up to 120 m² and a second level. Extra openings raise the cost of securing a shelter. `defensibility_tier` uses the rounded score. Low is below 0.40, medium is 0.40 to below 0.65, and high starts at 0.65. The surround yields **1,219 low, 672 medium and 257 high**, with 806 generator flags and 1,177 catchment flags. The core has **17 low, 24 medium and 1 high**. Review the single high candidate, `way/1589185565`, against a house and a ruin. Its 133.2285 m², two floors, one door and five windows give 0.670 and 6.66 kW. Neither flag supplies equipment, fuel or water.

### M5 authority and persistence boundary

- The importer helper assigns per-site opening IDs `2i + 1` for doors and `2i + 2` for windows, using zero-based indices within each array. Persist the link from the full source ID to a stable nonzero site ID. Reconcile changed geometry or opening order explicitly on a later dataset revision.
- When a site becomes playable, the host can register `OccupiedBuilding`, a dedicated world storage root and reviewed openings in [ShelterWorld](../../core/survival_core/include/survival_core/shelter.hpp). Start unfinished openings with zero work and durability. Support remains an independent gameplay value. The [current core](../../core/survival_core/src/shelter.cpp) requires support 2 for a door and 1 for a window. `fortify` checks the inventory revision and consumes a plank. Build and repair currently take 30 s and 10 s respectively.
- Keep timed work, damage, actual installed watts, fuel and battery charge in the authoritative save. The roof estimate is in kW while `PowerGrid.solar_w` is in W. Only installed capacity contributes to the grid. Both input schemes use the same commands. Reload the saved site without granting new equipment or rebuilding destroyed barricades from the template.

[Offline checks](../../roadmap/KPI_SCORECARD.md) verify the metadata and transforms. Editor spawning, host registration, reachability, balance and a packaged fortify/save/reload loop remain open.

## Package 14 · Neighbourhood review

[Clustering](../../tools/world_compiler/ecology.py) assigns every high-tier kit once to a leader within 100 m. Of 57 groups, 39 contain multiple sites and 18 are singletons. Use the cluster for route comparison only. Q116 allows occupying other sites. A leader change must leave each building's opening IDs, installed equipment, ownership and saved damage intact.
