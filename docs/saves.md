# Saves

How the game is written into the player's file, and how that file is kept whole. The original read from the USA v0 `code.bin` with Ghidra and by disassembly on 2026-12-26. Ours: `src/game/engine/saving.h` (the request) and
`src/game/file/save_keeper.h` (the files). What is in a file: [blackboards.md](blackboards.md), "In a file".

## When

- **A new game** (`Game.SaveNewGame`, 0x228314, by 0x26C330) is saved once its first level is there. So the title shows a new game as a game from its first moments on, though it was never saved at a ship: at `StartPoint0`, with 99 energy. Going on with it is beginning again.
- **At the ship** ([smart-objects.md](smart-objects.md)), at a save station (0x4051A0), and by the scripts' `Game.SaveGame("savedata", key, start point, same too)`: all by 0x26F074.

0x26F074 makes a checkpoint first ([checkpoints.md](checkpoints.md)) and ends a save that is still going on. It copies the sections that changed from the checkpoint to the last save, and seven values from the save's section `GAME` to
the profile's `SETTINGS`: for each of the three reserve tanks whether it is on and full, and whether the menu for amiibo is there. Then both boards are asked to be written (0x270D14, 0x2F722C), and the script function
`slots.SetDirtyByProfileID` is called with the profile's name.

## The files

A profile (`profile0` to `profile2`) is a folder. Each package of the two boards is a file in it, by the package's name in small letters with the ending `.bmssv`. A board without packages is one file: `game` for the last save, `pkprfl` for
the profile (0x26E958, 0x59FD80, 0x59FDD4). No file has a sum or a length, so a damaged one can pass as a good one.

**The original** has a thread that writes (0x11FB38, 0x3F8A04, 0x3F9ACC). Only packages that changed are written, each over the file that is there, and committed one by one. When it is done, the game's step hears of it
(0x2710F4, 0x116CB0) and calls whoever asked. After an error it calls `guicallbacks.OnASyncOpIOError` with the kind of the request and the status, and whoever asked isn't called.

## What ours does

The game's own files are the same, byte for byte, so a save can go either way. Only with gift bags (`[gifts] bags`, off by itself) the last save has one section more, `GIFT_BAGS` ([gift-bags.md](gift-bags.md)). The rest is different, so that nothing that happens during a save costs the one before:

| In the folder `save` | What it is |
|---|---|
| `profile0/` | the last save: the game's files, and `check.txt`, ours |
| `profile0.before/` | the save before it |
| `profile0.new/` | a save that is being written; it is there only after a write that was cut off |
| `profile0.aside-1/`, ... | a save that was damaged, or came from the console, when newer ones took its place. Ours never deletes these |
| `profile0.erased-1/`, `profile0.erased-1.before/`, ... | a game that was erased, or that a new game or a copy took the place of, and the save before it. Ours never deletes these either |

`check.txt` has a line for each file with its CRC-32 and its length, and at its end one for itself.

**Writing.** All packages of both boards are written into `profile0.new`, `check.txt` first, and read back. Only if all of it fits does the save before go, the last become the one before, and the new one the last. Whatever stops in between, one whole
save is there. A folder is only ever deleted if `check.txt` is in it.

**A new game over another** ([menus.md](menus.md), "A new game over a file"). The old game stays where it is until the new one is saved for the first time, once its first level is there. The new save is written beside it and read back; then `profile0.before` becomes
`profile0.erased-1.before`, `profile0` becomes `profile0.erased-1`, and the new one takes its place. The number is the first that is free. If one of these moves can't be made, those before it are taken back, the log says so, the old game is still in the file, and the next save tries again. These folders are only
ever moved, whole. The original writes over the old save.

**Erasing** ([menus.md](menus.md), "Erasing a file"). Nothing is deleted. All that is there of the file goes to the next free number: `profile0.before` to `profile0.erased-1.before`, `profile0.new` to `profile0.erased-1.new`, and `profile0` last. So nothing old comes back in a file that was erased. If one of the moves
can't be made, those before it are taken back, the log says so, and the title still shows the file. The original deletes the save (0x26D2C4).

**Copying** ([menus.md](menus.md), "Copying a file"). The newest whole save of the one file is read and written as the other's, file by file the same: into `profile1.new`, read back, and only then put in its place. What was in that file is set aside first, as by a new game. If anything fails, what was moved is
moved back and the new folder is taken away, so both files are as they were, and the log says so. The save before (`.before`) is not copied. The original writes the copy over what is there (0x26BF10, 0x2F73BC).

