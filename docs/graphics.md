# Graphics: how the game draws, and what our renderer needs

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000. The code was read in a decompiler; the counts come
from command lists captured in the emulator (`tools/gpu_capture.py`, docs/emulator.md). Function names are ours. "Own code" leaves out the 3DS's SDK, the
C library, Lua and class registration, which are replaced or have their own stories (docs/startup.md, section 9).

## In short

- **To the title and file menus on screen: about 564 KB of own code** (538 KB without sound), with no 3D scene behind them. The top screen's 3D scene adds
  271 KB, 235 of it loading the scenario and 36 drawing it.
- **Graphics is a small part of that**: 85 KB for the menus, 29 KB more for the scene and its effects. The menus' own code and the game object are the bulk.
- **The menus need very little of a renderer**: one vertex program, one combiner setup, three blends and four texture formats.
- **Our renderer plugs in at two functions**: 0x5497F8, where the changed settings are written out of plain structs, and 0x54B044, which draws.
- **A Link Between Worlds' (ALBW) renderer lacks, for this game**: pixel lighting, fog, smaller texture sizes, copies of raw bytes, and this game's vertex programs.
  The menus need only the last of these, and only one program.

## One frame

The frame function 0x1099AC calls the draw, 0x112B80, once per logic step, in three parts:

| part | what it does |
|---|---|
| 0x12BAB0 | keeps `dt`, frees what was let go (0x13FE40), gets each pass ready (0x154E34) |
| 0x12BA84 | first settings (0x13F084), what the camera sees of a list the renderer keeps (0x156564; which list wasn't identified), then draws each pass (0x154D9C, 0x1740C4) |
| 0x12BB0C | shows the frame through the limiter (0x13FDC4; docs/timing.md) |

**The scene** (0x12AF00, at +0x214 of the renderer at `*0x76F360`) holds five passes with room for 2048, 2048, 256, 128 and 64 objects. A pass has a camera, a
list of objects and a kind that draws it:

- **The 3D kind** (0x582C3C, 0x590608): drops objects the camera can't see (0x5827F4), sorts the rest into lights (as it seems: they go to 0x54C2F0) and things to draw (0x58F8CC), draws them
  (0x58F59C), then the post effects (0x58FEF8, 0x590140).
- **The flat kind** (0x582A6C, 0x58F2C4): draws its objects in order, for the menus and the HUD.

**An object becomes items** (0x5893F8). An item has a kind, a sort key, and a mark for solid or see-through:

| object | item | drawn by |
|---|---|---|
| 0x2 | a model's mesh, one item each | 0x58B4EC, 0x58A9F8 |
| 0x20 | 0x400: a set of an effect's particles ([effects.md](effects.md), "Corners"); 0x2000: a material over models that are there ([effects.md](effects.md), "A material over other models") | 0x58DB8C; 0x58DA7C |
| 0x80 | a picture over a whole screen: the fades (0x13D634 makes it) | 0x58BFA0 |
| 0x100 | a sprite of the menus (0x586EF8 makes it) | 0x58B3E0 |
| 0x200 | a text (0x585670 makes it) | 0x58B7D0 |
| 0x800 | many small pictures out of one texture: the shots ([shots.md](shots.md), "The picture of a shot") | 0x58D740, 0x58D940 |
| 0x1000 | not identified | 0x58D990 |

Solid meshes are sorted by a key (0x58C9F4, 0x58C440) so the same material and mesh come together: 0x58B4EC sets a material or a mesh only when it changes.
Which object belongs to which file is still to be read.

**A material** is set by 0x58B8DC: its vertex program (0x1750BC), textures, render state, colors for lighting and combiner, and the program's switches and numbers.
The first time, it writes its textures and its render state as graphics commands and keeps them (0x54BACC, 0x54BB9C); later draws copy them. **The game makes these
from its own plain settings**, so ours never has to read commands back.

**A draw** goes through 0x5899DC: it writes the settings that changed (0x5497F8), then draws (0x54B044). With 3D on (0x152C54) it draws twice, once per eye. When the next mesh
is the same as the last, 0x58B4EC changes only the matrix and draws again, without 0x5497F8.

**The screens.** The top picture is drawn into one buffer per eye, 400x240, and the post effects use smaller pictures: 3 full size, 2 half, 5 quarter and 3
eighth. The chip's copy engine makes the smaller sizes. Then both eyes are copied out, and the bottom screen is drawn into the first eye's buffer and copied out.

**Stereoscopic 3D is left out of ours**: 0x152C54 answers no. In the captures both eyes get the same number of scene draws, so ours makes about half of them.

**In the original it always answers yes** (0x70B094+0x0C: the only store found is of a 1, at 0x153248, as the graphics start; it read as 1 at the title in the emulator).
So one thing of 3D's stays in ours: **every frame begins with the top picture cleared** to black, color and depth (0x13F0A0 to 0x13F100, once per eye). A pass's own clear on the top screen
then only keeps its color for the next frame's, and only while the byte after that one is set (0x211A68; it was 0 at the title, and seems to be the slider's: not checked). Ours clears there as well (0x1536E4 to 0x153714). Without the first clear, a top screen with no world to draw kept the
last frame, and what is added to it, like the flare of the title's logo, grew brighter with every frame (MSR-94).

## Where our renderer plugs in

Decision #1084: the game's code tells the renderer what it draws, in its own terms.

- **Settings are plain values until 0x5497F8.** The setters (0x1707C8 to 0x171FFF, 0x549B20 to 0x54AB18) only store a value and mark its group as changed. The groups are at
  0x70B094 (what changed), 0x777628 (render state), 0x79FA68 (combiner) and 0x79FB7C (lighting tables).
- **So tell the renderer there**: at 0x5497F8 hand it the changed groups as values, and at 0x54B044 the draw. That is two places instead of the 46 functions
  known to write commands.
- **A vertex program's numbers have ids**, looked up when the program is chosen (0x1750BC, 0x1BDCCC): matrices (0x19395C), rows (0x1B4D24, 0x1B4DB8), switches
  (0x1B4CF0). Each handle names a place in the program, and ours tells numbers by that place.
- **Fills and copies** go through the same request queue as command lists (0x1AE170) and are told on their own.
- **One way around it**: for a picture over the screen, when 0x549D98 answers 2, 0x58BFA0 calls the parts of 0x5497F8 and the draw's inner function (0x54AF38) itself. Ours does the same.
- **0x54B044 with 1 repeats the last draw's commands.** Told as the same draw with the settings as they are now.

**Settings written only in part.** Commands can change some bytes of a register and leave the rest. In the captures that happens to 25 registers, among them: which texture units
are on (0x080), fog with the combiner's buffer (0x0E0), blending (0x100), the alpha test (0x104), and what is read and written of color and depth (0x112 to 0x115). When a material's
kept render state is used, the depth range (0x5C6A80), the depth and color masks (0x5C6EAC) and the blend rule are written after it. Told from the structs at 0x5497F8 each group is
whole, so the renderer has no halves to put together. The tests that compare with the original's commands must apply the byte masks.

