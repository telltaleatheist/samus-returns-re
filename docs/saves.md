# Saves

How the game is written into the player's file, and how that file is kept whole. The original read from the USA v0 `code.bin` with Ghidra and by disassembly on 2026-12-26. Ours: `src/game/engine/saving.h` (the request) and
`src/game/file/save_keeper.h` (the files). What is in a file: [blackboards.md](blackboards.md), "In a file".

## When

- **A new game** (`Game.SaveNewGame`, 0x228314, by 0x26C330) is saved at once.
- **At the ship** ([smart-objects.md](smart-objects.md)), at a save station (0x4051A0, not ported), and by the scripts' `Game.SaveGame("savedata", key, start point, same too)`: all by 0x26F074.

0x26F074 makes a checkpoint first ([checkpoints.md](checkpoints.md)) and ends a save that is still going on. It copies the sections that changed from the checkpoint to the last save, and seven values from the save's section `GAME` to
the profile's `SETTINGS`: for each of the three reserve tanks whether it is on and full, and whether the menu for amiibo is there. Then both boards are asked to be written (0x270D14, 0x2F722C), and the script function
`slots.SetDirtyByProfileID` is called with the profile's name.

## The files

A profile (`profile0` to `profile2`) is a folder. Each package of the two boards is a file in it, by the package's name in small letters with the ending `.bmssv`. A board without packages is one file: `game` for the last save, `pkprfl` for
the profile (0x26E958, 0x59FD80, 0x59FDD4). No file has a sum or a length, so a damaged one can pass as a good one.

**The original** has a thread that writes (0x11FB38, 0x3F8A04, 0x3F9ACC). Only packages that changed are written, each over the file that is there, and committed one by one. When it is done, the game's step hears of it
(0x2710F4, 0x116CB0) and calls whoever asked. After an error it calls `guicallbacks.OnASyncOpIOError` with the kind of the request and the status, and whoever asked isn't called.

## What ours does

The game's own files are the same, byte for byte, so a save can go either way. The rest is different, so that nothing that happens during a save costs the one before:

| In the folder `save` | What it is |
|---|---|
| `profile0/` | the last save: the game's files, and `check.txt`, ours |
| `profile0.before/` | the save before it |
| `profile0.new/` | a save that is being written; it is there only after a write that was cut off |
| `profile0.aside-1/`, ... | a save that was damaged, or came from the console, when newer ones took its place. Ours never deletes these |

`check.txt` has a line for each file with its CRC-32 and its length, and at its end one for itself.

**Writing.** All packages of both boards are written into `profile0.new`, `check.txt` first, and read back. Only if all of it fits does the save before go, the last become the one before, and the new one the last. Whatever stops in between, one whole
save is there. A folder is only ever deleted if `check.txt` is in it.

**Reading.** The first of these that is whole is taken: the last, one that was written but not yet put in its place, the one before. Whole means that all files fit `check.txt`, those that weren't asked for too. Without a `check.txt`, as with a save of the console's, it is enough that the
game can read each `.bmssv` file. If it isn't the last that is taken, the log says so. Reading changes nothing.

**When.** Ours has no second thread. The save is written in the step after the one it was asked in, and in that step whoever asked is told. Until then the game counts as saving (0x1348F0), as in the original. Before the program ends, or the PC
sleeps, a save that is waiting is written.

**At the title** each file shows the save that going on with it would take, by the same reading. The original reads the profile's file and `common` of each folder (0x3FA2D4, 0x3F9C1C), and what can't be read is shown as empty, so a new game
begins over it. In ours a file with a save of which none is whole says "Damaged save", and A on it does nothing. To use that file again, the player moves its folder out of `save`.

**If it fails,** the log says so, the script function is called as in the original, and the ship lets her go without the message that it has saved.

## Not ported

- Going on with a save from the title, copying one and erasing one (0x26C11C, 0x4AA350).
- Of what the title reads of a file (0x3F8B98): the gallery's numbers (0x3FA034), what of the menu was seen, and the amiibo's. Nothing in ours shows them yet.
- The scripts' `slots.SetDirtyByProfileID` is called, but no script with that table is in the game's files.
- What the original does with its devices after an error (from 0x116D88 on), and with the title of the save for the console.
- What a checkpoint doesn't keep, a save doesn't either: see [checkpoints.md](checkpoints.md).

Not checked: how long the original takes for a save on the console, and so how long it counts as saving.

## Tests

`save_0026F074` compares the request with the original's: all boards, and the order of what is called. `saves` is ours alone: a write is stopped after each of its steps, each byte of a save is changed and each length cut, and the same runs once on
the disk. `summarize_003F8B98` compares what the title takes from a save with the original's. `files_at_title` has a damaged save, one whose last is damaged and one without `check.txt` shown at the title, and presses A on the damaged one. `new_game_in_play` has a new game saved, and saved again at the ship, on the disk.
