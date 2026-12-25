# First-person movement
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q057 | Movement pace | C/P | Grounded and relatively slow, not unplayably sluggish; explore own feel. |
| Q058 | Sprint fatigue | C | Stamina, but long-distance travel not annoying; some indication e.g. diegetic/status. |
| Q059 | Vault/climb | C | Fences, walls, roofs and suitably sized open/broken windows; realistic limits, no superhuman jump. |
| Q060 | Weight and climbing | C/P | Ordinary climbing not heavily load-gated; specialized climbing could impose sensible restrictions. |
| Q061 | Stances | C | Crouch, prone, lean, crawl. |
| Q062 | Backwards while interacting | O | Wants rationale. |
| Q063 | Doors | C | Quick or slow quiet open; balance noise. |
| Q064 | Furniture movement | D/P | Explore later; not base game requirement. |
| Q065 | Visible hands | C | Physical interaction animations. |
| Q066 | Injury movement | C | Injuries affect movement/animation. |
| Q067 | Swim/dive/rivers | C/P | Yes; currents and carried weight matter somewhat. |
| Q068 | Motion comfort | C | Adjustable camera shake and motion-sickness settings. |

R: allow interruptible backward movement for lightweight interactions, but lock in place only for actions that clearly need both hands. Never trap player in long interaction animation. Test camera stabilization, FOV, motion blur/off, head bob and controller responsiveness. Physical grounding beats extreme camera distortion.

## Initial camera choice · 2026-12-25

Hugues confirmed switching between first- and third-person views for initial versions. Q057–061/Q068 · The [browser experiment](../../tools/graybox_viewer/README.md) keeps movement, heading and crouch on a shared player state. Walk uses eye height and Chase adds a right-shoulder offset and terrain pull-in. V, field of view, speeds and distances are trial settings. Review comfort on steep ground and near walls in the playable M1 scene. Controller mapping and Q062 remain open.

## Package 14 · Retreat and perspective

[Q062 and Q222 options](../OPEN_QUESTIONS_ANALYSIS.md) separate interruption from camera choice. **R for M1** Repeat the same reach test in both perspectives. Switching the view should preserve the actor's position, target and pending work. Measure reach from the actor to the target. The viewer has no authoritative interaction or wall test.
