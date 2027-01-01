# The emulator reference (tests only)

A 3DS emulator runs the player's own dump, so we can watch what the original really does: stop it at an address, read its memory, see
which code writes a value. It is a test tool and is never part of the game. What it saves (memory, screenshots, save states) comes from the
game, so it never goes into git.

## What we use

A Link Between Worlds (ALBW) built the tool, and we use it from its own checkout, unchanged: its patched build of Azahar 2127.1 and
`tools/emu_probe.py`. The manual is ALBW's `docs/emulator.md`: `serve`, `run`, `shot`, `stop`, drive scripts, and what the patch changes. This page has only
what differs for Metroid: Samus Returns.

## Setting it up

**Write the settings before the first start.** An empty home gets Azahar's defaults: sound, and the graphics card. The file is
`<home>/Library/Application Support/Azahar/config/qt-config.ini`. Each key needs its `\default=false` line beside it, or Azahar ignores the value:

| section | key | value |
|---|---|---|
| `[Audio]` | `output_type` | `1` (no sound) |
| | `input_type` | `1` (no microphone) |
| | `volume` | `0` |
| `[Data%20Storage]` | `nand_directory`, `sdmc_directory` | `<home>/Library/Application Support/Azahar/nand/` and `.../sdmc/` |
| `[Debugging]` | `use_gdbstub`, `enable_rpc_server`, `deterministic_async_operations` | `true` |
| | `gdbstub_port` | `24789` |
| `[Renderer]` | `graphics_api` | `0` (software) |
| `[System]` | `init_clock`, `init_time` | `1`, `946681277` (a fixed clock) |
| `[UI]` | `firstStart` | `false` |

The two storage folders are full paths: change them when the home moves. `log/azahar_log.txt` in the home lists the settings really in use (`Renderer_GraphicsAPI:
Software`, `Audio_OutputType: 1`).

The environment, on every command:

| variable | value |
|---|---|
| `ALBW_EMU` | the patched `azahar` ALBW built, not the released one, which has no offscreen mode |
| `ALBW_EMU_HOME` | **our own** home folder, never ALBW's |
| `ALBW_DUMP` | the decrypted dump of Samus Returns, read only |
| `QT_PLUGIN_PATH` | the plugins of the Qt it was built with |
| `QT_QPA_PLATFORM` | `offscreen` |
| `ALBW_EMU_DRAW_EVERY` | `60` for driving into play; leave it out when the picture itself matters |
| `PYTHONDONTWRITEBYTECODE` | `1`, so nothing is written in ALBW's checkout |

## Running it

