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
| `shaders/` | the vertex programs (the materials' in `materials.hlsli`), the color mixing and the lights |

## What isn't drawn yet

A draw that asks for something ours doesn't have is left out whole, counted and named (`Missing`, and the `not_drawn` rows of `shared/strings.csv`), never drawn wrongly:
vertex programs without one of ours, texture kinds other than flat, formats other than the six, a texture's smaller sizes down to one that isn't a multiple of 8, a texture that isn't there, the lights' colors in a program without normals, more than eight lights, spotlights,
shadows, bumps, geometry factors, light tables used in a way the game's files don't, dot products, the fourth texture, a
stencil, blending by the smaller or larger value or by the constant's alpha, and depth written without a test. A
vertex program that has none of ours is counted by its name too. So is a draw whose indices lead past the bytes of its corners: it is refused before anything is read.
`msr_native` prints the counts when the game ends, and a texture that is refused at once, with its size and why, once for each size and format. That holds for the draws that put the screens together, too, which the counts leave out.

## Pictures

The console keeps its pictures lying on their sides: the top screen is 240 by 400, the bottom one 240 by 320, each row running up the screen. Ours do the same, so the game's
places and sizes hold. `Image::upright` stands one up. The two screens are two pictures (`draw_in`): the game says with each draw and each `clear` which one it is for.

Rows count up from the lowest on the console and down from the top on the PC. A texture's first row in memory is the PC's first row, and the shaders turn the coordinate over.

A texture that the game made by drawing is told with `read_as_picture`. When a texture's bytes change, `texture_changed` has to say so; until then the first picture made of them is used.

**Copies.** `copy_picture` keeps what the top screen shows so far in a texture that later draws read, and makes smaller ones of it ([graphics.md](graphics.md), "The finished picture"). The game names each by an address that stands for its bytes. They are made at the first use and
kept. Copying is SDL's blit with linear filtering: at half the size that is the average of four points. **Not tried on Vulkan and Direct3D 12**, where nothing special is asked of them: blits, and textures that are drawn in and then read.

## The window

`GameWindow` puts the two screens upright into one picture, the touch screen under the middle of the top one, and shows it as large as the window allows, with its proportions kept and black around it.
Where the screens lie is `ScreenLayout`, all of it values in one place. Players get `wide_view` by default ([wide-view.md](wide-view.md)), or `kOneView` with the 3DS's shape ([one-view.md](one-view.md)): the top screen fills the picture and has no touch screen beside it.
The touch screen's picture then has as many pixels as it takes in a view that high, and is cleared to nothing in place of black. Its alpha is kept as how much of what is below is hidden (`see_through_touch`), whatever the game's own rule for the alpha says, so `draw_touch` can put any part of it over the view, just as if the game had drawn there.
The picture has as many pixels as it takes in the window (`fit`), so what is drawn over the screens is sharp in a window of any size (`draw_over`: the map, [map-view.md](map-view.md)). How sharp the two screens themselves are is the next section's.

### The whole screen

`FullScreen` (`src/platform/gfx/full_screen.h`) puts the window over the whole screen and back ([config.md](config.md), `[view] full_screen`). The screen's own mode is never changed: the window gets the desktop's size, without an edge. SDL keeps the size and the place that it had.

- **Nothing waits for it.** On a Mac the change takes about as long as the system's animation, and elsewhere a system may take its time too. What depends on the size (the picture, how sharp, the letters' sheet, the HUD) asks for the window's real size at each picture, and until the game draws again the old picture is stretched.
- **The setting follows the window,** by SDL's events, so it is right whoever changed it: our key, the setup menu, or the system's own button or menu. A counted run (`--frames`) never opens that way.
- **On a Mac** it is a space of its own, SDL's default (`SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES`), and not a plain window without an edge. By SDL 3.4.12's source (`SDL_cocoawindow.m`, read and not tried): the plain one lies above all other programs' windows, as its level is that of the
  system's menu and one more, and with it the window's green button and Cmd + Ctrl + F don't work. In a space all ways do the same, and another program comes to the front as usual. Cmd + Ctrl + F is in the menu that SDL makes; we only keep the F from the game, since doing it as well would turn it back.
- **The mouse pointer** is hidden there once it wasn't moved for three seconds, and comes back as it moves. In a window it stays.

The test `full_screen` has SDL's driver without a screen. **Not checked:** a real window on any system.

### How sharp

The game tells its places and sizes in the console's points. Each of them gets n by n pixels (`GameWindow::draw_finer`, `SettingsRenderer::draw_finer`): the pictures are n times as large, and every draw's part of them too. With `[view] sharpness = 0`
n is the smallest whole number that fills the window in real pixels, 4 at most to begin with, and 9 where the card has the time (below); 1 is the console's own, and the same picture as before there was a choice, bit by bit (60 pictures of the Queen's fight, window and all).
The touch screen that lies over the view has as many pixels as it takes in the window, as before, whatever n is.

- **Another size of the window** keeps what was drawn, stretched, until the game draws again, so nothing flashes.
- **The copies for the effects** (`copy_picture`) of the screen itself are n times as large as well. The smaller ones that the game makes of them are not: they say how wide the glow is. Were they, the glow would be n times as narrow. On the way from n to 1
  the picture is never made smaller than half at once (`copy_smaller`), as a pixel of SDL's blit is made of four at most, and what lies between them would be passed over and flicker.
- **If the card has time to spare** (`SpareTime` in `slow_card.h`): with programs of their own on, and the window larger than 4 fills, the card is timed on 60 pictures, once the window has been there for three seconds and no program is being made. n goes up at once as far as a picture would
  take a third of a step, 11 ms, at most, if the card's time grew as the number of pixels does; it grows less, so from there it may go on. 54 of the 60 must keep within that, and what is over it counts no matter why. If nothing fits it asks again after 10 seconds, then 20, 40 and so on.
  So nobody begins with a slow game, and a player with a fast card has the full size some five to ten seconds after the start, while the title is seen. On an M1 Ultra it went from 4 to 9, or to 8 and then 9, already over the title, and over the surface from 4 to 6 and 9. A line in the log says so (`app.sharper`).
  *How it is timed:* the game's draws are given to the card alone, before the picture for the window is put together, and we look each quarter of a millisecond whether it is done, for 7 ms at most. So the wait for the screen isn't in it. Only the pictures that are timed cost that wait.
  *Once the card has been too slow, n never goes up again in that run*, so it can't go to and fro. The same if the card has no room for such pictures.
