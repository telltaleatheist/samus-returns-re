# Checkpoints

What the game keeps to come back to, and how the player comes back after Samus's death. Read from the USA v0 `code.bin` with Ghidra and by disassembly on 2026-12-26. Ours: `src/game/engine/checkpoint.cpp` and
`src/game/engine/player_end.cpp`.

## The boards

The game object has four [blackboards](blackboards.md) in a row, and the code gives them by number:

| Number | At | What it is |
|---|---|---|
| 0 | +0x4A8 | the game now |
| 1 | +0x528 | the checkpoint |
| 2 | +0x5A8 | the last save |
| 3 | +0x628 | not known; it takes only what changed, and the sections of the player, the game and the level in any case |

A checkpoint is the board of the game now, copied. So it has what Samus owns and how much energy she has, where the next start is, and what each level remembers in its section: doors that are open for good, items that are taken.

## A checkpoint is made

`Game.SaveGame("checkpoint", key, start point, same too)` (0x2239EC) leads to 0x1802E0, which:

1. Does nothing if the last checkpoint had the same key, and "same too" is off.
2. Writes into the board now: the version of the build (773604), the key, the start point, and the time that was played, if that is a second or more off. A start point of "" is the nearest to Samus
   that isn't named "ST_DEBUG_..." (0x1BB25C). "[MANTAIN]", the game's own spelling, for the key or the start point leaves what is there.
3. Copies the sections that changed since the last one, or that the checkpoint doesn't have.
4. Takes the marks of a change off the board now (0x1A4704).

**A new game** (`Game.SaveNewGame`, 0x228314) empties the checkpoint and the save, makes a checkpoint without a key, and copies all of it to the save. The game's script calls it after it has filled the board and before
it loads the level. So there is always a checkpoint to go back to.

## After her death

Samus's death ([life.md](life.md), "Her death") begins an end in the mode INGAME (0x24F68C), which that mode steps (0x24FD90) with its +0x68, the part, and +0x6C, the seconds left:

| Part | Seconds | What is so |
|---|---|---|
| 1 | 0.5 | everyone goes on; Samus plays her end |
| 2 | 1.5 | from here on the level stands still but for the camera |
| 3 | 0.2 | |
| 4 | 0.25 | |
| 5 | 1.75 | |
| 6 | 0.4 | the lower screen's menu asks whether to go on |

Each part but the first lasts one step longer than its seconds. During the end the last boss can't be hurt.

**Going on** (0x24F23C, by the menu's button at 0x489ABC) does this:

1. The boss can be hurt again, and the end is over (0x250980).
2. The checkpoint gets a number for her energy, 0 if it had none (0x270138). It reads the most she can have, too, and does nothing with it. So she comes back with the energy she had at the checkpoint, not with all of it.
3. The players are taken out of the level, and the checkpoint becomes the board now (0x27067C).
4. The time played is the checkpoint's. Samus is made anew from the board (0x144938), and the level is asked for at the checkpoint's start point (0x27023C).
5. The scripts' `guicallbacks.OnPlayerRevived` is called with her name (0x383F88).

The level is then loaded from the beginning ([level-loading.md](level-loading.md)), so its creatures are all back.

## What isn't ported

- **The question.** Ours goes on by itself when the fifth part is over, and says so once in the log. The menu that asks can run on a PC; it only isn't written yet.
- **All that is seen and heard of the end:** the camera's way there, the colors and the fog, the third player in Samus's place, the sounds and the music.
- **What a checkpoint doesn't keep yet:** which blocks are broken (written at 0x1AB1F8, read at 0x14C6A8), which husks were found (0x1A89C8), the minimap (written at 0x18F934, read at 0x5106AC), and the line of text that a save is shown with (0x1A4F4C).
  So after her death all blocks are whole again, where the original reads which stay broken.
- **Triggers** that were turned off by going off are on again. Whether the original's board keeps any of that: not checked.
- **The player's file:** `SaveGame("savedata", ...)` (0x26F074) and the writing of a new game's save do nothing.
- That the ball becomes Samus before the way back (0x1A52D8), a yes or no of the first level's (0x2B67E4), and that a level's `GetOnDeathOverrides` can lead to the main menu. All 17 levels' scripts say no to that.
- **Back on the spot**, without a level loaded: the game does that while its +0x154 is set.

## Open

- What sets the game's +0x154. Not checked.
- How the player gets from the end to the title screen. 0x4714E0 asks for something to be confirmed; that it is this is a guess.
- What the texts are for whose names begin with GAME_OVER. Not checked.
