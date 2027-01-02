# The game object, its nine modes and its step

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000; sizes are in bytes, KB are 1,024. Names
are ours unless quoted. This is the map made before porting (MSR-49).

## In short

- One object of **0x18C8 bytes**, kept at `*0x76F314`, holds what the game is doing: the mode, the scenario, the players, the entities, the
  saved data, the fades and the slow motion. 134 functions work on it, 50 KB in all; nearly everything else reads it.
- **Nine modes** say what a step does. A mode is asked for by name and changed at one fixed place in the step, so a mode never ends in the
  middle of its own work.
- **The step** (0x10C688) is short and mostly calls others: input, slow motion, the mode, the menus, the fades, the change of mode, then loading.
- **Two of the modes are never entered**, as far as I can find: RECOVERY and INTROLOGOS (section 5).
- The object and the step can be ported now with hooks. The modes and the parts they call are at least another 216 KB, listed at the end as stories.

**Its class's name is probably `CGameManager`:** its input listener is named "GameManager" (0x10E4F0), and the matching Dread decompilation
(MIT, read as a reference) has that class with the same parts: a list of modes, blackboards, player info. This version doesn't register it, so the
name isn't in our copy of the game.

**How it was found.** The constructor was run in the CPU emulator, with four of its callees stubbed, to see every member's first value. Every
function that reads or writes a member was listed from the code, with the script function's name where it is one (docs/lua.md). All functions with a
size below in sections 2 to 4 were read as decompiled C; the change of mode was read as instructions too. Marks: **?** is a guess from who uses it.

## 1. The members

"Handle" is a counted weak reference to an entity: empty once the entity is gone. "Name" is a string id, "text" the engine's string.
Everything not named otherwise starts at 0, empty or "no name".

### Entities and players

| offset | what | from |
|---|---|---|
| +0x000 | a list, of entities (?) | 0x232DE8, `PrintGameEntities` |
| +0x018 | entities stepped each step: an array with room for 256, count at +0x20 ([entities.md](entities.md), "The lists") | 0x26DBD4, `GetEntities` |
| +0x034 | one 0xA0-byte object, stepped after the entities: the enemies | 0x125940, 0x3D7A0C, 0x14E220 |
| +0x0D4 | a second array of 256 entities, not in the step's loop | 0x13313C, 0x26E0E8 |
| +0x0F0, +0x0F4 | handles: the first and second player | `GetDefaultPlayer`, `GetSecondaryPlayer` |
| +0x0F8 | handle: a third entity, shown in the player's place in 0x24FD90 | 0x24FD90, 0x130668 |
| +0x0FC | handle: the player now. `GetPlayer`, 275 callers | 0x1A5654 |
| +0x100 | the button layouts, at +0x20 the one in use ([input.md](input.md)); then what is kept about where the player is (0x94 bytes in all). Scripts know it as `CPlayerInfo`, from `Game.GetPlayerInfo` ([lua.md](lua.md)): | 0x115674, 0x115B40 |
| +0x124, +0x128 | how many waters the player is in, and how many places slow them ([triggers.md](triggers.md)) | 0x252EDC, 0x15C97C, 0x3239B0 |
| +0x12C, +0x12D | the player's chest is under, and the ears | 0x253ACC, 0x253290 |
| +0x130 to +0x144 | the Metroid that drains the player, and how that goes ([larva.md](larva.md)) | 0x1437CC, 0x253C50 |
| +0x148 | how many Metroids are after her (the same) | 0x36A338 |
| +0x194, +0x1D4, +0x214 | three pooled lists: entities to delete; handles of those to take out; entities to add | 0x18002C; 0x1A5528; 0x1C5CE8 |
| +0x410 | handle: the camera entity, found again by 0x144CE8 when empty | 0x144CE8 |
| +0x7B9 | entities' AI is on | `EnableAI`, 0x26CDA8 |
| +0x17EC to +0x17F8 | two handles for the AI's tools; the group and the kind of the boss that is fought, for the music | `GetSelectedAI`, 0x26DAE0 |
| +0x17FC | `m_menu_of_play`: the pause menu with the HUD (121 callers) | 0x1A4D30 |
| +0x183C | 0.64: how far the ear sits from the camera toward the player | 0x26DBD4 |
| +0x1858 | 1 while the player is being stepped | 0x26DBD4 |

### Modes and scenarios

| offset | what | from |
|---|---|---|
| +0x254 | text: the mode before | `GetPreviousGameMode` |
| +0x268 | the list of modes; first at +0x270 | 0x12DD68, 0x1A5608 |
| +0x280 | the mode now | `GetCurrentGameModeID` |
| +0x284 | the scenario asked for, 0x72 bytes: a flag, level (+0x288), scenario (+0x29C), start point (+0x2B0), the player's name (+0x2C4), a camera or a script function (+0x2C8), how the screen comes back (+0x2DC, 0 to 2), a text (+0x2E0), flags +0x2DD, +0x2DE, +0x2F4, +0x2F5 | 0x143918, `LoadScenario` |
| +0x2F8, +0x2FC | a mode is asked for, and its name | `IsGameModeChangePending` |
| +0x310, +0x314 | what to unload when leaving, as bits (section 3), and which packs: 0, 1 or 2 | 0x10D144, `SetCutsceneModeForceUnloadPacks` |
| +0x318 | the scenario (over 200 readers) | 0x130790 |
| +0x31C, +0x320, +0x324 | names: the set of packs mounted for the scenario, the level, the scenario | 0x132EF8, 0x1335C0, 0x116450 |
| +0x32C | text: where data is read from | `SetDefaultPath` |
| +0x1340 | a scenario is loading | `IsLoadingScenario`, 0x1300C8 |
| +0x139D, +0x139E | "RECOVERY" is off; skip it once | 0x12BD58, 0x251748 |
| +0x1801, +0x1802 | the player's two packs are loaded | 0x12F7F4, 0x116200 |

### Time and slow motion

