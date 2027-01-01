# From the fourth elevator to the sixth area: Area 4

What Area 4 asks of Samus from the elevator that brings her out of Area 3 to the one that takes her down to Area 6, and which of the original's code does it. The page before this one is [area3.md](area3.md), the one after it [area6.md](area6.md).

The area is two levels: `s040_area4`, with the elevators from Area 3 and to Area 6, two seals and the Spazer Beam; and `s050_area5`, below it, with the Diggernaut's chase, the Super Missile, the Space Jump and the first Zeta. The files give `s050_area5` a number of its own, but it has no seal, its elevator calls the functions for rides within an area, and its two Metroids are needed for the second seal of `s040_area4`. So both are one area here.

- **Tried** (2026-12-29): ours ran without a window, with Samus put at one of the levels' own starting points, or at a place on the way, and given what she would have.
- **Read:** taken from the levels' files, their scripts, the original's code and the map of what is solid. What says neither "tried" nor "walked" is only read.
- **Walked** (2026-12-29): she went from elevator to elevator by buttons alone, which a program found by trying. The section "On foot" has the way, in the order that it took.

Sizes are of the original's code, in KB: what isn't ported of a class's file.

## In short

**It can be played from one elevator to the other** (walked), with the four Metroids, both seals, the Spazer Beam, the Space Jump and the Super Missile. Nothing that is known stops her.

**The Zeta fights, can be beaten and leaves its DNA** (tried): it goes from the floor up the walls and along the ceiling, bites, leaps over her, spits fire, and can be struck back or pulled down with the Grapple Beam. The second seal wants three, one from every Metroid that is left.

**The Diggernaut chases her** through all three stages, can catch her, and leaves the Space Jump at the end (tried). She can outrun it (walked).

**All four Metroids can be beaten** (tried): `Alpha_001`, `Gamma_001`, `Gamma_002` and `Zeta_001`. Both seals take their DNA and drain their pools (tried).

**The Spazer Beam and the Super Missile can be taken and fired** (tried). So can the Space Jump, and with it she jumps again in the air (tried).

**All kinds of creatures are there** and, but for the Zeta, do what they do.

Both levels load and run from all their 32 starting points without a crash and with less than 0.3 GB. Two of `s040_area4` lie in the first pool, and kill her as long as it is full; the game uses them only later.

## On foot

Walked on 2026-12-29, in 34 minutes of the game's time. She began at the elevator with what Area 3's walk ends with and nothing beside: 114 of 299 energy and 84 missiles. She ended with 329 of 399 energy, 81 missiles, 5 Super Missiles and 14 Metroids. Played back in one go the buttons end at the same step, in the same place, with the same energy and missiles.

The buttons were found by a program, stage by stage, with many tries from save states, in the fights and the chase too. So the walk shows that the area can be played through, not how hard it is for a player at the first try.

It was walked on the build of commit 1ee621ce. Another build moves the creatures by other chances, so the same buttons don't lead through it.

1. `s040_area4`: past the first seal to the save station, and through the long hall to **the Spazer Beam**; out through `Door003`, back, up the shaft, and through `Door004` to `Gamma_001`, by its three caves. Back to the first seal, which takes the one DNA.
2. Through the bed of the pool to `LE_GrappleDest_006` and an energy tank, and with `LE_GrappleMov_001` out of the way to the elevator.
3. `s050_area5`: the save station, the broken statue, **the chase** and **the Space Jump**. Up on the right to `LE_SaveStation_002` and the energy recharge, and through `Door004` to **the Super Missile**.
4. `Door005`, `Door014`, and `Gamma_002` by its three caves. Back to the energy recharge, through `Door002` and up to the left, through `Door009` to `Zeta_001`.
5. Back through `Door002`, then `Door012` and `Door011` to the elevator.
6. `s040_area4`: to the left past `LE_GrappleDest_005` and `LE_Fan_002`, through `Door009` and `Door012` to `Alpha_001`. Back to the second seal, which takes three DNA and fills up her energy and missiles. By two rows of blocks for bombs into the drained bed, and by the elevator to Area 6.

**What the way needs of what is found here:**

- **The Spazer Beam**, for `Door003`, `Door004` and `Door009` of `s040_area4`. A shield falls after three or four plain shots from right before it.
- **The Super Missile**, for `Door005`, `Door002` and `Door012` of `s050_area5`, for the blocks on the way back from `Gamma_002`, and at `LE_GrappleDest_005`.
- **The Space Jump**, for the way up after the chase.

