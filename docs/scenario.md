# The scenario, and the actors its list puts in it

A level that is loaded is a *scenario*: class `CScenario`, 0x54C bytes, made at 0x158614 and kept at +0x318 of the game object. Its list, the file `.bmsld`, says which
creatures, doors, items and triggers there are and where. Ours is `src/game/world/scenario.h`; the entities themselves are in [entities.md](entities.md).
*Metroid: Samus Returns*, USA v0; addresses are in the decompressed `code.bin`.

## The object

| offset | what | |
|---|---|---|
| +0x008, +0x00C | the names of the level and of the scenario | |
| +0x028 | the paths, by name | not ported |
| +0x070 to +0x18F, +0x384 | what of it is turned on, the queue, the groups | `ScenarioEntities`, [entities.md](entities.md) |
| +0x090 | the list's fifth kind, by name | not ported |
| +0x0BC | the points, by name | not ported |
| +0x2E8 | the shapes, by name | not ported |
| +0x318 | four numbers from the list | read; what they are for: not checked |
| +0x340, +0x358 | the two lists of names from `.bmsel` (0x166510) | not ported |
| +0x4D8 to +0x513 | the walls and the camera's shapes | `LevelShapes`, [collision.md](collision.md) |
| +0x514 | the list's actors, as handles | |
| +0x52C | the actor files they use, each counted as used once by the scenario | |

The rest of the 0x54C bytes: the sceneries, lights and sounds, not read closely.

**Its end** (0x59E5BC). What is in it leaves it, then its actors are deleted, which happens when the lists are settled (0x158234, 0x158518). What is in it without being of its list is
deleted there too, but for the player: ours leaves that out.

## The list

`.bmsld`, read by 0x1668C8. Texts end with a 0, counts and whole numbers have 4 bytes, `f` is a float, `b` a byte. In this order:

| what | each one |
|---|---|
| a head | `MSLD` and 4 bytes, passed over |
| four numbers | `ffff` |
| points | a name, a place, and angles in degrees |
| paths | a name, a count of lines, and for each a count of places `fff` |
| shapes, twice | a name and a shape, as in the walls' file ([collision.md](collision.md)) |
| a fifth kind | a name, seven numbers, a `b`, three numbers, a name |
| **19 lists of actors** | below |
| groups | a name, a count, and that many actors' names |

An actor (0x18A560): its name, its actor file's name, a place `fff`, angles `fff` in degrees, a count of calls. A call: the part's name, the function's name, a count of arguments, each
a letter (as a whole number) and a value: `i`, `f`, `b`, or a text for `s`. With any other letter nothing is read.

**Making one:**

1. The actor file is looked for among those the scenario has, then read (0x1BB5E0).
2. The entity is made with the flags 0x28 (0x1C8540): it waits for its group, and is in none of the game's lists yet. So its name stays as it is, even when two have the same.
3. It is placed and turned (0x1AC918). Of its parts only the model is told. The entity keeps the angles brought between minus half and half a turn (0x1C42F8), the model gets them as they are in the file.
4. It is noted at +0x514 (0x1BB3A8).
5. Each call goes to its part, like those from the actor file.
6. `PreBeginPlay` for each part (0x1B9AC0).

Which of the 19 lists an actor is in makes one difference only: those in the sixth, the seventh and the ninth get +0xE9, so they step with the enemies.

## What the cartridge has

19 lists, one of them empty: the main menu's. All are read to their last byte.

| | |
|---|---|
| actors | 4,899, from 4 at the title to 453 in one level |
| actor files they use | 120 |
| actors turned some way | 2,356 |
| actors with a call or more | all; 5,860 calls |
| lists used, of the 19 | 10 |
| groups | 635, of which 28 are empty; 9,530 names in them |
| actors in no group, in more than one | 12, 2,695 |
| points, paths, shapes, the fifth kind | 637, 913, 1,341, 28 |

The shapes are all of polygons. The calls name few functions: `SetScenarioParams` for a spawn point (1,785), a spawn group (799), the model (658), a start point (309), life (235), a
"smart object" (151), a trigger (136), what is picked up (36) and what is used (10); `SetAABBTriggerScenarioParams` for a trigger (780); and `AddActivationCondition` for a trigger (961). None of the three is a
function that a component registers: each goes to the part's own call by name. A function's arguments have the same letters each time, but for `AddActivationCondition`, whose last ones may be missing.

A component that isn't ported does nothing with its calls. The log names each such function once.

## Not ported yet

- The five kinds before the actors are read and dropped, and the groups aren't read, so nothing turns an actor on.
- The texts at +0x7BC of the game object (0x1A53BC): those of an actor file's second list of names, unless `.bmsel` names the file.
- An entity isn't taken out of the store at `*0x76F270` (flag 0x08).
- The reading doesn't stop when the game is being quit (+0x1378 of the game object).
- Nothing makes a scenario yet: loading one step by step is [level-loading.md](level-loading.md)'s.

## Tests

- `scenario_list`: drawn lists of drawn actor files, through 0x158614 and 0x157910, with the original's own object and all its lists. Compared are what each part is asked and
  told, in order and with the arguments, then every actor with its place, angles and parts, and the scenario's actor files with their counts. Then some actors are put in the scenario, and it ends. Damaged
  lists, given to ours only, are refused.
- `scenario_list_real`: the same with every list on the cartridge.
