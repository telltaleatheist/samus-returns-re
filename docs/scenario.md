# The scenario, and what its list puts in it

A level that is loaded is a *scenario*: class `CScenario`, 0x54C bytes, made at 0x158614 and kept at +0x318 of the game object. Its list, the file `.bmsld`, says which
creatures, doors, items and triggers there are and where. Ours is `src/game/world/scenario.h`; the entities themselves are in [entities.md](entities.md).
*Metroid: Samus Returns*, USA v0; addresses are in the decompressed `code.bin`.

## The object

| offset | what | |
|---|---|---|
| +0x008, +0x00C | the names of the level and of the scenario | |
| +0x028 | the paths, by name | |
| +0x070 to +0x18F, +0x384 | what of it is turned on, the queue, the groups | `ScenarioEntities`, [entities.md](entities.md) |
| +0x090 | the cameras, by name | |
| +0x0BC | the points, by name | |
| +0x2E8 | the shapes, by name | |
| +0x318 | four numbers from the list | read; what they are for: not checked |
| +0x340, +0x358 | the two lists of names from `.bmsel` (0x166510) | not ported |
| +0x4D8 to +0x513 | the walls and the camera's shapes | `LevelShapes`, [collision.md](collision.md) |
| +0x514 | the list's actors, as handles | |
| +0x52C | the actor files they use, each counted as used once by the scenario | |

The rest of the 0x54C bytes: the sceneries, lights and sounds, not read closely.

**Its end** (0x59E5BC). What is in it leaves it, one after the other. One that isn't of its list (the entity's +0xF0) is deleted with that, unless it is the game's first or second player
(0x158234, 0x1D8124), and so are those that were to come. Then its actors are deleted (0x158518). Deleting happens when the lists are settled.

**Room for 256.** The three lists of what is in it, comes and leaves have a pool of 256 places each (0x158908). One more is told that it is in the scenario, takes its steps and stands in the
space like the others, but it isn't on the list. So nothing makes it leave when the scenario ends, and it keeps pointing at freed memory; ours makes it leave (fixes.md). The greatest group on the
cartridge has 143 names. Whether the game ever has more than 256 turned on at once: not checked.

## The list

`.bmsld`, read by 0x1668C8. Texts end with a 0, counts and whole numbers have 4 bytes, `f` is a float, `b` a byte. In this order:

| what | each one |
|---|---|
| a head | `MSLD` and 4 bytes, passed over |
| four numbers | `ffff` |
| points | a name, a place, and angles in degrees |
| paths | a name, a count of lines, and for each a count of places `fff` |
| shapes, twice | a name and a shape, as in the walls' file ([collision.md](collision.md)) |
| cameras | a name, position `fff`, direction `fff`, `FovX`, a `b` for `Static`, `MinExtraZDist`, `MaxExtraZDist`, `DefaultInterp`, the name of its `Controller` |
| **19 lists of actors** | below |
| groups | a name, a count, and that many actors' names |

An actor (0x18A560): its name, its actor file's name, a place `fff`, angles `fff` in degrees, a count of calls. A call: the part's name, the function's name, a count of arguments, each
a letter (as a whole number) and a value: `i`, `f`, `b`, or a text for `s`. With any other letter nothing is read.

**Kept by name.** Of two points, paths or cameras with one name the first stays; of two shapes the later is found. A point's angles are kept in radians, each within half a turn. A camera is a
`CLogicCamera`, 0x5C bytes, whose field names are those above (0x2733DC). **The polygon shapes are made solid** (their +0x8C, 0x167658): what is wholly inside touches them too, which no other
file's shapes do. Nothing ported asks for any of the four yet.

**The groups** (0x168078, 0x19CEB0). Each name is looked for among the actors (0x1BB540). One that none of them has is passed over, without a word. A group's name that is there already takes the
place of the old group. Then the script's garbage collector takes a step (0x15C2D4).

**Making an actor:**

1. The actor file is looked for among those the scenario has, then read (0x1BB5E0).
2. The entity is made with the flags 0x28 (0x1C8540): it waits for its group, and is in none of the game's lists yet. So its name stays as it is, even when two have the same.
3. It is placed and turned (0x1AC918). Of its parts only the model is told. The entity keeps the angles brought between minus half and half a turn (0x1C42F8), the model gets them as they are in the file.
4. It is noted at +0x514 (0x1BB3A8).
5. Each call goes to its part, like those from the actor file.
6. `PreBeginPlay` for each part (0x1B9AC0).

Which of the 19 lists an actor is in makes one difference only: those in the sixth, the seventh and the ninth get +0xE9, so they step with the enemies.

## What the cartridge has

20 levels have a list. The main menu and the credits have the same one, which is empty, so there are 19 different ones. All are read to their last byte.

| | |
|---|---|
| actors | 4,899, from 4 at the title to 453 in one level |
| actor files they use | 120 |
| actors turned some way | 2,356 |
| actors with a call or more | all; 5,860 calls |
| lists used, of the 19 | 10 |
| groups | 635, of which 28 are empty; 9,530 names in them |
| actors in no group, in more than one | 12, 2,695 |
| names in groups that no actor of the list has | 247 |
| points, paths, shapes, cameras | 637, 913, 1,341, 28 |

No name comes twice among a list's groups, points, paths or shapes. The shapes are all of polygons. The calls name few functions: `SetScenarioParams` for a spawn point (1,785), a spawn group (799), the model (658), a start point (309), life (235), a
"smart object" (151), a trigger (136), what is picked up (36) and what is used (10); `SetAABBTriggerScenarioParams` for a trigger (780); and `AddActivationCondition` for a trigger (961). None of the three is a
function that a component registers: each goes to the part's own call by name. A function's arguments have the same letters each time, but for `AddActivationCondition`, whose last ones may be missing.

A component that isn't ported does nothing with its calls. The log names each such function once.

## Not ported yet

- `CLogicCamera` isn't in the class table, so its fields can't be asked for by name.
- The texts at +0x7BC of the game object (0x1A53BC): those of an actor file's second list of names, unless `.bmsel` names the file.
- An entity isn't taken out of the store at `*0x76F270` (flag 0x08).
- The reading doesn't stop, as the original does before the shapes, after a camera and before an actor, when +0x1378 of the game object is set ([level-loading.md](level-loading.md), section 1).
- Nothing makes a scenario yet: loading one step by step is [level-loading.md](level-loading.md)'s.

## Tests

- `scenario_list`: drawn lists of drawn actor files, through 0x158614 and 0x157910, with the original's own object and all its lists. Compared are what each part is asked and
  told, in order and with the arguments, then every actor with its place, angles and parts, the scenario's actor files with their counts, what is kept by name, and the groups. Then some actors
  and some that aren't of the list are put in the scenario, two of those as the players, two groups are turned on, and it ends. Damaged lists, given to ours only, are refused.
- `scenario_list_real`: the same with the 19 lists on the cartridge.
- `level_real`: the title's 4 actors and the greatest level's 453. Their nine greatest groups are turned on, first without a player and then with one, until more than 256 are on, then off, and
  two on again, with 42 steps for everyone in between. The parts are doubles that say what they are told, but for the collision parts: each side has its own, with the actors' own files, and the
  colliders in the level's space are compared, with their layers and places (103 at most). The level's walls aren't in it, and no model has a bone for a collider to follow.
- Not compared: those that are to come when the scenario ends, as nothing ported puts any there.
