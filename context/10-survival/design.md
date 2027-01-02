# Survival, health and progression
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q131 | Hunger/thirst | C | Realistic-inspired, reasonably long intervals, avoid constant chores. |
| Q132 | Nutrition quality | D | Not now. |
| Q133 | Fatigue/sleep | C/P | Solo sleep required; multiplayer version unclear. |
| Q134 | Sleep accelerates time | C | Solo yes. |
| Q135 | Cold/heat/wetness | C | All matter. |
| Q136 | Illness/infections | P | Explore later tuning. |
| Q137 | Medicine | C | Balance accessible and detailed. |
| Q138 | Appearance changes | P | In solo, injuries/dirt etc desirable; character modeling later. |
| Q139 | Clothing degradation | C | Especially damage from combats/attacks. |
| Q140 | Hunt/fish/forage | C | Yes. |
| Q141 | Cooking | C | Meaningful for raw foods; avoid overcomplicated timing/tasks. |
| Q142 | Improve skills via use | P | Solo repeated actions may improve proficiency/speed; multiplayer prefer gear/player knowledge. |
| Q143 | Physical fitness | O | General skill idea discussed; no explicit fitness progression decision. |
| Q144 | Character skill vs equipment | C/P | Solo some skill progression, future public multiplayer player skill/knowledge and equipment. |
| Q145 | Custom characters | P | Interested, possibly user-supplied photo/avatar import with explicit consent and local/privacy-aware handling. |
| Q146 | Death | C/D | Solo earlier save; multiplayer policy deferred. |

R: broad status bands plus inspect details; tune survival decay against full day length. Avoid multiplayer progression that gives unfair mechanical advantage. Save/load in solo; permadeath optional later.

## Package 5 experiment · 2026-12-18

Q137 · A six-zone prototype tracks trauma, bleeding, fractures, blood volume and shock. Five treatment actions consume M2 supplies. Combat restores require the matching M2 revision to keep wounds and consumed supplies in sync. Effects are fictional test parameters. Medical depth and play balance remain open. Q146 is unchanged. [Linux evidence](../../roadmap/KPI_SCORECARD.md).

## Package 8 experiment · 2026-12-22

Q131/Q133–135/Q139/Q141 · The solo core tests day-scaled needs, sheltered sleep, rain and wind exposure, clothing wear, water and food safety. Raw and spoiled food are refused. Recipes, illness and final balance remain open. Status bands and inspection are experimental. Q166 remains open and D-019 stays R. See [verification](../../roadmap/KPI_SCORECARD.md).

## Package 10 experiment · 2026-12-25

Code: [physiology](../../core/survival_core/include/survival_core/physiology.hpp) · [loot](../../core/survival_core/include/survival_core/loot.hpp) · [crafting](../../core/survival_core/include/survival_core/crafting.hpp). Values are R. No question status changed.

### Temperature

`felt = air + shelter warmth + clothing − 0.5 × wind × exposure − 8 × wetness`

Clothing adds up to 14 °C, less when worn or wet. `thermal()` reports felt temperature, cold stress and hypothermia risk from the same formula that drives body heat, so a readout cannot disagree with the effect. Drying speed now depends on sun, wind and fog.

### Searching

| Rule | Value |
|---|---|
| Time | 12 s × up to 2.2 in the dark × up to 1.5 when exhausted |
| Reach | 2.5 m. Walking away cancels the search and costs only time |
| Finds | Fixed by seed, building type and what the region has left |
| Region stock | Finite. Food, medical, material, fuel, ammunition, tools |

Building types are homes, farms, shops, civic or industrial buildings and ruins. The six D-022 templates select homes, farms, civic buildings or ruins. Shops have no template, so level data must set them. Nothing refills a region unless a host starts the [Package 18 ledger](../12-simulation/design.md). Q086, Q101 and Q174 stay deferred, so this is only the simplest starting rule.

### Recipes (Q141, Q071)

