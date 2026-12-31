# From the seventh area's elevator to the Queen's: Area 9

What Area 9 asks of Samus from the elevator that brings her down from Area 7 to the one that takes her to Area 10, and which of the original's code does it. The page before this one is [area7.md](area7.md).

It is one level, `s090_area9`, and the last one before the Queen's, `s100_area10`. There is no Area 8 in the files.

- **Walked** (2026-12-30): from elevator to elevator by key presses alone, with nothing set on the way, in two halves ("On foot").
- **Tried** (2026-12-30): ours ran without a window, with Samus put at one of the level's own starting points, or at a place on the way, and given what she would have.
- **Read:** taken from the level's files, its script, the original's code, and a map of which places are joined, and by which doors and blocks. What doesn't say "tried" or "walked" is only read.

## In short

**Everything that the area asks for is ported, and nothing was found that keeps her from going through.** It has three Omegas, one of them evolved, and one seal that wants the DNA of all three. Each Omega was fought with the keys from its first step to its death, the seal took the three DNA, the pool behind it went, and the elevator took her to Area 10 (tried). There are no scenes in this area. **The whole area is walked**, and nothing in ours had to be mended for it.

**She needs the Power Bomb and the Grapple Beam.** On the map the evolved Omega can't be reached without the Power Bomb, and without its DNA the seal stays shut. She gets the Power Bomb in Area 7 once the Diggernaut is dead, so **a game from the beginning gets through here only when the Diggernaut can be beaten** ([area7.md](area7.md)).

All 18 starting points load without a crash and with less than 0.3 GB (tried). At the one before the elevator to Area 10 she dies, because it lies in the pool as long as that is full; no player comes to it like that. Two more lie inside the rooms of `Omega_001` and `Omega_003`, where the Omega is upon her at once.

## On foot, the first half

Walked on 2026-12-30, rows 1 to 5 of the way, in 10 minutes of the game's time. She began at the elevator with what Area 7's walk ends with: 399 energy, 85 of 87 missiles, three of five Power Bombs, 1300 Aeion, 23 Metroids counted, and all that a player must have found by then. The five Super Missiles are a guess. She ended by the second Teleport Station with 279 energy, 31 missiles, two DNA and 25 Metroids counted. Played back in one go on the build of commit 4c0a44d1, the buttons end at the same step, in the same place, with the same energy and missiles.

The buttons were found by a program, stage by stage, with many tries from save states: 27,878 for `Omega_001` and 30,077 for `Omega_003`. So the walk shows that the half can be played through, not how hard it is for a player at the first try.

**The recordings are from before two changes,** and their buttons lead elsewhere now. They were walked on builds up to that of commit a8fc4fe3. Since d5f57c0e an Omega gets angry as its second way to fight begins, as in the original ([omega.md](omega.md)). And since bb559d3a the trail of the High Jump Boots draws random numbers, as the original's does, so the creatures do other things from her first high jump on. The numbers told here for the walk are those of the old recordings.

**All three Omegas were fought anew, angry now,** on the build of commit ad3498c6, with buttons that a program found from save states. Each got angry, and nothing was given to her in a fight:

| | energy | missiles | time | tries |
|---|---|---|---|---|
| `Omega_001` | 376, never less, 399 at the end | 82, then 39 | 50 seconds | 21,766 |
| `Omega_003` | 390, never less, 399 at the end | 81, then 31 | 57 seconds | 25,158 |
| `Omega_002`, evolved | 399, then 259: its pool hit her twice | 83, then 10 | 80 seconds | 35,929 |

To the first she walked from the elevator. To the other two she began before their doors, with the energy and missiles that the old walk had brought there. It says that it can be done, not that it is easy: a simple player who follows the rules of the test and dodges nothing lost all ten fights with `Omega_001` from the same door. Beyond the fights the way wasn't walked again.

