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