- **If the card is too slow** (`SlowCard`, there too): a picture is late when the card is still at it after a step. Once that has gone on for two seconds or so, n is one less, or above 4 a fourth less (9, 6, 4: about half the pixels each time), for the rest of the run, and a line in the log says which size it is now (`app.less_sharp`). Not with a number of the player's own.
  Only the card counts. It is asked whether it has done a piece of work that it was given more than a step ago: if the computer was busy with other things and our program came late, the card is done by then, and nothing was late.
  A standstill counts as a tenth of a second at most. Nothing counts for three seconds after the window was opened, got another size or was out of sight, nor while programs of their own are still being made ("Programs of their own"): the picture gets
  faster with each of them, and the slower one for all says nothing about the card.
- **A change of n isn't seen.** What was drawn is stretched to the new size and shown, and the next step draws in it. Looked at 2160 high, before, stretched and after, over the title, the surface, Area 7 and the Queen, up and down: nothing moves, flashes or is missing, only the edges get finer. It takes about 2 ms.
  Another program that keeps the card busy can't be told from a slow card.

What it costs with one program for all, on an M1 Ultra (Metal), which is now only `own_programs = false`; the next section has the times with programs of their own. A whole step with its drawing until the card is done, in ms, the middle one, the 99th of 100 and the longest. The sizes took turns in the same stretch of play, in a window just as large.

| n | the Queen | Area 7 |
|---|---|---|
| 1 | 4.5, 6.2, 8.5 | 4.0, 5.5, 7.4 |
| 2 | 6.9, 10.1, 13.1 | 6.2, 8.0, 8.4 |
| 3 | 9.3, 13.6, 14.6 | 9.1, 11.7, 13.2 |
| 4 | 11.3, 19.2, 20.0 | 10.2, 14.0, 14.6 |
| 9, a 4K screen | 30.6, 35.8, 42.6 | not measured |

So 9 doesn't keep up with 30 steps a second there that way. At 4 the game's own work is 0.5 ms of a step and getting the draws ready 1.4; the rest is the card's, and nearly all that grows is the mixing stages of each pixel.
The pixel program therefore works out only the stages that do something, and reads only the textures that are used. The program took 207 to 254 MB at every size; the card's own memory wasn't measured.

**Memory on the card** for a window of 3840 by 2160 at 9, by reckoning from the sizes of our pictures in the Queen's fight, at 4 bytes for a pixel's color and 4 for its depth: 234 MiB. The game's picture takes 63, the touch screen that lies over it 47, the two together 63, and the copies for the effects 60.
Where a depth takes 8 bytes (cards without 24 bits) it is 321. The window's own pictures are another 32 each, two or three of them, and the game's textures come on top. At 4 it is about 140. As n changes, the old picture and the new are there for a moment together.

**What is coarse at 2160 high.** The world, Samus, the creatures and the new HUD are drawn in full; the world's textures are soft, as they are the 3DS's. What the 3DS has as small pictures stays as it is, each of its pixels a block of 7 to 9: all letters and the signs of the buttons, the old HUD, the menus and their signs, the small
signs on the map (its rooms and lines are sharp). With `[view] sharp_letters` the letters are drawn in full as well ([texts.md](texts.md), "Sharp letters").

The setup kit's menu ([config.md](config.md), "The setup menu") comes as a picture of the whole window. `draw_picture` puts the part of it that lies over ours there, and makes a texture of it only when it is another.

The game draws 30 times a second. The picture is shown again at each of the screen's refreshes with `video.vsync`, and never more often than that, else once for each step.
On a computer too slow for that, every third step's picture is shown (docs/main-loop.md, "Pacing").

`open(false, ...)` makes no window; `read` gives the same picture either way, as large as the layout says. `msr_native --frames 60 --picture last.png` saves it. **Not checked:** the window itself. No test opens one.

The card is given its work when a picture is shown or read, and at the latest when 256 pieces of it wait (`GraphicsCard::kMostWaiting`). Without a window nothing is shown, and a game that is
behind shows only some of its steps. Before that limit all frames of `--picture` waited for the end as one: from the title's 535th frame (26,772 draws, Metal) the card did none of them, both screens
were black, and SDL reported no error.

## Waiting for the card

