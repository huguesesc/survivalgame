# Future multiplayer
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q192 | Co-op/public servers | C | Both. |
| Q193 | Solo convertible to co-op | C | Yes, private co-op distinct from public world/rules. |
| Q194 | Self-host private servers | C | Local hosting for solo/co-op. |
| Q195 | PvE-only rulesets | O | Asked what PvE means; PvE = players vs environment (infected/NPCs/world), no enabled hostile player combat. |
| Q196 | PvP | C | Important public multiplayer feature. |
| Q197 | Offline characters present | P/C | Lean yes after explanation; offline vulnerability/fairness requires testing. |
| Q198 | Offline base vulnerability | C | Yes. |
| Q199 | Groups/settlements | C | Formal groups; recognizable armbands and voice, not intrusive HUD markers. |
| Q200 | Permissions/shared assets | C | Shared storage, vehicles and access, potentially diegetic badge/key/password; server validates real authorization. |
| Q201 | Proximity voice | C | Yes; possible volume-dependent range, no global default. |
| Q202 | Radios | C | Long-distance communication; text uncertain. |
| Q203 | Player economy | D/P | Later. |
| Q204 | Trades and shops | D/P | Both potentially, later. |
| Q205 | Server wipes | D | Later. |
| Q206 | Admin events/settings | D | Later. |
| Q207 | PC/console cross-play | D | Much later. |

Public multiplayer: no human NPCs; human-player interaction via roleplay/visual identifiers/voice, infected still present; co-op may retain solo NPCs as a distinct ruleset. 
R: separate authoritative action validation and snapshots from UI/input, stable entity/item IDs, replication-friendly data model, persistence behind interfaces, local authority in solo. Periodic 2-client testing early, not full production matchmaking. Later security, moderation, exploit prevention, fairness and backup gates. Offline character rule needs owner review of griefing and disconnect edge cases.

## Package 3 experiment · 2026-12-18

Q192–194/Q200 · The single-writer command API checks stale revisions and records outcomes. The experiment covers local conflicts only. Session authorization, replication and multi-client testing remain open. [Linux evidence](../../roadmap/KPI_SCORECARD.md).

## Package 14 · Public camera fairness

Q222 (O) — Which perspective rules should apply in public PvP? [Initial solo switching](../05-movement/design.md) stands. The viewer's chase camera tests terrain clearance only. Compare unrestricted chase, eye-based visibility and a first-person public profile in the [engineering analysis](../OPEN_QUESTIONS_ANALYSIS.md). No public rule or co-op restriction has been chosen.
