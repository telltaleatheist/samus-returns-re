# How the game loads a level

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000; sizes are in bytes, KB are 1,024. Names
are ours unless quoted. This is a map made before porting (MSR-98): nothing in it is ported unless it says so. The three functions of section 1 are
ported since (`src/game/world/level_loading.cpp`), with the order of their steps compared; what a step calls may not be, and then says so once in the log.

## In short

- **A level is loaded in one go, inside one step of the game** (0x116450, called in step 11 of docs/game-object.md): the old one is dropped, the
  packs are mounted, up to 13 kinds of files are read (0x130790), then the scripts start the level (0x12F9F0).
- **Everything that stands in a level is an entity made of parts** (components). A level's list of actors names an actor file for each; the actor
  file names the parts and what each is told, for instance which model to load.
- **An actor from the list isn't in play until its group is turned on**, and groups belong to sub-areas. So nothing would show if the sub-areas were left out.
- **The room behind the title is small**: 4 actors, no scenery, 6 lights, 1 sub-area. Models, their joints and their fog are already ported.
- **To see that room, standing still: about 152 KB**, as counted before any of it was ported, 12 stories, some in two parts. Another 73 KB makes it move, lights it and
  lets the menu play with it. Leaving it is 61 KB more, needed before the first change of level.
- **The first room to stand in** needs far more: collision, the sub-areas' packs and crossings, and Samus herself (section 6).

**How it was found.** The functions with an address below were read as decompiled C, except where it says "not read". What the title's room has
was read from the player's cartridge with `tools/packs.py`. Nothing was run. "Inferred" marks what follows from the reading but wasn't seen.

**What the sizes are.** A size of a step is its code *with all it calls directly and that isn't ported* (`docs/port-inventory.tsv`, and the copies
of the list in `docs/list-copies.tsv`). A function counts once, for the first step that needs it. Calls through a class's table are counted only for
the classes named. Branches that the title never takes are in the sizes unless a step says it leaves them out. So they are good to about a quarter, not more.

## 1. The order

### 0x116450, 2,144 bytes: load the scenario asked for

| | what | where | ours |
|---|---|---|---|
| 1 | copies the request, sets "loading" (+0x1340) | 0x116450 | ported |
| 2 | the loading screen: its text is looked up by the scenario's name | 0x183F70, 0x122E90, 0x1362DC | left out: the text goes into a local that nothing reads |
| 3 | the player leaves the old scenario; sounds and music for loading | 0x157370, 0x1511E0, 0x172CA4 | the first |
| 4 | **drops the old scenario**, if there is one (section 4) | 0x132594 | its own things, the shapes and the actors, and what the camera had of it ([scene.md](scene.md)) |
| 5 | **mounts the packs** of the set, each with its `_discardables` twin, and waits | 0x132EF8; 0x151670 waits | ported ([packs.md](packs.md)) |
| 6 | the camera entity looks back as at first, and its file ends | 0x144CE8, 0x17F5A0, 0x13455C, 0x1344BC | without the file ([scene.md](scene.md)) |
| | calls put off by scripts are dropped | 0x14E320 | ported |
| 7 | **reads the level's files** | 0x130790 | ported |
| 8 | keeps the names of the level and the scenario (+0x320, +0x324), takes "loading" away | 0x116450 | ported |
| 9 | **starts it** | 0x12F9F0 | ported |

Three things that the reading showed:

- **The scripts' `CurrentScenario.OnLoaded` gets the names of the level before**: +0x320 and +0x324 are set in row 8, after 0x130790 has called it.
- **The data path is put before the name of the packs' set twice** (0x116544, 0x1169FC). With the path empty, as it starts, that shows nothing.
- **+0x1378 stops the loading**: 0x130790 looks at it after nearly every step, and returns. 0x116450 goes on and starts the level all the same.
  One place sets it: the script function `Game.FormatSavedGames` (0x22F9AC, the store at 0x22FAB0), not ported. Every store of a register to that offset in the program's ARM code
  was looked for, also through a base that has part of it added; one that is reached another way wouldn't show. Nothing found takes it away again. So a loading that begins after the
  saved games were wiped would start a level that isn't there: ours puts nobody into it (docs/fixes.md). Whether the menu ever loads one then: not checked.