SDL waits for the card in two places: when it is given work while two pieces are out, and when a window is asked for a third picture. On Metal that wait keeps a processor core busy
until the card is done (`METAL_WaitForFences` in SDL 3.4.12; SDL's main branch waits without that). So `GraphicsCard` asks whether the work is done and rests half a millisecond between
(`rest_until_done`), and only then calls SDL. Processor time on a Mac (M-series, 60 Hz screen, window hidden), in percent of one core, over 15 seconds each:

| where | before | after |
|---|---|---|
| the setup page | 7 | 3 |
| the title | 15 | 11 |
| the first level, Samus standing on her ship | 50 | 18 |
| the surface before Ridley | 80 | 22 |
| the Queen's cave, after her first scene | 66 | 21 |

Before Ridley, resting alone brought 80 down to 24; the rest is from showing less often ([main-loop.md](main-loop.md), "Pacing"). The last pictures of the runs before and after are the same to the byte.
**Not checked:** a window that is seen. One was read at about 125 before the change, on the setup page.

On Windows (RTX 3090 Ti, no window) SDL's own wait is a real one: over waits of 14 to 26 ms it used 2% of a core with Direct3D 12 and 4% with Vulkan. Ours before it uses as much, 3 and 4%, and ends 0.3 to 0.5 ms later, for half a
millisecond's rest takes 1.1 ms there. So it gains nothing on Windows and costs next to nothing.

## What a step costs

Beginning to draw in a picture costs the card far more than a draw does: about 0.14 ms each time (Metal), whatever is drawn. Every draw used to begin anew, so the time went with the number of draws and
not with what was on the screen: 243 of them took 35 ms. Now draws in the same picture go on where the one before left off (`GraphicsCard::draw_in`), until the picture is cleared or
another is drawn in, copied or read. Vertices and textures can't be sent up in the midst of that, so they have a command buffer of their own, which goes just before the draws
(`GraphicsCard::uploading`). It may: what is sent up never lies where a draw that waits reads, for the vertices lie one behind another and a full buffer is changed for the next.

Whole stretches of the game, played from save to save by a made-up gamepad at a picture of 426 by 240, each step waiting until the card was done, on a Mac Studio (Metal), other work going on beside. In ms:
the mean of a step, the mean in the worst second and how much of it was the card, and how many steps took longer than the 33 that a step lasts.

| where | before: mean, worst second (card), too long | after |
|---|---|---|
| Area 5, with the Diggernaut's chase | 35, 55 (49), 5,915 of 9,690 | 9, 12 (9), 2 |
| Area 7 to Area 9 | 26, 52 (47), 4,819 of 27,810 | 9, 10 (8), 2 |
| Area 9 | 16, 52 (47), 2,006 of 12,060 | 3, 8 (6), 1 of 19,950 |
| the Queen | 22, 46 (41), 612 of 13,020 | 7, 9 (7), 2 |
| Ridley and the credits | 17, 41 (37), 190 of 24,420 | 8, 10 (7), 2 of 21,840 |

The game's own step is 0.2 ms in the worst of those seconds, and getting the draws ready about 2. What is still too long are single steps: those of the game's own work (next),
and those where the card's driver first made a pipeline, which are gone since (below). The pictures before and after are the same to the byte, compared every 50 steps.
**On Windows a pass costs little.** 243 small made-up draws, as many as in the worst step of the chase, on an RTX 3090 Ti, in ms until the card is done (the median of 180 steps):

| picture | through | in one pass | each in a pass of its own | so a pass costs |
|---|---|---|---|---|
| 426 by 240 | Direct3D 12 | 1.1 | 3.5 | 0.010 |
| 426 by 240 | Vulkan | 1.5 | 3.3 | 0.007 |
| 1278 by 720 | Direct3D 12 | 2.4 | 5.8 | 0.014 |
| 1278 by 720 | Vulkan | 2.8 | 4.6 | 0.007 |

Of the first numbers, 0.7 ms (Direct3D) and 1.1 (Vulkan) are what it takes to hand the draws over. That card is a fast one, but the program was built without optimization (`Debug`), so handing over should take less in a build for players (not measured).
**Not measured:** the game in play on Windows or Linux, a larger window in play, and a computer that is slower.

### The game's own work

In the recorded game, 840,000 steps from "New game" to the title, 126 steps took more than 12 ms of the game's own work, on a Mac Studio with two games played at once:

| steps | ms, at most | what it does | what is seen |
|---|---|---|---|
| 113 | 53 | loads a level, all in one step (`load_scenario`) | nothing: the screen is black |
| 9 | 70 | writes a save ([saves.md](saves.md), "When") | 7 of them in the open: the picture stays for a step or two longer |
| 2 | 12 | changes the files of a part of a level | nothing: the screen is black |
| 2 | 15 | makes the title's menu | nothing: the screen is black |

Black means that the first screen fade covers all of it. For a level's load the picture was read as well, once: every point was 0.

## Ready before the first picture

The card's driver makes a program of its own, a pipeline, for each way of drawing: a vertex program, a pixel program, how its colors mix with what is there, and the rules for depth and for the sides left out. It keeps them
from one run to the next, so only the first run on a computer shows the cost. On a Mac (Metal), with nothing kept:

- **Each vertex program costs about 16 ms** the first time, and **each pixel program with a new way of mixing about 75.** The rules for depth and for the sides cost nothing.
- Made when first drawn with, they held up ten steps of a new game's first 6,000, by 15 to 75 ms each. Once kept by the driver, each takes under 0.4 ms.

So 39 are made as the card is opened (`ways_at_start`): one for each of the 26 vertex programs, one for each other mixing, five in all for the materials' pixel program and seven for the flat one, and three for a material that writes its
depth, which only Vulkan needs (below). The first 36 take 1.3 s with nothing kept and 30 ms after that, and no pipeline made later in those 6,000 steps took more than 0.1 ms. The whole game, played from save to save, draws in 68 ways,
and all of them are ready by these. The pictures are the same to the byte.

**What the player sees:** the window opens only after this, so on the first run it comes about two seconds after the start and not about one, and there is never one that doesn't answer. Later runs are as before.

**If one is missing** the program says so once in its log (`app.late_way`) and draws it all the same. The test `ways_ready` looks through every material of the player's copy, and `draw_rules` through what the flat drawing and our window ask for.

**On Windows**, with an RTX 3090 Ti (driver 610.88). Nothing kept was had by other numbers in every shader, so no driver knew them:

| | Direct3D 12 | Vulkan |
|---|---|---|
| all at the start, nothing kept | 0.6 s | 1.8 s |
| the same, kept by the driver | 8 ms | 6 ms |
| a vertex program | 16 to 34 ms | 18 to 35 ms |
| a pixel program | 70 ms, once | 155 ms for each kind of use |
| 288 more ways, other mixings, depth rules and sides | 6 ms in all, none over 2 | 4 took 155 ms each, the rest nothing |

- **No driver there makes each whole pipeline anew.** Direct3D's makes each program once, whatever it is used with.
- **Vulkan's makes the pixel program anew by whether the depth is written and by three kinds of mixing:** over nothing, by the color's alpha, and with the alpha in the color already. So a solid material that writes its depth, as most do,
  would have held up the first level by 155 ms. The three ways for it are in the list since. The four that still cost something are flat drawing that writes its depth and a material with its alpha in its color that does:
  neither is in the recorded game, nor is such a material in the player's copy.
- The first draw with a pipeline takes no longer than the second, so nothing is put off until then.

**Not checked:** the drivers of AMD and Intel cards, and any real card under Linux. They may go by something else.

## Memory

What waits for the card takes memory until the card is done with it, so three things keep it small. Measured on a Mac (Metal, SDL 3.4.12):

- **The vertices of many draws share a buffer**, 4 MB or as large as the largest draw, one behind the other. Before, SDL was asked for its next buffer at every draw, and it has none free until the
  whole work is done: 900 draws of the title with 144 MB of vertices took 2,934 MB.
- **At most two pieces of submitted work are out** (`kMostAtWork`), and one goes off when 256 draws, clears and the like or 32 MB of vertices wait. Without a window nothing else slows the program down.
  Metal itself keeps about half a megabyte for each of those pieces, whatever is drawn.
- **SDL's fences are let go only after the next submission.** SDL looks for finished work when more is submitted, by its fence. A fence that is let go right after waiting for it goes to that new work and
  counts as not done again, so the old work is never found finished and its buffers are never used again: every picture read back cost all that it was drawn with.

So `samus_in_play_probe` with its 261 pictures needs 261 MB at most, and `msr_native` without a window 422 MB, the same from the first second to the last. Before, both passed 5 GB within seconds.
A `SettingsRenderer` lets go of its textures when it goes. Not measured: Vulkan and Direct3D.

## Textures

Six formats: RGBA8, gray with alpha, gray and ETC1, the four the menus use, and RGB8 and ETC1 with 4 bits of alpha, which other textures of the game use.
In memory a picture is tiles of 8 by 8 pixels, row by row, and in each tile the bits of x and y take turns.
Sources: 3dbrew's pages on the GPU for the order and the bytes, and Khronos' `OES_compressed_ETC1_RGB8_texture`, whose blocks of 64 bits are kept lowest byte first. The
extension leaves open what a second color outside 5 bits is; ours wraps it. The order of RGB8's bytes, and of the alpha that comes before each block of ETC1, is from GBATEK's page on
the 3DS's texture formats. That page gives RGB8's colors as bits of a number and not as bytes, so I looked at textures of the game too: lowest byte first, blue, gives the right colors.

The smaller sizes lie in memory one after the other, the largest first. Each is decoded and handed to the graphics card, never made there. Ours reads the sizes from the first to the last the game
names, the nearest one or two mixed, as `minify` says. How the 3DS works out which size is nearest: not checked against a console.
Before that it adds the texture's bias to the number of the size, 0 the largest, kept as a signed number in 1/256 (0x5C73B4). The game gives every texture -0.8 (0x7646E4, which nothing writes to), so a texture is
read at its full size until it is drawn at about 0.4 of that, where without the bias it would be 0.7 (`minify` 4, the nearest size). SDL's own bias isn't there on every system, so the shader adds it.

**A texture that is off gives 0, 0, 0, 0.** Thirteen of the player's 4,085 models have such draws, 15 in all (every node counted, 2026-12-31): the material names no texture for that unit, a mixing stage of
its shader names it all the same, and the game clears the unit's bit (0x5DFCA8, 0x5C72C0). What each does with it:

| shader | unit | draws, in | what it reads |
|---|---|---|---|
| `mp_transcubemtl00` | 1 | 7: `powerup_gravitysuit`, `queeninside`, `queen`, `zeta`, `zetaevolved`, the Zeta of the credits, the scene after them | red alone, for the alpha |
| `mp_fxmodelmtl02` | 0 | 2: `zetaevolved`, the Zeta of the credits | red, a factor of the alpha, and the color. The alpha is 0 then, and with their blending the draw isn't seen at all, whatever the color is |
| `mp_metroidcoreveinsmtl00` | 2 | 2: the cores of two Metroids, the title's among them | 1 less red, a factor of the alpha, so 1. They are drawn without blending, so the alpha doesn't show |
| `mp_fxadditivefresnelmtl00` | 0 | 4, one in the pack of each Aeion ability | the color, times the material's second color, which is black in all four files |

So green and blue count nowhere, and what rests on the emulator alone is red.
- **Seen in the emulator** (2026-12-30), at the glowing skin of the Queen's belly (`mp_transcubemtl00`). Its fourth stage makes the alpha 4 × (red of unit 1 + 0.25), and unit 1 is off. With the 0.25 made 0 in the
  finished commands the skin was gone, and so with the unit's alpha in the place of its red; with 1 less either of them it was there. So red and alpha are 0; green and blue weren't tried. **Not checked on a console.**
- It hardly matters there: with 0.25 the alpha comes to 0.99 with an off texture of 0 and to 1 with one of 1.
- Ours left such draws out until then. The skin was missing, the Queen's red heart lay bare, and the room's lamps shone through beside a ball inside her.

A texture's border isn't in SDL, so the shader works out how much of a sample is border.

## Mixing colors

Six stages, each with three inputs for color and three for alpha: OpenGL's `ARB_texture_env_combine`, with libctru's numbers (`gpu/enums.h`). The result is
cut to 0 to 1 and down to whole 255ths, then comes the scale, and it is cut to 1 again.

Certain from those sources: the inputs, the parts of a color, and operations 0 to 5. The rest was measured in the emulator, Azahar with its software renderer (2027-01-01): a command list of our own before the title's last full draw, up to 256 inputs for each rule, for color and alpha.
**It isn't a console,** so that is evidence and no proof. The comments in that renderer's source name no test on a console for any of these:

- **When a kept color can be read:** the same in the emulator. Ours lets the stage after the next read it, not the next one. The game's own mixing program needs that: its stages 1 and 2 both keep their color, and
  stage 3 adds the kept one to the one before. Were it there at once, stage 3 would add stage 2 to itself and stage 1 would be lost.
- **Operation 9** (add, then multiply) cuts the sum at 1 before it multiplies: the same in the emulator. Without the cut, Area 7 would look different over a third of the picture.
- **What "the stage before" is in the first stage**: ours takes the vertex's color, as in OpenGL; the emulator gives 0. No pixel of 1,504 pictures from the whole game depends on it, so ours stays.
- **Each stage cuts down to whole 255ths before its scale.** Not one of the values measured was otherwise, in any operation, and color and alpha are alike in it. Ours rounded once, at the end, and was 3.4 of 255 too bright on average and up to 13 in some places,
  as a scale of 4 makes four of what was lost. Beside the emulator's picture of Samus on her ship, with the glow, the ship was brighter by 3.8, 7.3 and 6.5 of 255 (red, green, blue), and is now by 0.9, 0.7 and 0.0; the rocks by 3.9 in each, now 1.4. At Area 1's elevator the rocks were brighter by 5.3 to 7.1, now by 1.4 to 2.5.
  The alpha shows most where thin layers lie over each other with a scale of 4: the sphere with the Morph Ball was nearly white in the middle and is green now.
  What is left may be the glow's own rounding, the fog's or the blending's, and wasn't looked for.

## Fog

After the last stage, a pixel's depth in the depth buffer, 0 to 1, times 128 picks one of the table's 128 steps, and the rest of it says how far on the way to the next. That gives the share of its own color a pixel keeps; the
fog's color is the rest. The alpha stays as it is.

From citro3d's `source/fog.c` and `include/c3d/fog.h`: the two numbers of a step (11 bits, and 13 with a sign, both in 1/2048), that step `i` stands for depth `i / 128`, and that a large value is little fog.

**Not certain on a console:**

- **The other way round** (`Fog::flipped`): ours reads the table at 1 less the depth. The name says no more. The game never asks for it: the only call of 0x193A94, at 0x171BB8, passes 0.
- **A depth told with `by_w`:** ours reads the table by that depth too. The game makes its table for it: its fog begins at start / end of the way (0x58D224 gives 1 / end as the scale).
- **Fog before or after the alpha test** makes no difference, as it leaves the alpha alone.
- **Rounding**, and what happens when a value and its step lead past 0 or 1: ours stops there.

**What shines through the haze.** A model's material has no say in the fog: the game turns it on for each model that it draws (0x58D8A4) and asks nothing of the material (0x58A35C with 0). Only the particles are drawn without it (0x58DB8C).
So a bright part shows through a haze that hides a dark one. In Area 7's scene where the Diggernaut steals the sphere, the blue lamps on its arm seem to have no haze, but they are a part of the arm's own mesh, in one material with its steel (`MP_ManicMtl00_05`).
Measured in our picture, without the glow and the particles, by drawing that material with the fog and without: both keep about 0.71 of their own color. The steel's is nearly black, so what is seen of it is the haze's orange; the lamps' is a full blue, and then it also glows. Not compared with the emulator.

## Lights

A pixel gets two colors from the lights, which a stage can mix as sources 1 and 2. The settings are `Lighting` in `draw_settings.h`; every rule is in `shaders/lights.hlsli`.

**What a vertex program hands on.** All 50 of the game's for materials, lit or not, name the same seven outputs: place, a quaternion, the view, three texture coordinates and a color. The
numbers of the outputs are libctru's (`gpu/shbin.h`). `Between::turn` and `Between::view` are the two for light. As citro3d's example `fragment_light` makes them, the quaternion turns 0, 0, 1 into
the normal, and the view is the corner's place made negative, so it leads to the eye. The normal here is the quaternion made one long, then `2(xz + wy), 2(yz - wx), 1 - 2(x² + y²)`.

**For each light,** with N the normal, L the way to the light, V the way to the eye and H halfway between L and V, all one long:

- first color = what lies on everything + strength × diffuse × (L·N, or 0 when that is below 0);
- second color = strength × (highlight 1 × its table + highlight 2 × its table);
- the alpha of either is what Fresnel's table gives, if asked for, else 1;
- strength is the falloff's table at distance × scale + offset, or 1 for a light that doesn't fall off;
- a table has 256 steps from 0 to 1, each a value and the way to the next, looked up by N·H, N·V or L·N without its sign. What it gives is multiplied by its scale.

`Lighting::order` says which of the eight places count, in turn. A spotlight's direction and table are told but not drawn: such a draw is refused.

**From public files** (citro3d's `light.c`, `lightenv.c`, `lightlut.c`, and libctru's `gpu/enums.h`, both zlib): the numbers of a table's step (12 bits in 1/4096, 11 and a sign in 1/2048), that step `i`
stands for `i / 256`, how a distance is looked up, what a table can be looked up by, the scales, a point or a direction, and that material and light are multiplied beforehand.

**What the game's files use** (counted over the player's copy, 2026-12-24):

