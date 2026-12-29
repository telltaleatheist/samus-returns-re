# From the third elevator to the fourth: Area 3

What Area 3 asks of Samus from the elevator that brings her out of Area 2 to the one that takes her down to Area 4, and which of the original's code does it. The page before this one is [area2.md](area2.md).

The area is three levels: `s030_area3`, wide, with both elevators, the seal and the Grapple Beam; `s033_area3b`, a deep shaft with six of the ten Metroids; `s036_area3c`, between the two others on the right. She goes to and fro between them by five elevators.

- **Tried** (2026-12-28): ours ran without a window, with Samus put at one of the levels' own starting points and given what she would have.
- **Read:** taken from the levels' files, their scripts, the original's code and the map of what is solid. What doesn't say "tried" is only read. **Nobody has walked the area yet**, so the order below is the maps', not a player's.

Sizes are of the original's code, in KB: what isn't ported of a class's file.

## In short

**The seal wants ten DNA, one of every Metroid here, and five of them can't be fought yet.** So the area can't be finished.

- **Three Gammas flee from cave to cave**, `Gamma_004`, `Gamma_005` and `Gamma_007`. Which cave one is in is chosen by code that isn't ported, so none of the three comes at all (`Gamma_004` and `Gamma_005` tried; `Gamma_007` has the same scripts).
- **Two Gammas hide in a lair**, `Gamma_003` and `Gamma_006`, and nothing tells them that she has opened it (`Gamma_003` tried: it is there behind its valve and stays).

The three Alphas, `Gamma_001` and `Gamma_002` need nothing new. `Alpha_001`, `Alpha_002`, `Alpha_003` and `Gamma_001` come and fight (tried); `Alpha_001` was beaten.

**The Beam Burst can be taken but not used.** **Eight kinds of creature stand still**, and the swarms of bees aren't there. The Grapple Beam's swing and the blocks that it moves are steps of the Grapple Beam's own ([grapple-beam.md](grapple-beam.md)).

All three levels load and run, from 28 starting points and more, without a crash and with less than 0.5 GB.

## The way

### `s030_area3`, the left end

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the elevator from Area 2; the first **autrack** and the first **stronger hornoads** | "The creatures" | the elevator arrives (tried); both kinds stand still |
| 2 | the seal and its pool, `hazarouspool_03`; the cutscene `area3cam01`; `Door002` for a charged shot; `LE_SaveStation_001` | [seal.md](seal.md) | the cutscene is one of those that ours plays; the seal is not tried |
| 3 | `Door004`, which opens from one side; an elevator down to `s033_area3b` | [doors.md](doors.md) | |
| 4 | up from the save station: a tall shaft and the hall of **the Beam Burst**; under it two **blob throwers**, a black wallfire | "The Beam Burst", "The creatures" | tried: she rolls into the statue's mouth and has it; a black surface hides the place |

### `s033_area3b`, down and up again

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 5 | **Metroid** `Alpha_002`, Evolved; the first **adamant gravitts** and **ramulkens** | [alpha.md](alpha.md) | it fights (tried) |
| 6 | up a shaft to the elevator back to `s030_area3`; down it to **Metroid** `Gamma_001` | [gamma.md](gamma.md) | it fights (tried) |
| 7 | **Metroid** `Gamma_002`, over water, which first waits in the wall; the Teleport Stations, two more save stations | [gamma.md](gamma.md) | not brought about in the tries |
| 8 | up on the right: **Metroid** `Alpha_003`, Evolved | [alpha.md](alpha.md) | it fights (tried) |
| 9 | above lava: **Metroid** `Gamma_003`, Evolved, in its lair | "A Gamma in its lair" | stays inside (tried) |
| 10 | at the bottom of the shaft: **Metroid** `Gamma_004`, Evolved, with three caves | "The Gammas that flee" | doesn't come (tried) |
| 11 | in the middle: a plate to pull off with the Grapple Beam; behind it **the Diggernaut's first scene**, and the way to `s036_area3c` | "The Diggernaut's first scene" | not tried with the beam |

### `s030_area3`, the middle and the right

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 12 | from the elevator of row 6: autracks, **halzyns**, blocking plants, a third blob thrower; an event in the background | "The creatures" | the event plays its actor's animation |
| 13 | **the Grapple Beam**, in the hands of a statue | [grapple-beam.md](grapple-beam.md) | she takes it, and the message comes (tried) |
| 14 | from there on places for the Grapple Beam: seven points to swing from, one to hang from, two blocks to move; bees; `LE_SaveStation_002`; the elevator to `s036_area3c` | the Grapple Beam's steps | the point to hang from works |
| 15 | **Metroid** `Gamma_005`, with three caves | "The Gammas that flee" | doesn't come (tried) |