Our debugger port is **24789** (ALBW's is 24689), given with `--port` on `serve`, `run` and `stop`. `emu_probe.py` below is ALBW's.

```
# boot, stop at the game's main and at its frame function, save some memory, and end the emulator
emu_probe.py run --port 24789 --break 0x00108E1C --break 0x001099AC --hits 2 --dump 0x00700000:0x1000 --out <scratch>

# boot to the title screen, with a screenshot
emu_probe.py run --port 24789 --script tools/emu_drive/to-title.txt --out <scratch>

# keep one running, play into the first area, then look around in it
emu_probe.py serve --port 24789 --idle-minutes 15
emu_probe.py run --attach --port 24789 --script tools/emu_drive/to-gameplay.txt --out <scratch>
emu_probe.py stop
```

- **The scripting port, UDP 45987, is fixed and only one emulator can hold it.** Check who has it before every command (`emu_probe.py` does).
  If ALBW holds it, wait. Never stop an emulator that isn't ours.
- **Always `stop` when done**, and check that the PID is gone. A forgotten game runs at full speed.
- Never `--window`. Run it under `nice -n 20`; it used 1.1 to 1.7 GB of memory.

## What works

- **Stops** at code addresses, from the game's first instruction.
- **Joining a game in progress**: connect to the debugger port, ask `?`, set stops, and detach with `D`. The game runs on, with no reset.
- **Write watchpoints** (`Z2,<address>,<size>`). The stop names the address written and the code that wrote it. `emu_probe.py run` has no option for
  them; use its `Gdb` class.
- **Reading memory without stopping**: request 1 on the scripting port takes an address and a size. Use this for anything about timing: a stop
  every frame makes the emulated frames longer (mostly 83 ms and up, instead of 33).
- **Reading the clock**: the clock object is at `*0x76F368`, and `dt` is at +0x28 (docs/timing.md).
- **A new game** needs no save.
- **The graphics commands** of whole frames: `tools/gpu_capture.py save <folder>` while the emulator runs, then `count`. It stops at the request queue
  (0x1AE170) and once a frame (0x156450). `ALBW_TOOLS` names the folder of ALBW's `emu_probe.py`. What was found is in docs/graphics.md.
- **The home may hold a save** from an earlier run. The title's first taps then open that file's menu, not a new game.
- **Any place of the game, in minutes:** ours writes saves in the original's own format. Go to a start point in ours, give Samus what she needs, save, and put the save's three files into `profile0` of the title's
  save folder in the emulator's scratch home. The original's "Continue" then leads there. Ours shows her items in full only after going on with a save too, so do that before comparing.
- **Save states**, saved and loaded. After loading one, attach the debugger again and detach it; then the game goes on and screenshots answer.
- **Moving Samus:** stop the game with the debugger and write her place. Writes through the memory requests while it runs didn't take.
- **An ability's button** acts as it is let go, so tap it.
- **A fast emulator and a slow one:** with one frame drawn in 60 the game runs fast enough to record numbers and to save a state shortly before a moment. With every frame drawn it goes at some 3 steps a second; load the state there and take the picture.
- **Calling a function of the original:** stop at 0x13C608, once a step, set `r0` and on, `lr` to that address and `pc` to the function, go on until it stops there again, and put all registers back. So an attack can be chosen, or a creature hurt. Not while a scene plays: one such call crashed the game.
- **What if:** stop where a finished command list is queued (0x1AE170), change a word in it and look at the picture. That told what a texture that is off gives ([renderer.md](renderer.md)).
- **A look at the camera:** its field, place and direction can be read from memory and set beside ours. That says whether two pictures may be compared at all.

## What doesn't, or wasn't tried

- **The cartridge save file** can't simply be copied in: the emulator keeps saves as loose files, not as a cartridge image. Saves that ours wrote can be (above).
- **Every screenshot with one frame drawn in 60**: some came out blank or in one flat color. Take another, or draw every frame.
- **Real timing**: the emulator doesn't time a 3DS's processor and graphics, so it can't show where the original slows down. That needs a console.

- **The credits, called by the debugger: don't.** `ShowEndGameCredits` (0x234A08), called from another level (Ridley's save station), crashes the emulator itself in its software renderer as they begin. Twice, the same way; the cause wasn't found.
- **Ridley's death: don't.** From a kept state of his third stage, with his life set to 1 and shot by Samus, the game went on by itself for more than a minute, he was gone from the level, and then the emulator crashed ("Unhandled EXC_BAD_ACCESS"), once. No function was called by hand. **A guess:** it is the credits' level again, which comes after his last scene. So `ridley4` was never seen there.
- **After a crash, read its report before starting again** (`~/Library/Logs/DiagnosticReports/azahar-*.ips`): it names the part that failed. Each crash also puts a window in front of whoever sits at the Mac, unless a small library loaded into the emulator ends it quietly at the signal. Then there is no report either.
- **Reading while the game loads** answers with errors or old addresses. After a state is loaded the game stands still until a debugger has been attached and has let it go on.

## Checked (2026-12-24)

- Boot to the title screen, both with every frame drawn and with one in 60.
- `run` with an emulator of its own: stopped at 0x108E1C and then 0x1099AC, 11 seconds in all, and the emulator was gone afterwards.
- `tools/emu_drive/to-gameplay.txt`, once from boot, with an emulator of its own: it ended with Samus walking on her ship. `to-title.txt` is that
  script's first two steps and wasn't run apart.
- The results on the frame time, the threads and the visibility flag are in docs/timing.md.

## Our pictures beside the emulator's (2026-12-29)

Seen in pairs: the surface, Area 1's elevator, four places of Area 6 (dark, water, two with lava), the Phase Drift, and the first Gamma's scene up to the fight's begin. The emulator isn't a console.

- **The same:** where Samus stands, and the camera, to a few tenths of a unit. In the Gamma's scene the camera takes the same way. The colors, water, lava, sky, glow and effects look alike.
- **The arm cannon** has the beam's color in both, seen in the Gamma's scene with the Power Beam.
- **The panels' lock:** in an elevator of Area 6 the original's lower screen is dimmed, as is ours ([menus.md](menus.md), "The lock of the panels").
- **Explained since:** ours was a little brighter, in three places by about 2 of 255 without the glow and by some 5 with it. In the emulator each mixing stage cuts down to whole 255ths, and ours does so too now ([renderer.md](renderer.md), "Mixing colors").
- **The emulator's own:** the glow in blocks of 8 by 8, speckled textures, and a picture one row lower.
- **Another step, not a difference:** creatures, sparks and the flicker of light in the Gamma's scene.

**Ridley and the Queen's inside (2026-12-30):** [ridley.md](ridley.md), "Beside the original", and [queen.md](queen.md). Colors, places and effects look alike in 32 pairs. The Queen's glowing skin was missing in ours and is there now.
Samus's cannon was yellow in some of ours and green in the original. That was the test: with the same beams (ice and plasma), a save that is gone on from puts the Plasma Beam in her hand, whose color is green, but beams given by `Game.SetItemAmount` alone leave the Power Beam there, whose color is yellow. An item's own script also calls `Game.OnPrimaryGunsPropertiesChanged`, and so do the tests with Ridley now. Of the scenes only the Baby's intro names a gun of its own for the cannon, the ice beam; in Ridley's it is that of the gun in her hand.