| | |
|---|---:|
| materials | 5,773 |
| that mix one of the two colors | 4,502 |
| the second as a color | 4,166 |
| the first's alpha, the second's | 129, 23 |
| with the first highlight's table, the second's, Fresnel's | 4,151, 4,005, 496 |
| point lights that fall off, in the light files | 868 |
| lights of kind 4 there, one in each of 19 files: what lies on everything, as it seems | 19 |

The highlights' tables are looked up by L·N, but for one material by N·H. Fresnel's is looked up by N·V, and in 9 materials by N·H. Scales are 1, 2 and a quarter. No light file has a spotlight or a light from one direction,
but the code can make both (0x58AE38). The code takes at most 7 lights (0x58D354). I found nothing that turns on bumps, shadows or cutting off highlights (bits of what 0x1BD064 writes), and no shader file asks for a geometry factor.

**Not certain on a console, and most of it can't be seen in this game.** Every draw with light in 2,179 pictures from the whole game, 347,584 of them, has one light, and all its colors are black: it is the one that follows Samus, and the rooms' lights
fall on the corners ([scenery.md](scenery.md)). So what is left of this is mostly Fresnel's table, in the alpha. The sum is as the chip's makers printed it (Kazakov and Ohbuchi, "Fragment shader", HPG 2011): highlights aren't multiplied by L·N without the geometry factor, and both colors
fade with distance. Each of these is a line in `lights.hlsli`. 1,504 pictures were drawn both ways:

