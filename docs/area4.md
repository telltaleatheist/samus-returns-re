# From the fourth elevator to the sixth area: Area 4

What Area 4 asks of Samus from the elevator that brings her out of Area 3 to the one that takes her down to Area 6, and which of the original's code does it. The page before this one is [area3.md](area3.md).

The area is two levels: `s040_area4`, with the elevators from Area 3 and to Area 6, two seals and the Spazer Beam; and `s050_area5`, below it, with the Diggernaut's chase, the Super Missile, the Space Jump and the first Zeta. The files give `s050_area5` a number of its own, but it has no seal, its elevator calls the functions for rides within an area, and its two Metroids are needed for the second seal of `s040_area4`. So both are one area here.

- **Tried** (2026-12-29): ours ran without a window, with Samus put at one of the levels' own starting points, or at a place on the way, and given what she would have.
- **Read:** taken from the levels' files, their scripts, the original's code and the map of what is solid. What doesn't say "tried" is only read. **Nobody has walked the area yet**, so the order below is the maps', not a player's.

Sizes are of the original's code, in KB: what isn't ported of a class's file.

## In short

**The area can't be finished yet.** Two things stop her, both in `s050_area5`:

- **The Zeta doesn't fight.** It is made, but has no AI, so it leaves no DNA. The second seal wants three, one from every Metroid that is left, and without them the way to Area 6 stays under poison.
- **The Diggernaut's chase doesn't happen.** Its two scenes are passed over and nothing follows her. The scene at the end is also what gives the Space Jump and opens the rooms behind.

**Three of the four Metroids can be beaten** (tried): `Alpha_001`, `Gamma_001` and `Gamma_002`. Both seals take their DNA and drain their pools (tried).

**The Spazer Beam and the Super Missile can be taken and fired** (tried). So can the Space Jump, once its sphere is there, and it jumps again in the air (tried, with the scene at the end switched on for the try).

**Four kinds of creatures stand still or aren't seen:** the autoad, the gawron, the stronger moto and a tsumuri that drips acid.

Both levels load and run from all their 32 starting points without a crash and with less than 0.3 GB. Two of `s040_area4` lie in the first pool, and kill her as long as it is full; the game uses them only later.

## The way

### `s040_area4`, to the first seal

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the elevator from Area 3; **halzyns**, the first **gawron** | "The creatures" | the elevator's place is right (tried); the gawron isn't seen |
| 2 | **the first seal**, `LE_ChozoUnlockAreaDNA_001`, which wants one DNA, and its pool, `hazarouspool_04` | "Two seals" | it takes one of the DNA, and the pool drains (tried) |
| 3 | to the left through `Door006`, for a charged shot: the save station, the Teleport Station, a tall shaft with **autoads** | "The creatures" | the autoads stand still (tried) |
| 4 | down through `Door007`, another for a charged shot, and to the left through a long hall: a door for missiles, and behind it **the Spazer Beam** in the hands of a statue | [abilities.md](abilities.md) | she takes it, the message comes, and three shots fly (tried) |
| 5 | down through `Door008`, which opens from one side: **Metroid** `Alpha_001`, Evolved, behind `Door012` | [alpha.md](alpha.md) | beaten, and its DNA taken (tried) |
| 6 | up the shaft, past the ammo recharge, and through a door for the Spazer Beam: **Metroid** `Gamma_001`, with three caves, and a loop of swing points, crystals and brambles between them | [arenas.md](arenas.md), [gamma.md](gamma.md) | it fights and flees in the first cave, and was beaten in each of the other two, which were set up by hand (tried) |

One Metroid is enough for the first seal, and `Alpha_001` is the nearer one.

### `s050_area5`, the chase

