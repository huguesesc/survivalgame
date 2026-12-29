# Single-player, progression and purpose
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q179 | Main storyline | D/P | Possibly, after gameplay foundation. |
| Q180 | Initial objective | O | Not fixed; narrative opening later. |
| Q181 | Optional NPC missions | C | Yes. |
| Q182 | Endless survival/completion | P | Likely indefinite survival; story possibilities. |
| Q183 | Multiple endings | P | Likely, if story later. |
| Q184 | Collapse mystery | D/P | Explore later. |
| Q185 | Starting supplies | P | Probably little/nothing, reconcile with starter tablet narrative. |
| Q186 | Background/occupation | D | Not relevant now. |
| Q187 | Difficulty | P | Adjustable solo potentially; not individualized public multiplayer. |
| Q188 | Creative mode | D | Later. |
| Q189 | Hardcore permadeath | D | Later. |
| Q190 | Multiple worlds | D | Build one world first. |
| Q191 | Modding/scenarios | P | Early data-driven tuning and custom scenarios useful; full modding later. |

R: no campaign commitment in first prototype. Minimal emergent objective loop: find supplies, secure shelter, survive night, transport loot, restore power, save/reload. Add story after playtests; provide data-driven tuning presets and dev-only scenario/config tools without committing to a public mod SDK.

## Package 18 · Radio leads and opt-in work · 2026-12-26

Code: [ledger](../../core/survival_core/include/survival_core/world_ledger.hpp) · [tests](../../core/survival_core/tests/test_world_ledger.cpp). All values are R. Q181 stays C, Q179 and Q184 stay D/P and Q180 stays O. No story is written.

### Radio

The player tunes to a frequency. Every station within 5 kHz that is on air and in range is heard.

| Kind | Typical use | Can give |
|---|---|---|
| Broadcast | A voice on a schedule | A contact, a hint |
| Distress | Someone needs help | An offer |
| Supply | Goods left somewhere | A hidden cache position |

- Each station has a place, a range, a start and an optional end. A storm halves the range.
- A station can be **coded**. It is logged when heard, and understood once the matching field note is read. See [world](../01-world/design.md).
- Hearing nothing costs nothing. A missed station is simply missed.

### Work, never quests

| State | Meaning |
|---|---|
| Hidden | Not discovered. The game does not reveal that it exists |
| Offered | On a journal page. May end on a date |
| Accepted | The player chose it. A deadline may start |
| Completed | Raises standing and may reveal a cache |
| Failed | Accepted and ran out of time |
| Lapsed, Declined | No consequence |

| Goal | Done when |
|---|---|
| Visit | The player stands within 10 m of the place |
| Deliver | The goods lie in the agreed container and the player is there. They leave through one ordinary inventory command |
| Secure | The building is recorded as cleared or occupied, by whatever means |

Sandbox rules:
1. No contract unlocks a system, an area or another contract.
2. Nothing starts without the player accepting it.
3. Rewards are standing and information. The ledger creates no items.
4. Everything is reached through the world: a radio, a note, a place. There is no quest marker (D-004).

### Paper journal (Q021)

The ledger keeps discoveries in order, one entry each: note, station, offer or cache, with the game minute. The journal screen can draw a page from that and the note's `sketch` key. The journal is paper, so it needs no power (D-021). Player drawings, photographs (Q024) and free text are not covered.

### Example of the whole chain

1. A coded station is heard near the village. The journal logs it.
2. A note at the mill explains the code. The offer and a cache position appear.
3. The player accepts, clears the building and reports back. Standing rises.
4. Three sessions later the building is still cleared and the truck still stands where it was left.

The test covers each link with placeholder content. Nobody has played it.

### Gaps

- `SliceCoordinator` and UE have no radio, note or contract action. There is no journal screen.
- Terrain does not block radio, although the valley walls should.
- The host must supply text, drawings, sound and cache contents.
- Clients in co-op receive none of this. Whether contracts are shared is part of D-014 later.

### Open question

- **Q231 (O)** — What receives radio: the tablet, a separate handheld, a vehicle set, or several with different range? It also decides whether listening needs power (Q016, Q222).

## Package 11 · Reading one solo hour · 2026-12-25

Q179–185/Q191 · The [review trace](../../tools/graybox_viewer/sample_trace_60m.json) follows a seeded Gémenos scenario. It offers a repeatable way to inspect travel, exposure and logistics while the narrative opening, starter supplies and difficulty remain open. Its 60 minutes measure scenario duration. Q166 day length remains open.

| Replay time | Review task |
|---|---|
| 00:00 | Note the shelter location and initial carried load of 3.018 kg. |
| 10:40 | Jump to the first vehicle departure. Compare the route scale and the change in travel speed with the walking segments. |
| 18:20 | Jump to the encounter. Compare its location with the player marker and read thirst, fatigue and 4.928 kg carried. No combat outcomes are called out. |
| 60:00 | Check the return to shelter, 13.340 kg carried and the final fatigue level. Scrub backward to compare earlier loads. |

The compact projection keeps movement and inventory transitions from the sampled export. Interpolated vitals illustrate trends between snapshots. Static event locations remain visible for route comparison, including future stops. Equipment identity, conservation, AI reactions and save integrity require separate authoritative checks. The viewer cannot alter the session or prove M6 playability. [Evidence and remaining gates](../../roadmap/KPI_SCORECARD.md).

## Package 14 · What survives a restart

Q185/Q190–191 · The [standalone snapshot](../../core/survival_core/src/session_snapshot.cpp) groups inventory, simulation, combat, vehicles, shelter and physiology for one session. The separate [disk adapter](../../core/survival_persistence/src/atomic_save.cpp) provides slot and backup handling. These six systems do not imply six save worlds. The browser trace cannot be resumed as a save. A packaged restart still needs to demonstrate that revisiting a compiled site preserves player changes.
