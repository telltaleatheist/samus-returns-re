# The scene: two screens, five passes

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000. Names are ours. The code is in `src/game/graphics`:
`scene`, `scene_objects.h`, `item_drawer`, `item_pools`, `frame_drawing`, `frame_settings` and `quad_buffers`. The flat items are in docs/graphics.md, "The flat pass"; what draws the world's isn't ported.

## The passes

The scene (0x12AF00) has five passes. Each has a kind, which turns its objects into items and draws them, and shows one layer: a set of objects and a camera.

| pass | kind | screen | steps and draws | only what the camera sees | clears color | clears depth |
|---:|---|---|---|---|---|---|
| 0 | world | top | yes | yes | yes | yes |
| 1 | flat | touch | yes | no | yes | no |
| 2 | flat | top | yes | no | no | no |
| 3 | overlay | top | no | no | yes | yes |
| 4 | overlay | touch | no | no | yes | yes |

- **Drawn in this order:** the world, the flat things on the top screen, then the touch screen. Passes 3 and 4 aren't in that list. The loading screen (0x13DE88) draws them by itself.
- **The list's end is settled once.** The first draw of the program keeps the number of the last pass (0x70BFE8), and a list that changes later is still drawn that far.
- **A flat pass** asks every object for its item, in order. **The world** asks for those that the camera sees (0x5827F4, not ported: ours finds none), or for every one when the pass isn't limited to them.
- **The flat drawer draws nothing for fewer than two items**, not even its clear (0x58F2C4).
- **A step of less than 0.000001 s** steps nothing. It is compared as whole numbers, so a NaN without its sign counts as time.

## A frame

| when | original | what |
|---|---|---|
| begin | 0x13EFC8 | each pass's objects begin the frame; what was put off is freed |
| prepare | 0x12BAB0 | the scene's speed, 0 while paused; what nothing holds is let go; the passes step |
| draw | 0x12BA84 | the settings a frame starts with (0x13F084): three constant colors, the light on everything, the fog. Then the small pool's view test, and the passes |
| present | 0x12BB0C | what was told goes to the graphics chip. Its wait is the main loop's (main-loop.md) |

**The fog's range** starts as 0 to 0. The original divides the two for its table, so until a scene sets a range, the table's values are NaN. Ours keeps that; `set_fog_table` makes 0 of them, as the
original's does.

## The screens

Both screens are drawn through the same target (0x77757C), one after the other: `choose_screen` (0x549DA8) says which screen it is, and leaves the size there. The sizes are the original's:
400x240 on top, 320x240 on the touch screen. They stand in `DrawTarget`, `PassView` and, for the pictures ours draws in, `SettingsRenderer`. How the two are shown in a window isn't the scene's affair: the
game draws two pictures, and nothing here knows of a window.

## The pools

Two pools are made at the start, one of 10,000 and one of 256 things with a place, a sphere around it and an owner. The camera's view test goes through them: the small one's for each frame, the large
one's for each layer that says it needs it. What the things are wasn't identified.

## Left out

- The 3DS's own: the pictures in video memory (0x152CF4) with their half, quarter and eighth sizes, the first clear of both screens (0x153794), the right eye.
- For later stories: the light a scene starts with (0x12AAB4), the look (0x12B8B4), the quads and pictures of the effects, the list of what is drawn in the scene (+0x210, 0x12A2F8).
- What a frame calls that isn't ported is in `scene_steps.h`.

## Tests

`tests/graphics/test_scene.py` and `test_frame_drawing.py`. The scene is made on both sides and everything it leads to is compared. Passes and frames are compared by what they leave in memory and by the calls they
make, in order, with what is handed over: colors, depth, view, place, items.
