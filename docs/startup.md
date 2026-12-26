# How the game starts

*Metroid: Samus Returns*, USA v0: everything from the first instruction (0x100000) to the first frame shown and the first sound. Addresses are
in the decompressed `code.bin`, loaded at 0x100000; sizes are in bytes. Names are ours unless quoted.

## In short

- The C runtime sets up memory and runs 1,204 static constructors. Then `main` (0x108E1C) does three things: set-up (0x1096C0), the
  main loop (0x112FA4) and shutdown (0x1091EC).
- By the end of the first frame **6,699 functions have run, 2,004 KB of code**. Half of that (1,019 KB) only registers classes, fields and
  names, which ours does with one small system (MSR-33).
- All the memory comes from **five fixed heaps** cut out of one 55.75 MB block, plus 256 KB for thread stacks.
- The first frame is a heavy one: it opens the main menu and loads the whole scenario behind it, so the menu needs most of the
  engine, the world and the graphics.
- The first sound is a music stream that the sound thread starts during that same first frame.

## How it was found, and what the marks mean

The game ran in the emulator (docs/emulator.md) with a one-time stop at each of the 22,797 function starts we know. Each function's first call
was written down in order, with its thread, caller and arguments: 6,815 functions up to frame 25. A second run stopped at every service,
file and heap request. Both were one boot with no save file, on an emulated New 3DS, and what a different boot would reach is not in the counts.

Marks: **R** = seen running, in this place in the order. **C** = the code was read as well. **?** = the address and order are sure, but what it does
is a guess from its strings, its callers or the objects it uses.

"New KB" is the code first reached during that step, including everything below it. Other threads run meanwhile, so a few KB can land in a
neighboring step.

## 1. The C runtime (0x100000, 36 bytes)

| step | size | what it does | checked |
|---|---|---|---|
| 0x100024 | 36 | clears the zeroed data, 0x770178 to 0x7CDF88 | R C |
| 0x108E54 | 84 | C library start: sets the float mode through 0x3021AC, then the locale (0x2185D8, 0x218620) | R C |
| 0x100084 | 12 | the SDK's own start, two calls: | R C |
| 0x111250 | 36 | the main thread's id, the address ranges for shared memory (0x10000000 to 0x14000000, and from 0x0E000000), an event | R C |
| 0x2FCEE8 | 72 | connects to the service manager (`srv:`) and registers the program | R C |
| 0x108EA8 | 72 | asks for the memory and makes the heaps (section 2) | R C |
| 0x104D30 | 36 | the static constructors (section 3) | R C |
| 0x100050 | 28 | a second table of start-up functions, which is empty | R C |
| 0x10006C | 24 | the SDK's applet start (section 4) | R C |
| 0x108E1C | 56 | **main** | R C |
| 0x2FE2D4 | 8 | ends the process, when main returns | C |

## 2. Memory

0x108EA8 takes everything the system gives the program, 56 MB (0x3800000), in two parts:

- **256 KB at 0x08000000** (0x109034): thread stacks. 0x1131C8 later cuts it into one part of 0x1D000 bytes and one of 0x3000 (0x126348).
- **55.75 MB at 0x30000000** (0x108F54), memory the GPU can read. The heap manager (object 0x770534, made by 0x13AE20) divides it.

0x51BBC4 makes the five heaps, each a standard "dlmalloc" heap (0x5976CC, ?). The manager keeps them in slots 0 to 4. In use was read from
the heaps' own block lists at frame 100, on the main menu:

| slot | range | size | in use | what for |
|---|---|---|---|---|
| 0 | 0x31880000 to 0x33440000 | 27.75 MB | 9.9 MB, 18,014 blocks | everything else |
| 1 | 0x33440000 to 0x33640000 | 2 MB | 0.6 MB, 9,954 blocks | Lua, and anything asked for with tag 0x06, 0x15 or 0x3E |
| 2 | 0x30000000 to 0x30480000 | 4.5 MB | 6 blocks | would be tried before slot 0, but a flag set as it is made (manager +0x79) turns that off. What clears it: not checked |
| 3 | 0x33640000 to 0x337C0000 | 1.5 MB | 0.6 MB, 2,067 blocks | the pool of names (string ids) |
| 4 | 0x30480000 to 0x31880000 | 20 MB | 11.6 MB, 6 blocks | whole pack files |