`Door002` and `Door009` of `s040_area4` and `Door005` of `s050_area5` open only from the right: their actor file names no weapon for the left. So from `Alpha_001` she comes back by `Door008`, which opens only from the left.

**The chase can be won by buttons alone,** with nothing changed or given. Its three stages took her 36, 24 and 37 seconds. Mostly the drill was 600 to 1700 behind her. Where it was closest, it came to where she had been one second later: at the blocks for bombs, which she has to break at once. On the last ledge it stopped 110 short of her. The Lightning Armor took the harm of the spikes on the way. That was one run by one way; the time that other ways leave wasn't measured.

**It can still be won now that its four moheeks walk** (2027-01-01), by buttons alone from the same save. The old buttons failed in the second stage: a moheek that goes round a block there hit her twice and threw her off her way, and the machine caught her. By new buttons from there on, the stages took 37, 26 and 37 seconds. She came in with 112 energy and was never below 82: spikes took 30 and that moheek 10, a pickup gave 25 back, and she ended the chase with 97. Measured at every step, the drill's front came nearest at 145 in the first stage, 787 in the second and 127 in the third, where it stops before the last ledge. It was where she had been after 0.5, 1.1 and 0.6 seconds at the least. `SP_Moheek_004`, on its ledge near the end of the first stage, didn't touch her. In five more tries of that stage, in which she lost up to two seconds before the ledge, it hit her once each, for 10 to 18 energy. Once it threw her back, by 161. She got away each time, and the drill came no nearer than 429 there. All of these ways were found by search, so they don't say how hard it is for a person.

**The whole fight with the Zeta** took 40 seconds, with 4 Super Missiles and 28 missiles, and cost her 105 energy.

**Death** was tried at three places. In the brambles of `s040_area4` she came back at the last checkpoint, before the Spazer Beam, with the energy, missiles and Aeion of then. In the second stage of the chase she came back at that stage's start, and the machine began again at once, twice in a row. In the Zeta's den she came back before the door, and its scene and fight began anew. What she carried and the Metroids counted were those of the checkpoint each time, and the area's, the chase's and the Zeta's music came as it should.

**What stopped nothing, but was wrong, and is mended:** once a menu had been open, or the page of a new ability, the music stayed the menu's in its mode until the next level. So the fights after it had no music of their own ([audio.md](audio.md)).

**Passed over:** the other tanks, the ride by a Teleport Station, the way by `Door008` of `s050_area5` through the lava, the pocket under `LE_GrappleDest_005`, and the doors and blocks for later.

## The way

### `s040_area4`, to the first seal

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the elevator from Area 3; **halzyns**, the first **gawron** | "The creatures" | the elevator's place is right (tried); gawrons burst out of the rock and ram her (tried with another one of this level) |
| 2 | **the first seal**, `LE_ChozoUnlockAreaDNA_001`, which wants one DNA, and its pool, `hazarouspool_04` | "Two seals" | it takes one of the DNA, and the pool drains (tried) |
| 3 | to the left through `Door006`, for a charged shot: the save station, the Teleport Station, a tall shaft with **autoads** | "The creatures" | an autoad sees her, runs after her and strikes the ground, which takes Aeion and her abilities for a time (tried) |
| 4 | down through `Door007`, another for a charged shot, and to the left through a long hall: a door for missiles, and behind it **the Spazer Beam** in the hands of a statue | [abilities.md](abilities.md) | she takes it, the message comes, and three shots fly (tried) |
| 5 | down through `Door008`, which opens from one side: **Metroid** `Alpha_001`, Evolved, behind `Door012` | [alpha.md](alpha.md) | beaten, and its DNA taken (tried); on the way it comes last, from the right (walked) |
| 6 | up the shaft, past the ammo recharge, and through a door for the Spazer Beam: **Metroid** `Gamma_001`, with three caves, and a loop of swing points, crystals and brambles between them | [arenas.md](arenas.md), [gamma.md](gamma.md) | it fights and flees in the first cave, and was beaten in each of the other two, which were set up by hand (tried) |

One Metroid is enough for the first seal, and it has to be `Gamma_001` (walked). The near way to `Alpha_001` leads through the first pool, which kills her as long as it is full, and the way from the right needs the Super Missile. So row 5 comes after the chase, and on the way back to the second seal.

### `s050_area5`, the chase

