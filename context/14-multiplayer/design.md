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

## Package 13 protocol preparation · 2026-12-25

Code: [replication](../../core/survival_core/include/survival_core/replication.hpp) · [tests](../../core/survival_core/tests/test_replication_protocol.cpp). All limits are R. No question or decision status changed. This is a protocol tested inside one process. **There is no socket, encryption, login, server or real client yet.**

### Who does what (D-002)

One `Session` on the authority stays the only simulation. `ReplicationAuthority` sits in front of it, checks commands and builds what each player may see. Clients send wishes and receive records. They never send results.

### Command envelope

`player_id · seq · tick · payload`. The payload is a move, an item command or a treatment. Checks run in this order:

| Check | Verdict on failure | Uses up the sequence number |
|---|---|---|
| Player has joined | `UnknownPlayer` | No |
| At most 8 envelopes per player per tick, bad ones included | `RateLimited` | No |
| `seq` is exactly the next one | `Replayed` or `OutOfOrder` | No |
| `tick` is not ahead of the authority | `FutureTick` | No |
| `tick` is at most 20 steps (1 s) old and never runs backwards | `StaleTick` | No |
| Movement fits the time earned | `TooFast` | Yes |
| Inventory revision is current | `StaleRevision` | Yes |
| Containers and items are the player's own or within reach | `Unauthorized` | Yes |
| Patient is within 2.5 m | `OutOfReach` | Yes |
| The world's own rules | `Refused` | Yes |

Leaving and rejoining keeps the sequence number and the last position. An envelope recorded before a disconnect is still a replay afterwards. This memory is not saved to disk, so a restarted host needs new connection keys.

### Anti-cheat boundaries

| Attempt | Why it fails |
|---|---|
| Teleport or speed hack | Each player earns 50 ms of movement per authority step and can save up 0.5 s. A move costs its distance divided by the allowed speed, with 10% tolerance. The client's clock never buys distance |
| Sprinting while crouched | The allowed speed follows stance, carried weight and leg wounds, using the same function as solo |
| Moving silently | The authority makes the footsteps |
| Creating, consuming or registering items | The wire has no code for it, and the same command built in process is refused |
| Taking from another player's rig or from far away | Reach is measured from the authority's position |
| Flooding the audit ledger with bad commands | Stale and unauthorized commands are refused before the ledger |
| Treating an infected to learn its health | Only joined players can be patients |

Not covered: moving through walls (the core has no geometry), stamina limits, aim, driving, and seeing infected behind cover within 250 m. Any player within reach may open any container, because ownership and keys (Q200) are not modelled.

### State, digest and delta

- State is a set of records such as one item, one vehicle or one infected. Each holds canonical JSON, so equal states have equal bytes.
- The digest is 64-bit FNV-1a over the tick and every record. It finds divergence. It does not prove who sent a frame.
- A delta holds the base digest, target digest, tick, removed records and changed records. A changed record sends only the bytes between its common start and end.
- A client applies a delta only when its own digest equals the base. It then checks the target digest before replacing anything. After a lost frame the authority keeps sending from the last acknowledged state, or sends a full frame.
- Unfiltered records rebuild the complete `Session`, including random generators. That is for trusted uses such as host migration.

### Interest grid

The map is split into 250 m cells. That makes 8 × 8 cells for the 2 km Gémenos core and 16 × 16 for the 4 km region. A player receives entities in their own cell and its eight neighbours, limited to 250 m, or 60 m for tracks. Nine cells always cover that radius.

| Sent | Never sent |
|---|---|
| Nearby players, vehicles, shelters, loot places and tracks | Loot stock, random seeds, forecast |
| Position, heading, speed and state of nearby infected | Their suspicion, memory, route and health |
| Contents of the player's own and reachable containers | Other containers, other players' bags |
| Clock and current weather | Distant groups, noise heat, command ledger |
| Own needs, wounds, quick slots, next sequence number | Doors and tires, which have no position in the core yet |

The view is an allow-list. A field added to a later save stays private until someone names it.

### Measured

One minute, two players, up to six infected, updates at 10 Hz with 20% of unfiltered frames dropped at random, on the Linux VM in the [scorecard](../../roadmap/KPI_SCORECARD.md):

| Measure | Observed |
|---|---:|
| First filtered frame for a guest | 2,791 B |
| Filtered delta, mean | 199 B, about 2 kB/s |
| Unfiltered delta, mean | 3,632 B |
| Build and encode one guest view | 1.1 ms |

The replica matched the authority byte for byte after every applied frame. A session rebuilt from it stayed identical for 400 more steps.

### Before co-op can be played (M8)

1. **Guests are not simulated bodies.** The core tracks one actor. Guests have a position, rig, wounds and audible steps, but infected do not see or attack them, and hunger and temperature belong to the host only.
2. Add door, search, craft, shoot, eat and drive commands. The core rules exist, but several assume the single actor.
3. One inventory revision covers the whole world. In the contested test one of two simultaneous transfers always had to retry. More players will make that common.
4. Building a view serializes the whole session. 1.1 ms per client is acceptable for a test, not for many clients.
5. Test on two machines with latency and loss before giving K16 or K17 a result.

The limit of four players matches the K16 test size. It is not a product decision. Q195, Q197, Q203–207 and Q226 stay as they were.
