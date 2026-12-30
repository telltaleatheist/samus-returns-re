# From the seventh area's elevator to the Queen's: Area 9

What Area 9 asks of Samus from the elevator that brings her down from Area 7 to the one that takes her to Area 10, and which of the original's code does it. The page before this one is [area7.md](area7.md).

It is one level, `s090_area9`, and the last one before the Queen's, `s100_area10`. There is no Area 8 in the files.

- **Tried** (2026-12-30): ours ran without a window, with Samus put at one of the level's own starting points, or at a place on the way, and given what she would have.
- **Read:** taken from the level's files, its script, the original's code, and a map of which places are joined, and by which doors and blocks. What doesn't say "tried" is only read. **Nobody has walked the area yet**, so the order below is the map's, not a player's.

## In short

**Everything that the area asks for is ported, and nothing was found that keeps her from going through.** It has three Omegas, one of them evolved, and one seal that wants the DNA of all three. Each Omega was fought with the keys from its first step to its death, the seal took the three DNA, the pool behind it went, and the elevator took her to Area 10 (tried). There are no scenes in this area.

**She needs the Power Bomb.** On the map the evolved Omega can't be reached without it, and without its DNA the seal stays shut. She gets the Power Bomb in Area 7 once the Diggernaut is dead, so **a game from the beginning gets through here only when the Diggernaut can be beaten** ([area7.md](area7.md)).

All 18 starting points load without a crash and with less than 0.3 GB (tried). At the one before the elevator to Area 10 she dies, because it lies in the pool as long as that is full; no player comes to it like that. Two more lie inside the rooms of `Omega_001` and `Omega_003`, where the Omega is upon her at once.

## The way

Rows 2 to 5 are one way that the map allows. The first two Omegas can also be fought in the other order.

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | in the east, the elevator from Area 7; the great lower cave with `LE_SaveStation001`, stronger drivels, ramulkens, autracks and poison. **The seal** `LE_ChozoUnlockAreaDNA`, for three DNA, is at its west end | [seal.md](seal.md) | loads there and is right to look at (tried) |
| 2 | to the west through `Door012`, for a charged shot, and up behind blocks for bombs: the first Teleport Station, a black autoad, `LE_SaveStation002` and an energy recharge | [doors.md](doors.md), [blocks.md](blocks.md) | the door opens, the black autoad gives its shocks (tried) |
| 3 | up through `Door017` and `Door018` to the north-west, and through `Door016`: **Metroid** `Omega_001`, not evolved | [omega.md](omega.md) | beaten, leaves its DNA (tried) |
| 4 | back and east through `Door001`, for a charged shot, into the great northern cave with `LE_SaveStation003`; and through `Door003`, which a plant holds shut. It opens only from this side | [doors.md](doors.md) | both open, the plant dies by the Plasma Beam (tried) |
| 5 | down past the second Teleport Station and through `Door007`, which has a shield for the Spazer Beam, and `Door015`: **Metroid** `Omega_003`, not evolved | [omega.md](omega.md) | the shield breaks, `Omega_003` is beaten and leaves its DNA (tried) |
| 6 | through `Door005`, for a charged shot, to `LE_SaveStation005`, and through **a block for a Power Bomb** | [shots.md](shots.md), "The power bomb" | the door opens, the bomb breaks the block and she gets through (tried) |
| 7 | the eastern cave with black wallfires and gunzoos, and through `Door006`, which has a shield for the Spazer Beam: **the evolved Metroid** `Omega_002`. It drops from above as she comes in | [omega.md](omega.md) | the shield breaks, it drops, is beaten and leaves its DNA (tried) |
| 8 | down through `Door011`, which opens only from this side, into the lower cave and to the seal | [seal.md](seal.md) | the door opens; the seal takes the three DNA and lets her go; where the poison was she is unhurt (tried) |
| 9 | west through `Door008`, `Door010` and `Door014` over the drained bed, with black autoads and gunzoos, and up through two blocks for the Power Beam or her weight to **the elevator to Area 10** | [smart-objects.md](smart-objects.md), "The elevator" | the elevator asks, goes, and she stands in `s100_area10` (tried) |

**What the way asks for, by the map:** bombs, charged shots, the Spazer and Plasma Beams, and the Power Bomb. Without the Screw Attack only a side place under the drained bed is shut, without the Baby two more. The map doesn't know how high she has to jump, so what else she needs is for whoever walks it.

**`Door004` and `Door011` open only from the east** (tried), so neither is a way round the block for the Power Bomb.

**Not on the way:** the ten tanks that lie open and the three that are hidden, a fourth save station that only blocks lead to, points to pull at with the Grapple Beam, and the second way out of `Omega_003`'s room. One tank each for energy, Power Bombs and Super Missiles was taken and counted (tried).

## The three Omegas

All of [omega.md](omega.md) holds here. The evolved one has the same attacks with other numbers, and more life: 5,000 instead of 4,000, and 6,000 instead of 5,000 for its shell.

**None of them has a scene.** `Omega_001` and `Omega_003` stand in their rooms from the start. The evolved one waits for a trigger and then drops in with an action of its own.

**Tried, each with two random starts, with Samus played by the keys:** all three use all their ten attacks, lose the shell, get it back once and die, and she takes the DNA and walks out. Her energy was filled up from 5 to 13 times in a fight, so this doesn't say how hard an Omega is. The bite was struck back and held in five of the six fights; in the sixth, against `Omega_001`, she struck at four bites and held none.

**A Power Bomb breaks the shell at once** (tried): that is the first area where she has one against an Omega. The leap back from it was not seen in play.

**If she dies in there,** she is back before the door with the energy she had when the checkpoint was set (tried with `Omega_003`).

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
- **An action's event 151** comes up here too, as in [area3.md](area3.md).
- **The Teleport Stations' starting points** don't let her go at the start of a new game, as in [area4.md](area4.md). Riding by one wasn't tried.

## What is missing, in the order for making it

No piece of the original's code that this area needs is known to be missing, but for event 151, so there are no sizes in KB. What is missing is the proof, on foot. Each row is one hand-in. The points are guesses.

| | what | how it shows | points | after |
|---|---|---|---|---|
| 1 | on foot, first half: from the elevator to `Omega_001` and `Omega_003`, rows 1 to 5 of the way | played with a gamepad's buttons alone; it says what the way needs | 5 | |
| 2 | on foot, second half: the block for the Power Bomb, the evolved Omega, the seal, the drained bed and the elevator, rows 6 to 9 | the same, up to `s100_area10`; and the Power Bomb is given to her until Area 7's row 4 is done | 5 | 1 |
| 3 | the side places: the tanks, the fan and what is pulled, a ride by a Teleport Station, the leap back from a Power Bomb, and a save and Continue after the Omegas | each is seen once | 3 | |

13 points in all. None of it waits for the Diggernaut; only a game played from the beginning does.

## What comes after: Area 10

`s100_area10` loads from this elevator (tried). It has the Metroids themselves and the Queen, whose classes aren't ported. It needs a page of its own.