The elevator lies on the right, behind the first pool.

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 7 | the elevator from `s040_area4`; `Door006` for a charged shot, `Door013` for missiles; `LE_SaveStation_001` | nothing | loads there and is right to look at (tried) |
| 8 | a statue that is broken: the cutscene `brokenchozostatue` | [cutscenes.md](cutscenes.md) | it plays (tried) |
| 9 | **the Diggernaut's chase**, in three stages, each with its own starting point | "The Diggernaut's chase" | it chases her; caught, she begins again at the stage's starting point (tried) |
| 10 | **the Space Jump**, which falls out of the machine at the end | "The Diggernaut's chase" | she shoots the sphere open, takes it and jumps with it (tried) |

### `s050_area5`, the upper half

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 11 | from the end of the chase up on the right and through `Door007`; the Teleport Station, `LE_SaveStation_002`, the energy recharge; two events in the background; **tsumuris that leave acid behind them**, motos, stronger gulluggs | "The creatures" | the tsumuris leave their acid, and the motos charge (tried) |
| 12 | a door for missiles: **the Super Missile** | [abilities.md](abilities.md) | she takes it, and it flies (tried). From there on three doors open that only it opens |
| 13 | up on the right: **Metroid** `Gamma_002`, Evolved, with three caves; gawrons | [arenas.md](arenas.md) | fights in all three, was beaten in the first (tried) |
| 14 | on the left, through a door for the Super Missile or one for the Spazer Beam: **stronger motos**, and **Metroid** `Zeta_001` | "The Zeta" | it comes, goes over walls and the ceiling, can be pulled down, can be killed and leaves its DNA (tried) |

### Back to the second seal

With the three DNA the pool `hazarouspool_04sec` of `s040_area4` drains, and the way goes on through its bed to the elevator to Area 6. **The seal takes them and the pool drains** (tried, with the DNA given to her). The place where she arrives from Area 6 is right (tried).

**For later:** a door in `s040_area4` that only the Plasma Beam opens, and blocks for the Screw Attack, Power Bombs and the Baby. All of these lie before tanks or beside the way.

## Two seals

It is the first level with two seals and two pools. The first seal wants one DNA and the second three, four together. When the first pool drains, the script turns the second one on: before that she couldn't have got there. The seals are ported ([seal.md](seal.md)), and nothing is missing for the second one.

## The Diggernaut's chase

A place on the way, after the broken statue, begins it. The cutscene `intromanicminerbotchase` shows the machine behind her. Then it follows her through the rock, and she has to outrun it.

- **The machine** is an actor of its own, `manicminerbothidden`, with a movement that no other creature has, `CManicMinerBotHiddenMovement` 0x7870E8, and its settings 0x787068 (`src/game/world/diggernaut_chase.h`). The level's script calls two functions of it: `StartStage` 0x416CFC, as a stage begins, and `OnPlayerReachedSafePoint` 0x418B40, as she is safe.
- **The end** is the cutscene `manicminerbotchaseend`: the machine bursts, and the Space Jump falls out of it. The script then changes the rooms and moves two of the area's tanks to other places. For that it asks where a landmark is, `Game.GetLandmarkPosition` 0x23587C.
- **Both scenes** are described in [cutscenes.md](cutscenes.md), "The Diggernaut's chase".

### How the chase works

**Three stages** (the table 0x731594): to the right, back to the left, and to the right again. Each has a landmark where the machine begins, a starting point of its own, and an action whose motion is the machine's way. Nobody sees that action played: the machine shows another, in which it walks, and is carried by the first (0x418B74). Nothing else moves it, and no wall stops it.

**How fast it goes** (0x5C5668, 0x4193A8) hangs on how far its drill is from her, to the side. Up to 1500 it is the way's own speed; from there it grows, to one and a half times that at 2000 and more. So she can't leave it far behind. It never waits for her when she is near.

**What the drill meets** (0x417DD8, 0x416AF4): blocks break, and where there is rock, dust and stones show. It has a second collider for her, whose touch does 100,000 of harm that nothing she has on keeps off, the Lightning Armor neither. She is turned the way the machine goes.

**The camera** (0x418A48, 0x4186C0) is the level's `CAM_ManicMinerBotRun`, 2400 farther back than its file says. It looks back toward the machine: Samus stands 0.7 of the way from the middle of the picture to the edge before her, until the drill is so near that it would come past the edge behind her. From then on that edge stays at the drill. The numbers are those of the original's picture, so a wide window shows more of the machine (not looked at). **The music** of the chase begins at once with each stage. At a safe point it fades in 5 seconds, while the area's own comes back. When the machine catches her only the tune of her end is heard, and the chase's begins again with the stage. Going to another level ends it, too.

