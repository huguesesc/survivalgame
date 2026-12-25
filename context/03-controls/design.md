# Controller and keyboard/mouse
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q029 | Grid, list or hybrid | P | Grid with reduced travel; explore wheel quick-access (GTA/RDR-like concept) plus long-term backpack management. |
| Q030 | Automatic spatial organization on controller | C/P | Auto-fit/arrange shortcuts for controller; evaluate details. |
| Q031 | Radial quick-action hold | P | Maybe; explore wheels, not decided. |
| Q032 | Tap vs hold | C | Different actions e.g. crouch/prone, back/instant close; select/take and inspect/equip, intuitive. |
| Q033 | Direct loot | C | Pick up in world without menu. |
| Q034 | Take all | P | Consider quick transfer subject to capacity. |
| Q035 | Context suggestions | C | Suggest compatible attachments/replacements rather than force; useful comparisons. |
| Q036 | Menu while moving | P | Maybe auto-walk, like an intentional option; evaluate exposure and safe interruption. |
| Q037 | Aim assist | D | Later. |
| Q038 | Mixed-input multiplayer | D | Later. |
| Q039 | Full remapping | D | Later decision; agent recommendation: action abstraction early. |
| Q040 | Distinct controller UI | C/P | Accept input-specific layout, possibly fixed input mode per session. Switching input mid-session unclear; test. |

R: controller-first interaction test from initial prototype, shared action API and inventory data. Support D-pad focus, shoulder-tab navigation, one press transfer, instant close; do not make controller imitate a mouse. Offer a manual input mode selector and test hot-switching before enforcing a session lock. Essential actions should never require a pointer.

## Revision 2026-12-17
Owner: detailed control layouts can be finalized later. Controller inclusion remains a core constraint from previous decisions; implement semantic input actions, basic controller smoke tests and focus-friendly UI structure early, defer button mapping, radial-wheel specifics, and platform-specific polish. Do not equate delaying mapping decisions with dropping controller support.

## Package 3 experiment · 2026-12-18

Q029–040 · Both input adapters can use the same semantic actions. Synthetic events exercise radial scaling, glyph switching and explicit action priority. Physical mappings and controller usability remain open under D-024. [Linux evidence](../../roadmap/KPI_SCORECARD.md).

## Package 14 · Cancellation and input parity

The [UE character scaffold](../../unreal/Source/SurvivalGame/Private/SurvivalCharacterBase.cpp) maps both Enhanced Input sets to common actions. Completed and cancelled buttons both send a release. This alone cannot decide whether an interaction took effect. The [Q062 trial](../OPEN_QUESTIONS_ANALYSIS.md) should compare a held key with stick retreat just inside and outside the dead zone. Keep the same authority check for either input.