The elevator lies on the right, behind the first pool.

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 7 | the elevator from `s040_area4`; `Door006` for a charged shot, `Door013` for missiles; `LE_SaveStation_001` | nothing | loads there and is right to look at (tried) |
| 8 | a statue that is broken: the cutscene `brokenchozostatue` | [cutscenes.md](cutscenes.md) | it plays (tried) |
| 9 | **the Diggernaut's chase**, in three stages, each with its own starting point | "The Diggernaut's chase" | nothing follows her (tried) |
| 10 | **the Space Jump**, which falls out of the machine at the end | "The Diggernaut's chase" | only with the scene switched on (tried) |

### `s050_area5`, the upper half

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 11 | from the end of the chase up on the right and through `Door007`; the Teleport Station, `LE_SaveStation_002`, the energy recharge; two events in the background; **tsumuris that drip acid**, motos, stronger gulluggs | "The creatures" | the tsumuris stand where they are (tried) |
| 12 | a door for missiles: **the Super Missile** | [abilities.md](abilities.md) | she takes it, and it flies (tried). From there on three doors open that only it opens |
| 13 | up on the right: **Metroid** `Gamma_002`, Evolved, with three caves; gawrons | [arenas.md](arenas.md) | fights in all three, was beaten in the first (tried) |
| 14 | on the left, through a door for the Super Missile or one for the Spazer Beam: **stronger motos**, and **Metroid** `Zeta_001` | "The Zeta" | nothing happens in its room (tried) |

### Back to the second seal

With the three DNA the pool `hazarouspool_04sec` of `s040_area4` drains, and the way goes on through its bed to the elevator to Area 6. **The seal takes them and the pool drains** (tried, with the DNA given to her). The place where she arrives from Area 6 is right (tried).

**For later:** a door in `s040_area4` that only the Plasma Beam opens, and blocks for the Screw Attack, Power Bombs and the Baby. All of these lie before tanks or beside the way.

## Two seals

It is the first level with two seals and two pools. The first seal wants one DNA and the second three, four together. When the first pool drains, the script turns the second one on: before that she couldn't have got there. The seals are ported ([seal.md](seal.md)), and nothing is missing for the second one.

## The Diggernaut's chase

A place on the way, after the broken statue, begins it. The cutscene `intromanicminerbotchase` shows the machine behind her. Then it follows her through the rock, and she has to outrun it.

- **The machine** is an actor of its own, `manicminerbothidden`, with a movement that no other creature has, `CManicMinerBotHiddenMovement` 0x7870E8, 11.7 KB, and its settings 0x787068, 0.5 KB. The level's script calls two functions of it: `StartStage` 0x416CFC, as a stage begins, and `OnPlayerReachedSafePoint` 0x418B40, as she is safe.
- **The end** is the cutscene `manicminerbotchaseend`: the machine bursts, and the Space Jump falls out of it. The script then changes the rooms and moves two of the area's tanks to other places. For that it asks where a landmark is, `Game.GetLandmarkPosition` 0x23587C, 104 bytes. It isn't ported, and the script fails there (tried).
- **Both scenes play in ours** when they are added to those that it plays, and are right to look at (tried, in a build that was thrown away). They aren't switched on, as the chase between them is missing. An event of kind 66 in the first one isn't ported.

This isn't the fight with the Diggernaut. That is in a later area.

## The Zeta

The third form of a Metroid, and by its files the first that walks: on the floor, up the walls and along the ceiling. It bites, leaps at her, and spits fire in five ways. It can be seized with the Grapple Beam. Its scene, `introzeta`, has two takes and shows it coming out of a Gamma's skin; it plays when switched on (tried, as above).

Ported of it are the numbers that can be tuned, and what all Metroids share: the arena, the doors, the DNA. Missing, 74.5 KB:

| what | records | KB |
|---|---|---|
| its AI, settings and movement | 0x78D328, 0x78D038, 0x78D474, 0x78D264 | 26.3 |
| what its behavior tree does and asks: climbing up and down a wall, turning on it, waiting, chasing; which surface it is on, how long and with how many attacks; whether it is held by the Grapple Beam | 0x78CB4C to 0x78CFAC, 0x77FCE4 | 22.1 |
| the attack that the others build on, the bite and the leap | 0x78C548, 0x78C6EC, 0x78C28C, 0x78C778, 0x78C660, 0x78CAC0 | 8.5 |
| fire: bouncing, close, in an arc, in a burst, in a burst along the ground; how its balls of fire fly | 0x78C318 to 0x78C4BC, 0x78C5D4, 0x78C804 to 0x78CA34, 0x794568, 0x7945E8 | 17.6 |