| Recipe | Uses | Time |
|---|---|---:|
| Bandage | 2 cloth | 15 s |
| Splint | 1 plank, 1 cloth, multitool | 30 s |
| Purify water | 1 dirty water, 1 tablet | 20 s |
| Boil water | 1 dirty water, powered bench | 45 s |
| Multitool | 2 scrap metal, 1 cloth, workshop | 60 s |
| Clean weapon | 1 cloth, cleaning kit | 40 s |
| Mend clothing | 2 cloth, 1 duct tape | 45 s |
| Reinforce barricade | 1 plank, 6 nails, multitool | 30 s |
| Patch tire | 1 rubber patch, 1 duct tape, multitool | 60 s |

Dirty water cannot be drunk. There is no illness by default (Q136 stays P). Package 20 adds optional wound infection. Cooking raw food is still missing.

### What the 60-minute run showed

The run used a 60-minute day, half of the default test day. The survivor ate twice and drank three times. Body temperature ranged from 36.4 to 39.0 °C, and fatigue reached its limit because the script does not sleep. Sleep is covered separately by `test_physiology_survival`. Needs scale with the day, so a longer day means fewer meals per real hour.

## Package 13 finding · 2026-12-25

- **Q227 (O)** — Should wounds heal, and how fast? By default, treatment stops bleeding, but injury damage, lost blood and shock never recover by themselves. Saline and painkillers restore the last two. Injury damage has no cure, so about twelve infected hits to the torso are fatal over any length of time. The [24-hour soak](../12-simulation/design.md) exposed this. Options are slow healing during sleep, healing only when fed and treated, or lasting injuries. Raised by the agent. Relates to Q137 and Q146. Package 20 lets Hugues try three answers without choosing one.

## Package 20 · Healing, infection and splints · 2026-12-26

Code: [combat](../../core/survival_core/include/survival_core/combat.hpp) · [tests](../../core/survival_core/tests/test_medical_recovery_and_armor.cpp). All values are R. **Q227 stays O** and Q136 stays P. Both rules are off unless a host sets `SliceSeed::medical` or calls `set_medical_rules`.

### Healing policy (Q227)

| Policy | Injury heals | Needs |
|---|---|---|
| `None`, the default | Never | — |
| `RestWhenFedAndTreated` | 30 per game day asleep, 15 awake in a shelter, 0 elsewhere | Hunger and thirst below critical, body at 36 °C or more |
| `SlowPassive` | 5 per game day, anywhere | Nothing |

Under both active policies:

- A wound heals only once it has stopped bleeding and is free of infection.
- Lost blood returns at 15 per game day when fed and hydrated. A saline unit gives 20 at once.
- Shock fades by 40 per game day.
- Neither returns while any wound bleeds or, for shock, during sepsis.
- Someone who is down does not get up by waiting. Q146 is unchanged.

In a two-week test with two claw wounds a day, the survivor went down on day 7 under `None`. A fed, treated and sheltered survivor under `RestWhenFedAndTreated` lasted all 14 days. The same person without food did not.

### Fractures and sprains

A limb hit of 35 or more breaks the bone, as before. Under an active policy, a hit of 15 to 35 sprains it. A splint fits both.

| Injury | With splint | Without | Walking on it |
|---|---:|---:|---|
| Fracture | 2 days of full rest | 8 | 60% speed, 85% with a splint |
| Sprain | 0.7 | 2.7 | 85%, full speed with a splint |

Resting awake takes twice as long, and `SlowPassive` six times as long. Until the bone mends, the limb keeps at least 35 injury, or 15 for a sprain. A new break starts over and needs a new splint.

### Infection (Q136)

This switch is separate, so either rule can be tried alone.

| Wound | Dirt at the start |
|---|---:|
| Claws | 0.8 |
| Round, cut or anything else that breaks the skin | 0.3 |
| Blow stopped by armor | 0 |

Dirt feeds the infection, twice as fast in an open wound. A fed, hydrated and warm body fights it and slowly cleans a dressed wound.

| Dressed wound without medicine | Infected from | Outcome |
|---|---:|---|
| Claws, healthy body | day 1.1 | Peaks at 44%, clears, healed after 6.7 days in bed |
| Claws, starving | day 0.5 | Septic at day 1.3, down at day 2.7 |
| Bullet graze, healthy body | Never | Heals normally |
| Bullet graze, starving | day 1.4 | Septic at day 3.3, down at day 5.0 |

