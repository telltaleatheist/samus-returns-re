# Input: buttons, sticks and touch

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000. Names are ours unless they are
the game's. The game's side is in `src/game/input`, the PC's in `src/platform/input`. The settings are in docs/config.md.

| part | what it does |
|---|---|
| `InputSource` (`input_source.h`) | what the game asked the console for: the newest buttons, sticks and touch. The only thing between the two sides |
| `PadReader`, `ExtraPadReader` | the 3DS SDK's part: what was pressed since the last reading, and the sticks' clamp |
| `PadDevice`, `TouchDevice` | what the game's code asks: is this input held, pressed, let go, and how far |
| `InputQueue`, `InputListener` | the same as messages, for menus and Samus |
| `PcInput` | keys and gamepads as an `InputSource` |

## One step

`step_input` (0x001136C4) runs once per logic step, before the game's step (docs/main-loop.md):

1. the buttons and sticks (0x005234B4), then the touch panel (0x005231C8)
2. a record of all 30 inputs for the queue (0x00135D04)
3. the queue hands messages to its listeners (0x00135EFC)

**The original takes the newest sample only.** Pressed and let go come from comparing it with the last one, so a press shorter than a
step is lost. The first reading presses nothing (0x004270A8).

## Where each value comes from

| value | what it is | address |
|---|---|---|
| button bits | A 0, B 1, SELECT 2, START 3, right 4, left 5, up 6, down 7, R 8, L 9, X 10, Y 11, ZL 14, ZR 15; bit 13 is cleared | 0x005CD638, 0x004270A8 |
| SELECT | always counts as START. The flag that would keep them apart (0x0076CA1C) is only read, and starts at 0 | 0x0042B3B0, 0x00426E60 |
| the stick's clamp | a circle: up to 40 from the middle is 0, 145 and over is all the way, so 0 to 105 | 0x0042B0F4, 0x00426D80 |
| two other clamps | a cross, least 36, and a square in a circle. The game starts with the circle and I found nothing that changes it | 0x0042AFF0, 0x0042B1D8 |
| how far | the clamped position over 105, and 1 beyond it | 0x00426D04 |
| the game's own dead zone | 0.21, after the clamp. Some inputs are the sticks without it | 0x00523704, 0x005CD800, 0x005CD890 |
| "any button" | bits 0x1FFB | 0x005CD158, 0x005CD634 |
| the D-pad as an axis | right and up are 1, left and down -1 | 0x005CCCFC |
| the touch panel's drag | 0.2 of the newest move and 0.8 of the drag before | 0x005231C8, 0x005232A0 |

Inputs 0x1000 to 0x40000 have no button in this version. 0x80000 is the message a listener gets once when the game is paused.

Slips of the original's that are kept:

- "The second stick was let go" looks at the first stick (0x005CD15C).
- The D-pad's axis is let go only when both of its buttons are, in the same step (0x005CD15C).
- The second stick's up and down without the dead zone reads as 1 or 0, never how far: its number is negative there (0x005CCCFC).

## Messages

A listener names the inputs it wants. Each step it gets "pressed", "held" and "let go" for each, with the time and how far. A new listener is
deaf for one step, so the press that opened a menu isn't the menu's first (0x00122150). One that doesn't hear while the game is paused gets
0x80000 once. It holds at most 120 messages.

## The second stick

**It is the New 3DS's C-stick, not the Circle Pad Pro add-on.** At start-up the game asks which console it runs on (applet command 0x101 at
0x001006D0, which public documentation calls GetTargetPlatform) and keeps the answer (0x00108EBC). Only on a New 3DS does it
open the service that gives the second stick, ZL and ZR (0x005233C8), so on this path the add-on on an older 3DS isn't read.

What the game does with it:

| who | what | address |
|---|---|---|
| the lower screen's map | moves with it while the Circle Pad is still | 0x0049D7E4 |
| menus | take up and down as events of their own | 0x001381B0 |
| the free camera, which nothing seems to turn on (docs/discoveries.md) | turns with it | 0x002D4AFC |
| Samus | neither of her two button layouts uses it, or ZL and ZR | 0x00115674 |

Two menus also ask which console it is (0x004507F8, 0x00453754, 0x004AC898, 0x004AD858): what changes there is not checked.

**Ours always says New 3DS,** so a gamepad's right stick moves the map.

The control `map` is ours alone and the game doesn't hear of it: [map-view.md](map-view.md). Nor does it of the four for the lower screen's touches, but for two that reach her input part as inputs of the game's:
`switch_beam` as 0x1000, and `super_missile` as R ([one-view.md](one-view.md), "What a touch did").

## What a button does

Samus's input part (`CInputComponent`, `src/game/world/input_component.h`) listens for all inputs. In its step (0x2D911C) it makes *actions* of them by a layout
(`button_layout.h`), and tells whoever hears her actions: her movement, her gun and more have one listener each. The game makes two layouts, "DIGITAL" and "ANALOG", and
takes the second (0x115674), until a script asks for the other (`SetInputPreset` 0x253204, `SwitchInputPreset` 0x2539F4). On the cartridge only the two scripts of the developers' menus do. An input can be for more than one action.

| action | bit | "ANALOG" | "DIGITAL" |
|---|---|---|---|
| `Move`, `Look` | 0x1, 0x2 | the Circle Pad | the D-pad |
| `Fire` | 0x4 | Y | the same |
| `SwitchGunMode` | 0x10 | R | the same |
| `Jump` | 0x20 | B | the same |
| `Aim` | 0x40 | L | the same |
| `Melee` | 0x80 | X | the same |
| `ActivateAbility` | 0x100 | A | the same |
| `SelectAbilityLeftRight`, `SelectAbilityUpDown` | 0x200, 0x400 | the D-pad | the Circle Pad |
| `SwitchGun` | 0x800 | a button that isn't there (0x1000); ours has `switch_beam` for it | the same |
| `AimX`, `AimY` | 0x1000, 0x2000 | the Circle Pad without the dead zone | the D-pad |
| `LoosingInputs` | 0x4000 | the game was paused (0x80000) | the same |
| `Convert` | 0x8000 | SELECT, which is never held | the same |