| ours | drawn the other way |
|---|---|
| A table that is off counts as 1; the sum; the second color's falloff; the last light decides Fresnel; sums cut once | no pixel differs |
| L·N without its sign in a table | at most 0.3% of a picture by more than 10 of 255 |
| H is made one long | 2 pictures with more than 1% |
| **The quaternion is mixed as it is** across a triangle and then made one long | 16 to 36 pictures with more than 1%, 13% at most (Area 7). Can't be told from what was compared so far |

What each would look like if it is wrong:

| ours | what would look different |
|---|---|
| **A table that is off counts as 1** | The highlights of the materials below: gone, or of another strength |
| **The sum itself,** above all that highlights aren't multiplied by L·N | Every room: the edge between lit and dark sides |
| **L·N without its sign** in a table (libctru calls the setting "abs") | Sides turned away from the light: ours can have highlights there, else they'd have the table's first value |
| **The second color fades with distance** as the first does | Shine on things far from their light |
| **H is made one long** | The one material whose highlights use N·H, and the 9 whose Fresnel does |
| **With several lights, the last one decides** Fresnel by N·H | Those 9, under two lights |
| **Alpha is 1** without Fresnel | Materials that mix a light's alpha without it. The files have none |
| **Without a light** the first color is what lies on everything, the second black | Rooms with no light near |
| **The quaternion is mixed as it is** across a triangle and then made one long. Two corners can have opposite signs for nearly the same normal | A dark or bright seam within a triangle, most likely where the surface faces away from the eye |
| **Sums are cut to 0 to 1 once,** after the last light, and nothing is rounded before | Very bright places under several lights; else one step of color |

**Materials with a table off and that highlight's color not black,** by their shader:

| table off | shaders (materials) |
|---|---|
| the second | `mp_manicmtl00` (46), `mp_omegamtl00` (29), `mp_transcubemtl00` (25), `mp_ridleymtl00` (2) |
| the first | `mp_energyshieldmtl00` (7), `mp_metroidcoreveinsmtl00` (2) |
| both, with both colors | `mp_flowadditivealphaclipmtl00` (4), `mp_fxadditivefresnelmtl01` (2) |

Not looked at: a setting that lights both sides of a surface (`C3D_LightTwoSideDiffuse`). I saw nothing of the game's set it.

## The game's vertex programs

Written by hand from the originals' instructions, with the constants kept beside them in the shader files. Of 29, 25 are here: `shader_hud_ctr` (pictures and text),
`pp_mixer_ctr` and `pp_maskedmixer_ctr` (the effects over the scene), and 22 for materials. Everything the first three draw is flat, at depth `DepthRange::offset`.

