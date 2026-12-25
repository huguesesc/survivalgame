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

Q131/Q133–135/Q139/Q141 · The solo core tests day-scaled needs, sheltered sleep, rain and wind exposure, clothing wear, drinking water and food spoilage. Raw and spoiled food are refused. Recipes, illness and final balance remain open. Status bands and inspection are experimental. Q166 remains open and D-019 stays R. See [verification](../../roadmap/KPI_SCORECARD.md).

## Package 14 · Water, forage and exposed ground

Q131/Q135–136/Q140–141 · [Offline candidates](../../tools/world_compiler/ecology.py) use game risk bands. The data cannot establish real water quality, flow, crops, wind or safe access.

- **20 water nodes** comprise nine Le Fauge river points, ten stream points and the Source de Saint-Pons landmark `node/1872888728` at (1,015.457, −320.990) m. Sixteen nodes lie in the proposed core. The ten stream points carry high seasonal risk. Two river points carry high contamination risk from proximity to mapped farmland or development. All others have moderate contamination risk. Every candidate samples as stream bank.
- **Three farmland pockets** use interior points of clipped polygons. Two are in the core, near the workshop. No orchard polygon occurs in this snapshot. Fruit is a possible fictional yield. No harvest quantity, season or replenishment rule follows from the tag.
- **247 exposed ridge zones**, 60 in the core, mark high wind exposure and elevated cold stress. Use a matched sheltered stop to test clothing, wetness and recovery before choosing any multiplier.

**R for M3–M6** Compare collection near (244.346, −372.029) m with a longer trip to the spring. Validate approach, container capacity and the inventory revision on the host. [PhysiologyWorld::consume](../../core/survival_core/src/physiology.cpp) currently accepts `water` or unspoiled `cooked_food`. It has no raw-water treatment, harvest or location-based exposure path. Keep collection and processing distinct from consumption. If implemented, persist the resulting inventory and resource changes together across [session restores](../../core/survival_core/src/session_snapshot.cpp). Q136 remains provisional and Q174 deferred.