## The settings

`src/game/graphics/` has the original's groups and setters. Each setter compares, keeps, and marks its group as changed, as the original's does.

| file | what | the original's data |
|---|---|---|
| `draw_state` | blending, alpha test, stencil, depth, culling, depth range, viewports, the screen | 0x70B094, 0x777628, 0x7776A8, 0x77757C |
| `texture_units` | the three textures and how each is read | 0x7646E0, 0x7AD480, 0x7ADC8C, 0x7ADCE0 |
| `texture_pool` | the records of loaded textures ([resources.md](resources.md), "Textures") | 0x7646E8, 0x7AD48C |
| `color_mixing` | the six combiner stages, their buffer and constant colors | 0x79FA68 |
| `fog` | the fog's color, range and table | 0x7A07B8, 0x764698, 0x7ACDB8 |
| `vertex_numbers` | a vertex program's rows, loops and switches | 0x764694 |
| `shader_file`, `shader_list` | the shader files, and the game's shaders by name | `*0x76F334` |
| `pixel_settings` | what a shader file says of pixels | 0x7AD1F0, 0x764564 |
| `drawer.h` | the drawing object: camera, view, program, what a frame starts with, and the switches beside it | `*0x76F348`, 0x70AE50 |
| `program_choice` | choosing a shader for a draw, and the numbers it starts with | 0x764694 |
| `vertex_format` | vertices and indices in memory, and what each input of a program reads | 0x764730, 0x7645C8 |
| `flat_pass` | the steps of a flat pass ("The flat pass" below) | |
| `flat_items` | a picture over the screen, a sprite and a run of text, drawn ("Pictures and text" below) | |
| `screen_picture` | a picture over the screen: made from a texture, placed, colored, and its vertices filled | |
| `draw` | what changed goes to the renderer (0x5497F8), then the draw (0x54B044) | 0x7645C8, 0x764730 |

**What the program starts with** counts, as a material can be drawn before the first frame's end tells everything anew (0x54A10C): textures 1 and 2 are of kind 1, flat, when they are on, the ways to go on and the filters are
unset (-1), so that the first one asked for is always told (0x5FA448), and every texture's sizes have a bias of -0.8 (0x7646E4; "Textures" in [renderer.md](renderer.md)).

**Samus's textures lie in two packs.** Her suit's model and its own are in `power.pkg`, `varia.pkg` or `gravity.pkg`; the arm cannon's and the one her suit reflects are in `common.pkg`, which the game loads along with those three (0x143EB8).
Without it a checkered stand-in shows there. With both loaded, and none of the code of Samus's own run, her model is drawn in the right colors (seen 2026-12-25). Whether that code changes them in play, as when she is hurt: not looked at.

**What the renderer is told** is `src/platform/gfx/draw_settings.h`: one struct of plain values that holds everything told so far, with a bit for each part that changed since the
last draw. No command is made or read in the program.

**Beside ALBW's `draw_record`:** the structs were written for this game's groups, and no text was copied, but not blind: `draw_record.h` had been read in full for the check below, shortly
before. What is alike: settings hold until told again; a target's own write switches are apart from the depth test's; the name `by_w`; a fog step as a value and the way to the next.
What differs: one struct of everything with changed bits, where ALBW has a list of small settings; the chip's numbers, where ALBW has enums; texels by pointer, where ALBW has the 3DS's
addresses. It includes none of ALBW's headers.

- **A material's kept state** is a copy of the struct, where the original keeps the finished commands (0x54A220 and 0x54AD28 make them).
- **Left out, because nothing turns it on:** logic operations and shadow maps in the state (+0x10 and +0x18 of 0x777628), and cube faces. I looked at every place in the code that names
  these structs' addresses.
- **Not told, because it only helps the 3DS:** whether the target is read (0x5C6CA0). A blend that takes the smaller or larger value with the factors one and zero is counted there as
  not reading the target. What a console draws then: not checked.
- **A draw repeated with the same vertex format and index buffer** uses the count from the first time, even if the buffer's count has changed (0x54AF38). Kept as it is.

**The tests** (`tests/graphics/`) compare every setter's memory with the original's. `commands.py` reads the commands the original writes, byte masks applied, and makes the
same registers from what ours told; a register that only one side has fails the test.

**Not ported yet:**

- a setter that takes a whole material: 0x170840.

## The flat pass

`FlatItemDrawer::draw` (0x58F2C4), for fewer than two items nothing at all (the camera counts as one: docs/scene.md). In order:

1. **The screen** (0x549DA8) and the camera (0x58A758). The camera's matrices aren't ported: none of the three kinds of item reads them.
2. **What the pass clears**: the color as four bytes, the depth (0x589AF4). A color above 1 isn't cut off: it goes over into the byte beside it. Ours does the same.
3. **The view** (0x58D224): the part of the screen drawn in, the fog, and the settings that everything starts with (0x155A08, off).
4. **The clear** (0x1536BC). The 3DS fills its memory (0x17A320). It makes a whole number of the depth first, so whatever is below 1 becomes 0; so does ours. A stencil to clear isn't told: the drawing object starts with 0 (0x13F254); who else sets it: not checked.
5. **The items** (0x58A2D0, 0x5893F8, 0x58CE2C), in the order they came: the program `shader_hud` and its settings once, before the first (0x155A08, on), then each by its kind. Ours takes
   the three kinds above; an item of another kind is left out.
6. **The sign that HOME isn't allowed** (0x58C820), on the touch screen: faded in for 84 ms, held for 1,000, faded out for 333, by the clock and not by steps. At its strongest it has a quarter
   of its alpha. The main loop asks for it (0x113BC4, 0x13E628), and 0x155D84 makes the picture from `system_ui_disabled`.
7. **The end** (0x58CFD0), and when the drawer says so everything is told again from the next draw on (0x58CDB0, 0x54A10C).

**Not ported:** 3D, the 3DS's copies between its pictures, and a number at +0x8AF4 that is changed around a pass on the
top screen (0x58C608); what it is for: not checked.

### The start

`drawing_start` makes what drawing needs when the game starts (0x13E8CC, from 0x113A48), in the original's order: the sprites' buffers, the list of shaders with `shader_hud` in it,
the renderer's maker for the resources, the first part of the screen to draw in, the two pools of items, the settings everything starts with, and the sign's picture (0x155D84).
Then the shaders of the materials are read (0x1129E8). `end_drawer` gives back what ours made (0x13E660, 0x156000).

**Left out of 0x13E8CC:**

- the 3DS's own screens and memory (0x155934, 0x153154), and the thread that draws the loading screen (0x15660C);
- the pictures the effects draw in (0x152CF4), with the two at +0x8AF8 and +0x8AFC that show one of them. Ours has its own: "The finished picture";
- a list of indices at +0x8FF8, two triangles for each four corners (0 1 2, 0 2 3): the small pictures' (0x1B9708), and `billboards.cpp` has it;
- the texture `debug` at +0x900C: who reads it: not checked.