1. From the elevator to the left, `LE_SaveStation001`, past the seal and through `Door012`.
2. Up on the left through blocks for the Screw Attack, past the black autoad and through more of them to `LE_SaveStation002`. Round on the left and up to `Door017`.
3. Up through blocks for the Power Beam, through `Door018`, and to the left over the red plants to `Door016` and **`Omega_001`**.
4. The same way back, through `Door001` and the northern cave, `Door002`, `LE_SaveStation003`, and down to the ammo recharge, which filled her missiles from 28 to 87. The plant at `Door003` died by the Plasma Beam.
5. Down past the second Teleport Station, with blocks for the Screw Attack on the way, through `Door007`, under the arena to the left and up to `Door015` and **`Omega_003`**.
6. Out of its room on the right, by a block for missiles and two that give way under her. That brings her down on the left of `Door007`, and through it back to the second Teleport Station.

**Both Omegas** died at the first try of the program. She went in to the first with 316 energy and 81 missiles, was never below 249, and had 30 missiles left. To the second it was 390 and 81, never below 124, and 34 left. Nothing was given to her.

**What the way needs:**

- **Not** the Grapple Beam, the Ice, Wave or Spazer Beam, nor any of the four abilities for Aeion. For each of these eight the same buttons were played with that one alone taken from her, and each time they ended at the same step, in the same place, with the same energy and missiles.
- **The shield of `Door007` breaks by the Plasma Beam too**, without the Spazer Beam. The Plasma Beam fires three shots side by side as well, and by the original's settings a hit of it counts as one of the Spazer Beam's.
- **The Plasma Beam**, for the plant at `Door003` ([doors.md](doors.md)).
- **The Screw Attack** broke blocks at five places. The map has a way round each: at the first three by blocks for bombs, at the last two through the open. The first was tried by hand without it and not managed: the blocks for bombs lie high in a wall over an autrack. Whether it can be done without is open.
- The walk laid no bomb and fired no Power Bomb.

**Save stations and Continue:** the game was saved at three stations. After the Continue from each, she stood there with the same energy, missiles, DNA and Metroids.

**Death** was tried in both fights. Each time she came back before the door with the energy, missiles and Aeion of the checkpoint, and the fight began anew as she went in.

**The music** of both fights came, and after the first that of the victory and then the area's. Behind `Door003` another piece plays.

**Passed over:** all tanks, the energy recharges, the Teleport Stations, the save station `LE_SaveStation004`, and all that is pulled.

## On foot, the second half

Walked on 2026-12-30, rows 6 to 9 of the way, from where the first half ended to Area 10, in 9 minutes and a half of the game's time. The whole area took 19 minutes and a half. Played back in one go from the first elevator, the buttons end at the same step, in the same place, with the same energy and missiles.

**She arrives in Area 10** with 332 energy, 84 of 87 missiles, all five Super Missiles and Power Bombs, 1300 Aeion and 26 Metroids counted.

1. With 31 missiles left she first went back up through `Door003` to the ammo recharge, and down again. The door opens from the left as well once its plant is dead and it was opened from the right.
2. Through `Door005` to `LE_SaveStation005`, and at the end of its room a Power Bomb breaks the block in the floor.
3. In the cave below, up on the left, over the top past black wallfires, and down on the right to `Door006`. Its shield broke by the Plasma Beam, like that of `Door007`. Behind it: **`Omega_002`**, the evolved one.
4. Back through `Door006` and up through blocks for the Screw Attack into a tunnel, which leads straight to the cave. Down and through `Door011`, `LE_SaveStation001`, and to **the seal**. It took the three DNA and filled up her energy and missiles.
5. Down where the poison was, through `Door008`, `Door010` and `Door014`, and past **the big block behind the drained bed** (below).
6. Up through the cave behind it, through two rows of blocks for the Power Beam or her weight, and to the left to **the elevator to Area 10**.

**The evolved Omega** died at the first try of the program that looks ahead. She went in with 399 energy and 83 missiles, was never below 259, and had 12 missiles left once it was over. Nothing was given to her. With 31 missiles instead it wasn't tried.