## The creatures

4 is `s040_area4`, 5 `s050_area5`. What each does is told by the names of its classes and settings, and not by a reading of their code.

| what | how many | what it does | records | KB |
|---|---|---|---|---|
| autoad | 5 in 4 | a machine that goes after her and strikes the ground, which sends out a shock wave. Now it stands still | 0x782A4C, 0x782AEC, 0x77E024, 0x77E0B0, 0x782920, 0x7829C0 | 12.5 |
| gawron | 10 in 4, 12 in 5 | lies buried in the rock until she is near, then flies out and rams her. Now it isn't seen | 0x785B90, 0x785B04, 0x785A78, 0x7859EC | 8.1 |
| tsumuri that drips acid, `tsumurialternative` | 21 in 5 | crawls like the others, and lets acid drip where there is room below. Now it stays where it is, but can be shot | 0x78B9B8, 0x78B82C, 0x77F05C, 0x77DD80 | 8.4 |
| stronger moto | 15 in 5 | the moto's stronger kind. Now it stands still | 0x788218, 0x78818C | 3.5 |

**Ported, and here again:** halzyn, moheek, mumbo, tsumuri, moto, stronger gullugg, parabites, a swarm of bees, a swarm of fleeches, wallfires with flames and with balls of fire.

## Small things

- **Scripts:** `Game.MetroidRadarForceStateOnBegin` 0x243CF8 and its end, for the sign of a Metroid nearby, and `GUI.ElevatorStartUseActionStep1InnerArea` 0x2450A8 for the lower screen in a ride. Neither stops her. The scripts of the creatures that aren't ported fail as they are made.
- **A fan that is blocked:** `LE_Fan_002` of `s040_area4` turns only once the Grapple Beam has moved the block before it. Its script is there; not tried.
- **An action's event 151** and the effects' `FXCreateCustomMaterial` come up here too, as in [area3.md](area3.md).
- **The Teleport Stations' starting points:** put there, Samus is still not free to move after 600 steps. Not looked into: she may be waiting for the ride that the try didn't make.
- **As a level with lava is left,** a script, `LavaZone.OnDisable`, fails in ours. It was seen only as the program quits, and in Area 3 too.

## What is missing, in the order for making it

Each row is one hand-in. Rows 1 to 5 open the way. The rows for the chase and for the Zeta don't touch each other, so two can work side by side.

| | what | KB | points | after |
|---|---|---|---|---|
| 1 | the Diggernaut's chase: the machine's movement, both scenes, where a landmark is, the Space Jump at the end | 12.3 | 5 | |
| 2 | the Zeta, first part: its scene, AI, settings and movement; it stands in its room, can be hurt and killed, and leaves its DNA | 26.3 | 8 | |
| 3 | the Zeta, second part: its behavior tree, with the walls and the ceiling, and the Grapple Beam's hold | 22.1 | 5 | 2 |
| 4 | the Zeta, third part: the bite and the leap | 8.5 | 3 | 3 |
| 5 | the Zeta, fourth part: fire | 17.6 | 5 | 3 |
| 6 | the gawron, 22 of them in both levels | 8.1 | 3 | |
| 7 | the tsumuri that drips acid, and the stronger moto | 11.9 | 3 | |
| 8 | the autoad | 12.5 | 3 | |
| 9 | the area on foot, from elevator to elevator | | 5 | 1 to 5 |

Some 119 KB and 40 points in all; the Zeta alone is 74.5 KB of it. For the way itself rows 1, 2 and 3 are the least; without 4 and 5 the Zeta would be harmless.