### 0x130790, 7,684 bytes: the files

"Where" is the reader. Names are `maps/levels/<level>/<scenario>/<scenario>` and the ending. "Title" says whether the title's room has the file.

| | file | what it makes | where | left, KB | title |
|---|---|---|---|---|---|
| 1 | | the scenario object, 0x54C bytes, kept at +0x318 of the game object: class `CScenario`, made at 0x158614 | 0x158614 | 6.0 | yes |
| 2 | `.bmssd` | scenery, lights, and groups of both, as the new layer of scene pass 0 | 0x175B10, 0x174064, 0x195EA4 | 17.7 | yes: lights and a group only |
| 3 | | the sub-area manager, 0x1C8 bytes at `*0x76F240` | 0x1A71A8 | in row 9 | yes |
| 4 | `.lua` and `_auto.lua` | the level's scripts; then `Scenario.SetCurrentScenario` | 0x134F7C | 0: ported | yes, both |
| 5 | `.bmsel` | two lists of names | 0x166510 | 0.8 | no |
| 6 | `.bmscd` | the walls, floors and other shapes (+0x4E0). INGAME and MAINMENU only | 0x1573BC | written, with row 7 ([collision.md](collision.md)) | yes |
| 7 | `.bmscc` | the shapes that the camera keeps to, the same format (+0x4FC). INGAME and MAINMENU only | 0x157C80 | | yes |
| 8 | `.bmsev`, `.bmses`, `.bmsem` | the surroundings: how each place looks, its sounds, its music | 0x14B4CC: 0x1644F4, 0x1657E0, 0x164B60 | 9.4 | yes. `.bmsev`: docs/graphics.md; the others: [audio.md](audio.md) |
| 9 | `.bmssa` | the sub-areas: their setups, each with the names of its groups and packs | 0x1465BC, 0x15F054, 0x146058 | 0: ported ([sub-areas.md](sub-areas.md)) | yes |
| 10 | `.bmsnd` | sounds that stand in places, as entities with a sound part, and the areas with a sound or music ([placed-sounds.md](placed-sounds.md)) | 0x157940, 0x168444 | about 9 | yes |
| 11 | `.bmsld` | **the actors**, and the groups they are in | 0x157910, 0x1668C8, 0x18A560 | ported ([scenario.md](scenario.md)); in INGAME the level's object for blocks is there before, for the items that hide behind one ([items.md](items.md)) | yes |
| 12 | `.bmsbk` | blocks that can be broken. INGAME only | 0x14B6DC | ported ([blocks.md](blocks.md)) | no |
| 13 | `.bmsnav` | where creatures can walk and fly; part of the scenario, +0x3A4 | 0x157320, 0x16EE2C | ported ([ways.md](ways.md)), but for the list at its end | no |

Then, still in 0x130790:

- 0x15E808 goes through all the actors and all the sub-areas' setups and makes one more group (its name is at 0x705AA0), which 0x1462D4 turns on at once: the actors that no
  sub-area has, in any of its setups. 0x161094 does the same with the blocks that break, 0x705A98. All four of the title's actors are in its sub-area's group, so nothing is left for this one there.
- The `_discardables` packs are unmounted, except in CREDITS (0x1335C0, 548 bytes): from here on the files of this table are gone.
- **The first sub-area.** With a player or a start point named in the request, the player is placed and the sub-area is the one there. With neither, and exactly one sub-area
  (+0x144 of the manager is 1), that one is entered (0x145920). That is the title's case.
- The scripts are called: `ScenarioMenu.InitScenarioMenuGameBlackboard`, **`Scenario.InitScenario`** with the level, the scenario, the start point and whether it is a reload,
  then `CurrentScenario.OnLoaded` or `OnReloaded`.
- The fade in: 1 in the request's +0x58 brings the screen back from black, 2 the picture behind the menus (0x156C4C). The request is cleared; entities that wait to go are dropped (0x14428C); the packs are swept.

