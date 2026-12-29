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

## Package 9 contract · 2026-12-25

Code: [input core](../../core/survival_core/include/survival_core/input.hpp) · [input config](../../unreal/Source/SurvivalGame/Public/SurvivalInputConfig.h) · [player controller](../../unreal/Source/SurvivalGame/Public/SurvivalPlayerController.h). No Q or D status changes.

### Path from key to command (D-003)

1. A mapping context turns a physical key into a `UInputAction`. Each device has its own action assets, and that is how the source device is known.
2. `ASurvivalPlayerController` binds both sets with the same code. Buttons listen to Triggered, Completed and Canceled so tap and hold triggers work. Axes listen to Triggered and Completed.
3. `ToCoreAction` converts `ESurvivalButton` to `survival_core::Action`.
4. `SliceCoordinator::button` passes the event to `InputRouter` for glyph selection, then to `InputState`.
5. `InputState` turns repeated events into one press. A button held on both devices is released only when both let go.
6. An accepted press runs one command in the coordinator. Sprint, lean and freelook are read as holds.

`InputRouter` remains the device abstraction from Package 3. `InputState` is new. Mouse look is a displacement. Stick look is a rate multiplied by frame time, so turning speed does not depend on frame rate. The controller writes control rotation directly, avoiding UE's legacy input scales.

### Trial bindings (R)

`USurvivalInputConfig::CreatePrototype` builds these at run time when no input asset is assigned. They exist for smoke tests. D-024 still defers the layout, and assets can replace them without code changes.

| Action | Keyboard and mouse | Controller | Core effect |
|---|---|---|---|
| Move | WASD | Left stick | Walk, or throttle and steer while driving |
| Look | Mouse | Right stick | Control rotation, or head only during freelook |
| Sprint | Left Shift hold | L3 hold | Faster and louder while standing |
| Crouch | C | B | Toggle |
| LeanLeft / LeanRight | Q / E hold | LB / RB hold | Camera peek |
| Freelook | Left Alt hold | R3 hold | Head turns without the body |
| Interact | F | X tap | Current offer |
| EnterExitVehicle | V | X hold | Seat change |
| ToggleInventory | Tab or I | Menu | Open or close |
| QuickSlot1–4 | 1–4 | D-pad up, right, down, left | Eat, drink or treat |
| QuickHeal | H | Y | Best carried treatment |
| PrimaryAction | Left mouse | RT | Fire one round |
| SecondaryAction | Right mouse | LT | Reserved. No effect yet |
| Reload | R | A tap | Fill the magazine |
| TogglePerspective | P | A hold | Switch between bodycam and chase view |
| ToggleFlashlight | L | R3 tap | Changes infected sight |
| ToggleTablet | T | View tap | Changes glow |
| SaveSnapshot | F5 | View hold | Disk save |

The contract test requires all 20 buttons on both devices. A second test sends the same sequence through each device and compares the resulting save bytes.

### Still to test

- Whether two tap and hold actions on one key behave as intended in UE 5.5, and whether UE applies a dead zone before the core's 0.18.
- Mouse sensitivity (2.5° per unit) and stick speed (150°/s) are guesses.
- Holding R3 while moving the same stick for freelook may be awkward. Q032 hold behaviour, Q036 movement in menus and Q040 device switching stay open. The scaffold blocks movement in the inventory and leaves both devices active.
- The inventory widget must be fully usable with D-pad focus. No widget exists yet.

## Package 10 contract · 2026-12-25

Code: [input core](../../core/survival_core/include/survival_core/input.hpp) · [input config](../../unreal/Source/SurvivalGame/Public/SurvivalInputConfig.h).

### Perspective toggle (D-025, D-003)

`TogglePerspective` is one semantic action for both devices. It follows the same path as every other button and flips `SliceCoordinator::perspective()`.

| Case | Behaviour |
|---|---|
| Press on either device | Switches once |
| Button held or repeated each frame | No second switch |
| Inventory or text entry open | Ignored |
| While driving | Allowed |
| After loading a save | Choice kept |

The trial keys are **P** and **hold A** (R). A was chosen because it was the least harmful button to split: an accidental tap only reloads. The cost is that controller reload now fires on release, within 0.3 s. D-024 still defers final layouts, so assets can change this without code.

### Controls in chase view

- Look, move, sprint, crouch and freelook behave the same. Freelook orbits the camera around the player.
- Lean does not move the chase camera. The camera already sits beside the player.
- Aim comes from the screen centre, then the shot is traced from the player's eye. See [movement](../05-movement/design.md).

### Still to test on hardware

- Whether hold A feels slow, and whether tap and hold on A behave as intended in UE 5.5.
- Searching, crafting and repairing need bindings or a menu. None are proposed yet (Q031, Q032).

## Package 14 · Cancellation and input parity

The [UE character scaffold](../../unreal/Source/SurvivalGame/Private/SurvivalCharacterBase.cpp) maps both Enhanced Input sets to common actions. Completed and cancelled buttons both send a release. This alone cannot decide whether an interaction took effect. The [Q062 trial](../OPEN_QUESTIONS_ANALYSIS.md) should compare a held key with stick retreat just inside and outside the dead zone. Keep the same authority check for either input.