| offset | first | what | from |
|---|---|---|---|
| +0x340 | 1/30 | the step's length while the free camera stops time | 0x10C688 |
| +0x344 | | the easing: from, to (+0x348), length (+0x34C), difference (+0x350), time so far (+0x354), the curve's name (+0x358), last value (+0x36C) | 0x151908, 0x128654 |
| +0x370 | 1 | not found out | |
| +0x374 | 1 | **the game's speed**, which the clock multiplies the next step by | `SetSlomo`, 0x1099AC |
| +0x37C, +0x380 | 0 | slow motion's time left, and how long it takes to ease back | 0x10C688, 0x26C6BC |
| +0x384, +0x398, +0x3AC | | the script function called when it ends, its arguments' kinds, the arguments | `CallbackOnEndSlomo` |
| +0x3B0 | 0 | the time played | `GetTotalPlayTime` |
| +0x1374 | | the speed kept while a menu is open | 0x26BEE0, 0x26CD94 |
| +0x1804 | 0 | the free camera stops time | 0x26E894 |
| +0x1860 | 0 | game time, standing still in a pause | `GetGameTimeStamp` |

### Saved data

| offset | what | from |
|---|---|---|
| +0x3B4 to +0x40F | the save or load being done: done, being handled, who to call, files, result (+0x3D8), kind (+0x3DC: 2 load, 3 save, 4 delete, 5 the slots' summary), a lock (+0x404) | 0x116CB0, `IsSaveDataBusy` |
| +0x414 | text: the profile's name | 0x26C11C |
| +0x428, +0x4A8, +0x528, +0x5A8, +0x628, +0x6A8 | six blackboards of 0x80 bytes: profile, the game now, checkpoint, last save, (?), the volatile one, emptied with the scenario | 0x114D0C, 0x26EA30, 0x1329FC; [blackboards.md](blackboards.md) |
| +0x728 | two arrays: each scenario's name and its section in the blackboards; ours is a list beside the object | `SetScenarioBlackboardSectionID` |
| +0x1859 to +0x185C | fusion mode, forced fusion, hard mode, forced hard mode | scripts |

### Fades, input, sound and the rest

| offset | what | from |
|---|---|---|
| +0x744 | a fade behind the menus | `FadeOutBG`, 0x12BBCC |
| +0x75C, +0x78C | two screen fades, drawn at depth -25000 and -20000 (section 4, "The fades") | `FadeIn`, `FadeOut`, 0x1152EC |
| +0x788 | -1, or the fade-in's length asked for by a script | `OverrideScenarioRequestPostponeFadeInTime` |
| +0x7B4, +0x7B8 | the transition's fade, and whether to use it | `TransitionFadeOut` |
| +0x7BC | a list of texts, emptied by 0x10D144 | 0x1445DC, 0x1A53BC |
| +0x7D8 | its input listener: priority 11, inputs 0x00B010FF, room for 120 messages, their count at +0x1338 | 0x122150, 0x115EF8 |
| +0x1344, +0x1810 | maps: the camera's presets (below, "The camera's presets"), the logic cameras | `AddCameraFXPreset`, 0x26E4CC |
| +0x13C8 | motion blur's strength, 1 at first | 0x10C688 |
| +0x13D0 | the level's blocks that break ([blocks.md](blocks.md)), 0x94 bytes | 0x1215BC, 0x1218EC |
| +0x1468 | which weapons uncover a block that they don't break ([blocks.md](blocks.md)) | `SetRevealTilesMode` |
| +0x15B4 to +0x17EB | who listens to what the player does: a list and seven groups of 0x50 bytes ("Who listens") | 0x2A9680, 0x2AB228 |
| +0x1840, +0x1841, +0x1844 | sound faded for a menu: asked for, done, the volume before | 0x270AB0 |
| +0x1864, +0x187C, +0x1894 | three lists (?) | 0x10EBC8 |
| +0x18AC | texts: cutscenes to have loaded by the start of the next step | 0x15CD1C, 0x1496D4 |
| the rest | single bytes scripts and debug tools set: +0x328, +0x1379, +0x137A, +0x1394, +0x13C4, +0x13C5, +0x13CD, +0x1594 (weapons do nothing to blocks) | |

### Who listens

Some objects want to hear of it when something about the player changes. Each kind of change has a group of its own in the game (from +0x15BC on), and a listener is an object of three words: its class, who it is for, and the function that is called.

- **All of a group are called in the order in which they came.** One whose function answers no is taken out and isn't called again.
- **Who comes or goes while a group is called** waits for the end of that: first those who go are taken out, then those who came are added, at the end. Of a coming and a going in the meantime the later one holds.
- One who comes twice is called twice.

The code for it is inline everywhere (0x4FB1E8, 0x4FD694, 0x1A9FE0, 0x3840C4). Ours: `src/game/engine/listeners.h`. The HUD listens to all seven from when it is made until it goes ([menus.md](menus.md), "The HUD"), and the gun's part for the ball to the last one (0x2AD290, 0x2ADBB0). Nobody else does:

| group | what for | who tells |
|---|---|---|
| +0x15BC | she readied a secondary gun or put it away | 0x2AB228, at the end of her gun part's step (0x2AC8D4); then her script makes the sound of it ([audio.md](audio.md), "Samus's sounds") |
| +0x160C | another gun of hers fires from now on | |
| +0x165C | the Beam Burst begins or ends | |
| +0x16AC | her energy, or the most that she can have | 0x3840C4, if it is asked to |
| +0x16FC | her Aeion | 0x18A6B8, at each change |
| +0x174C | a hit took energy from her, and whether it is one that she doesn't react to | 0x385158 |
| +0x179C | the amount of something that she has: which, and how much there is now; only of the one who plays | 0x1A9FE0, if it is asked to |

**Checked:** `script_items` has five listeners, among them one who hears once only, one who goes while all are called and one who comes then; `player_life` has two; `guns` compares when the secondary guns' listeners and scripts are called.

### Who else hears of something

Other things keep lists of their own. Each that puts something on one in the original was looked up by the calls of the function that does it, and held against ours: who, when it comes, when it goes, and what its function answers, as one that answers no is taken out. All are ported, but for those named under "not in ours".

| list | comes and goes by | who is on it, and when | not in ours |
|---|---|---|---|
| ends of a creature's actions | 0x3519B4, 0x353148 | 21: attacks of Ridley, the Omega, the Zeta and the Diggernaut and the Zeta's climbs, from when they begin until they end; a creature's movement while it turns (0x2BB460); a Zeta that falls; the Gamma and its valve, the Diggernaut's lasers and the menu's Samus from when play begins | |
| steps of a creature's movement | 0x2B90FC, 0x2BA5B8 | 15 nodes and attacks, while they go on; who answers no was asked for once | three nodes of flying creatures that only answer yes (0x27F094, 0x2842C0, 0x2860FC), and the navigation's part, which does nothing (0x3A18A4) |
| polygons of the [ways](ways.md) | 0x5414F4, 0x5415B0; 0x54166C, 0x541724 | each creature's AI while it is on, of both changes; each way that was found, of those that close, until it is found anew or goes | the way to a path, which knows none of its polygons |
| buttons | 0x122150, 0x122208 | the game, the menus, a cutscene that waits for a button (0x2ED5F0), Samus's input part while she can be played | the developers' free camera (0x2D54F8), a page of theirs (0x515D24) |
| what Samus is asked to do | 0x2D8FC0, 0x2D906C | her movement, the ball's, her gun, her aim, her abilities | |
| blocks that break | their list's +0x94, one only | the three tutorials of blocks | |
| what breaks by a shot | 0x334FEC, one for each | nine of the shots, before play begins for them | |

The order on a list matters nowhere: each does something of its own.

## 2. Made, started, ended

| address | size | what |
|---|---|---|
| 0x10DF68 | 3,168 | the constructor. The size 0x18C8 is at 0x109860, in set-up (0x1096C0) |
| 0x10D6B8 | 2,224 | the start |
| 0x10D594 | 292 | the first part of the end: cutscenes, the input listener, the class registry |
| 0x10EBC8 | 3,236 | the destructor |

**The start,** in order:

1. The text for the language (0x11F844), the classes (0x11E3E0), the balance file (0x133C60), the turns to attack (0x15D4F0, 0x11E314), and the [drops](drops.md) with their pictures (0x1377A0, 0x12355C).
2. An easing from the speed to itself, so slow motion is at rest (0x151908). The cutscene manager (0x11F27C).
3. The first fade goes to black at once (0x14369C with a length of 0). The transition's fade is made (0x1205F4).
4. The modes are made and added in this order: INGAME, MAINMENU, INGAME_MENU, MAP_MENU, CUTSCENE, CREDITS, INTROLOGOS, RECOVERY, LOADING. Each one's
   set-up (vtable +0x18) runs too, except INTROLOGOS's (0x2DA0AC) and RECOVERY's (0x2B1B3C), which aren't called here. Whether anything calls them is
   not checked.
5. The scripts `init`, `scenario`, `camerafxpresets`, `cutscenes`, `husks`, `enemies` and `sound` (0x134F7C).
6. The input listener (0x122150), and two graphics settings (0x12BA70, 0x13FDA8).

Then set-up loads the player's pack (0x12F7F4) and asks for the first mode: **MAINMENU** (0x1096C0).

## 3. Asking for a mode, and the change

**Asking** (0x12F7C8, 44 bytes) writes the name to +0x2FC, sets +0x2F8, and puts +0x310 to 0 and +0x314 to 2. Asking twice keeps the last.

**The change** (0x1302DC, 360 bytes) does nothing unless +0x2F8 is set. It finds the mode by its name. With no such mode the request is dropped. Else:

1. the mode's name now goes to +0x254, and its **leave** (vtable +0x14) runs, told the next name; neither happens when there is no mode yet
2. the player, if there is one, is told both names (0x156B64)
3. the request is cleared
4. +0x280 is the new mode, and its **enter** (+0x10) runs, told the name before
5. the script function `guicallbacks.OnGameModeChanged` gets both names (0x18406C)

The order matters: **a request made while leaving is lost, one made while entering stands** for the next change. A mode may be changed to itself.

It is called from three places: twice in the step, and at once by the cutscene manager (0x120140).

**Unloading** (0x10D144, 1,104 bytes) is what INGAME, MAINMENU, CUTSCENE and INTROLOGOS do on leaving: entities, sounds, packs, then the scenario (0x1329FC,
1,276 bytes), which gets +0x310 as bits: 1 also ends the entities, 2 empties the blackboard at +0x6A8, 4 drops the scenario's scripts, 8 forgets the players.

| who leaves | +0x310 |
|---|---|
| INGAME, MAINMENU | 11 |
| INGAME to LOADING | 6 |
| CUTSCENE | 3 |
| INTROLOGOS | 1 |
| the end of the program (0x1091EC) | 9 |

## 4. The step (0x10C688, 2,748 bytes)

`delta` is the clock's step, slowed by the game's speed; "raw" is the clock's elapsed time without it (0x12C7F8).

1. With +0x1804 set, `delta` is +0x340 instead.
2. Sound for a menu: once the volume has reached 0, the sounds are paused (0x1274E8, 0x13B028, 0x13AF84) and +0x1841 is set.
3. **Cutscenes loading:** if the loader's byte +0x44 is set (0x163740), only the cutscene manager (0x120140) and the change of mode run, and **the step ends**.
4. **A scenario is loading** (+0x1340): the step ends.
5. The cutscenes named at +0x18AC are loaded, unless they are already (0x1496D4), and the list emptied.
6. The renderer is told whether the game is paused (+0x23D) and a number (+0x20C).
7. **Its own input** (0x115EF8, 776 bytes): goes through its messages and empties them. While the free camera stops time and the mode isn't paused, it calls the
   mode's +0x2C. START pressed calls the mode's +0x30, if the mode's byte +0x18 is set; else the pad's back button, B, calls +0x3C, if +0x1C is; then +0x38 gets the two analog
   values, if +0x1A is. So START doesn't pause here: the pause in play comes from elsewhere: from the pause menu's own answer to START ([menus.md](menus.md), "What START opens"), and from `TogglePause`.
8. Motion blur goes toward 0 in a cutscene and 1 outside it, by `delta` as the weight, and to the shaders as "MOTION_BLUR_LEVEL".
9. Then one of two (paused is the mode's +0x28; with no mode it is not paused):

| | not paused | paused |
|---|---|---|
| a | game time +0x1860 | the mode's step, only if its +0x24 says so |
| b | 0x1218EC (the blocks that break), 0x1255F8 (the [drops](drops.md)), 0x1211E8 (a voice with its text, [left-out.md](left-out.md)) | the camera's step, if it is the free camera; else "PAUSED" in the middle of the screen, if the menus allow (0x126AEC) |
| c | the speed from the easing, by raw time (0x128654); slow motion's time left, and at its end the ease back to 1 and the script function (0x143A60) | |
| d | **the mode's step** (vtable +0x08) | |
| e | the menus (0x126DE4) | the menus |
| f | both fades, the fade behind the menus, the transition's fade | the second fade |

10. The effects that are over are given back (0x11483C, [effects.md](effects.md#fired-once)), **the change of mode**, the cutscene manager, the sound manager's step; the sound player's, unless the loading screen is up (0x1755F0).
11. **A scenario is asked for** (+0x284), in INGAME, MAINMENU or CREDITS only. The player's input is turned off (0x17F5A0), then:
    - with +0x139E, +0x2DD or +0x2F4 set, or when 0x12BD58 says yes, which it always does: +0x139E is cleared and the scenario is loaded (0x116450)
    - otherwise, so never, the loading screen is shown (0x1362DC), the script function `guicallbacks.OnLoadScenarioRequest` is called, RECOVERY is asked for, and **the step ends**
12. Entities waiting to go or come (0x116338), the save thread's object, and what a finished save or load has to tell (0x116CB0, 4,460 bytes).

Two things a port must not smooth over:

- The mode's step uses the old `delta` in the step where the speed changes. The new speed counts from the next frame, through the clock.
- After a change of mode in 10, the new mode's own step first runs a step later.

### The fades

None of them counts frames: each adds up the `delta` it is given, in seconds. Ours are in `src/game/engine/fades.*`, the script functions in `src/game/script/fade_calls.cpp`.

- **The two screen fades** (0x28 bytes, made at 0x1153DC) each have one rectangle over the whole top screen. Fade out: 0x14369C. Fade in: 0x15C8F8, which can wait first;
  it begins at 0x1435D8. While a cutscene is being skipped neither can be started. A fade out can hold the player's input for its length, and tells
  `guicallbacks.OnFadeOutStart`. The script functions all use the first fade.
- **The rectangle** (0x118 bytes, 0x13D634) is a draw item with one picture in it ("gui/textures/white.bctex"), 1.5 by 1.5 around the middle, in one color. It is on the top
  screen's layer, and the scene steps it there (0x57EAE4). The second fade's stands still in a pause, by its byte +0x114; the first one's never does.
  A fade is one logic step (1/30 s) longer than asked for. Scripts fade to an alpha of 0.25, and every alpha above 0.249 is made 0.26. Why that is full black is not checked.
- **The fade behind the menus** (+0x744, step 0x12BBCC) draws nothing itself: it takes the last number of the renderer's color +0x8B64 from 1 to 0. It is the fourth
  constant color of every material, and most take its alpha as their own ([graphics.md](graphics.md), "The picture's colors").
  Its step can also go the other way, but nothing was found that asks for it: the first fade's fade in sets the color back at once.
- **The transition's fade** (+0x7B4, step 0x120558) is two times running down. Its start (0x335F48) tells the player, with 0.8 s. The black itself is the first screen fade's.

### Easing

An easing goes from one number to another in a time (0x151908 starts it, 0x128654 steps it). Its curve is a text, and each letter changes the value `x` that
the one before left (0x13C23C). `x` starts as `t`, the share of the time that has passed. Without letters it is a straight line.

| letter | `x` becomes |
|---|---|
| `2`, `a`, `q` | x², x² (2 - x), √x |
| `i`, `z` | 1 - x, 2x - 1 |
| `s`, `S` | a smooth start and end, and its reverse |
| `o` | up to 1 and back: 2x, from the half on 2 - 2x |
| `d` | 1.1x - 0.1, but 1 below 0.1 |
| `I`, `O` | x (1 - t), x times `o` of t |
| `P`, `C` | (2x - 1) (1 - t), (2x - 1) times `o` of t |
| `r`, `R` | x times a random number from 0 to 1, x times one from -1 to 1 |

At the end of the time, an `x` within 0.00001 of 0 or of 1 is made exactly that. Once the time is up, the easing stays at the value worked out at its start.

## 5. The nine modes

The base (constructor 0x133A7C, vtable 0x6CCC3C) holds the name at +0x04 and six flags from +0x18. Virtual functions, by offset; the others are 0:

| offset | what | in the base |
|---|---|---|
| +0x00, +0x04 | destructors | 0x2A7C60, 0x2A7C40 |
| +0x08 | step(delta) | nothing (0x2A7BF4) |
| +0x10 | enter(name before) | sets the sounds for the mode by its name (0x2A7BF8, 64 bytes) |
| +0x14 | leave(name after) | nothing (0x2A7C38) |
| +0x18 | set-up | 0x2A7BDC |
| +0x24 | steps while paused | no (0x2A7BEC) |
| +0x28 | is paused | none: each mode has its own |
| +0x2C | pause or go on | none: each mode has its own |
| +0x30 | the start button | nothing (0x2A7BE4) |
| +0x38, +0x3C, +0x44 | the analog input, another button, and a call when a scenario has loaded (?) | nothing (0x2A7BE0, 0x2A7C3C, 0x2A7BE8). Only MAINMENU (0x2ADF00) and CREDITS (0x261AE0) do something at +0x44 |

Where each mode's functions are, with sizes:

| mode | object | vtable | constructor | step | enter | leave |
|---|---|---|---|---|---|---|
| INGAME | 0x70 | 0x6CBD88 | 0x115270 | 0x2513FC (844) | 0x251748 (516) | 0x25194C (676) |
| MAINMENU | 0x25C | 0x6CCD30 | 0x11EE84 | 0x2AEFBC (248) | 0x2AF0B4 (904) | 0x2AF43C (280) |
| INGAME_MENU | 0x3C | 0x6CE7F8 | 0x11F0A4 | 0x2D70F4 (404) | 0x2D7288 (232) | 0x2D7370 (652) |
| MAP_MENU | 0x3C | 0x6CC664 | 0x117ECC | 0x273858 (308) | 0x27398C (228) | 0x273A70 (712) |
| CUTSCENE | 0x70 | 0x6CCBD8 | 0x11ECB4 | 0x2A68DC (916) | 0x2A6C70 (424) | 0x2A6E18 (292) |
| CREDITS | 0x16C | 0x6CC374 | 0x115D14 | 0x262E98 (896) | 0x263218 (1,812) | 0x26392C (496) |
| INTROLOGOS | 0x68 | 0x6CE8D0 | 0x11F100 | 0x2DA5E0 (604) | 0x2DA83C (312) | 0x2DA974 (88) |
| RECOVERY | 0x94 | 0x6CCEE8 | 0x11EF5C | 0x2B1B48 (876) | 0x2B1EB4 (148) | 0x2B1F48, nothing |
| LOADING | 0x5C | 0x6CC5F8 | 0x117E34 | 0x2729B4 (188) | 0x272A70 (140) | 0x272AFC (216) |

| mode | steps while paused | is paused | pause | start button |
|---|---|---|---|---|
| INGAME | yes, 0x250CA4 | its flag +0x1D, or 0x44A2FC: 0x251BF0 | 0x24F0B0 (180) | nothing |
| MAINMENU | no | never, 0x2AF554 | nothing | the script `Init.LoadNewGame`, 0x2ADE50 |
| INGAME_MENU | yes, 0x2D70EC | **always**, 0x2D75FC | nothing | nothing |
| MAP_MENU | yes, 0x273850 | **always**, 0x273D38 | nothing | nothing |
| CUTSCENE | no | its flag, 0x2A6F3C | 0x2A6554 | skips, 0x2A6570 (124) |
| CREDITS | no | never, 0x263B1C | nothing | 0x25E790 (460) |
| INTROLOGOS | no | never, 0x2DA9CC | nothing | `Init.LoadNewGame`, 0x2DA4D8 |
| RECOVERY | no | never, 0x2B1F4C | nothing | nothing |
| LOADING | no | its flag, 0x272BD4 | 0x2726FC | nothing |

So the map and the pause menu are the game paused, in a mode that steps all the same. That is what the draw's +0x24 question is for.

**INGAME.** Step: whether the world's objects step (0x19B2E4; not in a pause, unless the free camera is on; they are drawn either way); the scripts' timers (0x3E0F28), told whether it is
paused; the time played, by raw time of at most 1 s, only while the menu of play is in its state 2 and shows no new item (+0x25D4), and in a cutscene only if that can't be skipped (0x59C40C) and its main actor isn't in an action that repeats (0x59CCC8); paused, it ends here. Then the creatures' turns to attack (0x27498C), the cutscene if there is
one, else the entities (0x26DBD4), then the [shots](shots.md) (0x273E94) and the pool of [pictures](pictures.md) (0x3A8108). When byte +0x68 is above 0, 0x24FD90 runs too: Samus's end, begun by
her death, and from its second part on the entities and shots stand still ([checkpoints.md](checkpoints.md), "After her death").
Enter: gives back the speed; from the menus and the credits it goes on where it was; from the main menu and the like it makes the camera "MainCamera" (0x26C724, ported: [scene.md](scene.md)) and
the HUD (0x251C84); from a cutscene it sets +0x139E. Leave: keeps the speed; to INGAME_MENU and MAP_MENU it unloads nothing; to CREDITS it drops the HUD; to
LOADING it unloads the scenario only (0x132594); to anything else it unloads all. So nobody of the level is left at the title, and the title's enter makes a new camera. One that was kept stood by her death's
controller for as long as she was dead, and the title was black (`samus_dies` and `pause_in_play` compare what is behind the title with what was there at first).

**MAINMENU.** Step: timers, cutscene, entities. Enter: music, asks for the scenario behind the menu, reads the profile the first time (0x26E958) and the slots' summary
(0x26FAA8), builds the screen (0x2AE68C, 1,968). It holds a record for each of the three files. The enter is ported (`main_menu_mode.cpp`), without the music, the camera, the profile and the
summaries (docs/menus.md, "What the title still misses"). Leave takes the menu away with its scripts, tells the script's messages that the title is over (`msemessage.SetTextVersionEnabled`), puts the stage "Scene" off, a name that none of the five stages has, and unloads all. It is ported too; of the
unloading (0x10D144) ours has the level, all entities with the camera (0x13313C), the store, the board that is emptied with a scenario, and then the players, whom the level's scripts look for. To CREDITS nothing of it happens unless CREDITS' byte is on: the menu stays, for the way back. From the credits it makes no new menu unless a byte of CREDITS (+0xDD) is on, as after the credits at the game's end.

**INGAME_MENU, MAP_MENU.** Step: the blur behind the menu ("BLUR_LEVEL"); INGAME_MENU also runs the timers. Enter from INGAME: the sound fades within 0.14 s
(0x270AB0), the music goes to the volume that `CTunableMusicVolume` has for menus, and the world's objects stop stepping, but are still drawn. INGAME_MENU also takes the look of
slowed time off (0x271724). Leave, to any mode, calls the script function kept at +0x24. To INGAME it also undoes what enter did. To MAINMENU it does that, then enters INGAME by
hand and leaves it, so that INGAME unloads.

#### What asks for the two menus

**MAP_MENU is the pause menu that play uses:** the lower screen's big menu (`CIngameMenu`, the object at +0x17FC, docs/menus.md). One function asks for the mode, 0x24F168.
It has the mode close the menus on leaving, names `menu_root.OnIngameMenuClosed` as the function to call then, and asks. It has five callers (every branch in the code was searched).
Each then puts the menu in one of its 30 states:

| caller | on what | first state, and its enter |
|---|---|---|
| 0x4851F0 | **a touch** (menu event 0x19) on the button at the bottom left of the lower screen, "ButtonBotLeftShape"; only in state 2, play, and when 0x24FB80 allows it (no pause, no fade, no free camera) | 7, 0x49EF60 |
| 0x488C34 | **START**, in the same state and on the same terms; pressed during a change of state it is put off until that is over (0x471904) | 7 |
| 0x47BC98 | the script function `Game.GoToStateItemStatus` (0x235964) | 0xC, 0x47281C |
| 0x49AE04 | the script function `Game.GoToStateItemSpecialAbilities` (0x243C64) | 0xB, 0x4967E4 |
| 0x499C24 | 0x3FAFA4, a virtual function of `CTeleporterUsableComponent`: a Teleport Station | by a value of a blackboard: 0xD, 0x493598, which goes through the areas and whether each was discovered; or 0x16, 0x46B718. Ours has a choice of its own ([map-view.md](map-view.md)) |

The two script functions are called in `gui/scripts/guicallbacks`, for the messages after an item is picked up. The states have numbers only. 0xC and 0xB are the
pages for what is new ([menus.md](menus.md)); what 0x16 shows was not read.

**INGAME_MENU: nothing in the shipped game was found that asks for it.** Two script functions do, `OpenIngameMenuMode` (0x231044) and `SetIngameMenuModeEnabled` (0x23D8E4), and neither
name is in any file on the cartridge (searched as plain text). The mode has no menu of its own to show first: that would be up to the script. `Game.OpenIngameMenu` (0x22CD28) has
a misleading name: it asks for INGAME.

**Buttons.** START opens MAP_MENU: it becomes menu event 0x21 (0x1381B0), sent to the widget with the focus, and in play that is the pause menu, which answers with 0x488C30 ([menus.md](menus.md), "What START opens"). SELECT counts as START (0x42B3B0).

**Back to the game:** 0x27379C asks for INGAME, from six places (0x451178, 0x4563F4, 0x46F688, 0x46FEAC, 0x479448, 0x498F50).

**CUTSCENE.** Step: timers, cutscene (0x2EDC8C), time played, the player's clock on screen (0x2A7350); at the end it goes to INTROLOGOS or MAINMENU, unless something else
is asked for. Enter: reads the sound script again, starts the cutscene (0x2A65EC) and its screen (0x2A6F44).

**LOADING.** The same as CUTSCENE without the screen: it plays the cutscene named at +0x20 while something loads (0x27271C).

**INTROLOGOS.** Six screens by number (+0x20), each with a length (0x2DA0E4); number 3 is a cutscene, `cs00_intromse`. Ends in MAINMENU.
**I found nothing that starts it.** Its name is in the code twice: in its constructor, and where CUTSCENE goes back to it after that cutscene (0x2A6C08). No file on the
cartridge has the name, scripts included (searched in every file, packs included).

**RECOVERY.** One step long. Enter copies the scenario asked for. Its step takes the start point from the current game's blackboard, puts the request back with +0x2F4 set,
and asks for INGAME: the way to start a scenario again from a clean heap. **It is never reached:** only the step asks for it (0x10D134), when 0x12BD58 says no. That function
compares 1.0 with a number of at most 0.6 picked by the scenario's name, so it always says yes (0x12BDC8, 0x12C6B4). The scenarios it knows aren't
this game's (docs/discoveries.md). No file on the cartridge has the mode's name either.

**CREDITS.** The scrolling names, the small scenes behind them and the picture of Samus at the end. By far the largest. The names (`src/game/engine/credits_mode.cpp`), the scenes (`credits_scenes.cpp`) and the end (`credits_ending.cpp`) are ported, compared with the original step by step (`tests/script/credits_names.py`, `credits_scenes.py`, `credits_ending.py`) and seen from beginning to end (`tests/world/credits_in_play_probe.cpp`).

- **Who asks for it:** a script, by `ShowEndGameCredits` (0x234A08) at the game's end and `ShowCredits` (0x228470), which no file on the cartridge names (searched as plain text); and the options of a file at the title (0x4AD42C), with the byte on for a finished game ([menus.md](menus.md), "The options of a file"). The first sets the byte +0xDD, the second takes it back. With it the level before is remembered and `s020_credits` loaded behind the names; without it they go by over the main menu, which stays.
- **The names** are the player's own file, `system/localization/mse_english.txt`, read as they begin. Each is a title, a subtitle, a name or the one that comes after the end. Forty lines, each with its shadow, are used again and again: one that has left the picture at the top gets the next name and goes below the last. They move up by one pixel in each step of the game, however long that took: some four minutes in all.
- **Samus at the end**, only if the script asked for her: the last of the scenes has no time of its own. It waits for the last line to leave the picture, or for START twice, which then passes over the names and not over her; then it goes on in six steps (+0x168, 0x25EA80), each with an action of hers and a camera's file of the same name:
  - She runs in and runs, while "clear time" comes letter by letter. Some seconds later the time itself stands under it, and she runs off.
  - She is seen as she earned it (0x260AC4): one of three pictures for each of the three modes, by the time the game took. Both limits are settings in the player's file. Slower than the longer one she is in her suit, up to it without the helmet, and up to the shorter one without the suit. If a script asks for both other modes at once, no picture is kept.
  - "See you next mission" comes, and any button ends it, 2 seconds to black.
  - The number of the picture, 0 to 8, is a bit in `SuitsUnlocked` of the profile's "SETTINGS". It is set as the credits begin. The options at the title ask for a picture by its number (+0xEE); then there is no time, and the last line stands in the middle.
- **The end without her:** when the last line has left the picture, 2 seconds to black, or half a second over the main menu. Then the level before is asked for with INGAME, or MAINMENU when there was none; over the main menu it is told to go back.
- **START** does nothing in the first 3 seconds. After that the first press shows for 2 seconds that another one ends them, and a second in that time does. That holds only at the game's end, and only if the file had been finished once before Ridley was beaten this time (+0x1803 of the game object, which a script sets).
- **The small scenes** are put up by the level's script as it begins, 13 of them, each by one call of `AddCreditsDiorama` (0x231264): a file that moves a camera, of which only the first moment of the first camera is used (0x25D63C); how far the stick turns the scene to the side and up; its seconds; its lights, by the name of one of the level's looks; and a table for each actor, with its file, its action and, if the script wants, its model, what is loaded in its cannon, the parts of the model that are hidden and the color of the cannon. An actor that stands in several scenes is made once (0x25F2E8).
- **How the scenes change** (0x25FD58): the first waits 10 seconds under black. Each comes out of black in 2.5 seconds, stays for its own seconds and goes back into black in 2.5; under it the next one takes its place (0x260F18). The first stays a second longer, as its clock begins at -1. The names go on over all of it. With the picture of Samus at the end, the 13th scene is that picture's own place and comes only once the names are over.
- **The stick** turns the actors of the scene (0x25DDCC), not the camera: about the camera's own upright and level lines, up to the script's angles, by the shorter way round. In each step of a 30th of a second they go a 60th of the way that is left, so slowly there and back.
- **The camera** (0x262964): in the mode's first step the controller that follows Samus is taken out of the camera, so that nothing moves it but the scenes.
- **The music** begins a quarter of a second after the names.

### The camera's presets

`AddCameraFXPreset` (0x2311F4) gives 0x26E2D4 a name, a class's name and a table of fields. The class is looked up by its
name (0x1E15D8) and must derive from `CCameraFX`; the object gets the name, then its fields (0x2760B8), and goes into the map
at +0x1344. Ours keeps a list beside the object (`src/game/camera/camera_presets.*`); of two with one name the original
finds the later one first.

| class | size | what a script can set |
|---|---|---|
| `CCameraFX` | 0x18 | `sID`, its name |
| `CCameraFX_Shake` | 0x24 | `fTime` |
| `CCameraFX_CrossShake` | 0x2C | `fDistance`; not `fIterations`, see below |
| `CCameraFX_MotionShake` | 0x2C | `fDistance`, `sFunction` |
| `CCameraFX_RandShake` | 0x40 | `sFunction`, `fDistance`, `fTwist` |
| `CCameraFX_RotationShake` | 0x40 | `fAmplitude`, `sFunction`, `bCentered` |

A field is set only by a value of its own type. `m_fIterations` is an integer, and a number whose name starts with an f
always arrives as a float (0x1FFAC8), so it stays 0.

**How a preset is played.** 0x26EFC0 finds it by its name, gives it a direction and hands it to the camera's part (0x2EB2E4), which keeps
those at play in a list (+0x80), in the order in which they came. Each then starts from its beginning. A preset that is at play already isn't added
again, and it forgets its direction, the new one too. 0x26F3C8 stops one by its name, 0x1C6B10 all.

In each step of the camera (0x2EB3B0), once the controller at play has moved, each preset in turn moves a copy of the place, the direction, the field
and the roll, and only the picture gets the copy. So when a shake ends the camera is where it would have been without it. A preset that is over is taken out.

| kind | what it does with the picture |
|---|---|
| `_Shake` | nothing; it counts the time, at most a 30th of a second in a step |
| `_CrossShake` | along a bow, two straight lines and two slants (0x37F510), as far as `fDistance` across and up |
| `_MotionShake` | to its direction, `fDistance` far, by the curve |
| `_RandShake` | at random, up to `fDistance` along x, y and z, and turned about the line of sight by up to `fTwist` |
| `_RotationShake` | turned about its direction by `fAmplitude` degrees times the curve; with `bCentered` about Samus, as far from her as before |

**Its random numbers** come from the one sequence that the whole program shares (0x103580), so a shake changes what is drawn after it. A `_RandShake`
draws four as it starts, whose result is never used, and four in each step but those after its end: x, y, z, the twist. A curve with an `r`
draws one of its own first, in every kind that has a curve. They are drawn when the camera's part steps, and those of the start at the moment of the counter, the shot, the hit or the bomb.

**Who plays one, in ours:** a blow that strikes back ("MELEE", 0x41BA70, which its end stops, 0x41BB54) and the shot after it ("MELEE_COUNTER", 0x2A1858); each shot of Samus's while she holds a creature, by the name in its actor file (0x2BFEBC);
a hit of strength 2 or 3 on Samus ("DAMAGE_STRENGTH_HARD", 0x383648); the power bomb ("POWER_BOMB", 0x347718); a projectile that hits, by the name in its
actor file (0x36AD98); a Gamma's ram that a wall stops ("GAMMA_WALL_COLLISON", 0x257D00); and the scripts' `PlayCameraFXPreset` (0x2340B8) and `PlayDirectionalCameraFXPreset` (0x243D84). The camera of Samus's death stops all.
An action can play one (153, 0x359804) and end it (167, 0x3598BC). Both Omegas end their cry's so, and a thing that flies by in Area 2 its own.
The lesson about the counter plays "MELEE" too (0x22DB04).
**Not ported,** as the code around them isn't: 0x278BB0, 0x2C3E14, 0x2CEEA0, 0x2D3884,
and 0x43498C; 0x2D2ED4 and 0x434840, which stop one; and 0x1BA3F4, which stops all as a cutscene starts.

Checked by `camera_shakes` against the original, all kinds with drawn settings and several at once, and in the first level by `melee_in_play`.

The classes' own functions, reached through their vtables and from one another:

| vtable | what | `CCameraFX` | `_Shake` | `_CrossShake` | `_MotionShake` | `_RandShake` | `_RotationShake` |
|---|---|---|---|---|---|---|---|
| +0x14 | one step of the shake | 0x59C348 | 0x2D4968 | 0x37F5D8, with 0x37F510 | 0x392030 | 0x35D96C | 0x3B3704 |
| +0x18 | is it over? | 0x59C27C (yes) | 0x2D48A0 | 0x37F420 | 0x391F2C | 0x35D6D8 | 0x3B35AC |
| +0x1C | start over | 0x59C2F0 | 0x2D4904 | the same | the same | 0x35D758 | the same |
| +0x20 | forget the direction | 0x59C344 | 0x2D4950 | the same | the same | the same | the same |

## 6. How big, and what comes next

"Own" is code that nothing else in the game uses, counted from the call table: it is what a story must port. Shared code below it comes on top, so
these are lower limits. The call table misses calls through a pointer.

**Ported (`src/game/engine/game_object.*`, `game_modes.*`, `easing.*`):** the object, start, step, input and change (12.7 KB); slow motion (0x151908, 0x128654, 0x143A60, 0x1809DC, 0x26C6BC, 0x26DB9C,
0x26E910, 0x26BEE0, 0x26CD94: 1.7 KB); the modes' base and their short functions (yes, no, their flag). The fades, INGAME_MENU and MAP_MENU, and the sound that fades for them (`fades.*`, `menu_modes.cpp`, `fade_calls.cpp`: 7.2 KB). The other modes' steps, enters and leaves are hooks until their stories, but for the scripts' delayed calls.
What they call that isn't ported is a named function in `game_steps.h` that does nothing or answers as the game does at rest. The modes' own work is in
`mode_steps.cpp`: five steps make the calls that scripts have put off (docs/lua.md, "Work across frames"), and the rest is empty.
Calls of script functions go to the script host (`src/game/script`).

- The original keeps the modes in a linked list (+0x268); ours is a `std::vector` beside the object, in the same order.
- The classes (0x11E3E0) and the balance file (0x133C60), which the start reads after the texts, are read before it: the program stops when they can't be.
- Compared with the original (`tests/engine/test_game_object.py`, `test_game_modes.py`, `test_mode_steps.py`, `test_easing.py`, `test_fades.py`, `test_menu_modes.py`): the making, the start, the step with its calls in
  order, the change, asking, slow motion, the delayed calls, the modes' making and short functions, the fades with their script functions, and all of the two menus. **Not compared:** the end (0x10D594) and the destructor (0x10EBC8).
- The step reads members that ours doesn't keep, so what it does to them isn't compared: the player's handle (+0xFC), the list of cutscenes to load (+0x18AC,
  which it also empties), +0x13D0, and the camera (+0x410) through 0x144CE8.

| next story | own KB | waits for |
|---|---|---|
| A. The fades | 3.2 | done; the rectangle is in the top screen's pass (`src/game/graphics/fade_picture.cpp`) |
| B. INGAME_MENU and MAP_MENU, with 0x270AB0 and 0x271724 | 3.4 | done |
| C. RECOVERY: never reached, for preservation | 1.2 | this |
| D. The entities' lists: add, remove, find, step, the camera entity (0x26DBD4, 0x13313C, 0x14428C, 0x116338, 0x144CE8, 0x26C724 and 14 more) | 21.1, 11.0 of it on the object | the lists and the step are ported ([entities.md](entities.md)) |
| F. Saving and loading: 0x116CB0, 0x26EA30, 0x26C11C and 13 more | 14.3 | the save thread (the blackboards are in: [blackboards.md](blackboards.md)) |
| G. Asking for, unloading and loading a scenario (0x143918, 0x10D144, 0x1329FC, 0x132594, 0x116450) | 10.1 on the object and its loader; **94 with all they alone use** | D, MSR-48; loading itself is mapped and cut into stories in [level-loading.md](level-loading.md) |
| H. Cutscenes: the manager and loader (0x120140, 0x134AE8, 0x1498B4) 6.9; the player's step (0x2EDC8C) 4.4 | 11.3 | the packs' loader; the rest of the cutscene code is not in this count |
| I. CUTSCENE and LOADING | 4.6 | H |
| J. INGAME's step, enter and leave, with the HUD's making | 15.9 | D, H; the HUD's part waits for the menus' toolkit |
| K. INTROLOGOS: seems never reached, for preservation | 5.3 | the menus' toolkit; its cutscene waits for I |
| L. MAINMENU, with its screen's making | 4.1 | the menus' toolkit, F, G |
| M. CREDITS | 29.7 | all of it is done; what the scripts do after it is left ([area10.md](area10.md)) |
| N. What the player does, told to others (+0x15B4) | 4.6 | D |

**Side by side, once this is merged:** C, and F's blackboards. They touch different files and none needs another.
**When MSR-44 is in:** D. G and H can start with D's interfaces settled.
**Last:** I, J, L and M. The menus' toolkit (0x126DE4 and the widgets) is what most of them share, so it is worth starting early. C and K can wait for the end.

0x1255F8 is ported ([drops](drops.md)). So are 0x273E94 ([shots](shots.md)) and 0x3A8108 ([pictures](pictures.md)). 0x1211E8 (0.3) steps a voice with its text, which nothing begins ([left-out.md](left-out.md)).

## Not checked

- Members marked (?), and every byte the rest row only names.
- What starts the first of the transition's two times (+0x00).
- What sets CUTSCENE's +0x20, which sends it back to INTROLOGOS, other than INTROLOGOS itself (0x2DA0E4).
- Which button the "one more" in 0x115EF8 is. It is read from the button object at run time.
- The order of the modes as seen in a running game. This is all from the code.