**Which materials have one.** The player's 4,085 models have 5,773 materials with 41 shaders, and these have 21 programs, as some have the same one, instruction for instruction (counted 2026-12-25).
Instructions are those after the start that all share. Nine more material shaders are on no model. Six of them have one of these programs too: `mp_standardtelemtl00` that of `mp_standardmtl00`, `mp_causticsmtl00`,
`mp_fxgradientmtl00` and `mp_watersplashmtl00` that of `mp_fluidsmtl00`, `mp_addblendmtl00` and `mp_fxdamagemtl01` that of `mp_dissolvemtl00`. The last three have programs of their own: `mp_billboardmtl00`,
which the game itself takes for the shots' small pictures (0x174B44) and ours has, `mp_metroidtargetmtl00` and `mp_scanningpulsemtl00`.

| shaders (materials) | instructions | ours |
|---|---:|---|
| `mp_standardmtl00` (3,807), `mp_standardemmtl00` (116) | 118 | `standard_vertex` |
| `mp_vignettemtl00` (693) | 50 | `plain_vertex` |
| `mp_fluidsmtl00` (347), `mp_fxmodelmtl00` (12), `01` (3), `02` (11), `mp_dissolvebasemtl00` (9), `mp_lightshaftmtl00` (8), `mp_queenroarmtl00` (3), `mp_metroidcoreveinsmtl00` (2), `mp_warprmtl00` (2), `mp_fxashesmtl00` (1), `mp_waterwavesmtl00` (1) | 78 | `flowing_vertex` |
| `mp_texmtl00` (265), `mp_texadditivemtl00` (45) | 63 | `textured_vertex` |
| `mp_fxmeshmtl00` (97) | 63 | `effect_vertex` |
| `mp_manicmtl00` (46), `mp_samusmtl00` (44), `mp_ridleymtl00` (2) | 100 | `reflecting_vertex` |
| `mp_standardpropmtl00` (56) | 98 | `prop_vertex` |
| `mp_texalphamtl00` (29), `mp_fxspecialenergymtl00` (3) | 61 | `colored_vertex` |
| `mp_omegamtl00` (29) | 88 | `skylit_vertex` |
| `mp_transcubemtl00` (25) | 74 | `shell_vertex` |
| `mp_metroidcoremtl00` (15), `mp_dnabubblemtl00` (10) | 78 | `core_vertex` |
| `mp_fxmeshxt1mtl00` (22) | 74 | `effect_pair_vertex` |
| `mp_dissolvemtl00` (10), `mp_fxadditivefresnelmtl00` (8), `01` (2), `mp_fxhighdamagemtl00` (1), `mp_fxdamagemtl00` (1) | 70 | `still_vertex` |
| `mp_charactermtl00` (16) | 85 | `character_vertex` |
| `mp_standardrefmtl00` (9) | 127 | `mirror_vertex` |
| `mp_energyshieldmtl00` (7) | 74 | `shield_vertex` |
| `mp_fxmodelxt1mtl00` (5) | 77 | `screened_vertex` |
| `mp_flowadditivealphaclipmtl00` (4) | 74 | `streaming_vertex` |
| `mp_orbmtl00` (4) | 80 | `orb_vertex` |
| `mp_fxmtl00` (2) | 80 | `effect_three_vertex` |
| `mp_hazbubblemtl00` (1) | 76 | `bubble_vertex` |
| `mp_billboardmtl00` (none) | 56 | `billboard_vertex` |

**Compared** (`kinds_of_surface`, and `model_at_rest` for `textured_vertex`): each of the 22 beside the original's own program, on one of the player's models that uses it (`billboard_vertex` on made-up pictures), pixel by pixel: place, depth, the normal,
the view, the three texture places and the color. Each as the game draws it, then with all its switches on, with other joints, lights and texture places, without light or normals, and with depth by distance.
Not compared: what the original does when a switch leaves a register as the corner before left it. A texture that lies where the normal points, in a draw without normals, is such a case; ours takes 0. The game turns normals on whenever it chooses a program for a material (0x58B8DC).

**What the pixel settings lack:** of the 6,075 draws that all these models make, some read a texture that is off ("Textures" above), and nothing else is asked for that ours hasn't got. Counted without the game's lights, which aren't there yet.

**A material's program** (`shaders/materials.hlsli`; `seen` is what they share): the corner is moved by its joints, the object, the camera and the projection. Switches 1 to 3 say how the
joints work: number 0 for all, one for each corner, or three weighed against each other. Switch 4 is for normals, 8 for moving the texture.

- **The normal's length counts z twice**, so the light falls as if the surface were turned: by up to about 5 degrees where it faces the eye, by more
  at corners that face away. All 50 programs have the same two instructions. Ours does the same.
- **Light at the corners** (`corner_light`; [graphics.md](graphics.md), "The lights", for its rows; switch 11 for all of it): the sky's color times the normal's y, the ground's times minus y (switch 6), then up to six points (switch 5, counted by the program's loop), each
  weaker from one distance to another. The sum is held to 0 to 1 after each. The normal isn't made one long first, so a thing that is scaled up is lit more strongly. This is the vertex color: the stages mix it as source 0,
  apart from the lights of each pixel.
- **The depth's color** (switch 7, `standard_vertex`): where the world's z is less than row 95's fourth number, the alpha says how much of it a pixel takes, less where the points shine.
- **A texture can lie where the normal points,** as the eye sees it, like a reflection: the third of `reflecting_vertex` (Samus' suit) and of `skylit_vertex`, the first of `shell_vertex` (a Metroid's outside) and of
  `bubble_vertex`, the first two of `mirror_vertex`, and all three of `core_vertex` (what is inside a Metroid) and `orb_vertex`.