INGAME also makes two more objects (`*0x76F218`, 0x142D10: the [effects that all levels share](effects.md#fired-once); `*0x76F278`, 0x14A93C: the [husks](husks.md)) and tells the [minimap](minimap.md) (0x150980, in every mode).

Not followed: the name ending in `.bgph` that 0x130790 also builds. The title's room has no such file.

**In ours** the actors' file is read into the scenario's list, the shapes and the sub-areas are read, the surroundings' look is kept, and the scripts are loaded and called. The actors
and the blocks that no sub-area has get their group, and the only sub-area is entered (section 3). Left
out and named in the log: the sounds, and the creatures' paths. Nothing was found to read the names of `.bmsel`.
Also left out, without a line in the log: a list at the game object's +0x1384 that 0x130790 empties (0x1313E4); what is in it: not checked.

### 0x12F9F0, 1,752 bytes: starting it

Calls `Scenario.HideLoadingScreen`, puts each player there is into the scenario (0x1D7F6C) and at the start point, tells the minimap (0x14DF74, 0x14F5AC, 0x157970) and
calls `Scenario.ActivateDefaultCamera`. Before all that it waits for a second (0x15237C with 1,000); ours doesn't (docs/fixes.md). Most of it runs only with a player, so little of it at the title.

### The start point

A start point is an actor of the level with the part `CStartPointComponent` (`src/game/world/start_point.h`). The level tells it (0x38BAE0), in this order: a script's function, a
camera of the level, whether that camera looks at once (+0x58), whether the player is put on the ground (+0x59), and one more yes or no (+0x5A; what for: not checked).

1. **While the files are read** (0x131C94 to 0x131CEC) the player goes to the point's place, with the colliders. The camera's shape there, looked for in the layer CAMERA_RED (0x159030, each
   polygon alone: 0x1700FC), names the sub-area (0x14648C), and that one is entered.
2. **When the scenario starts** (0x12FB94 to 0x12FEE8) the player is put there again and turned as the point is; the sides of the movement follow from the angle, and it is stopped.
   With +0x59 the place is that of the ground less than 1,000 below, higher by how far the model reaches down (0x1F923C); without such ground it is the point's own.
3. Then the point tells that someone arrived (0x14C0C0): its script's function is called, and its camera looks.

In the first level the point is above the ship, and +0x59 is off: Samus falls about 20 units onto the ship's lid, whose collider hangs on a bone of the ship's model. An earlier test that put Samus
there by hand saw a push of 19 units to the left; with the loading's own start it doesn't happen, and it wasn't explained.

**Not ported:** the script's function, as an actor's script isn't; and the lower screen's menu (0x131D98). The log names them.

## 2. From the actors' list to something in play

1. **`.bmsld`** (0x1668C8, 7,036 bytes) starts with an 8-byte head and five counted lists of points, paths, shapes (two) and cameras, which the title's room has empty ([scenario.md](scenario.md)). Then come
   19 counted lists of actors, all of one format, each actor read by 0x18A560; the title uses one of them. An actor has
   a name, an actor file's name, a place and turn (six floats), and what this one actor's parts are told.
   Last come the groups: a name, a count and that many actors' names (0x19CEB0 makes one).
2. **The actor file, `.bmsad`** (class `CCharClass`), is looked for by name in eight folders in turn: weapons, characters, props, logic, items, spawnpoints, events, swarms (0x1A7B38).
   It is read once and kept in a table at `*0x76F260` (0x1840E4, 0x1A3A38, 0x1C471C, 3,120 bytes). In this order it holds the model's place and size numbers; the list of parts by
   class name, each with its calls, their arguments and its settings; **after all the parts**, the groups of actions, each with calls of its own and timed events (0x1E84B4, 0x1F8800); and
   last a list of sounds. All of it is read ([actor-files.md](actor-files.md)).
   The settings go to a class of their own for each kind of part: 104 classes with 653 settings, about 80 KB, of which five classes are ported. The registration that the tunables use
   covers all their kinds ([reflection.md](reflection.md)).
3. **The entity** (class `CEntity`, 0x1C8 bytes, 0x1E9910) is made by 0x1A8290: one part per name in the file, found through the class registry, given its data (table +0x14)
   and hung on the entity (0x1D6510), which also keeps short ways to the usual ones (0x1D6A00). The parts are sorted (0x1D6808) and started (0x1B9C68: table +0x1C for all, then +0x18).
4. **The calls**: each one from the file, then each one from `.bmsld`, goes to its part by name (0x1E9714, table +0x6C; what a part doesn't know goes to `CComponent`'s, 0x249A14).
   This is where `LoadModel` and `LoadAnimTree` load things. Then every part is told it is complete (0x1B9AC0, table +0x2C).
5. **Asleep until its group is on.** An actor from the list is marked at +0x120, so its parts are not woken while it is in no scenario (+0x60 empty; 0x1B9B64).
   Turning a group on (0x1789EC, 0x19D648) puts it into the scenario's list (0x1D7F6C), and 0x1B9D10 then wakes the parts (table +0x44, +0x58).
6. **The step**: the entities' loop (0x26DBD4) calls 0x19B850 for each, which steps its parts (table +0x54).

**A part's table, as far as this reading goes** (30 entries): +0x14 takes its data, +0x18 and +0x1C start, +0x2C all calls are done, +0x44 and +0x48 into and out of a scenario, +0x54 the step,
+0x58 and +0x5C on and off, +0x6C a call by name.

## 3. Sub-areas

A **sub-area** has one or more **setups**. A setup names two groups of lights and scenery, groups of actors, a group of blocks, the look and sound of the
surroundings, and the actor files and packs it needs (0x1465BC). They are read, and one can be entered from nowhere ([sub-areas.md](sub-areas.md)): of the table below rows 1, 3, 4
and 5, the scenery, the actors, the blocks ([blocks.md](blocks.md)) and the look of row 2 are ported.

Entering one (0x145920, 588 bytes):

| | what | where | left, KB |
|---|---|---|---|
| 1 | which packs and actor files must come and go | 0x1615F8 | ported |
| 2 | its surroundings: how it looks, sounds and which music | 0x15E3BC | ported |
| 3 | loads its packs, `subareas/subarearp<n>`, drops the ones not needed | 0x15FEA4 | ported, but for cutscenes |
| 4 | **turns its eight parts on**, by number: 0 the shapes from `.bmscd` to use (0x178FCC), 1, 2 and 5 groups of lights and scenery, 3, 4 and 6 groups of actors, 7 a group of blocks that break (+0x13D0, which 0x14B6DC fills) | 0x18260C, 0x147FAC | 5.2 |
| 5 | tells the script: `CurrentScenario.OnSubAreaChange` | 0x18406C | ported |

With an earlier sub-area it is a crossing instead, spread over many steps: smooth (ported), or, when files change, faded, with the player walked across (ported as well): [sub-areas.md](sub-areas.md), "Crossing".

## 4. Leaving

As another level is loaded (0x132594, `leave_scenario`): the sounds end, the camera's controllers go, the entities that are on their way out or in go, the input rests until the new level starts, and nobody takes
steps in cutscenes any more. Then the level is taken down (0x1329FC, `take_level_down`), as also when the mode changes or the program ends (docs/game-object.md, section 3):

1. the shared effects end;
2. the level's script hears `OnExit`, with everything still in its place, Samus in the level too;
3. the three players are taken out of the scenario, and the sounds of the first two end;
4. every other entity leaves it (0x158234, 0x158518), and goes;
5. the camera forgets the level, the volatile blackboard is emptied if that is asked for, and what flies about of drops goes;
6. the two scripts are unloaded if that is asked for, and then the scenario goes, with its scene;
7. the other entities, the players and the store go, if that is asked for;
8. the minimap is put away.

The order is compared for every combination of what is asked for (`level_left_00132594`, `level_taken_down_001329FC`). What the original has to tidy of packs and of cutscenes loaded ahead (0x12F2FC, 0x17F934, 0x134588) ours hasn't.

On the way from play to the title, and from the title to play, the level goes at once with everything else, not as the next one is loaded.

**What the next level doesn't find** (0x00132764, 0x00132C94, 0x00132CF4): on an ordinary way to another level the volatile blackboard is emptied, and the level's two scripts are
unloaded, so what such a script keeps in its own table is as in its file when she comes back. Going back to a checkpoint keeps both. A script that was loaded twice, as by going back to a checkpoint in its
level, has to be unloaded twice and so stays. Few scripts keep anything in play: those of Areas 5, 9 and 10 and of the surface after the Queen. Those of 9 and 10 set it again before they read it. Two are read first: Area 5's `oManicMinerBotEntity`, the
machine of the chase, by the triggers on its way, and `bAfterCredits`, which is set only on the way out of the credits. Of ours only the word that a bomb killed the Queen is on that blackboard, and each
such death sets it again.

The entities leave the scenario while its sub-areas and scenery are still there. So the script of a trigger that a player is taken out of then, such as the pool's in `s000_surface`, can still change a sub-area's setup.

## 5. The title's room

### What the cartridge has for it

| pack | files |
|---|---|
| the room's | 70: 22 textures, 22 models' animations, 16 sounds, 4 models, 4 cameras' animations, 1 particle file, 1 light file |
| its `_discardables` | 16: 4 actor files, 2 scripts, 2 animation trees, and one each of `.bmsld` (4 actors, 1 group), `.bmssd`, `.bmssa`, `.bmsnd`, `.bmsev`, `.bmses`, `.bmscd`, `.bmscc` |
| its only sub-area's | 5 sounds, and 1 actor file in the twin |

There is **no** `.bmsel`, `.bmsbk`, `.bmsnav` or `.bmsem`. The `.bmssd` (366 bytes) has no scenery, 6 lights and 1 group with all 6. The `.bmsld` places all four actors through one group, and
tells each one thing.

The four actors use 7 classes of parts:

| part | actors | own code, KB | left with all it calls, KB |
|---|---|---|---|
| `CModelUpdaterComponent` | 4 | 4.9 | 23.2 |
| `CAnimationComponent` | 4 | 3.9 | 13.0, and 25.6 for the trees |
| `CCallbacksComponent` | 4 | below 0.1 | 0.1 |
| `CAudioComponent` | 4 | 0.6 | 26.7 with the list of sounds |
| `CFXComponent` | 2 | 16.1 | 47.2 |
| `CInventoryComponent` | 1 | 0.7 | 2.1 |
| `CMenuAnimationChangeComponent` | 1 | 0.5 | 0.5 |

One tree is a single node (`CSkeletalAnimationNode`); Samus's has a filter node with two animations under it, for the upper and the lower body.

The room's script calls four script functions of the game, all ported: `SetCurrentEnvironmentPreset` (0x2424AC), `PlayCameraAnimation` (0x235E30),
`SetEntityAction` (0x22E49C) and `DisableEntity` (0x22B7E4). `ActivateDefaultCamera` of `scripts/scenario` has what it needs ([scene.md](scene.md), "How it follows Samus"). What `InitScenario` needs: not checked.

### The shortest way to seeing it

| | what | left, KB |
|---|---|---|
| a | the actor file read: its parts and calls (0x1C471C) | 0: ported ([actor-files.md](actor-files.md)) |
| b | the rest of the file: its groups with their calls, its actions (0x1F8800) and its list of sounds. All come after the parts, so the parts can be used without them | 0: ported, but for loading the animations (0x209DBC, 0.9) |
| c | the entity and its parts made and told (0x1A8290) | 0: ported ([entities.md](entities.md)) |
| d | placed, named, in the lists, found, groups turned on, stepped (0x1789EC, 0x26DBD4) | 0: ported ([entities.md](entities.md)); from one group to another (0x1795A4, 0x1798B4) is left, 1.5 |
| e | the scenario object (0x158614) | what ported code needs: ported ([scenario.md](scenario.md)) |
| f | the actors' list (0x1668C8) | ported ([scenario.md](scenario.md)) |
| g | 0x116450, 0x130790 and 0x12F9F0 themselves, with the packs' two (0x132EF8, 0x1335C0); all else behind hooks that report | 12.4 |
| h | the model part: its loading and its step (0x3AB2AC, 0x3AB674, 0x3AAE4C) | 0: ported ([entities.md](entities.md), "The model"), but for a model that hangs on another (0x3AAC48, 0x3AA630), 1.9 |
| i | the sub-areas' file (0x1465BC) | 13.0 |
| j | the first sub-area's groups turned on (0x145920, 0x147FAC) | 0: ported |
| k | the camera entity "MainCamera" and its part (0x26C724, 0x2EAA24, 0x2EB3B0); it also gets a script part, not counted. Ported, without what the controllers do of their own ([scene.md](scene.md)) | 15.1 |
| l | the camera moved by a file (0x185954, `PlayCameraAnimation`, and 0x4C5C04, by which the menu asks for its view), without what keeps it to a region. Ported ([scene.md](scene.md); 0x4C5C04 in [menus.md](menus.md)) | 16.0 |
| | **the room, standing still, in the light of its surroundings** | **152.1** |
| m | the animation trees (0x1EA0BC and the nodes; ported: [animation-trees.md](animation-trees.md)) and the animation part (0x352508; ported) | 38.6 |
| n | the rest of the model part: blinking, tints, a second model (0x3A9DF8, 0x3A9714, 0x3A8B74); ported | 10.5 |
| o | the room's lights (0x195EA4) | 0: ported ([scenery.md](scenery.md)) |
| p | the small parts and the other three script functions; ported | 6.7 |
| | **the room as it is meant to be, without sound and particles** | **225.6** |

The reader of the camera's file itself (`MCAN`, 0x551AA0) is behind a table of kinds, so it isn't in l: 1.5 KB. Ported.

**What can wait, though the room has it:**

- **The sub-area's packs** (0x15FEA4): the four models and the four actor files are in the room's own packs. The sub-area's hold sounds and one actor file
  that the list doesn't use. Two actor files also name models and effects that are in none of the room's packs; which pack brings them, and whether they show: not checked.
- **Both collision files**: read at the title, but nothing there falls or walks. The camera follows its file, not the regions (inferred from the script; the region's use in 0x35BF38 isn't read).
- **All sounds**, and the touch of light on the console (`CFXComponent`).
- **The minimap, cutscenes, blocks, creatures' paths**: nothing in the room uses them.
- **Leaving**, until a game can be started.

## 6. The first room to stand in

That is in `s000_surface`, where a new game starts. The same readers get much more to do there:

| | the title's room | the surface |
|---|---|---|
| actor files, classes of parts | 5, 7 | 58 in its packs (some more than once), 49 |
| scenery models placed by the first list of `.bmssd` | 0 | 187 |
| files the title doesn't have | | `.bmsnav`, `.bmsbk`, `.bmsem`, 16 more collision files (some more than once), behavior trees, 50 or so scripts |
| sub-areas' packs | 1 | 2 |

What it needs beyond sections 1 to 5:

| what | where | left, KB | under |
|---|---|---|---|
| the scenery: `.bmssd`'s other lists | 0x195EA4 | in o above | MSR-13 |
| the level's collision and the camera's regions | 0x1573BC, 0x157C80 | written; testing shapes against each other is left, in [collision.md](collision.md) | MSR-9 |
| the parts nearly every actor there has: script, collision, interpolation, faction, start point | their classes | 40.7 | MSR-13, MSR-9 |
| leaving a level | 0x132594 | 60.9 | MSR-13 |
| creatures' paths | 0x157320 | 7.6 | MSR-9 |
| particles | 0x267B7C | 47.2 | MSR-8 |
| the minimap told of the level; ported but for how it looks ([minimap.md](minimap.md)) | 0x150980 | 126, most of it the minimap itself | MSR-14 |
| INGAME's enter, step and HUD | docs/game-object.md, row J | 15.9 | MSR-6 |
| Samus: her input, movement, collision, guns | not sized here | | MSR-10 |

Standing on the ground needs the scenery, the collision, the first sub-area's packs, the common parts and a first piece of Samus. Blocks, paths, sounds, particles,
crossings and the minimap can come after it.

## 7. Proposed stories

8 points have been 9.6 and 13.1 KB so far (MSR-91, MSR-77). Letters are rows of section 5.

### To the title's room

| | story | rows | KB | points | waits on | what can be seen when it is done |
|---|---|---|---|---|---|---|
| 1 | An actor's file is read: which parts it has and what each is told | a | ported, 13 | 8 | | [actor-files.md](actor-files.md) |
| 2 | The rest of an actor's file is read: its groups, its actions (which animation, how long, what happens when) and its sounds | b | ported, 9.6 | 8 | 1 | [actor-files.md](actor-files.md) |
| 3 | A thing in the game is made of parts, as its file says | c, the making | 10 | 8 | 1 | a drawn actor file becomes an entity like the original's |
| 4 | Things have a place, are found by name, and take a step | rest of c, d | 18.4, in two | 8 and 5 | 3 | groups turned on wake their things; parts step in the original's order |
| 5 | The room object, and the list of actors that stand in it | e, half of f | 12 | 8 | 3 | the title's four actors are made, each in its place |
| 6 | The groups and other lists of a level's actors | half of f | 12 | 8 | 5 | every level's list on the cartridge is read to its last byte |
| 7 | An actor loads its 3D model and shows it | h | 12.7 | 8 | 4 | an actor from a file is drawn, in a run without a window |
| 8 | A level's sub-areas are read | i | 13.0 | 8 | | a tool counts the sub-areas and setups of every level |
| 9 | The game loads a scenario: the steps in order | g | 12.4 | 8 | 5 | the title asks for its room and gets it; what isn't ported is reported by name |
| 10 | The first sub-area comes on | j | 5.2 | 3 | 4, 6, 8, 9 | the four actors are in play |
| 11 | The game's main camera | k | 15.1, in two | 8 and 5 | 4 | the room's scene has a camera |
| 12 | A camera moves as its file says | l, and the file | 17.5, in two | 8 and 5 | 11 | **the room behind the title is seen for the first time**, with 7 and 10 |
| 13 | Animation trees: which animation bends which bones | m, the trees | ported, 25.6, in two | 8 and 8 | 2 | an actor file's tree is built like the original's |
| 14 | An actor plays its actions | m, the part | 13.0 | 8 | 7, 13 | the room moves |
| 15 | The room's lights stand in their places | o, lights and groups | ported, about 8 | 5 | 10, MSR-84 | the room is lit as it should be |
| 16 | The title's menu and its room work together | p, n | 17.2, in two | 8 and 5 | 12, 14 | choosing in the menu moves the camera, Samus and the baby |

The points add up to 148, 106 of them for the first twelve.
The order that shows the room soonest is 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12. 8 waits on nothing, and once 4 is in, 5, 7 and 11 can go side by side.

### After it

| | story | KB | points | waits on | what can be seen when it is done |
|---|---|---|---|---|---|
| 17 | Things end, and are dropped from the lists | 17.2, in two | 8 and 5 | 4 | |
| 18 | A level is left: the scenario ends, with all it holds | 43.7, in four | 8 each | 9, 17 | from the title into a game, and back |
| 19 | A level's scenery stands in its place: done, [scenery.md](scenery.md) | about 10 | 8 | 9 | the surface seen, with a camera of ours |
| 20 | A sub-area brings its own packs: done, [sub-areas.md](sub-areas.md) | 14.1 | 8 | 10 | actors of the first sub-area |
| 21 | A level's collision files are read | 7.9 | 5 | 9 | the shapes drawn over the surface, in a test |
| 22 | The parts most actors have | 40.7, in four | 8 each | 4, MSR-9 | |
| 23 | Actors that no sub-area has, and crossing into the next sub-area | 29.1, in three | 8 each | 20, Samus | |

Sounds, particles, blocks and paths are better cut when the stories before them are done.

MSR-95 (a room's light files) was 15: `.bmssd` names the lights and their groups, the light file has the lights and could move them.

## Not checked

- The two objects INGAME makes.
- Which of the calls above run at the title. The sizes come from the code alone.
- What else asks for the camera at the title between the room's script and the menu (docs/menus.md, section 9).
