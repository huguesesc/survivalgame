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

Dirty water cannot be drunk. There is no illness (Q136 stays P), and cooking raw food is still missing.

### What the 60-minute run showed

The run used a 60-minute day, half of the default test day. The survivor ate twice and drank three times. Body temperature ranged from 36.4 to 39.0 °C, and fatigue reached its limit because the script does not sleep. Sleep is covered separately by `test_physiology_survival`. Needs scale with the day, so a longer day means fewer meals per real hour.

## Package 13 finding · 2026-12-25

- **Q227 (O)** — Should wounds heal, and how fast? Treatment stops bleeding, but injury damage, lost blood and shock never recover by themselves. Saline and painkillers restore the last two. Injury damage has no cure, so about twelve infected hits to the torso are fatal over any length of time. The [24-hour soak](../12-simulation/design.md) exposed this. Options are slow healing during sleep, healing only when fed and treated, or lasting injuries. Raised by the agent. Relates to Q137 and Q146.