- **Or on the screen:** the second of `screened_vertex` (the teleporter's tunnel) takes its place from where the corner is on the screen, its two directions swapped.
- **Depth:** z over w is 0 at the nearest and -1 at the farthest; times `DepthRange::scale`, plus `offset`, it is the depth, 0 to 1. Ours cuts away what lies outside 0 to 1, the console what
  lies outside -1 to 0 before that. They differ only with an offset, and then by as much as the offset.
- **By distance** (`by_w`, which 0x58D224 sets when there is fog): the same, times w, so the depth grows evenly with the distance and reaches 1 where the fog ends. A corner's depth can't say
  that, as the graphics card divides it by w. So the vertex program hands the depth on and each pixel says its own, in a pixel program apart (`mixed_color_by_distance`). A pixel that says its
  own depth can't be tested before its color is worked out; everything else keeps that early test. What is flat has the same depth either way, as its w is 1, and stays with the common
  program. What the late test costs: not measured.
- **Not certain on a console:** past the fog's end the depth is more than 1. Ours stops at 1, and "less" than a screen cleared to 1 then fails: a model isn't drawn there.

**Seen, 2026-12-24:** the title's logo and a line of text in one of the game's fonts, both read from a dump and drawn on both screens by the game's own flat pass. They are the right way up and not
mirrored, with corners and texture places as the game makes them for a sprite (0x554BA0: two triangles, 0 2 1 and 1 2 3, of corners that go left to right, then down). Triangles that turn the other
way aren't drawn, as asked. Not compared with a picture of the original yet.

## Programs of their own

The pixel program of "Mixing colors" can do every kind of surface, and asks for each pixel what this one wants: where each stage's inputs come from, which textures, lights and fog there are. Most of the card's time went into that. A program in which the answers stand fixed asks nothing, and
its compiler leaves out what isn't used. So each kind of surface gets one of its own (`own_programs.h`), made on the player's computer while the game goes on, where the game is drawn finer than on the 3DS. At the 3DS's own size, in tests and in runs of a counted number of frames
the one for all draws, so that their pictures are the same each time.

- **A kind** is everything that the program chooses by and nothing else (`kind_of`): colors, textures and lights may be others. Over 7,241 pictures from all over the game there were 57, 10 in a picture on average and 19 at most. No list of them is kept: each is found as it is first drawn.
- **Until one is ready the one for all draws**, and nothing is missing from any picture. They are made one after another, in the order in which they were first drawn.
- **On a thread of their own.** It makes shaders and pipelines, lets go of its shaders, and calls the system's compiler: nothing else, no work for the card, no texture, no log, nothing of the game. It is given each job as a copy, and hands back the pipeline, which the thread that draws takes
  with its next draw. It ends before the card is let go of, after the one it is at.
- **What they are made from:** `tools/build_shaders.py` builds the same source a second time with 133 numbers in place of the questions (`choices.hlsli`). For Vulkan they are constants in the finished program, which are set in memory before SDL gets it. For Metal it is a text, and they are written before it. For Direct3D
  it is the source itself, and Windows' own compiler makes it (`d3dcompiler_47.dll`, from Windows' system folder alone).
- **Direct3D takes a pixel program of that compiler only beside a vertex program of the same**, so the vertex programs are made by it as well. They give the very same depths as the built ones: `own_pictures` looks at all 26.
- **If one can't be made**, the kind stays with the one for all, and the log says so once (`app.no_own_program`). Without that library there are none.
- `[view] own_programs = false` turns all of it off: no thread, nothing made.

**The pictures are the same but for single pixels.** Where a stage's color lies just on the edge between two whole 255ths, two compilers' sums may fall on either side, and it is cut down to the one or the other. A later stage's scale can make more of that 1. In play at 4 times: of 119 pictures of the Queen's fight, Area 7 and the surface 110 were the same to the byte, and in the others 27 pixels of 15 million were apart, each by 1 of 255.

What the card takes for a picture, M1 Ultra (Metal), in ms, the middle one and the 99th of 100. The sizes took turns in the same stretch of play:

| n | the Queen: one for all | their own | Area 7: one for all | their own | the surface: one for all | their own |
|---|---|---|---|---|---|---|
| 4 | 6.5, 9.6 | 1.6, 4.2 | 5.0, 7.8 | 1.3, 2.6 | 6.4, 7.9 | 1.7, 2.8 |
| 6 | 13.1, 19.1 | 2.6, 5.4 | 9.7, 17.4 | 2.0, 3.4 | 12.5, 15.1 | 2.7, 3.7 |
| 9, a 4K screen | 24.3, 34.6 | 4.6, 13.3 | 20.0, 31.0 | 3.6, 6.1 | 25.8, 32.7 | 4.9, 6.5 |

A whole step with all of the game's own work, by programs of their own, the middle one, the 99th of 100 and the longest: at 9 6.3, 7.6 and 8.3 in the Queen's fight, 6.6, 9.9 and 67.8 in Area 7, and 7.9, 9.9 and 10.6 on the surface; at 4 3.2, 3.4 and 3.7 in the middle. Two of Area 7's 1,105 steps took longer than the 33 that there are.

On an RTX 3090 Ti (Windows 11, driver 610.88), ten made-up draws over a whole 4K picture, for twelve kinds together: Direct3D 12 105.7 before and 14.4 after, Vulkan 83.4 and 8.5. The game itself wasn't timed there.

**How long one takes to make**, the middle one and the longest, with nothing kept by the driver: Metal 94 and 166 ms, Vulkan 34 and 57, Direct3D 12 37 and 140, of which all but 8 and 31 are the compiler. The drivers keep what they made, and the next run has each in a few ms; only Windows' compiler begins anew.
Forty made while the other thread drew a small picture every 12 ms or so: its longest took 5.7 ms on Metal, against 4.3 with nothing being made; 1.1 against 1.8 with Direct3D; 0.6 against 1.1 with Vulkan.

**SDL doesn't say whether another thread may make shaders and pipelines**, so this rests on its source, version 3.4.12. **To be looked at again with each new SDL:**

| | what is shared | where |
|---|---|---|
| all | nothing but the device's fixed fields | `SDL_CreateGPUShader`, `SDL_CreateGPUGraphicsPipeline` (`SDL_gpu.c`) |
| Vulkan | the tables of layouts, each behind a lock; what is let go of, behind `disposeLock`; the counts in a shader are atomic | `VULKAN_INTERNAL_FetchDescriptorSetLayout`, `VULKAN_INTERNAL_FetchGraphicsPipelineResourceLayout`, `VULKAN_ReleaseShader` (`SDL_gpu_vulkan.c`) |
| Direct3D 12 | nothing: each pipeline has a root signature of its own; a shader is only memory | `D3D12_CreateGraphicsPipeline`, `D3D12_INTERNAL_CreateGraphicsRootSignature`, `D3D12_ReleaseShader` (`SDL_gpu_d3d12.c`) |
| Metal | nothing: both only ask the `MTLDevice`, which any thread may | `METAL_CreateShader`, `METAL_INTERNAL_CompileShader`, `METAL_CreateGraphicsPipeline` (`SDL_gpu_metal.m`) |

Two more things rest on SDL there: that it has no way to give a program constants, and that Direct3D 12 looks no further into a program's bytes than their first four.

**Not checked:** cards of AMD and Intel, Linux, and the game itself on Windows with them.

## The shaders

Built ahead for all three systems and kept in the repository as `built_shaders.cpp`, and `built_own_shaders.cpp` with what the programs of their own are made from, so a build needs no shader tools. **To change one:** edit the source, then
`MSR_SHADER_TOOLS=<folder> python3 tools/build_shaders.py`. `trial_vertex` is none of the game's: the lights' test uses it to hand on normals. The folder holds `bin/dxc`, `bin/spirv-val` and `bin/spirv-cross`. `--check` says whether the file is as old as its sources.

### The same place in every program