**The big block behind the drained bed**, `LE_GrappleMov_001`, closes the way up, and can only be pulled from its left. The way there is a small puzzle:

- A tunnel for the ball leads there from a shaft. A block for missiles closes it, and there is no floor before it to fire from. She hangs at the edge across the shaft, aims behind her and fires. Then she has five seconds to jump over and roll through.
- Beyond it, up a narrow shaft, she stands on the left of the block and pulls it over. Where it was there is a way up now.
- Back she goes down through a block that gives way, and through one for bombs, to the bottom of the first shaft.

The test `area9_drained_bed` does it from the seal on.

**What this half needs:**

- **The Power Bomb**, for the block in the floor.
- **The Grapple Beam**, for the big block: the map knows no other way up.
- **Missiles**, for the tunnel to it, and **bombs**, for the way back.
- **Not** the Ice, Wave or Spazer Beam, nor any of the four abilities for Aeion: with each of these seven alone taken from her the same buttons lead from the first elevator to Area 10, to the same end.
- The Screw Attack only saves a detour behind `Door006`: she can go back the way she came.

**Save stations and Continue:** the game was saved at `LE_SaveStation005` and, after the last Omega, at `LE_SaveStation001`. After the Continue from each she stood there with the same energy, missiles, DNA and Metroids.

**Death** in the fight with the evolved Omega: she came back before `Door006` with the energy, missiles and Aeion of the checkpoint, and it dropped anew as she went in.

**The music** of the fight came, then that of the victory, then the area's, and at the seal another piece.

**Passed over:** all tanks, the energy recharge, the Teleport Stations, and what is for the Baby.

## The way

Rows 2 to 5 are one way that the map allows. The rows are the way that was walked. The first two Omegas can also be fought in the other order.

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | in the east, the elevator from Area 7; the great lower cave with `LE_SaveStation001`, stronger drivels, ramulkens, autracks and poison. **The seal** `LE_ChozoUnlockAreaDNA`, for three DNA, is at its west end | [seal.md](seal.md) | loads there and is right to look at (tried); walked |
| 2 | to the west through `Door012`, for a charged shot, and up behind blocks for bombs, or for the Screw Attack: the first Teleport Station, a black autoad, `LE_SaveStation002` and an energy recharge | [doors.md](doors.md), [blocks.md](blocks.md) | the door opens, the black autoad gives its shocks (tried); walked |
| 3 | up through `Door017` and `Door018` to the north-west, and through `Door016`: **Metroid** `Omega_001`, not evolved | [omega.md](omega.md) | beaten, leaves its DNA (tried, walked) |
| 4 | back and east through `Door001`, for a charged shot, into the great northern cave with `LE_SaveStation003`; and through `Door003`, which a plant holds shut. The first time it opens only from this side | [doors.md](doors.md) | both open, the plant dies by the Plasma Beam (tried, walked) |
| 5 | down past the second Teleport Station and through `Door007`, which has a shield for the Spazer Beam, and `Door015`: **Metroid** `Omega_003`, not evolved | [omega.md](omega.md) | the shield breaks, `Omega_003` is beaten and leaves its DNA (tried, walked) |
| 6 | through `Door005`, for a charged shot, to `LE_SaveStation005`, and through **a block for a Power Bomb** | [shots.md](shots.md), "The power bomb" | the door opens, the bomb breaks the block and she gets through (tried, walked) |
| 7 | the eastern cave with black wallfires and gunzoos, and through `Door006`, which has a shield for the Spazer Beam: **the evolved Metroid** `Omega_002`. It drops from above as she comes in | [omega.md](omega.md) | the shield breaks, it drops, is beaten and leaves its DNA (tried, walked) |
| 8 | down through `Door011`, which opens only from this side, into the lower cave and to the seal | [seal.md](seal.md) | the door opens; the seal takes the three DNA and lets her go; where the poison was she is unhurt (tried, walked) |
| 9 | west through `Door008`, `Door010` and `Door014` over the drained bed, with black autoads and gunzoos, round a big block to pull, and up through two rows of blocks for the Power Beam or her weight to **the elevator to Area 10** | [smart-objects.md](smart-objects.md), "The elevator" | the elevator asks, goes, and she stands in `s100_area10` (tried, walked) |