### `s036_area3c`

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 16 | from above: ramulkens, wallfires, three events in the background, **wallfires that spit fireballs**, bees | "The creatures" | |
| 17 | **Metroid** `Gamma_006`, in its lair | "A Gamma in its lair" | |
| 18 | to the right, along swing points over lava: **Metroid** `Alpha_001`, a normal one | the Grapple Beam's swing | it was beaten, with Samus put before its door (tried) |
| 19 | to the left, along swing points: **Metroid** `Gamma_007`, with two caves; a door for the Wave Beam | "The Gammas that flee" | |
| 20 | the elevator down to `s033_area3b` | | arrives (tried) |

### Back to the seal

With ten DNA the pool drains, and the way goes on under it through doors, stronger hornoads, tsumuris and a **glowfly's puzzle** to the elevator to Area 4.

**For later:** a door with a shield for Power Bombs in `s036_area3c`, with the area's one **gunzoo** behind it; one for Super Missiles there; one for the Spazer Beam in `s033_area3b`; blocks for the Screw Attack, Power Bombs and the Baby.

**What the Grapple Beam's steps owe the area:** the swing, for 6 to 16 points in each level, on the way to `Gamma_007` and `Alpha_001` (whether she can get there otherwise isn't tried); the blocks that move along, two small ones and a wide one; that a pull is answered by creatures. Plates and blocks to pull off are ported.

## The Gammas that flee

Such a Gamma fights in one cave for a while, then crawls into a valve in the wall and comes out in another cave, as hurt as it was. Samus has to follow.

- **Which cave** (0x1A5AAC, 1.7): at first chance decides, unless the level names one, as `s036_area3c` does (`SetArenaDefaultSpawnGroup` 0x23F610). Afterwards never the one that it is in. Of three, chance decides between the one before and the third.
- **Using it** (0x1C60E0, 1.7): that cave's group of creatures is the one in use, and only its trigger is on. All these triggers are off in the levels' files, which is why nothing comes in ours.
- **The list of such fights** belongs to the scenario (0x2A40C4 to 0x2A472C, 1.6). It keeps the cave, the one before, whether all is over and whether the Gamma comes in with its first scene. Scripts reach it by `SetArenaSelectedSpawnGroup` 0x2401E0 and `SetArenaNewRandomSelectedSpawnGroup` 0x245144.
- **When it leaves** (0x312E3C, 0.7): by three numbers of its settings. Its life has fallen to a share of the whole; or it has fought for a time, and then only while Samus has at least so much energy.
- **How** (0x310CCC, 0x311130, 0x30FF0C, 0x313E38, 0x313FC8, 0x315C08; 4.5): it takes the nearest valve that it can reach, goes in, writes down its life and how often it has fled, and asks for the next cave. `CGammaGotoValveAction` 0x7852B4 (2.3) is the step of its tree, `CGammaValveComponent` 0x78D698 with its settings 0x78D60C (2.8) the valve.

About 16 KB in all. The scripts that belong to it (`OnMultiArenaTrigger`, `SetArenaLife`, `GetNumValveUsed`) are the game's data and run.

## A Gamma in its lair

`Gamma_003` and `Gamma_006` wait behind a valve with two sides. The level's script tells each the place of a block and a function of the level. When something goes away at that place (0x311068, 0.2), the function is called: the valve opens, the waiting one gives way to the one that fights. Ours keeps both settings, but doesn't call.

`Gamma_003` also attacks only from some places: two triggers ask for the boss by `Game.GetBoss` 0x22283C, which isn't ported, and let it attack or not.

## The Beam Burst