**To get an old game back:** close the game and open the folder `save`. If the file is in use again, give its folders another name first (`profile0` and, if it is there, `profile0.before`). Then rename `profile0.erased-1` to `profile0`, and `profile0.erased-1.before`, if it is there, to `profile0.before`. If there are more numbers, the dates of the folders
tell which is which. `profile0` is the first file on the title, `profile1` the second, `profile2` the third. To have the space back, delete the folders with `erased` in their names.

**Reading.** The first of these that is whole is taken: the last, one that was written but not yet put in its place, the one before. Whole means that all files fit `check.txt`, those that weren't asked for too. Without a `check.txt`, as with a save of the console's, it is enough that the
game can read each `.bmssv` file. If it isn't the last that is taken, the log says so. Reading changes nothing.

**When.** The bytes of the save are gathered in the step after the one it was asked in. From then on a thread of ours writes them while the game goes on, as the original's does, and the step that finds it done tells whoever asked. Until then
the game counts as saving (0x1348F0): menus hear no buttons unless they pause the game, the station or the ship holds her, and its sign and sound go on. A second save waits until the first is written, and so does whatever reads, erases or copies
a save, goes back to a checkpoint, ends the program or lets the PC sleep.

### The thread

`src/game/file/save_writer.h`, made with the first save and kept until the program ends. It is on only in the program with its window: tests, recordings and runs of a counted number of frames write at once, in one step, so that they go the same way each time.