A material that lies over a model (docs/effects.md) is drawn by another vertex program than the model's own, and then only where the depth is exactly the same. A shader compiler may join a multiplication and an addition in one
program and not in the other, and the last bit differs: the model would be speckled, flicker or not be seen. So all 26 vertex programs are held to the same steps:

- **In the source:** every step toward the place is `precise`, and dot products on the way are written out (`along`), since a mark on a dot product doesn't say how it is added up. The place itself carries `[[vk::ext_decorate(18)]]`,
  SPIR-V's Invariant. `precise` alone doesn't put that there. A value handed to a function as an argument can lose its mark, so it is named first.
- **For Vulkan** each step has NoContraction and the place Invariant.
- **For Metal** spirv-cross writes `[[position, invariant]]` and works out each marked step in a function that the compiler may not join with another. SDL compiles Metal source without `preserveInvariance` (3.4.16), so whether Metal
  heeds `invariant` there isn't certain; the steps don't depend on it.
- **For Direct3D** there is no mark for the place. Its steps are without `fast`, which is what allows a compiler to work them out another way.

The test `same_place` reads the Vulkan and the Metal form in `built_shaders.cpp`: the marks, and that 19 of the materials' programs take the very same steps, as do the three that can take the depth farther away. `tools/build_shaders.py`
looks at Direct3D's form as it builds, and stops at a step that is `fast` or a dot product. The pixel programs are as they were.

**Seen:** the dissolving in `effect_in_level` on an M1 Ultra (Metal). Against the programs before the marks, at most 24 of a picture's 96,000 points changed there, each by 1 of 255. **Not looked at:** the dissolving on Windows or Linux, so whether each driver there keeps to the marks.

### Limits

**At most 4 KB of numbers in one place.** SDL's Vulkan side shows a shader no more of each (`MAX_UBO_SECTION_SIZE`, SDL 3.4.12), so the lights' tables have a place of their own, filled exactly.

**No array read by a number in the shader.** The mixing first kept its sources in one. On an M1 Ultra (Metal) the alpha test then compared something other than the color it wrote,
in whole blocks of a picture and not each time: up to a third of a 240 by 240 picture showed that should not have. With each source under its own name, none did in 400 draws at each
of three sizes. Why isn't known.

## Tests

- `texture_decoder`, `draw_rules` and `ways_ready` need no graphics card. `ways_ready` reads the player's copy (`MSR_DUMP`).
- `model_at_rest` draws a model of the player's by the game's own code, without a window (`MSR_GPU_TESTS=1` and `MSR_DUMP`). It runs the original's program, from the player's shader file,
  on the same corners (`original_program.h`), works out from that what each pixel should be, and compares: depth, texture places, color, normal and view; for the model as it is, with its
  joints moved, with the program's other switches, and with depth by distance, alone and in fog. Something flat drawn after it shows which depth it left. `MSR_PICTURES`, a folder, keeps the pictures.
- `own_programs` needs no card: which draws are of one kind, and the thread with a made-up maker. `own_pictures` (`MSR_GPU_TESTS=1`) draws made-up kinds and shapes by every vertex program with the one for all and with their own: the same but for single pixels, and at the very same depth; whole pictures
  while they are made; and the card let go of in the midst of it. Both ran under ThreadSanitizer on a Mac (Metal) without a word, which sees our side alone.
- **A saved picture has no alpha** (`Image::save_png`). The draws leave one in the picture, which no screen looks at: a solid material writes whatever its last mixing stage gives, often a texture's alpha that means something else, like how much a place shines.
  Saved as it was, the file was see-through there. That is why Arachnus' back and veins looked white in a viewer with a white ground (MSR-101); the drawing was right. Other pictures saved before that can be wrong in the same way.
- `settings_renderer` draws made-up settings on the computer's own card, without a window, and compares with values worked out from the rules above. It runs only with
  `MSR_GPU_TESTS=1`; without it the ledger says it can't run, which isn't a pass.

### On other graphics cards

`settings_renderer` on 2027-01-01, with SDL 3.4.12's own release files. It reads 372 pictures back; llvmpipe was last asked when it was 366, without those that are drawn finer.

| System | Through | Card and driver | Checks that fail |
|---|---|---|---|
| Windows 11 | Direct3D 12, which SDL takes there by itself | NVIDIA RTX 3090 Ti, 610.88 | none |
| Windows 11 | Vulkan | the same | none |
| Linux (Ubuntu 24.04 in WSL) | Vulkan | llvmpipe, Mesa 25.2.8: the processor draws, no card | 40, all of one kind |

- **Direct3D and Vulkan on that card give the same pictures:** 371 to the byte, and in the other one two numbers are apart by 1 of 255.
- **SDL moves pictures in memory under Vulkan, while no window is open.** When a picture is made, SDL may mark others to be moved, and it moves them as the next work is submitted. What is sent up goes before the draws ("What a step costs"), so
  the draws are recorded by then and still go to the old place. The picture drawn 8 times as fine came out wrong that way, so that case has a card opened anew, where it is right. With a window open SDL does it only at the end of the work that
  shows the picture, so the game shouldn't meet it: from reading SDL's source (`VULKAN_Submit`, 3.4.12), not seen with a window.
- **The 40 are llvmpipe's.** Two of the cases blend between a texture's sizes where the share is log2(1.6), 0.678. It gives 0.64, half of a log2(2.56) taken as a straight line between 2 and 4, and the color is off by 10 of 255.
  The cases whose share is a round number are right there.
- **Vulkan's validation layer says nothing** about it. It was on under Linux alone, and it does speak up when a wrong viewport is put in. Direct3D's debug layer was on and silent too, but two mistakes put in on purpose didn't
  make it speak, so its silence says nothing.
- **The middle of a row may lie just between two texels**, and then each card takes the one it likes: llvmpipe another than the NVIDIA card in a quarter of one row. The test reads what it got there instead of working it out.

**How long finer pictures take there.** Made-up draws, each over the whole picture: six with six mixing stages, then the copies and the glow. In ms until the card is done, the middle one of 180 and the 99th of 100:

| n | RTX 3090 Ti, Direct3D 12 | RTX 3090 Ti, Vulkan | M1 Ultra, Metal |
|---|---|---|---|
| 1 | 0.6, 0.7 | 0.4, 0.5 | 1.2, 2.0 |
| 4 | 1.6, 1.8 | 1.4, 1.7 | 6.1, 6.7 |
| 9 | 6.1, 8.5 | 5.8, 7.1 | 26.1, 28.1 |

**Not checked:** an AMD or an Intel card, a real card under Linux, the game itself on any of these, and the window's own pictures (the swapchain).