`CAbilityEnergyWave`, record 0x77AE38 (3.2 with what sets up its settings, which are ported), and `CEnergyWaveMovement` 0x7935A0 (1.5; that it is the Burst's is a guess by its name). While it is on, the gun fires three shots at once for Aeion. It is the first thing that gets through the shields of the blocking plant and the black wallfires.

- **What asks for it is ported:** the shields, the drops, the armor of several creatures ([ai.md](ai.md)).
- **What is left of it in the gun** isn't measured: that one beam is passed over in the choice, the three shots, their sounds (0x254360). With it some 8 KB.
- **Its cutscene**, `energywave01`, is passed over (tried).
- **A black surface** hides the statue's mouth and Samus before it, from her coming in from the left until the camera has moved on to the right (tried, looked at). The Lightning Armor's place in Area 2 has the same statue and no such surface. The cause isn't found.

## The Diggernaut's first scene

When the special plate comes off, the level's script turns two models off, takes the beam from Samus and plays `intromanicminerbotarea3`: the machine breaks through the wall. It isn't among the cutscenes that ours plays. The machine itself is a boss of a later area, and none of its AI is needed here.

## The creatures

3a is `s030_area3`, 3b `s033_area3b`, 3c `s036_area3c`. What each does is told by the names of its classes and settings, and not by a reading of their code.

| what | how many | what it does | records | KB |
|---|---|---|---|---|
| **bees**, `beeswarm` | 2 in 3a, 1 in 3c, and those that blob throwers send | a swarm along a path; some of it leave it and fly at her | 0x78DA54, 0x78DC84 | 28.2 |
| gunzoo | 1 in 3c, behind the Power Bomb door | by its settings: moves on a rail and fires a laser; armored | 0x7868C0, 0x786834, 0x78694C, 0x7867A8, 0x786708, 0x77E74C | 19.0 |
| autrack | 10 in 3a | a machine that aims at her with a thin line, charges and fires | 0x782DA8, 0x782E34, 0x782C90, 0x782D1C | 11.7 |
| blob thrower | 3 in 3a | a plant with a shield that sends bees to the left and right; the level's script gives it their paths | 0x7831FC, 0x7832B4, 0x7830E4, 0x783170 | 10.8 |
| ramulken | 25 in 3b, 17 in 3c | walks on walls too and rushes at her | 0x78A208, 0x78A17C, 0x78A0F0, 0x78A064 | 10.4 |
| halzyn | 13 in 3a | flies along a path and stomps down on her; one side armored | 0x786B7C, 0x786AF0, 0x786A64, 0x7869D8 | 8.0 |
| stronger hornoad | 24 in 3a, 9 in 3c | the hornoad that also spits; its shot is ported | 0x786FDC, 0x786EC4, 0x786DAC, 0x786C94 | 7.4 |
| fireball wallfire | 4 in 3c | sits in the wall and spits fireballs | 0x78C0E8, 0x78BFD0, 0x78BEB8, 0x78BDA0, 0x794450, 0x7943D0 | 8.5 |
| adamant gravitt | 2 in 3a, 15 in 3b | the gravitt's stronger kind, over the ported one | 0x78619C, 0x786110 | 1.8 |

**Steps of their trees** that aren't ported: back to its path 0x77D9C4 (3.0) and to its end 0x77D608 (1.2), in one tree, by its other steps the halzyn's; to its middle 0x77D714 (1.8), in one of 3c; a wait of drawn length 0x77EA08 (0.6). Which creature each tree belongs to isn't looked up.

**Ported, and here again:** gullugg and its stronger kind, moheek, gravitt, drivel, tsumuri, mumbo, parabites, wallfire, blocking plant, rock icicle, glowfly.

## Small things

- **Smoothing** (`CInterpolationComponent` 0x79B344, 4.3): most creatures that can be frozen have it, in Area 2 too. By its step (0x3B78D4) it eases what is seen of a creature toward where it is.
- **Scripts:** beside those above, `GUI.ElevatorStartUseActionStep1InnerArea` 0x2450A8 for the lower screen in a ride, and the same screen's parts at the Beam Burst (0x237674, 0x245B4C). None stops her. A few scripts of creatures fail, as they call parts that aren't ported.
- **Effects:** `FXCreateCustomMaterial` is asked for in 3b and 3c; no other kind is missing in the log.
- **An action's event 151** comes up in many places and isn't ported.

## The purple glow after a pool has drained

**It stays in the original too**, by the levels' files. Not checked against a picture of the 3DS.

When the pool is gone the level gives its rooms the setup `Hazarous_empty`. That setup names other sounds at most: the place for how the room looks is empty, and what a setup leaves empty, "Default" gives ([sub-areas.md](sub-areas.md); compared with the original by the test `sub_areas`). "Default" names the purple look. In `s028_area2c` and `s030_area3` there are no lights of that setup's own either, and the smoke and the patches of mud are scenery of the room that no script turns off. It is so for every such setup in every level with a pool. So ours is right, and the seal of this area will look the same.

## What is missing, in the order for making it

Each row is one hand-in. Rows 1 and 2 open the way, with the Grapple Beam's swing.

| | what | KB | points | after |
|---|---|---|---|---|
| 1 | the Gammas in their lairs come out; `GetBoss` | 0.5 | 2 | |
| 2 | the Gammas that flee: the choice of the cave, the valves, going in and out with the same life | 16 | 8 | |
| 3 | the stronger hornoad and the adamant gravitt | 9 | 3 | |
| 4 | the autrack | 12 | 5 | |
| 5 | the ramulken | 10 | 5 | |
| 6 | the Beam Burst: the ability, the gun's three shots, its sounds | 8 | 5 | |
| 7 | the black surface at the Beam Burst's statue, and its cutscene | | 3 | |
| 8 | the bees | 28 | 8 | |
| 9 | the blob thrower | 11 | 5 | 8 |
| 10 | the halzyn, with the ways back to its path | 12 | 5 | |
| 11 | the Diggernaut's first scene, by the plate that comes off | | 3 | |
| 12 | the wallfires that spit fireballs | 9 | 3 | |
| 13 | the smoothing of what is seen of creatures | 4 | 2 | |
| 14 | the area on foot, from elevator to elevator | | 5 | 1, 2, the swing |
| 15 | the gunzoo; it can wait until there are Power Bombs | 21 | 5 | |

Some 140 KB in all.
