# Our renderer

What draws on the PC, on SDL's GPU API: Metal, Vulkan or Direct3D 12. Run so far on Metal only: the shaders for the other two are built,
not tried. How the original draws is in docs/graphics.md. Code: `src/platform/gfx/`.

| file | what |
|---|---|
| `draw_settings.h` | what the game tells: the settings, a draw, its vertices and program |
| `draw_rules` | from those to a draw of ours, and what can't be drawn yet. No graphics card in it |
| `texture_decoder` | the console's textures as pictures |
| `graphics_card` | the graphics card: pictures, textures, one draw, copies, reading back, PNG files |
| `settings_renderer` | puts them together: the `Renderer` the game's code calls |
| `game_window` | the two screens in one picture, and that picture in a window |
| `shaders/` | the two vertex programs and the color mixing |

## What isn't drawn yet

A draw that asks for something ours doesn't have is left out whole, counted and named (`Missing`, and the `not_drawn` rows of `shared/strings.csv`), never drawn wrongly:
vertex programs without one of ours, texture kinds other than flat, formats other than the six, a texture's smaller sizes with a bias, or down to one that isn't a multiple of 8, the lights' colors, dot products, the fourth texture, a
stencil, blending by the smaller or larger value or by the constant's alpha, and depth written without a test. A
vertex program that has none of ours is counted by its name too. So is a draw whose indices lead past the bytes of its corners: it is refused before anything is read.
`msr_native` prints the counts when the game ends.

## Pictures

The console keeps its pictures lying on their sides: the top screen is 240 by 400, the bottom one 240 by 320, each row running up the screen. Ours do the same, so the game's
places and sizes hold. `Image::upright` stands one up. The two screens are two pictures (`draw_in`): the game says with each draw and each `clear` which one it is for.

Rows count up from the lowest on the console and down from the top on the PC. A texture's first row in memory is the PC's first row, and the shaders turn the coordinate over.

A texture that the game made by drawing is told with `read_as_picture`. When a texture's bytes change, `texture_changed` has to say so; until then the first picture made of them is used.

## The window

`GameWindow` puts the two screens upright into one picture, the touch screen under the middle of the top one, and shows it as large as the window allows, with its proportions kept and black around it.
Where the screens lie is `ScreenLayout`, all of it values in one place. How players see them in the end is still to be decided.

The game draws 30 times a second. The picture is shown again at each of the screen's refreshes with `video.vsync`, else once for each step.

`open(false, ...)` makes no window; `read` gives the same picture either way. `msr_native --frames 60 --picture last.png` saves it. **Not checked:** the window itself. No test opens one.

## Textures

Six formats: RGBA8, gray with alpha, gray and ETC1, the four the menus use, and RGB8 and ETC1 with 4 bits of alpha, which other textures of the game use.
In memory a picture is tiles of 8 by 8 pixels, row by row, and in each tile the bits of x and y take turns.
Sources: 3dbrew's pages on the GPU for the order and the bytes, and Khronos' `OES_compressed_ETC1_RGB8_texture`, whose blocks of 64 bits are kept lowest byte first. The
extension leaves open what a second color outside 5 bits is; ours wraps it. The order of RGB8's bytes, and of the alpha that comes before each block of ETC1, is from GBATEK's page on
the 3DS's texture formats. That page gives RGB8's colors as bits of a number and not as bytes, so I looked at textures of the game too: lowest byte first, blue, gives the right colors.

The smaller sizes lie in memory one after the other, the largest first. Each is decoded and handed to the graphics card, never made there. Ours reads the sizes from the first to the last the game
names, the nearest one or two mixed, as `minify` says. How the 3DS works out which size is nearest: not checked against a console.

A texture's border isn't in SDL, so the shader works out how much of a sample is border.

## Mixing colors

Six stages, each with three inputs for color and three for alpha: OpenGL's `ARB_texture_env_combine`, with libctru's numbers (`gpu/enums.h`). The scale comes last, then the result is
cut to 0 to 1.

Certain from those sources: the inputs, the parts of a color, and operations 0 to 5. **Not certain on a console:**

- **When a kept color can be read.** Ours lets the stage after the next read it, not the next one. The game's own mixing program needs that: its stages 1 and 2 both keep their color, and
  stage 3 adds the kept one to the one before. Were it there at once, stage 3 would add stage 2 to itself and stage 1 would be lost.
- **Operation 9** (add, then multiply): ours cuts the sum at 1 before it multiplies.
- **What "the stage before" is in the first stage**: the vertex's color, as in OpenGL.
- **Rounding.** Ours mixes in floats and rounds once, at the end.

## Fog

After the last stage, a pixel's depth in the depth buffer, 0 to 1, times 128 picks one of the table's 128 steps, and the rest of it says how far on the way to the next. That gives the share of its own color a pixel keeps; the
fog's color is the rest. The alpha stays as it is.

From citro3d's `source/fog.c` and `include/c3d/fog.h`: the two numbers of a step (11 bits, and 13 with a sign, both in 1/2048), that step `i` stands for depth `i / 128`, and that a large value is little fog.

**Not certain on a console:**

- **The other way round** (`Fog::flipped`): ours reads the table at 1 less the depth. The name says no more.
- **A depth told with `by_w`:** ours would read the table by that depth too. Nothing draws one yet.
- **Fog before or after the alpha test** makes no difference, as it leaves the alpha alone.
- **Rounding**, and what happens when a value and its step lead past 0 or 1: ours stops there.

## The game's vertex programs

Written by hand from the originals' instructions, with the constants kept beside them in the shader files. Of 29, two are here: `shader_hud_ctr` (pictures and text) and
`pp_mixer_ctr` (the effects over the scene). Everything they draw is flat, at depth `DepthRange::offset`.

**Seen, 2026-12-24:** the title's logo and a line of text in one of the game's fonts, both read from a dump and drawn on both screens by the game's own flat pass. They are the right way up and not
mirrored, with corners and texture places as the game makes them for a sprite (0x554BA0: two triangles, 0 2 1 and 1 2 3, of corners that go left to right, then down). Triangles that turn the other
way aren't drawn, as asked. Not compared with a picture of the original yet.

## The shaders

Built ahead for all three systems and kept in the repository as `built_shaders.cpp`, so a build needs no shader tools. **To change one:** edit the source, then
`MSR_SHADER_TOOLS=<folder> python3 tools/build_shaders.py`. The folder holds `bin/dxc`, `bin/spirv-val` and `bin/spirv-cross`. `--check` says whether the file is as old as its sources.

**No array read by a number in the shader.** The mixing first kept its sources in one. On an M1 Ultra (Metal) the alpha test then compared something other than the color it wrote,
in whole blocks of a picture and not each time: up to a third of a 240 by 240 picture showed that should not have. With each source under its own name, none did in 400 draws at each
of three sizes. Why isn't known.

## Tests

- `texture_decoder` and `draw_rules` need no graphics card.
- `settings_renderer` draws made-up settings on the computer's own card, without a window, and compares with values worked out from the rules above. It runs only with
  `MSR_GPU_TESTS=1`; without it the ledger says it can't run, which isn't a pass.