`start_drawer_0013E8CC` and `make_home_sign_00155D84` (`tests/graphics/test_drawing_start.py`) compare the calls, their order and what they are given.

`flat_pass_0058F2C4` (`tests/graphics/test_flat_pass.py`) runs the whole pass on both sides and compares every setting, the clear and the items in order; `draw_home_sign_0058C820` does the same for the sign at every millisecond of its fades.

## The world's pass

`camera` has what is seen (1), `world_drawer` the frame around the pass, `world_entries` the items and their order (3 to 7), `mesh_drawing` the camera (2) and a model's item with its material and meshes (in 7). For models and lights only: what isn't ported stands after the list. A thing of the world gives an item (docs/scene.md); a model's is the holder of its object.

1. **What is seen** (0x5827F4; docs/scene.md, "The camera"): each thing has a sphere, kept in whole numbers too. It is held against the six planes of the space the camera sees, beginning with the plane that hid it last time.
   Things marked for it are always taken.
2. **The camera** goes to the drawer when it changes (0x58A758): the view and the projection. What else that function does is for the two eyes. The projection goes through the 3DS's library even without 3D: it takes the six sides out of the matrix, makes it anew from them
   and turns it for a screen that lies on its side (0x21B650, 0x21B438, 0x21F03C). The differences in rounding are part of the result, so ours does the same steps.
   With +0xCEBD on, the camera stands at x and y 0 and every mesh is shifted the other way; who sets that: not checked.