**What the way asks for, by the map:** bombs, charged shots, the Spazer and Plasma Beams, the Grapple Beam, and the Power Bomb. The Plasma Beam does for the Spazer Beam at `Door007` and `Door006` (walked). Without the Screw Attack only a side place under the drained bed is shut, without the Baby two more.

**`Door004` and `Door011` open only from the east** (tried), so neither is a way round the block for the Power Bomb.

**Not on the way:** the ten tanks that lie open and the three that are hidden, a fourth save station that only blocks lead to, points to pull at with the Grapple Beam, and the second way out of `Omega_003`'s room. One tank each for energy, Power Bombs and Super Missiles was taken and counted (tried).

## The three Omegas

All of [omega.md](omega.md) holds here. The evolved one has the same attacks with other numbers, and more life: 5,000 instead of 4,000, and 6,000 instead of 5,000 for its shell.

**None of them has a scene.** `Omega_001` and `Omega_003` stand in their rooms from the start. The evolved one waits for a trigger and then drops in with an action of its own.

**Tried, each with two random starts, with Samus played by the keys:** all three use all their ten attacks, lose the shell, get it back once and die, and she takes the DNA and walks out. Her energy was filled up from 5 to 13 times in a fight, so this doesn't say how hard an Omega is. The bite was struck back and held in five of the six fights; in the sixth, against `Omega_001`, she struck at four bites and held none.

**A Power Bomb breaks the shell at once** (tried): that is the first area where she has one against an Omega. The leap back from it was not seen in play.

**If she dies in there,** she is back before the door with the energy she had when the checkpoint was set (tried with `Omega_003`, and with all three on the walk).

**What their deaths change,** by the script:

- **Creatures move in** where each Omega was (tried for all three).
- **When all three are dead,** four rooms get their other surroundings and the music changes to that of a quiet area (tried for the music, by the names of what plays, with two of the three noted as dead beforehand; not listened to).
- **A wall in the background** of `Omega_001`'s room comes and goes with it. Not looked at.

## The creatures

**All ported** ([ai.md](ai.md), [attacks.md](attacks.md)): stronger ramulken, autrack, gunzoo, stronger drivel, autoad and the black one, stronger gullugg and the electric one, bee swarm, the wallfire with balls of fire and its black kind, and the black wallfire with a flame.

**Tried here:** ramulkens, autracks and drivels attack; a black wallfire spits its balls of fire; the bees come out; gunzoos, an autoad and stronger gulluggs are among those that move in after the Omegas; the black autoad gives its shocks. The electric gulluggs lie over the drained bed and weren't seen here.

## Small things

- **The fan** `LE_Fan_001` blows down on her until she pulls away the block beside it with the Grapple Beam. That it is pulled is kept. The fan runs (tried); the block wasn't pulled.
- **Something flies by in the background** of the eastern cave, `LE_Event_09_01`, as she passes a place there (tried).
- **The Teleport Stations' starting points** don't let her go at the start of a new game, as in [area4.md](area4.md). Riding by one wasn't tried.

## What is missing, in the order for making it

No piece of the original's code that this area needs is known to be missing, so there are no sizes in KB. The way itself is walked. What is left is one hand-in, and its points are a guess.

| | what | how it shows | points | after |
|---|---|---|---|---|
| 1 | the side places: the tanks, the fan and what else is pulled, a ride by a Teleport Station, and the leap back from a Power Bomb | each is seen once | 3 | |

## What comes after: Area 10

`s100_area10` loads from this elevator (tried). It has the Metroids themselves and the Queen, who can be beaten: [area10.md](area10.md), which goes on to the ending.