**The stick** is kept from the messages of `Move` and `Look`. Its length is their root (0x2D97E8 to 0x2D9830): when it is over 0.7071068, both are divided by it and the length is exactly 1.
Otherwise all three stay as they are. So past about 71 percent of the way, counted between the clamp's 40 and 145, it is a run ([movement.md](movement.md), "Samus walks and runs"). An action that
is blocked reaches no listener, but the stick keeps its numbers.

**When she doesn't hear** (0x1451E8): for some seconds, while everything is ignored, or while the action at play has the tag "Ignore Input". Her movement is told when that begins and ends (its
table's +0x134 and +0x138). Single actions, and the stick to one side, can be ignored too, for some seconds or until told otherwise. Actor files and scripts ask for both by "IgnoreInput" and "IgnoreInputFor".

Left out: the scripts' functions that are called as an action begins or ends (0x2D8208), and five flags that `guicallbacks.OnInputIgnoredChanged` is told (+0xCB5 to +0xCB9, set by 0x181CDC); who asks for those is not checked.

## On the PC

`PcInput` follows SDL's events one at a time and makes one sample at each step (`take_events` in `run_game.cpp`).

- **The setup menu** ([config.md](config.md), "The setup menu") gets each event first and hands on what is the game's (`OverGame`). While it is open the game stands still, as under the whole map.
- **Before the window has the keyboard** gamepads are heard too. SDL drops what they send while no window of the program has it, and started from a terminal a window may come up without it, so that the gamepad would seem dead.
  `PcInput::hear_before_focus` allows it until a window gets the keyboard for the first time; from then on a gamepad that is used for something else does nothing here. Not checked with a real window.
- The keyboard always works. Of several gamepads, the one connected first plays. When it goes, its buttons are let go and the next one plays.
- **No press is lost,** which departs from the original: FIX (B) in `PcInput::step`. A button pressed and let go between two steps is held for one
  step. One let go and pressed again between two steps is let go for one step, then pressed. So a press may be seen a step late,
  and never more than 15 presses a second of one button. Presses of one button beyond that run together.
- That holds for buttons, triggers, the directions on keys, and touch. A tap keeps the place it was at. **Sticks give their newest position,** as in
  the original.
- A stick goes through the player's dead zone (`dead_zone`, `full_at`), then becomes the console's -154 to 154, and then goes through the
  game's own clamp and dead zone. 154 is past the clamp's 145, so all the way is all the way.
- Four keys make a stick pushed all the way. A diagonal goes no farther than one direction does.

### Two buttons together

What the player sees of it is in [config.md](config.md), "Two buttons together"; which controls wait is in `kControls` (`controls.cpp`). `PcInput::set_source` follows one button at a time:

- A press looks for a combination whose first button is down. If there is one, its control is held until this button is let go, and the button works nothing else.
- A button that is the first of some combination works only the controls that don't wait. Let go without a combination, it is pressed and let go for the others at once, which the game sees as one step.
- That tap is dropped when the button was down as the gamepad came, as the settings changed, as the map or a page of ours closed, or as the window lost the keyboard. SDL still tells then what is let go, and nothing of what is pressed.
- SDL also lets go of all buttons of a gamepad that is pulled out, before it says that it is gone. That is no tap either.
- Without a combination in the settings none of this does anything.

For a run without a window, `--press 60:a,90:b,120:touch=160x200` makes up a gamepad (SDL's virtual one, `made_up_input.cpp`) and presses its buttons at those
frames, each for one frame. The names are those of the settings.

Not there yet: nothing but `--press` calls `PcInput::touch`. That comes with the view that shows the lower screen. Keys arrive only once there is a
window.

## Where the code comes from

The gamepads' handling and the sticks' scaling are adapted from the A Link Between Worlds rebuild's `pad_input` (MIT), written anew there
from public documentation. The scaling, a dead zone and an outer limit on the stick's length with its direction kept, goes back to
[albw-native](https://github.com/spacestate1/albw-native)'s `native/platform/input.c`, which was MIT then (THIRD-PARTY.md). The configuration files of
that rebuild carry no license line, so nothing was taken from them.

## Tests

- `input_steps`: the original's devices, queue and listeners against ours, over drawn runs with both kinds of console, every position along the
  sticks' axes, all three clamps, pauses, listeners that come and go, and the prompt's answer (0x00113760).
- `input_part`: her input part in the original and ours, with the stick at the border of a run (0.7071 along each axis and the diagonals, one step to each side, and no number), then drawn
  messages, listeners and orders to ignore them. What her movement does when it is told is compared too.
- `pc_input`: made-up key events and SDL's made-up gamepad through `PcInput` and the game's own step, with no window, and the settings file.
- `controls_page`: the setup menu walked through with made-up keys and a made-up gamepad, in a hidden window without a screen: what it writes is read and used at once, what opens it, and what ends the program. How it looks isn't tested.

## Not checked

- What the original's devices hold before their first reading: its memory isn't cleared there, ours starts at 0 (docs/fixes.md).
- What 0x00136214 does to an animated camera when nothing was pressed. It is a hook, `nothing_was_pressed`.
- How a real gamepad feels, and the names of keys on other keyboards than a US one.