**A stage's end.** Triggers on the way tell the script that she is safe: the machine's sound fades in 2 seconds, and camera and music are the usual ones again. The machine goes on to its way's end out of sight, and is then no longer in a stage (`m_iCurrentStageIdx` -1). The next stage begins with a trigger farther on. The third has no safe point: at the end of the machine's way the script asks whether she lives, and the scene of the end plays. On the floor of that last hall it catches her; she has to be up on the ledge at the right (tried).

**When it catches her,** she dies as always. Each stage sets a checkpoint as it begins, at its own starting point, and the level keeps the stage's number in its blackboard (`ManicMinerBotChaseStageIdx`). So after Continue she stands there and the machine begins the same stage again at once, without the scene (0x419480).

**Afterwards** the level keeps `ChaseFinished`, and the machine isn't in a stage again.

Tests: `diggernaut_chase` compares all of that with the original, by drawn requests; stood in for are what every movement does in a step, what is touched, blocks and her life. `diggernaut_chase_in_play` is the chase in the game itself, as the table above says it, with Samus put ahead of the machine instead of running. The whole way has been run by buttons too ("On foot").

This isn't the fight with the Diggernaut. That is in a later area.

## The Zeta

The third form of a Metroid, and by its files the first that walks: on the floor, up the walls and along the ceiling. It bites, leaps at her, and spits fire in five ways. It can be seized with the Grapple Beam. Its scene, `introzeta`, shows it coming out of a Gamma's skin.

Ported of it are its AI, its settings, its movement and what its tree does with that, the Grapple Beam's hold, its bite, its leap and its fire ([zeta.md](zeta.md)), and what all Metroids share: the doors, the camera, the DNA.

## The creatures

4 is `s040_area4`, 5 `s050_area5`. All are ported: the autoad, 5 in 4 ([attacks.md](attacks.md), "The autoad's shock wave", and [ai.md](ai.md), "The machines"); the gawron, 10 in 4 and 12 in 5 ([attacks.md](attacks.md), "The gawron's ram"); the acid tsumuri, `tsumurialternative`, 21 in 5, and the stronger moto, 15 in 5 (the same, "The acid tsumuri's trail" and "The stronger moto's charge"); halzyn, moheek, mumbo, tsumuri, moto, stronger gullugg, parabites, a swarm of bees, a swarm of fleeches, wallfires with flames and with balls of fire.

## Small things

- **Scripts:** `GUI.ElevatorStartUseActionStep1InnerArea` 0x2450A8 locks the lower screen in a ride ([menus.md](menus.md), "The lock of the panels"). The scripts of the creatures that aren't ported fail as they are made.
- **A fan that is stopped by a block:** `LE_Fan_002` of `s040_area4` blows until the Grapple Beam has pulled `LE_GrappleMov_003` before it, and then stands still (walked). As long as it blows it carries a bomb up from the block below, which stays whole.
- **The Teleport Stations' starting points:** put there at the start of a new game, Samus is never free to move, as the station doesn't let out who knows no other one ([smart-objects.md](smart-objects.md), "Teleport Stations"). No player meets that: who comes by a ride knows two. With two known she can go after 193 steps (tried).
- **As a level with lava is left,** the script `LavaZone.OnDisable` of each pool looks for Samus. She is there when she goes to another level, and when a player quits to the title (tried). Only as the program ended was she gone first, so it failed, without harm; now the level goes first, as in the original (0x10D144).

## What is missing, in the order for making it

Each row is one hand-in. Rows 1 to 5 open the way. The rows for the chase and for the Zeta don't touch each other, so two can work side by side.

| | what | KB | points | after |
|---|---|---|---|---|
| 1 | done: the Diggernaut's chase | 12.3 | 5 | |
| 2 | done: the Zeta, first part: its scene, AI, settings and movement | 26.3 | 8 | |
| 3 | done: the Zeta, second part: its behavior tree, with the walls and the ceiling, and the Grapple Beam's hold | 22.1 | 5 | |
| 4 | done: the Zeta, third part: the bite and the leap | 8.5 | 3 | |
| 5 | done: the Zeta, fourth part: fire | 17.6 | 5 | |
| 6 | done: the gawron, 22 of them in both levels | 8.1 | 3 | |
| 7 | done: the tsumuri that leaves acid wherever it goes, and the stronger moto | 11.9 | 3 | |
| 8 | done: the autoad | 12.5 | 3 | |
| 9 | done: the area on foot, from elevator to elevator | | 5 | |

Some 119 KB and 40 points in all, and all of it is done.