- **What it is given** is its own copy: the folder's name, each file's name and bytes, and whether what is there is set aside for good. What changes in the game afterward isn't in the save.
- **What it does** is the same writing as above, in the same order, so a crash or a power cut leaves what it left before.
- **What it reaches:** `SaveKeeper::write` with `look`, `proven_by`, `set_aside`, `set_all_aside`, `clear` and `move_back`; `name_hash`, which is only a sum over the bytes; and the folder of the saves (`SaveFiles` in `src/platform/fs/storages.cpp`, whose one member is the
  folder's name and never changes) with `write_whole_file` and `read_whole_file`. Those call SDL's functions for files, which its headers allow from any thread. It makes no string id, writes nothing to the log and sees no board, script or other part of the game.
- **Whether the game can read a file** it can't look at, as that makes string ids, which are for one thread ([string-ids.md](string-ids.md)). So the game looks at the bytes before it hands them over, and the thread, as it reads them back, at their sums in `check.txt`.
- **Still written at once, by the game:** a save over one that has no `check.txt`, which is one of the console's, since only the game can tell whether that is whole. It happens once for each. And the profile's file alone (the options, the gallery, new ways to play, gifts), as the rest of
  the last save is read first for it. If the system gives no thread, all of them.
- **If something fails there,** or is thrown, as for want of memory, the save has failed, and that is told like any other.
- **A disk that never answers:** the game goes on and counts as saving for good, so a station or the ship doesn't let her go. Whatever waits for the save, quitting too, waits with it, as it did before there was a thread. There is no time limit, as none could tell a slow disk from a dead one, and
  giving up would leave a save half written.

**On Windows** a file that another program has open can't be moved or deleted, nor can its folder be moved, and a virus scanner opens each new file for a moment. So there each move, deletion and reading that fails is tried again, six times within a third of a second
(`try_for_a_moment` in `src/platform/fs/whole_file.h`; the settings and the player's texts are written with it too). Without that, a file of the last save held for 60 ms made the save fail. One that is held longer does so still: the failure is told, a whole save is there, and the next save works.
Anywhere else a move is tried once, as an open file is in nobody's way.

**How long it takes.** On a Mac's own disk about 20 to 40 ms from the request on, for three files of up to 36 KB in all. Much of it is waiting until the disk has each file for good. Measured in `new_game_in_play`, five saves each, the longest that saving held up one step:

| | at once | by the thread |
|---|---|---|
| the Mac's own disk | 34 ms | 0.13 ms |
| made slow: 100 ms more for each file written, moved or folder removed | 757 ms | 0.12 ms |

On the slow one the game went on for 31 to 42 steps while it saved. No really slow disk was measured.

**At the title** each file shows the save that going on with it would take, by the same reading. The original reads the profile's file and `common` of each folder (0x3FA2D4, 0x3F9C1C), and what can't be read is shown as empty, so a new game
begins over it. In ours a file with a save of which none is whole says "Damaged save". A opens it, and there it can only be erased, which sets it aside like any other. Then a new game can begin in it. Another file can be copied over it, after the same two questions as over a good one; it can't be copied itself.

**If it fails,** the log says so, the script function is called as in the original, and the ship lets her go without the message that it has saved.

## Going on

In the original each file is read by the thread, and what follows is called when it is done. Ours reads at once.

- **As the title's file is opened** (0x26C11C, then 0x26FFB4) all five boards are emptied, and the profile's is read from its package. If that fails, no profile is chosen.
- **As a new game is begun over a file** (0x4A94C0) the last save is read with it. Then `Scenario.OnLoadGameFromSaveData` is called, and the save becomes the checkpoint and the game now, with its time. The script of a new game empties all of that but `GAME_PROGRESS`: how far each area ever was, by which the title's gallery shows its images. So those stay with the file, and a new game only adds to them.
- **As the game starts** (state 34 of the menu) the same is done again, then the mode INGAME is asked for and the last save read (0x26FA3C, 0x270928).
- **With the save** (0x271264): the seven values of the reserve tanks and amiibo go back from the profile's `SETTINGS` to the save's `GAME`, false where there is none. The save becomes the checkpoint, and the script function
  `Scenario.OnLoadGameFromSaveData` is called. Then (0x27067C) Samus is taken out of the level, the checkpoint becomes the game now, and the rest is what happens after her death too: the checkpoint's level is asked for ([checkpoints.md](checkpoints.md)).
- **If the save changed since the title,** because someone worked in the folder: the original asks for the mode even so, and with a file it can't read waits for good. In ours, Continue first reads the three files again. If the chosen one is gone,
  damaged or another one, the menu goes back to the files and shows them as they are now.

### What stops working at the place

The station holds her at first, with its platform down, for as long as the music of her arrival would play: [smart-objects.md](smart-objects.md), "A save station".

## When the game is finished

After the credits the surface's script calls `SaveGameComplete` (0x22FFB8). It sets `GAME_COMPLETED` in the profile's `SETTINGS` and writes the profile's file with the last save's level and boards as they are (0x26C330 with 1): **the end itself isn't saved.** Going on with the file goes on from the last save before it, now as a file whose game was finished.

- `IsGameCompleted` (0x26E080) asks for that value. The title's files show it by two marks, and the ship behind them has the Baby. `CreditsNotSeenAfterUnlocked` is set beside it, and nothing reads it.
- **The credits ask for what was so before.** As Ridley dies the script keeps the answer (`SetGameCompletedOnRidleyDead`, 0x24345C, the game's +0x1803; 0x242F10 gives it back). So the first time they can't be skipped and the two messages come ([menus.md](menus.md), "After the first finished game"), although the file is finished by then.
- **If writing fails** the save before it is still there, as with any save; the log says so, and the file isn't one of a finished game.

**The profile alone** is written as the title notes that a way to play was seen ([menus.md](menus.md), "The ways to play"; 0x26C330 with 0). The original writes its one file over the old one. Ours always makes a new save, so it takes the other files from the newest whole one as they are, and that one is kept as the save before. Without a whole
save nothing is written.

`credits_names` compares these functions with the original; `ending_in_play` has a save fail, finishes the game twice and reads the file on the disk.

## Not ported


- A script's use of 0x26C11C (0x228208).
- Of what the title reads of a file (0x3F8B98): how many suits are unlocked is read, and nothing shows it.
- The scripts' `slots.SetDirtyByProfileID` is called, but no script with that table is in the game's files.
- What the original does with its devices after an error (from 0x116D88 on), and with the title of the save for the console.
- What a checkpoint doesn't keep, a save doesn't either: see [checkpoints.md](checkpoints.md).

Not checked: how long the original takes for a save on the console, and so how long it counts as saving.

## Tests

`save_0026F074` compares the request with the original's: all boards, and the order of what is called. `saves` is ours alone: a write is stopped after each of its steps, each byte of a save is changed and each length cut, and the same runs once on
the disk. All of that is done at once and by the thread. Then a disk that gives no answer until it is let shows that the game goes on, and that a second save, reading, copying, erasing and the end wait. On Windows another handle also holds a file of the last save and of the one before, for good and for a moment. A new game over another is stopped after each step, and has each move fail alone; so is erasing. `summarize_003F8B98` compares what the title takes from a save with the original's. `files_at_title` has a damaged save, one whose last is damaged and one without `check.txt` shown at the title. The damaged one is opened and erased: by touch in a folder in which nothing can be moved, then by buttons alone, with No once before. It also damages one save and replaces another while their screens are on, and presses Continue. `go_on_with_save_00271264` compares what becomes of a save that was read. `new_game_in_play` has a new game saved, saved again at the ship, and a third time far
away with energy and items of its own. Then the program is started afresh, and by A alone she stands at that place with all of it. At a third start a new game is begun over that one, and the old one is found set aside.