- **Slot 0's size is whatever is left over** (total less 28 MB); the other four are fixed.
- `0x19E928(size, tag)` is the game's `new`. **The tag is a category, not a heap**: 0x51BD54 only looks at the three tags above, and everything else
  goes to slot 0.
- **When slot 0 is full** the game does not carry on: 0x51BD54 calls five methods on every heap (a report, ?), then 0x10204C(-1), which looks like
  the C library's `exit` (?).
- The C library's `malloc` and C++'s own objects land in slot 0 too (the locale's blocks at 0x31880250).

**On the PC** the addresses don't matter, but the sizes may, if anything asks how much is left. Only the
frame function was seen to (0x112C1C, ?).

## 3. The static constructors

0x104D30 walks the table at 0x6FDF18: 1,204 entries, each an offset from its own address. **All ran, in table order** (checked against the run). The
functions in the table are 746 KB. They register the classes, fields and names, about one entry per source file (?).

| code family | entries |
|---|---|
| bosses | 249 |
| files we have no name for | 220 |
| shared AI | 167 |
| enemies | 157 |
| graphics | 97 |
| world | 69 |
| Samus | 67 |
| engine | 65 |
| SDK and C library | 45 |
| menus and HUD | 29 |
| camera | 17 |
| collision and navigation | 16 |
| sound | 6 |

- The first is 0x6A0BF0 (784 bytes); it makes the pool of names on its first use (0x1B2D94). The last is 0x107CEC.
- The largest are 0x603B8C (62,280 bytes, the engine's list of names), 0x623184 (20,076, the lower screen's menu) and 0x5F4704 (14,564).
- **The order can matter in one place**: a name's hash decides who it is, so of two names with one hash the first stays (docs/packs.md). A port that
  registers in another order gives the same result as long as no two names share a hash. Not checked for all names.
- Class registration itself is in docs/reflection.md.

## 4. The SDK before main (0x10006C) and at main's start (0x1131C8)

| step | size | what it does | checked |
|---|---|---|---|
| 0x100148 | 116 | turns on the service manager's notifications and starts the thread that waits for them | R C |
| 0x100298 | 200 | connects to the applet service (home button, sleep, other applets) as program 0x300 | R C |
| 0x100584 | 164 | starts the applet event thread | R C |
| 0x100378 | 84 | opens `ndm:u`, then tells the console's background network tasks to pause (0x1008B4, 0x10087C) | R C |
| 0x1131C8 | 416 | main's first call: | R C |
| 0x100748 | 142 | takes over the screen from the home menu | R ? |
| 0x1263B0 | 140 | the thread stack memory's bookkeeping | R C |
| 0x100E80 | 20 | asks for 30% of the second core for this program | R ? |
| 0x1261D0 | 192 | opens `fs:USER` | R C |
| 0x126290, 0x12630C | 40, 60 | sizes the RomFS tables and mounts the RomFS as `rom:` | R C |
| 0x126348 | 104 | the two stack areas (section 2) | R C |
| 0x101000 | 44 | `srand(0)`, called again near the end of set-up | R C |

**The three threads docs/timing.md left open** are all the SDK's, and none runs game code:

| thread | made at | what it does | checked |
|---|---|---|---|
| start 0x1264A4, priority 0x18 | 0x100148 | waits on the service manager's notification signal (0x1003F8) and hands each to its handler (0x1008EC). Asleep otherwise | R C |
| start 0x100BA0, priority 0x2F | 0x100584 | waits on three signals from the applet service (home button, sleep and the like). The main loop reads the result | R C |
| start 0x105D8C, priority 0x2A | 0x105FD8 | **the second stick**: opens `ir:USER`, reads 6-byte packets (0x105AF0), and stores two stick axes, buttons and the battery | R C |

The first two have no part in a port. The third is an input device, made only on a New 3DS: a second stick on a modern controller takes its place.
docs/input.md has what the game does with it.

## 5. Services, in the order they are opened

Every service is opened by 0x2FD6F4, except `srv:` itself.

| service | for | opened from |
|---|---|---|
| `srv:` | the service manager | 0x100218 |
| `APT:A` | applets; opened and closed again for each request, twice per frame too | 0x2FE404 |
| `ndm:u` | background network tasks | 0x100378 |
| `fs:USER` | files | 0x1261D0 |
| `dsp::DSP` | sound | 0x426114, from 0x59ACA8 |
| `cfg:u` | the console's settings, first asked by the sound (?) | 0x2FF044, from the same |
| `gsp::Gpu` | graphics | 0x1AE03C, from 0x153154 |
| `hid:USER` | buttons, circle pad, touch | 0x1264B8 |
| `ir:USER` | the second stick, ZL and ZR, opened twice | 0x305234 |

NFC, for amiibo, was not opened by the first frame.

## 6. Set-up (0x1096C0, 748 bytes)

Main hands it to 0x109CA0 (372 bytes), which first calls 0x1131C8 and makes a small list object. Then, in this order:

| step | size | new KB | what it does | checked |
|---|---|---|---|---|
| 0x113818 | 104 | 0.1 | the clock, `*0x76F368` (docs/timing.md) | R C |
| 0x11262C | 956 | 19.6 | the file devices, then the system packs (section 7); starts the pack loader thread | R C |
| 0x113BD4 | 52 | 0.3 | table at `*0x76F220`, used by script bindings and scenario loading, emptied by 0x10C53C | R ? |
| 0x113EC8 | 52 | 0.4 | object at `*0x76F2F0`; one other function uses it | R ? |
| 0x113CB4, 0x10FFC0 | 52, 136 | 1.2 | the save data object, `*0x76F258`, and its thread ("SaveDataThread") | R C |
| 0x113A30, 0x51CE10 | 24, 4 | 21.5 | sound: the player at `*0x76F340`, the DSP, 4 stream threads and 2 sound threads | R C |
| 0x113E60, 0x113880 | 52, 432 | 12.7 | the game's own sounds and music, `*0x76F2C8`; reads the sound tables | R ? |
| 0x110E94 | 64 | 0.1 | object at `*0x76F328` with two names | R ? |
| 0x113E94, 0x112ED4, 0x16C8BC | 52, 192, 140 | 1.1 | the resource manager, `*0x76F2D8`, and its first folder, "maps/textures/" ([resources.md](resources.md)) | R C |
| 0x113B28, 0x113A48 | 156, 224 | 80.9 | the renderer, `*0x76F360`: opens the GPU, its memory and interrupt thread, the two screens, the default scene and light | R C |
| 0x1129E8 | 408 | 6.0 | reads the 50 shader files in `system/shd` whose names begin with `mp_` | R C |
| 0x113EFC | 52 | 0.1 | object at `*0x76F300`, used by menus, Samus and scripts | R ? |
| 0x113654 | 112 | 8.4 | input: buttons, the second stick, NFC's object (docs/input.md) | R C |
| 0x113F30, 0x1289DC | 52, 140 | 0.2 | object at `*0x76F308` with "Title" and "Description" | R ? |
| 0x113DC0, 0x1107A4 | 56, 72 | 0.3 | the game's view of the input, `*0x76F298`; 0x1107A4 connects the two | R ? |
| 0x10C450 | 236 | 17.5 | **Lua**: makes the state (0x1142C8) and adds the engine's types, `Game` and the blackboards (docs/lua.md) | R C |
| 0x1137D4 | 68 | 0.3 | restarts the clock | R C |
| 0x113CE8, 0x110524 | 52, 20 | 1.7 | object at `*0x76F268`, used by script bindings and world code | R ? |
| 0x10DF68 | 3168 | 34.4 | makes the game object, `*0x76F314` ("GameManager") | R C |
| 0x10D6B8 | 2224 | 335.6 | starts it (below) | R C |
| 0x12F7F4 | 508 | 1.9 | loads the player's packs, `packs/players/samus.pkg` | R C |
| 0x10F86C | 816 | 30.3 | a block of fixed-size pools, `*0x76F31C`, 0x26C44 bytes | R ? |
| 0x113C48, 0x113E2C | 56, 52 | 0.3 | arenas for enemies (`*0x76F238`), effects in the world (`*0x76F2A4`) | R ? |
| 0x12F7C8 | 44 | 0.0 | asks for the mode "MAINMENU" | R C |
| 0x109E74 | 9560 | 16.9 | registers type descriptions: 646 small functions first run here | R ? |
| 0x113D1C, 0x11066C | 52, 172 | 1.3 | the scenario's lighting and fog blend, `*0x76F28C` | R ? |
| 0x113C80 | 52 | 0.7 | the sub-area manager, `*0x76F240` | R ? |
| 0x111784, 0x111428 | 1812, 860 | 96.9 | the menu system, `*0x76F32C` ("GUIManager"), and its Lua scripts | R C |
| 0x113D50 | 52 | 0.1 | object at `*0x76F290`, used by the modes and scripts | R ? |
| 0x113DF8, 0x110918 | 52, 1404 | 18.1 | the loading screen, `*0x76F2A0`: the elevator, hatchling and teleporter models | R C |
| 0x1131B8, 0x1131A8 | 16, 16 | 0.2 | two callbacks for the main loop, 0x113BC4 and 0x11FAF0 (the second waits for a save in progress, ?) | R C |

**Starting the game object** (0x10D6B8; docs/game-object.md has the object itself). New KB in brackets:

1. 0x11F844 [3.1]: the text file for the console's region and language, one of eight.
2. 0x1A5820, 0x11E3E0 [246.8]: the class registry; walks the class list and registers every class with its fields (docs/reflection.md).
3. 0x133C60 [22.5]: the balance file, `system/tunables/tunables.bmtun`.
4. 0x15D4F0 with 0x11E314: whose turn it is to attack ([attacks.md](attacks.md)). 0x1377A0, 0x12355C [21.9]: the drops and their pictures ([drops.md](drops.md)).
5. The modes, each an object with a name: "INGAME", "MAINMENU", "INGAME_MENU", "MAP_MENU", "CUTSCENE", "CREDITS", "INTROLOGOS", "RECOVERY", "LOADING"; also
   the cutscene manager (0x11F27C) and the screen fade.
6. 0x134F7C [34.9]: the script host runs the start-up scripts: init, scenario, camerafxpresets, cutscenes, husks, enemies, sound.

After set-up, 0x10915C (144 bytes) handles a start argument, with "samus" and "StartPoint0" as its defaults. Nothing new ran in it.

## 7. The first files

| when | file | asked by |
|---|---|---|
| set-up | `system/files.toc`, then `packs/system/system.pkg`, `system_discardables.pkg` and `system/pkg/pack_sets.bpsi` | 0x11262C |
| set-up | the 50 shaders for materials | 0x1129E8 |
| set-up | `system/localization/us_english.txt` | 0x11F844 |
| set-up | `packs/players/samus.pkg` | 0x12F7F4 |
| set-up | 15 menu scripts, `gui/scripts/guimanager.lc` first | 0x111428 |
| frame 1 | the menu's textures, and the script that lays out the main menu | 0x1302DC |
| frame 1 | the save: two files under `data://profile0/`, on the save thread | 0x11FB38 |
| frame 1 | the packs of scenario `s010_cockpit`, the scene behind the menu | 0x116450 |
| frame 1 | the music stream `sounds/streams/maps/spaceship_ms01.bcwav`, on the sound thread | 0x59A350 |

These are the loose files the game opens. Everything else, the start-up scripts and the tunables included, comes out of the packs in memory.

## 8. The main loop to the first frame and the first sound

0x112FA4 (516 bytes) calls the frame function until an exit is asked for. After each frame it checks the home button, sleep and exit. The frame
function, 0x1099AC (756 bytes), is described in docs/timing.md. What its first pass reaches:

| step | size | new KB | what it does | checked |
|---|---|---|---|---|
| 0x13C608 | 304 | 1.0 | the clock's step | R C |
| 0x146318, 0x110718 | 372, 64 | 4.9 | sub-areas; the lighting and fog blend | R ? |
| 0x113760, 0x1136C4 | 116, 116 | 6.1 | input | R C |
| 0x121FD8 | 196 | 1.5 | a callback the input step makes | R ? |
| 0x13EFC8 | 52 | 0.1 | starts the scene | R ? |
| **0x10C688** | 2748 | 419.9 | the game's step; in the first frame: | R C |
| 0x126DE4 | 644 | 25.3 | the menu system's step | R ? |
| 0x1302DC | 360 | 123.8 | enters the mode "MAINMENU" and builds the main menu | R ? |
| 0x116450 | 2144 | 251.2 | loads the scenario behind the menu, nearly all in 0x130790 (7,684 bytes) | R C |
| **0x112B80** | 156 | 71.1 | the draw, in three parts: | R C |
| 0x12BAB0 | 92 | 8.4 | gets the frame ready | R ? |
| 0x12BA84 | 44 | 60.8 | draws the scene and the menus | R ? |
| 0x12BB0C | 56 | 1.8 | shows it, through the frame limiter 0x156450 | R C |

- **The first frame shown** is frame 1's, at 0x156450. What is on it was not looked at.
- **The first sound**: the sound thread opens the music stream (0x59A350) and turns on two voices for it (0x42A9C4, called from 0x598F84), before frame 1
  is shown. The DSP side picks them up in frame 2 (0x429780).
- **A caution for tests**: the save, the packs and the music load on other threads, so how the frames and the loads line up depends on the machine. Our port
  needs a fixed order (docs/timing.md, threads).

## 9. What to port first

The 2,004 KB by who will replace or port it:

| group | functions | KB | what happens to it |
|---|---|---|---|
| static constructors, class and type registration | 2,903 | 1,019 | replaced by one hand-written system (MSR-33) |
| SDK and C library | 909 | 113 | replaced by the platform layer; the C library's math kept to the bit (MSR-36) |
| Lua | 167 | 48 | the official source with the game's changes (MSR-37) |
| the game's own code | 2,720 | 824 | ported |

The order below is chosen so that each story's test needs only the rows above it. KB is what start-up reaches of each, not the whole family,
and it was sorted by the step that first reached it, so take it as a guide. "New" means no story exists yet: the titles are suggestions.

| # | family | KB | needs | story |
|---|---|---|---|---|
| 1 | heaps and `new` with its tags, names (string ids), strings, lists | 3 | - | MSR-36 has names and memory; the rest new |
| 2 | file devices and packs | 13 | 1 | MSR-35 |
| 3 | class registry, type registration, the class list | 1,019 replaced | 1 | MSR-33 |
| 4 | the tunables file | 23 | 2, 3 | new |
| 5 | Lua, then the script host and the engine's types in it | 48 + 14 | 1, 2, 3 | MSR-37; the host new |
| 6 | the clock, the main loop, the frame function, the callbacks | 2 | 1 | new; follows docs/timing.md |
| 7 | input: the raw devices, then the game's view of them | 2 | 1, 6 | MSR-31; the game's side new |
| 8 | the game object, its modes, the text file, item drops | 64 | 3, 4, 5, 6 | new, 3 stories or so |
| 9 | graphics: device, scene, resources, shaders | 50 | 2 | new, under MSR-8, with MSR-2 |
| 10 | the menu system and its Lua side | 90 | 5, 7, 9 | new, under MSR-14 |
| 11 | sound: the player, streams, the game's sounds | 30 | 2, 5 | new, under MSR-15, with MSR-32 |
| 12 | the loading screen, lighting and fog blend, pools, small objects | 55 | 8, 9 | new |
| 13 | the save data object and its thread | 1 so far | 2, 8 | new, under MSR-5 |
| 14 | the main menu's screens | 146 | 10, 11, 13 | new, under MSR-14 |
| 15 | the scenario load: entities, components, collision, cameras | 242 | 3, 8, 9 | new, under MSR-13 and MSR-9; the largest, cut in [level-loading.md](level-loading.md) |
| 16 | the draw | 59 | 9, 15 | new, under MSR-8 |

- **Rows 1 to 6 can be tested without a picture**, against the original in Unicorn or against heap and object contents read in the emulator.
- **A first visible goal** is the main menu without its background: rows 1 to 14, about 490 KB, before the scenario load.
- The remaining 33 KB is the rest of the frame's code (0x10C688 and its small steps), and it goes with row 8.
- There is no function inventory in the repo yet (MSR-21), so these families are not marked in it. The story column above is what goes there.

## Not checked

- Steps marked "?".
- A boot with a save file, a start from the home menu after sleep, and another region or language.
- What turns heap slot 2 on, and what the game does when a heap is full.
- The GPU's own memory: how much is asked for, and where.
- How long each step takes: the emulator can't tell (docs/emulator.md).