3. **The items are parted by kind** (0x58F8CC): things to draw, lights, and the materials over models that write depth (0x2000, the material's +0xBB), which have a list of their own.
4. **The clear, then that list, then the lights** (0x58F59C, 0x589BA8, 0x58D354). The list is drawn without colors, so only its depth is left. It stays among the items, and comes up once more with the solid ones, where nothing of it is nearer than what is there ([effects.md](effects.md), "A material over other models"). The lights: the first ones in the list with a strength above 0, at most 7, and at most as many as the drawer allows (+0x8BBC; who sets it: not checked). Those of the vertex kind have a list of their own, for 6.
5. **One item for each node that shows** (0x5893F8), by its material: solid or see-through. All the small pictures of one kind (0x800) are one item together, when at least one was given.
6. **Order** (0x58C9F4, 0x58CBA8, 0x5DF898): a key of 32 bits. For solid ones it is the shader's number and the material's, so that few settings change; for see-through ones a number each material has, then the distance, the farthest first.
   The distance is coarse: 1,000 and a hundredth of the real one, in tens: things less than about 1,000 apart often have the same key.
   The sort (0x58C440) isn't stable, so the order of equal keys is part of the behavior: runs of up to 5 are sorted by swapping neighbors (the 5 is at 0x70AE50+0x48), longer ones are parted around the key in their middle.
7. **Solid, then see-through** (0x58934C, 0x58A694). For each item (0x58D8A4): the fog on, the material's settings if it isn't the one before's (0x58B8DC), then the mesh (0x58A9F8): the object's matrix, and for
   each part the joints' rows, the corners and the draw.
   Small pictures (0x58D740) are drawn the same way at no place of their own, as their corners are in the world already. An item can ask for **two draws** (0x58D940, 0x58BDC0): first over what is behind, in the last of the
   material's three colors, then as its material says. For the order they all count as being at the world's middle, so among themselves only the sort decides.
8. **What stands in many places** (docs/scene.md, "The pools") comes before the others of its kind, solid (0x58934C) or see-through (0x58A694), and only when there is at least one other. The first 300 seen are looked at, those of a model
   together (0x58AC30): for each of its nodes, whether that shows or not, one entry for each place, 299 of a kind at most. The settings and the mesh are told once (0x58B4EC); for each further place only the
   matrix is, and the last part of the mesh is drawn again. It is drawn twice, once for each eye, also without 3D, so what is see-through covers more from its second place on. Ours does the same. Which place is the first changes as she goes: it is the first in the pool's list that is seen, and there the last one
   takes the place of one that is turned off ([scene.md](scene.md), "The pools"). Example: one of the green beams in the first level's sky is dimmer in some steps than in others, by up to 56 of 255, as she comes from the ship into the next room.

**Around it** (0x590608, 0x58F700): nothing at all without an item. The fog's color, start and end go to the drawer. With fog the screen is cleared to black first and then to the fog's color; without it, to the pass's. The pass's own view isn't used: the world always has 400 by 240.

**What isn't ported of it:**

- **The picture between.** The original draws the world into a picture of its own, puts its effects on that and then puts it on the screen (0x590898). Ours draws straight to the screen and puts the effects on what is there: "The finished picture".
- **Other kinds of item:** 0x1000 is dropped by ours where the original takes it (0x5893F8), and so are the things of the small pool (0x589F44, 0x58A4BC).
- **A dark blue background** in place of any other when the drawer's +0xCEB6 is set. Who sets it: not checked.

### The finished picture

At the end of the world's pass the original adds a small, soft copy of the picture to itself, so that bright things glow (0x58FEF8; ours: `picture_effects.cpp`). Without it the title is a third darker, and its planet a dull green.

1. The picture is copied into a texture of 256 by 512, and that three times into one half as large (0x58FD90), down to 32 by 64. Each point is the average of four.
2. The shader `pp_mixer` draws the picture once more over the whole view, with the smallest copy added, magnified smoothly. That one is multiplied by a color and counts twice. The color is the look's `PP_BLOOM_COLOR_FACTOR` times
   2.25 (3, 1.5 and a half, 0x765F74), and 0.2 of each until a look says otherwise. The sum is multiplied by `PP_COLOR_CORR_FACTOR`, which is white: nothing found sets it.
   Each part of a color is cut to a byte's lowest eight bits, not to the largest: a look with more than 0.444 would begin again at dark. Ours does the same.

A blur between the two (`pp_blurer`) is there and never runs: the switch for it (0x765F54) is off in the file, and nothing found writes it.

**What glows:** all that the world's pass draws, models, effects and creatures alike. HUD, menus, texts, the game's messages and the fades come in later passes, over it, and don't.

**On and off.** The renderer keeps a number (+0x234, 0x12B8B4): 0 no effect, 1 bloom, 2 that of the Phase Drift. The world's drawer hears of it by the names `PP_ENABLED` and `PP_TYPE` (0x590788). It is 1 from the start (0x113B0C). While
Samus dies it is 0, from where only she is left to be seen, and afterwards what it was before (0x250214, 0x24F284). Scripts have `Game.SetPostprocessEnabled` and `Game.GetPostprocessEnabled`.

**Ours:**

- The renderer makes the copies (`copy_picture`, [renderer.md](renderer.md)) and the draw goes straight to the screen, as it reads only copies. The shader has long been there.
- The copies have room for the wide view too: 426 of 512 points.
- Where the picture ends in them they are black, so the glow is a little weaker at the upper and the right edge. The original's textures keep there what was in that memory before.
- The player can turn it off: `[video] bloom` ([config.md](config.md)).

**Checked:** each setting, number and draw against 0x58FEF8, in order (`draw_bloom`); which effect is on against 0x590788 and 0x12B8B4; the copies and the sum on the graphics card against values worked out (`settings_renderer`, within 1 of 255); the
title beside the emulator's by eye: the same colors. The emulator shows the small copy in blocks of 8 by 8 there, though the game asks for it smoothly. What a console shows is not checked.

#### While time is slowed

In the Phase Drift the world is violet and darker toward its edges, and a second picture of it, a little larger, shows through (0x590140; ours: `draw_phase_drift`). It is drawn after the bloom, so the glow is in it.

- The shader `pp_maskedmixer` mixes the picture with itself: as it is, and made larger by 3 in 100 about its middle. A mask, a small picture of the game's own that is loaded with the drawer (0x13E8CC), says how much of each is seen where.
- The mask turns by half a radian a second of the game's clock. The violet swings between 20 and 30 in 100, at 5 in 100 a second. Both go on from where the last drift ended.
- It begins and ends at once, with the part that slows time (0x403E14, 0x403DB4). While the menu is open it is off (0x271724).
- Its switch for smaller, blurred copies is the bloom's (0x765F54): off, so it has none.
- The player's switch for the bloom (`[video] bloom`) doesn't turn it off.

In the wide view the mask and the larger picture have their middle in that view's, so that nothing lies askew. With 3D on, the original does all this once for each eye, and mask and violet go twice as fast; ours has no 3D.

**Checked:** each setting, number and draw against 0x590140, in order, with how far mask and violet have gone (`draw_phase_drift`); the shader's three moved pictures on the graphics card (`settings_renderer`); when it is chosen against the original
(`phase_drift`). Looked at in play in Area 6, before, in and after a drift, in the 3DS's view and the wide one. Beside the emulator's pictures of the same place the look is the same, from its begin through its end; the flash at its end came at most a picture apart, and which step each one shows isn't known. Not checked: a console beside it. Not tried: Vulkan and Direct3D 12. The fourth constant color, which no stage reads, is a default in the original and black in ours.

**Cost:** 0.3 to 0.8 ms a frame on an M1 Ultra (Metal), of which 0.2 ms to hand the work over. That is with the screens at the console's size; finer ones cost more ([renderer.md](renderer.md), "How sharp").

**A material's settings** (0x58B8DC), in this order: the shader, its textures (0x5DFCA8), depth, blending and the like (0x5DFBC0), the light's strength, the light's five colors if a mixing stage takes the
light, the constant colors if one takes them, whether light falls on it, and how its textures move. The original keeps the commands of the textures and of the state with the material.

- **They are kept from the first draw on.** A picture or a blend that a material gets later isn't seen. Ours keeps the settings in place of the commands. Depth is the exception: it is set each time.
- **Depth "less or equal" becomes "less"** for a material that isn't blended (0x170B4C).
- **The light's five colors are told only when the program changes**, so a second material with the same program is lit in the colors of the one before it. Ours does the same.
- **Lights at the corners** are off for the meshes of a material whose +0xBE is 0, when the program counts such lights (0x58A35C). It isn't in the file: a material is made with 1 (0x57A890), and only Samus's model part changes it (0x586150).
- **An object without a chosen node** draws all its nodes, the last one first (0x58D8A4).

**What the player's models use** (counted over all of them): 41 shaders in 5,773 materials. 462 materials are drawn without light. 130 models have a single mesh and only the shader `mp_texmtl00` without light, the
simplest there are. The shaders share 21 vertex programs. Ours has all of them, for all 5,773 materials: which ones, and what was compared, is in [renderer.md](renderer.md), "The game's vertex programs".
The first picture of a model was drawn with the one of `mp_texmtl00` (MSR-81, 2026-12-24).

**At rest a bent mesh lies about its own shift,** not where its first joint is: its joints' matrices say how far they have moved, and that is not at all. An animation moves the joints from there ([models.md](models.md), "Animations at play"). The
Hornoad's walk keeps its feet by the ground, 70 below the point it stands at, and lifts them in a hop (MSR-91).

### The picture's colors

A mixing stage can take one of six constant colors by number (word 4 of a stage). 0 to 2 are the material's own three. 3 to 5 are the drawer's, told at the start of each frame (0x13F084):

| number | kept at | who sets it |
|---|---|---|
| 3 | +0x8B88, as bytes at +0xCF19 | 0x13FAC8, from the surroundings ("The surroundings" below) |
| 4 | +0x8B60, as bytes at +0xCF11 | 0x198D28 with 0: a fade in to 1, 0, 0, 1 (0x1435D8), the fade behind the menus only its alpha (0x12BBCC), and 0x24FD90 |
| 5 | +0x8B74, as bytes at +0xCF15 | 0x198D28 with 1, from the surroundings, and its strength through 0x155508 |

- 4 and 5 are a strength and a color, each number held to 0 to 1; the bytes are color × strength × 255 (0x1D5994, 0x19A628). 0x175484 sets both to strength 1 and 0, 0, 0, 1, and so does the drawer's constructor (0x13F254).
- **Number 4 has to have its red at 1**, or some surfaces are black: `mp_omegamtl00` (29 materials, the bodies of the Zeta, Gamma and Omega among them) multiplies by that red. The first fade in sets it. Until MSR-96 ours dropped the call.
- Of number 4 the shaders take only the red and the alpha. 5,022 of the 5,773 materials, in 3,379 of the 4,085 models, take it. 3,932 take number 3, in 2,755 models. None takes number 5.

### The surroundings

`surroundings.h`. Each level has a file of named presets (`.bmsev`; 232 in 19 levels). The one in use sets eleven things, and a new one takes over bit by bit: each thing goes from what the picture has now to what the preset
has, in a straight line and at its own speed (0x1D092C sets off, 0x120C4C goes on, once a frame from 0x110718). They are in the object at `*0x76F28C`, from +0x08.

| | what | where it goes | what it does |
|---:|---|---|---|
| 0 | fog's color | the world's pass (its drawer +0x9C) | the fog, and what the screen is cleared to |
| 1 | fog's reach | the same, +0xC4 | the fog's end times this, held to 0.1 to 10 |
| 2 | overall light | the drawer, +0x8C58 | falls on everything alike |
| 3 | depth color, with a fourth number | the drawer, +0x8B88 | constant color 3. The fourth stands last in two of the vertex program's rows, and isn't mixed: it is there at once |
| 4, 5 | a color of the picture and its strength | the drawer, +0x8B74 | constant color 5, which no shader takes |
| 6, 7 | three colors and a range | the light that follows Samus | black with range 0 in all 232 presets |
| 8, 9 | sky and ground | the drawer, +0x8B98 and +0x8BA4 | light at the corners (0x19A2A4; [renderer.md](renderer.md)) |
| 10 | bloom's color | +0x15C, then `PP_BLOOM_COLOR_FACTOR` | what glows: "The finished picture" |

- **A speed** is a part of the way in a second: 0.5 takes two seconds. Below a thousandth it is there at once (0x1C8900). From 0.99 on it has arrived (0x14B698).
- **The fog's reach is uneven:** it grows at 8 times its speed, and shrinks or stays at a third of it.
- **The first preset** (the name in use is the empty one) is there at once, and so is any when the caller says so.
- A preset can have other speeds for whoever comes from a certain preset. No file of the game's has any.
- **At the start** (0x11066C) the fog goes from 600 to 5,000, and the depth color is 1, 1, 1 with -150. Whether there is fog at all, the level's loading says (0x1644F4, `turn_world_fog`): only when it has presets.

**The surroundings' file** (`surroundings_file.h`, from 0x1872EC) has 8 bytes that nothing looks at (`MSEV` and a version), how many presets there are, and the presets one after the other. Numbers have 4 bytes, and a text ends with a 0. A preset is
its name and then seven blocks in this order, each with the numbers below, a count, and that many rows: the name of the preset one comes from, and one speed or two.

| block | numbers | speeds in a row |
|---|---|---:|
| fog | speed, color (4), the reach's speed, reach | 2 |
| overall light | speed, color (4) | 1 |
| depth color | speed, color (3), the fourth number | 1 |
| picture's color | speed, color (4), the strength's speed, strength | 2 |
| player's light | speed, three colors (4 each), the range's speed, range (2) | 2 |
| corners | sky's speed and color (3), ground's speed and color (3) | 2 |
| bloom | speed, color (3) | 1 |

All 232 presets have a count of 0 in every block. The original keeps the rows a list had when the count is 0 or less; the game always reads into a new list (0x14B4CC), so it doesn't show.

**Compared with the original:** the values' step and applying a preset, with and without a light that follows Samus (`test_surroundings.py`); the fog's way to the world's pass and back, through the original's own pass, kind and drawer (`test_world_fog.py`); and the file's reader, on made-up files and on the
cartridge's 19 (`surroundings_files.py`).

**Who picks a preset:** the sub-area the player is in (0x15E3BC, by name through 0x164658), the script function `SetCurrentEnvironmentPreset` (0x2424AC), the actions of a cutscene's actors ([cutscenes.md](cutscenes.md)), and the code of file 738, a boss (0x39DF48, 0x39E378, 0x39F1E4).

What picks a preset for the boss of file 738, Ridley: `ridley_storm.cpp`.

## The lights

`lights.h` holds three things apart, as the original does: what the scene gives (`GivenLight`, 0x79EED4 +0x9D0), what the material and its program give (`g_material_light`, 0x79FB7C), and the two mixed, as the
renderer is told them. How they fall on a pixel is in [renderer.md](renderer.md), "Lights".

1. **Which ones** (0x58D354): "The world's pass", step 4. Light at the corners is chosen into a list of its own, for the vertex program.
2. **Each one** (0x58AE38): its kind (from one direction, a spot, a point), its place with the pass's shift, the two distances and a spot's two angles in order, whichever way round they were given. The part that would lie on everything is always black.
3. **Where they are** (0x54C2F0) is worked out for the eye as soon as they are chosen, together with whether a highlight is weakened.
4. **A program** (0x19391C) sets which tables are on, what each is looked up by, and the tables' 256 values. **A material** (0x58B8DC) sets five colors: for what lies on everything, for the light itself, two for the highlights, and one of its own.
5. **Colors** (0x54CF6C) are light × material / 255, cut to whole numbers, and only worked out when either changed.

**Kept as they are:**

- A material's own color is added to what lies on everything in 8 bits: a sum above 255 starts again from 0.
- Whether a highlight is weakened is told with the lights' places (0x54C2F0), so in the whole pass it is as the last program before the pass left it.
- With no light found, the number of lights stays what it was (0x58D354).
- The falloff's table is only told when a spot or a point is among the lights at the moment it changed (0x54CAE4).
- A spot's table is made from the cosines of its half angles as if they were angles (0x58AE38, 0x54BEC4). No light file has a spot.

**Which tables the chip has at hand** is a program's setup number (0x1E5810). libctru lists them (`gpu/enums.h`): setups 0, 2 and 4 are without Fresnel's table, 0, 1 and 5 without the second highlight's, 1 without the first's.
27 of the programs in the player's shader files ask for Fresnel's in the alpha with setup 0, so nothing is looked up. Ours tells the renderer such a table is off; the alpha is then 1. That a console gives 1 there: not checked.

**The numbers** the original sends are in the chip's own small formats. Ours cuts them off in the same places and hands them on as floats. A distance too large for them comes out wrong in the same way.

**At the corners** (0x19A2A4) the vertex program gets two rows for each light: its color, times its own strength for corners (4 unless something sets it), its other strength and the one it was chosen with, with the nearer distance last; and its place,
with the farther one last. Then the sky's and the ground's color. The program's loop runs once more than its count, so without any light it is sent to the second light, whose rows are black.

**A light in the world** (`light_in_pass`) is a thing in a pass, like a model, whose item the drawer sorts out (0x58F8CC) before it chooses. Its sphere is as large as it reaches, for a spot or a point that reaches farther than 1.5, and
10,000,000 for any other, so those are always seen. Its strength can go up and down between two ends, with a rest at one of them (0x585974). When it is switched on or off its layer takes it in or out whatever its "shown" says, unlike a model (0x173844).

**The light the world begins with** (0x12AAB4) is white, from one direction, and falls on every model in the world's pass. It is made switched off. 0x1B7478 switches it, and is called from four places:

- the script function `EnableDefaultLight` (0x233B94). No file on the cartridge has "DefaultLight" in it;
- the start of a cutscene (0x1BA3F4), by a byte that its file gives, but the reader puts 0 there right after reading it (0x17646C): so it is switched off, and put back at the end (0x13FFB4);
- the start of a level (0x1644F4), which switches it off, as the light that follows Samus takes over.

So as far as was found, the game never has it on. `own_light_test.cpp` draws two models with it off and on.

**Other ways of drawing:** no light at all is chosen while the drawer's byte at +0x89E4 isn't 0 (0x58D39C). It is the way of drawing, one of eight, which 0x589BA8 sets. Only two places call that: the drawer's reset, with 0 (0x58CDB0), and the world's pass
with 6 (0x58F59C), for the materials over models that write depth: those are drawn first, into the depth alone. It is 0 again before the lights are chosen. These two are ported (`draw_depth_alone`). What the others are for: nothing calls them.

**A room's lights** come from its files: [scenery.md](scenery.md), "The lights".

**The light that follows Samus** (`player_light.h`; 0x120964, before the surroundings' other values) shines from a point, 100 above her and 250 before her. It is made in the first step with a player, and stays to the game's end.

- **Its way:** in each step it goes 7 times the step's length of the way to her. If its last step was more than a second ago, it is there at once.
- **What it looks like** is up to the place: the light's color, one for each of the two highlights, and the two distances it falls off between (0x1355BC, 0x1357C4). A new preset lets them go over from what the light has now (0x1A9B68, 0x1A9E1C);
  without a light yet they are there at once.
- **It shines nowhere.** All 232 presets of the 19 files give it black and the distances 0 and 0. Only a level without any preset would have it warm yellow (0.4, 0.35, 0.1), from 200 to 700 (0x1644F4), and each of the 19 has some. Nothing else in the code
  that was found gives it a color.
- **It still counts** as a light on pixels, always seen as it has no end, and takes one of the 7 places. The levels' own all fall on corners ([scenery.md](scenery.md), "The lights"), so it takes none away from them.
- **Where it stands shows all the same,** on one kind of surface. `mp_standardrefmtl00` takes the strength of what is mirrored in it from Fresnel's table by N·H (the first color's alpha), and H lies between the way to the light and the way to the eye.
  A light's color isn't in that. Nine models have it: the crystals of Areas 3, 4 and 5 (`crystal0401`, `0404`, `0405`, `0406`, `0411`, `crystalpath01`), `rockdamage01`, `rockdamage01x5` and the Space Jump lying there. All other surfaces with that table look
  it up by the eye alone.
- **One hardly sees it** (pictures of ours, the same step with and without the light): in a cave of Area 5 up to 11,555 of the 3DS's 96,000 pixels change, all over the green crystals, by 52 of 255 at most; at the start of Area 3 168 pixels
  by 11 at most; at two places of Area 4 none. As Samus goes by, the shine on the crystals shifts a little.

Compared with the original (`test_player_light.py`, `test_surroundings.py`): its making, its way, the start of a level, and colors and distances on their way.

## Pictures and text

`flat_items` has the three functions that a flat pass draws with: 0x58BFA0 for a picture over the screen, 0x58B3E0 for a sprite, 0x58B7D0 for a run of text. The last two take the same steps, and "text" below means both. Each takes the drawing object and one item. An item brings its texture, one color, two
sets of vertices with a number that says which is used, its indices, and its place.

- **The look** is one number for the blending and the filter together. An item with the last one's number sets neither. All kinds of item share the memory of the last one.
- **The place** is worked out once and kept until the item says otherwise. A picture has a whole matrix, a text a place and a scale (the turn it gives 0x1E49E4 is always 0). Then y is stretched by the view's width / height
  and the move along y is turned around (0x549F9C). A width / height of 0, less than 0 or no number counts as 1.6666666.
- **The second constant color** goes back to (255, 0, 0, 0) after a picture that changed it; 0x155A08 sets it so before the first. One whose +0x130 is 1 is drawn with 0 in its place. What the game's program does with it: not read.
- **A text's color** is told only when the program has a stage that takes one. A picture's always is.
- **On the touch screen** (0x549D98 answers 2) a picture takes a way of its own: the first tells everything; one with another look tells the state and the textures; the rest only the first texture and the colors. A text
  goes the ordinary way.
- **Pictures for one eye:** a picture can be for the left eye, the right one or both (+0x128), and says whether that counts (+0x13B). With 3D on and the slider above 0.1 the original draws the ones for one eye, and
  without it the ones for both. Ours has no 3D, so it draws the ones for both. On the touch screen it doesn't count.

**A run of text** is made in `text_item` (0x585670, 0x556804), and gets its corners at the next step after something changed (0x58544C):

- Four corners a glyph, cut from the font's texture, along one line. Lines are the label's: it has one of these for each.
- A pixel is 2 / the screen's width, down as well as across (0x57EEF4); the label's scale makes up for the rest.
- Everything lies half a point of the upper screen to the left and up. In a line's own start the two halves are the wrong way around (0x55561C).
- **Room only grows** (0x5561EC). A shorter text keeps the longer one's indices, so without a number of glyphs to show, the old text's last glyphs are drawn too.
  A label always gives that number.
- A 9 before a character makes the character's number the pixels to the next one, with nothing drawn; 1 to 8 before one do nothing here.
- **A color of each corner's own is left out.** With the flag at +0x97, 0x58544C copies the color at +0x60 to all corners (0x555BC4); ours have the 0.25 that they start with. Every byte store
  at an offset of 0x97 in the code was looked at: besides 0x58544C's own, only 0x590F28 makes one on a text. It draws the items of a pass of another kind, which isn't ported and which no flat pass
  goes through. The others are on things larger than a text item (0x98 bytes). The constructor clears the flag. Not checked: a word stored over it, or a computed offset.
- `Outline` (+0xE8) is kept, and the drawing (0x58B7D0) doesn't look at it. What does: not checked.

`text_item_steps` compares the corners, the indices and all that the drawing reads after each of 206 steps, with a made-up font, and what the text tells its layer (`text_object`). `pictures_on_stages` draws labels with a text and a font of the player's copy on both screens.

The tests (`tests/graphics/test_flat_items.py`) compare every call the three make, in order, with what it is given, 3D off in both.

## The shader files

The game's vertex programs are the player's data. Ours reads the files for names, places and settings, and never for the instructions: our own programs are written by hand
(decision #1091).

**The file** (`system/shd/NAME_ctr.bshdat`, read by 0x54FBB4) is a header and lists; a list is links of {item, next}, each place counted from the file's start.

| header | what |
|---|---|
| +0x00, +0x04 | "MSHD", version 0x30001 |
| +0x08 | the programs: each a compiled vertex program and its pixel settings |
| +0x0C | the choices {mask, value, program}: the first whose bits fit what is asked for decides (0x5DEEE8) |
| +0x10 | the program when none fits |
| +0x14, +0x1C | two more lists of names. The search for them always answers nothing (0x1E560C), so ours leaves them out |
| +0x18 | the names of the program's numbers, each with an id |
| +0x20 | the names of its inputs, each with what it is for |

- **A name's place** is looked up in the list that the compiled program carries (0x1FAE18). The first name that fits decides; what follows a dot isn't part of it. Places are: inputs below
  0x10, rows from 0x10, loops from 0x70, switches from 0x78 to 0x87. An input whose name has another kind of place still counts as one. No shipped file has that.
- **Ids** go from 0 to 0xE6 and on from 0x3E8 (0x1D94CC). Choosing a shader looks for 0 to 6, 0x57, 0x7A, 0x7B, 0x8A, 0x8B, 0x8D to 0x98, 0xC8, 0xC9, 0xD5 to 0xDF and 0xE6 (0x1BDCCC);
  `find_numbers` says which is which.
- **Pixel settings** (0x54B494): three tables for lights, and up to six mixing stages. The first time a program is chosen its stages are set one by one and kept; after that they are told whole
  (0x1D2E98, 0x54CCF0). The original keeps commands, ours a copy of the settings.
- **What the inputs are for**: 0 place, 1 normal, 2 to 4 texture coordinates, 5 color, 6 joints, 7 their weights, 8 tangent. A use that the vertices lack gets a constant: white, a normal
  straight up, or zeros.

**The list of shaders** (`*0x76F334`). At the start 0x1129E8 reads the 50 files whose names begin with `mp_`, for materials, each registered by its name. The other five (two for blurring and
brightness, two for mixing, one for menus) are read when something asks (0x1D514C), and registered by their whole path. A file that isn't there becomes "error" (0x19E2B8), which
isn't on the cartridge either.

**Who uses a shader.** Its file is loaded by the resource manager ([resources.md](resources.md)), and two counts say when it may go:

- **The file's uses.** Every asking loads it again, so counts one use more. The shader itself takes one more when it is made (0x193B78), but not when it is there already.
- **The shader's uses**, one for each asking.

Whoever asked gives both back once for each asking (0x584004; the renderer's end does it for the materials, 0x156204). At 0 uses the shader is no longer found by its name (0x193E68), but it is
destroyed later (0x153B98, from 0x13EFFC; how often that runs: not checked), and only then gives back its own use of the file. Asked for again before that, it is a new shader, with a new number, on the same
file. Two shaders can share a file: a material asked for by its path is a second one (0x174B44).

What we read in a file is made anew when the file is loaded anew, and the old kept, as the program chosen last may be one of its. The original hands its programs out of a pool of 69 and
0x54B348 never takes one back. Nothing ported calls `give_back` or `destroy_unused` yet.

**The renderer knows a program by its file's name**, without folder and ending: `shader_hud_ctr` for the menus, `pp_mixer_ctr` for mixing. All 55 are different. Each input is told as a pointer, a
step, a kind of number and how many, or as a constant.

**Vertices.** An attribute's numbers are always floats when set by 0x193768. When vertices lie one after another, an attribute's place in them follows from those before it, and one that the program
has no input for counts as a single byte at the start (0x1D28E4), so the others are read from the wrong place. When the data moves and each attribute lies by itself, the original gives the new
addresses out in the wrong order (0x19366C). Both are kept as they are. Whether the game ever does either: not checked.

**In place of the engine's own containers:** `ShaderFile` has `std::vector` where the original has plain arrays from its allocator, and `ShaderList` has `std::unordered_map` for the engine's hash
table (its buckets are the only engine's list here, docs/lists.md). 0x153DF4 makes a second table, of every shader there is by its address, and a list with room for 512. Ours has neither:
nothing ported here reads them. What does: not checked.

**The screen is told by itself** (0x170D98), as soon as it is chosen, and the viewport only with the next draw that tells what changed. On the touch screen a picture with the look of
the item before it doesn't tell that (0x58BFA0). An empty text sets the look and draws nothing, so a picture right after one goes to the right screen, but in the viewport of the top
one, a quarter too wide. `pictures_on_stages` has the case: the menus' debug screen has such a text. Whether the game ever shows a picture there: not checked.

**SDK code that falls away**, because it only prepares or drives the 3DS's chip:

| address | what it does there |
|---|---|
| 0x54B0A8, 0x54B348, 0x171928 | hand out compiled programs from fixed pools; ours are made with the file |
| 0x5C6468, 0x424110, 0x1C9010 | measure a compiled program and turn it into commands |
| 0x1D8688 | writes those commands when a program is chosen; ours tells the name |
| 0x1E2540, 0x1E2670, 0x1E2708, 0x1FB0C0 | make commands from the inputs' layout. What they work out is in `give_apart` and `give_interleaved` |
| 0x1E552C | keeps an input layout's commands with the format; ours keeps the inputs |
| 0x1939A4 | makes both eyes' matrices: no stereoscopic 3D in ours |

## What the captures use

One whole frame each. Draws are counted for both eyes, as the original sends them.

| | title | file screen | a file's menu | opening | in play | after walking |
|---|---:|---:|---:|---:|---:|---:|
| draws | 78 | 105 | 109 | 161 | 228 | 238 |
| of them: scene | 58 | 58 | 58 | 136 | 182 | 192 |
| of them: menus and HUD | 18 | 45 | 49 | 23 | 44 | 44 |
| of them: mixing the effects in | 2 | 2 | 2 | 2 | 2 | 2 |
| corners in the scene | 87,774 | 87,774 | 87,774 | 46,782 | 54,600 | 57,522 |
| draws that use lighting | 42 | 42 | 42 | 90 | 154 | 166 |
| of them with highlights | 12 | 12 | 12 | 76 | 140 | 152 |

The top screen shows the same 3D scene behind the title and the file screens. "In play" includes the map on the bottom screen, which was still empty.

| feature | used |
|---|---|
| vertex programs | 7 scene, 1 menu, 1 mixing. No geometry program |
| combiner | 11 setups in the scene, 1 in the menus, 1 for mixing; 1 to 6 stages |
| lighting | always 1 light, with tables for highlights; no bump map, no shadow |
| fog | on every scene draw, with a table |
| textures | up to 3 at once, all flat; ETC1, ETC1 with alpha, RGBA8, gray and gray with alpha; up to 6 smaller sizes; repeat, edge and (mixing only) border |
| blending | 3 rules: replace, normal see-through, add |
| depth | tested on scene draws; not used by the menus |
| alpha test, stencil, logic operations | never |
| per frame | 3 fills, 9 copies, 6 copies of raw bytes, 15 command lists |

**These are six frames near the start.** A feature missing here may be used later (water, bosses, special effects): the library code can write shadows, for example (0x5C6F54).

**The menus alone** use: 1 program of 21 instructions; 1 combiner setup; the 3 blends; RGBA8, gray, gray with alpha and, for 4 draws, ETC1; no depth, fog or lighting colors.

**The 55 shader files** hold one vertex program each and **29 different ones**. The 50 for materials begin with the same 75 instructions, a shared set of helpers.
Without that start, the 29 come to 2,041 instructions, 21 to 127 each. They use no instruction that ALBW's shader reader lacks (LIT, EMIT, SETEMIT).

## Against ALBW's renderer

As of 2026-12-23, read only.

| needed here | ALBW |
|---|---|
| draws told in plain terms | has it: `draw_record` covers every setting in the table above |
| combiner, all stages | has it, in one pixel shader |
| blending, depth, fills | has it |
| scaled copies | has them |
| texture formats | reads all of them |
| **pixel lighting** | a reference in C++, not in the renderer: counted as "not drawn" |
| **fog** | told, not drawn |
| **smaller texture sizes** | used, without a bias |
| **texture border** | drawn as the edge; here only the 2 mixing draws |
| **copies of raw bytes** | left out; 6 per frame here, for the effects |
| **models with joints, their vertex programs** | all 21 that the models use (MSR-81, MSR-93) |
| **the bottom screen** | drawn into its own buffer, not shown |

**What MSR may take from it.** Five parts of ALBW's renderer were written with GPL code at hand (note #1078). On 2026-12-24 they were read beside the code they name as their
source, for how it is written, not for the facts it holds (register layouts, formats, the ETC1 tables). "Fresh" means MSR writes its own and takes nothing. In doubt, it's fresh.

ALBW as a whole is GPL-2.0-or-later. Its files may be used here only where they were written new, by the same author, who can give them under the MIT license as well. When one is taken
over, its header here says MIT and `THIRD-PARTY.md` gets a row, as `pc_input` has.

| part | verdict | why |
|---|---|---|
| texture | **fresh** | the decoder is albw-native's `texdecode.c` over again: the same helpers, in the same order, with the same local names |
| lighting | **fresh** | one long function that follows Azahar's step for step, and settings that carry its register fields' names |
| combiner, and `combiner.hlsli` | **fresh**, in doubt | written in its own form, but the formulas and the order of a stage come from reading Azahar and albw-native |
| shader: running programs | **fresh**, if ever needed | the stacks and the ends of scopes are Azahar's interpreter's |
| shader: reading files, 24-bit floats, the listing | may be used after changes | their own form; the file layout is also in nihstro's headers (BSD, to be credited). `shader.h` has to lose what belongs to running. It says its rules were checked against albw-native's `dvlb.c` (GPL), so the reader is set against that file once more when it's taken. Only a test tool would need it |
| `cpu_render` | **fresh**, if ever needed | the rasterizer follows Azahar's; the rest was not compared |
| `draw_record`, `file_lists`, `frame_drawer` | may be used after changes | their own design. They use the types of the first three parts, so those types are written fresh first |
| `video_config` | **fresh** | it reads its file with `toml_lite.h`, which has no license line. MSR has its own settings reader (`src/platform/settings`); the `[video]` table belongs there |
| `renderer`, `screen_buffers`, `built_shaders.h`, `plain.hlsl` | may be used as they are, but for `video_config` | written on SDL's GPU API; no such code in either GPL project's part read. Nothing outside the renderer is behind them except `video_config` |
| the four commands of `tools/build_shaders.py` | may be used as they are | written by the same author, who gives them under MIT here: only the options passed to dxc, spirv-val and spirv-cross |

**Written fresh for the menus:**

- the types the record needs: a color, a stage of the combiner, a texture's format, a light. Public source for the numbers: libctru's `gpu/enums.h` and `gpu/registers.h` (zlib);
- the combiner's one setup, with the operations it uses. The operations are the OpenGL texture environment's. How the chip rounds isn't in a public source we have read: not checked;
- the decoder for RGBA8, gray, gray with alpha and ETC1. Public source for ETC1: Khronos' `OES_compressed_ETC1_RGB8_texture`. The tiles' order can be checked against our own captures.

## How far the menus are

A start-up trace lists every function in the order it first ran. A second one, of everything the first had not reached, went on through the title and the file
screens. **Up to the title nothing new ran.** The file screen then added 77 functions (35 KB), a file's own menu 47 (24 KB).

| own code, not ported yet | KB |
|---|---:|
| the menus: their system 80, their screens 149 | 229 |
| the game object 63, tunables 22, script host 10 | 95 |
| graphics: set-up and shader files 51, the menus' share of the draw 23 | 74 |
| first run in frame 2 or later | 56 |
| pools 31, the loading screen 21, the rest of frame 1 25 | 77 |
| sound | 26 |
| files, memory, input | 8 |
| **title and file menus, no 3D scene** | **564** |
| loading the scenario 235, drawing it 36 | 271 |
| **with the 3D scene** | **836** |

- Not in the table: class registration (1,017 KB, replaced by MSR-33), SDK and C library (108 KB), Lua (70 KB); and the file screens' own 59 KB, which come after the title.
- docs/startup.md said about 490 KB. This one adds what first runs after frame 1, and the rest of frame 1.
- It is an upper limit: whole functions are counted, and some of the pools, the loading screen and the later frames serve only the scene.
- The menus' share of the draw follows direct calls plus the two item drawers; calls through tables could move a few KB either way.
- The table sorts by when a function first ran, the stories below by what it does, so their graphics figures differ a little.

**What the graphics set-up comes to for the menus.** The table's 51 KB for set-up and shader files, looked at closer: from the start-up trace, the direct calls, and reading the
main functions (not every small one). About 21 KB of it is needed.

| needed for the menus | KB |
|---|---:|
| the renderer's object, the screens, the buffers for flat pictures | 4.6 |
| the scene and its passes | 3.1 |
| the pools of things to draw | 0.8 |
| the list of shaders and the files' structures | 8.3 |
| reading the shader files | 4.6 |
| **together** | **21.3** |
| counted elsewhere in the trace: choosing a program 3.8 (1.8 of it lights), the vertex format 1.9, the frame's three steps 1.8 | 7.5 |

| not needed for the menus | KB |
|---|---:|
| the scene's light, and the setters for light and fog | 6.0 |
| the post effects and their pictures | 6.9 |
| the resource manager's load (MSR-53) | 3.4 |
| the video memory's allocator, which falls away | 3.1 |
| sound threads that the trace caught in between | 2.5 |
| arithmetic ported already | 2.3 |
| a fill, which is told | 1.1 |
| the list of objects and the loading thread | 1.3 |

## Proposed stories

Sizes are own code that start-up reaches, with no overlap. "ALBW" is SDK code with the same bytes there.

| # | story | KB | needs |
|---|---|---:|---|
| 1 | The license check of ALBW's combiner, texture and lighting parts (done), and what is written fresh instead | - | - |
| 2 | The settings layer: setters, 0x5497F8, a program's numbers, told to the renderer | 22, and 5 ALBW | 1 |
| 3 | Set-up for the menus: the screens' buffers, the scene and its passes, the frame's three steps (MSR-52) | about 10 | 4 |
| 4 | The shader files, choosing a program, the vertex format (MSR-51, done); the menus' and the mixing program written for ours (MSR-50) | 17 | 2 |
| 5 | Flat passes: pictures and text on both screens. **The first menu picture**, once the menus' own code runs | 16, and 2 ALBW | 3, 4 |
| 6 | The renderer: one light with its tables, fog, smaller texture sizes, texture border | ours | 1 |
| 7 | Models: visibility, lights, sorting, materials, meshes | 24 | 3, 6 |
| 8 | The other vertex programs, on the shared start (all 21 that models use are done, MSR-93; 3 more are on no model) | done | 4 |
| 9 | Post effects: smaller pictures, mixing, raw copies | 4 | 7 |
| 10 | The rest of the engine's drawing that start-up doesn't reach: effects, animation, special materials | up to 303 | 7; cut later |

- **Stories 2 to 5 can be tested before any menu code runs**: call the functions in Unicorn, compare the commands with what was told.
- **Story 8 is for the lead to decide**: write the programs by hand, or turn the player's own files into our shaders when the game starts. By hand fits "native, no generated source"
  (#1084), and the shared start makes it smaller than 55 files sound. By hand is what this document assumes.

## Not checked

- What each pass is for, and the kinds of effect behind object 0x20 and 0x200.
- Whether the alpha test, stencil, shadows, cube textures or more than one light are used later in the game.
- The full map with explored rooms, water, bosses, cutscenes.
- How a picture's colors compare with a console's: the emulator's renderer stands in for one.
- `dt` inside the draw (docs/timing.md): each place still has to move out or be kept per step.
