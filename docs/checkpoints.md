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
| 3 | +0x628 | the game as it was when Samus came near a boss (below); it takes only what changed, and the sections of the player, the game and the level in any case |

A checkpoint is the board of the game now, copied. So it has what Samus owns and how much energy she has, where the next start is, and what each level remembers in its section: doors that are open for good, items that are taken.

## A checkpoint is made

`Game.SaveGame("checkpoint", key, start point, same too)` (0x2239EC) leads to 0x1802E0, which:

1. Does nothing if the last checkpoint had the same key, and "same too" is off.
2. Writes into the board now: the version of the build (773604), the key, the start point, and the time that was played, if that is a second or more off; then which [husks](husks.md)' Metroids were met, which [blocks](blocks.md#saves) are broken for good, and the [map](minimap.md). A start point of "" is the nearest to Samus
   that isn't named "ST_DEBUG_..." (0x1BB25C). "[MANTAIN]", the game's own spelling, for the key or the start point leaves what is there.
3. Copies the sections that changed since the last one, or that the checkpoint doesn't have.
4. Takes the marks of a change off the board now (0x1A4704).

**A new game** (`Game.SaveNewGame`, 0x228314) empties the checkpoint and the save, makes a checkpoint without a key, and copies all of it to the save. The game's script calls it after it has filled the board and before
it loads the level, and it is written into the player's file ([saves.md](saves.md)). So there is always a checkpoint to go back to.

## After her death

Samus's death ([life.md](life.md), "Her death") begins an end in the mode INGAME (0x24F68C), which that mode steps (0x24FD90) with its +0x68, the part, and +0x6C, the seconds left:

| Part | Seconds | What is so |
|---|---|---|
| 1 | 0.5 | everyone goes on; Samus plays her end, and the picture gets dark |
| 2 | 1.5 | from here on the level stands still but for the camera and the third player. The whole level is hidden, and she alone flashes white before black |
| 3 | 0.2 | the third player, Samus in her Zero Suit, is in her place, in a fog that turns from black to white |
| 4 | 0.25 | white |
| 5 | 1.75 | in the last second a plain picture over the upper screen, the menu's `TopScreenFade`, turns from clear to white (0x47A678) |
| 6 | 0.4 | the menu asks whether to go on, while the white turns black. This part doesn't end by itself |

Each part but the first lasts one step longer than its seconds. During the end the last boss can't be hurt.

**What is seen of it**, in the order in which it happens:

- **The camera.** From the first step on it is that of the controller `death` ([scene.md](scene.md)), which ranks above all others. When it gets the camera (0x2EEA40) it wants to look at her along z, from as far away as the camera is, but no farther than 1665.8 (or a number that the level's
  camera has). It goes there as any controller goes. As the second part begins it is told to be 1665.8 in front of her. It is over as soon as she lives (0x2EE9B8), and what had the camera before has it again.
- **She comes upright.** Only for Samus, not for the ball: in each step each of her three angles goes by at most 0.05 toward 0, and the one around the upright axis toward where she looks.
- **The picture's color** (0x198D28) is twice the seconds that are left of the first part, up to 1, for red and strength, so it stays bright for no more than a moment and is black at the end. From the third part on it is as usual.
- **The level is hidden** by a mark on each thing of the world's layer (0x1D4F3C), scenery that stands in many places too, and the mark is taken from her and the third player. A new level, or the end of the layer, takes it from all.
  Who is out of the layer just then keeps it. That is the Baby alone (seen in the fight with Ridley): the code that brings it back takes the mark from its model (0x42F364), but not from the two materials that it would dissolve in, in the original as in ours. Nobody can see that, as no action of its has the event for dissolving.