- The table counts a wound as infected from 25%. Any infection at all stops that wound from healing. From 60% it raises shock, which is what kills.
- **Antiseptic** removes the dirt from one wound. **Antibiotics** run for two game days, fight infection everywhere and work even when starving. A second dose during a course is refused.
- Quick heal now picks in this order: bleeding, splint, antiseptic, antibiotics, saline, painkiller.
- Nothing here is random. The same care always gives the same result. This is fictional game tuning, not medical advice.

### Saving

Snapshot schema 4 is unchanged. The combat document gains fields only when they are in use, so a save under the default rules has exactly the older format. Saves written by the code of Packages 9, 13, 16 and 18 are kept as test files, one for each schema. All four load with healing off and can then turn it on. Builds from before this package refuse a save that uses the new rules. Their disk loader then falls back to the backup copy.

### What the full runs showed

| Run | Default rules | `RestWhenFedAndTreated` with infection |
|---|---|---|
| 60 minutes | 8 injury left | 0 with antiseptic, 8 without |
| 24 hours, armored, real weapon handling | 154 left | 74 left |

The 24-hour survivor ran out of antiseptic after five uses and out of food at times, and both stopped healing. The two 24-hour runs follow the same script, but their fights differ slightly (45 and 39 infected down). The armored survivor also got into more fights than the unarmored one. The extra load may be the cause, but that was not tested.

### Gaps

- Only the simulated actor heals. Infected, hostiles and co-op guests do not (M8).
- Neither medicine can be found or made yet (Q235).
- Infection has no fever, smell or effect on aim. The core health readout reports sprains and infection. The UE view does not show them yet.
- Falling sick from dirty water or raw food is not modelled.

### Open questions

- **Q234 (O)** — Should wounds get infected at all, and how harshly? The trial spares a well-fed survivor and kills a starving one in under three days. Raised by the agent. Relates to Q136 and Q137.
- **Q235 (O)** — Where are armor, antiseptic and antibiotics found, and how rare are they? No loot table or recipe has them. If infection is on and medicine cannot be found, food and warmth are the only defence. Relates to Q070 and Q071.

Q131/Q133–135/Q139/Q141 · The solo core tests day-scaled needs, sheltered sleep, rain and wind exposure, clothing wear, drinking water and food spoilage. Raw and spoiled food are refused. Recipes, illness and final balance remain open. Status bands and inspection are experimental. Q166 remains open and D-019 stays R. See [verification](../../roadmap/KPI_SCORECARD.md).

## Package 14 · Water, forage and exposed ground

Q131/Q135–136/Q140–141 · [Offline candidates](../../tools/world_compiler/ecology.py) use game risk bands. The data cannot establish real water quality, flow, crops, wind or safe access.

- **20 water nodes** comprise nine Le Fauge river points, ten stream points and the Source de Saint-Pons landmark `node/1872888728` at (1,015.457, −320.990) m. Sixteen nodes lie in the proposed core. The ten stream points carry high seasonal risk. Two river points carry high contamination risk from proximity to mapped farmland or development. All others have moderate contamination risk. Every candidate samples as stream bank.
- **Three farmland pockets** use interior points of clipped polygons. Two are in the core, near the workshop. No orchard polygon occurs in this snapshot. Fruit is a possible fictional yield. No harvest quantity, season or replenishment rule follows from the tag.
- **247 exposed ridge zones**, 60 in the core, mark high wind exposure and elevated cold stress. Use a matched sheltered stop to test clothing, wetness and recovery before choosing any multiplier.

**R for M3–M6** Compare collection near (244.346, −372.029) m with a longer trip to the spring. Validate approach, container capacity and the inventory revision on the host. [PhysiologyWorld::consume](../../core/survival_core/src/physiology.cpp) currently accepts `water` or unspoiled `cooked_food`. It has no raw-water treatment, harvest or location-based exposure path. Keep collection and processing distinct from consumption. If implemented, persist the resulting inventory and resource changes together across [session restores](../../core/survival_core/src/session_snapshot.cpp). Q136 remains provisional and Q174 deferred.