- **She flashes** as after a hit that did no harm ([life.md](life.md)), white and as usual by turns.
- **The third player** (`samuszero`) is turned on, put where she is, turned as she is, and plays `death`. She is hidden, and shown again when the level starts (0x12FEEC).
- **Her suit flies off in pieces** as the third player comes (0x250418 on): an effect that `samuszero` has from its actor's file, `powerdeath`, `variadeath` or `gravitydeath` by the suit she has, or `fusiondeath` in Fusion Mode for all three.
  That one's third material gets a color by the suit: gray, green for the Varia Suit, purple for the Gravity Suit; the others' gets black. The effect begins anew, gives birth only as its file says, and goes off after its last piece. Its mark of a hidden thing is taken away, as all of the level has it by then.
- **The fog** goes from 10 to 7000. Its color is 0 to 1 in the 0.2 seconds of the third part. The screen is cleared to it, so all is white but the third player.

**The question** is state 25 of the pause menu ([menus.md](menus.md), "The question after Samus's death"), which the fifth part asks for as it ends (0x49E630). "Go on" leads back to play. "Leave" asks once more; "no" leads back to the first
question, and "yes" ends it and leads to the title screen, with all since the last save lost.

**Going on** (0x24F23C, by the menu's state 1, 0x471570) does this:

1. The boss can be hurt again, and the end is over (0x250980).
2. The checkpoint gets a number for her energy, 0 if it had none (0x270138). It reads the most she can have, too, and does nothing with it. So she comes back with the energy she had at the checkpoint, not with all of it.
3. The ball becomes Samus again, room or not (0x1A52D8). The players are taken out of the level, and the checkpoint becomes the board now (0x27067C). The pause menu's two restarts come in here too: from the checkpoint with this step, from the save by making the last save the checkpoint first (0x270CB8, [menus.md](menus.md)).
4. The time played is the checkpoint's. Samus is made anew from the board (0x144938), and the level is asked for at the checkpoint's start point (0x27023C).
5. The scripts' `guicallbacks.OnPlayerRevived` is called with her name (0x383F88).

The level is then loaded from the beginning ([level-loading.md](level-loading.md)), so its creatures are all back.

## Before a boss

A fight's checkpoint isn't one that is made as it begins, but the game as it was when Samus came near. Ours: `src/game/world/boss_checkpoints.h`, the object at *0x76F328.

1. **She comes near:** a trigger's script calls `Game.SetBossCheckPointNames` (0x23CF5C, 0x3A3B4C) with a start point for before, one for after, and up to three groups that the boss may come from. If she lives, both names are kept, the fourth board is emptied, and the game now is copied there (key "AfterExitBossBattle").
2. **She has fought it, it lives, and she comes by again:** then what is on the fourth board becomes the checkpoint at once, at the start point for after.
3. **The fight begins** with a boss that has all its life (0x3A3CE4): the fourth board gets the start point for before and becomes the checkpoint (key "BeforeEnterBossBattle"). The board now isn't changed. If she dies in the fight she comes back there, with what she had as she came near.
4. **The boss dies** (0x3A412C): the names are forgotten, and it is noted that it is dead.
5. **She is put at a start point** (in 0x14C0C0): at one of the two names, the game now is copied to the fourth board again; at any other, all is forgotten.

The object also keeps **the doors of a room that are shut until all in it are dead** (0x3A4164), which only the Metroids of Area 10 have it do: [larva.md](larva.md), "The doors". It has a list of the doors and one of the spawn points, with room for three each.

## What isn't ported

- **That a script can let the music go on** at her end (0x2457A4). No script on the cartridge does.
- **What a checkpoint doesn't keep yet:** the line of text that a save is shown with (0x1A4F4C).
- **Triggers** that were turned off by going off are on again, but for what one keeps on the blackboard ([triggers.md](triggers.md)).
- That a level's `GetOnDeathOverrides` can lead to the main menu. All 17 levels' scripts say no to that.
- **Back on the spot**, without a level loaded: the game does that while its +0x154 is set, and no code sets it. It is the +0x54 of the player's info, which only its constructor writes (0x115BE4), and off; the names that scripts have for that object (0x2532A0) don't lead to it. Searched: every store at +0x154, and at +0x54 of what is made from the game object.

## Open

- What 0x4714E0 asks for, which looks like a question too. Not checked.
