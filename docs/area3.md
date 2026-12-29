# From the third elevator to the fourth: Area 3

What Area 3 asks of Samus from the elevator that brings her out of Area 2 to the one that takes her down to Area 4, and which of the original's code does it. The page before this one is [area2.md](area2.md), the one after it [area4.md](area4.md).

The area is three levels: `s030_area3`, wide, with both elevators, the seal and the Grapple Beam; `s033_area3b`, a deep shaft with six of the ten Metroids; `s036_area3c`, between the two others on the right. She goes to and fro between them by five elevators.

- **Tried** (2026-12-28): ours ran without a window, with Samus put at one of the levels' own starting points and given what she would have.
- **Walked** (2026-12-29): a made-up player went the whole way from the one elevator to the other by presses of buttons alone, and beat all ten Metroids ("On foot", below). Samus wasn't put anywhere and was given nothing on the way.
- **Read:** taken from the levels' files, their scripts, the original's code and the map of what is solid. What says neither "tried" nor "walked" is only read. The order of the rows below is the maps'; the walk's own is told under "On foot".

Sizes are of the original's code, in KB: what isn't ported of a class's file.

## In short

**The seal wants ten DNA, one of every Metroid here, and all ten can be fought now.**

**Three Gammas flee from cave to cave**, `Gamma_004`, `Gamma_005` and `Gamma_007`. All three come, flee, are found again and can be beaten (walked).

**Two Gammas hide in a lair**, `Gamma_003` and `Gamma_006`. Both come out and can be beaten (walked).

The three Alphas, `Gamma_001` and `Gamma_002` need nothing new. All five were beaten (walked).

**The Beam Burst can be taken and used.** **One kind of creature stands still:** the gunzoo. The blocks that the Grapple Beam moves work ([grapple-beam.md](grapple-beam.md)).

All three levels load and run, from 28 starting points and more, without a crash and with less than 0.5 GB.

## On foot

Walked on 2026-12-29, in 70 minutes of the game's time. She began at the elevator with what Area 2's walk ends with, and with the energy and missile tanks of Areas 1 and 2 beside: 299 energy and 81 missiles. The Teleport Stations of the areas before weren't known. Played back in one go the buttons end at the same step, in the same place, with the same energy and missiles.

It was walked on the build of commit 8208c11c, from `Gamma_002` and `Gamma_004` on with the mend named below. Another build moves the creatures by other chances, so the same buttons don't lead through it.

1. `s030_area3`: `Door002`, up from the save station, **the Beam Burst**; to the right through the halls to **the Grapple Beam**, and back to the elevator at (-11204, 8100).
2. `s033_area3b`: `Alpha_002`, `Gamma_001`, the energy charge, the plate and the Diggernaut's first scene, and back up.
3. `s030_area3`: by the places for the Grapple Beam to `LE_SaveStation_002`, and the elevator at the top right.
4. `s036_area3c`: `Gamma_006`, `Alpha_001`, the door for the Wave Beam, `Gamma_007`, and back up.
5. `s030_area3`: `Gamma_005`, and all the way back to the left, for missiles.
6. `s033_area3b`: `Alpha_003` and `Gamma_003`; back up for missiles; down again to `Gamma_004` at the bottom, and up to `Gamma_002`, the tenth. Then through `Door003`, which only opens from the right, up the shaft and by the elevator at the far left.
7. `s030_area3`: `Door004`, and the seal. It took all ten DNA in one go, and filled up her energy and missiles. Down through the drained pool, the glowfly's puzzle, `Door010`, `Door008`, and by the elevator to Area 4.

**What the way needs of what is found here:**

- **The Beam Burst**, used three times: on a blob thrower and on two blocking plants on the way to the Grapple Beam, and on a blocking plant in `s033_area3b`.
- **The Grapple Beam**, for all of `s036_area3c`, `Gamma_005` and the Diggernaut's plate.

The Wave Beam of Area 2 opens `LE_WaveShield_Door_006`, before `Gamma_007`, and `LE_WaveShield_Door_007`, before `Gamma_002`.

**The elevator between `s033_area3b` and `s036_area3c` can't be used on this visit.** On both sides something stands in the way that is only pulled off from the elevator's side, `LE_GrappleDest_001` and `LE_GrappleDest_004`. The upper way there, right of the Diggernaut's plate, goes over weight blocks that give way at once. So `s036_area3c` is reached and left by `s030_area3`.

**The walls and ceilings of the Gammas' caves are oily**, and so is the pillar in the cave of `Gamma_007`: the Spider Ball slides off. That is in the levels' files, so it is the original's. The ways over are the points to swing from.

**Out of the cave of `Gamma_002`** she can't go the way that she came in, by the blocks for bombs at its left: the fan beside them takes every bomb that is laid on top of them, and only from below do they break. The way out is at the right, through a block for the Power Beam and one for bombs.

**What stopped her, and is mended:** after a swing from a point, turned into the ball in the air, she kept the Grapple Beam in her hand, and her beams didn't open a door any more ([grapple-beam.md](grapple-beam.md), "A gun that comes by itself").

**The glowfly's puzzle** here guards a missile tank, `LE_Item_001`, in tunnels below the drained pool. She got to it as the ball with 78 of her 299 energy left: three glowflies burst at her, for 73 or 74 each.

**Passed over:** all other tanks, `LE_GrappleMov_001`, which is held out of the lava, the ride by a Teleport Station, and the doors and blocks for later.

## The way

### `s030_area3`, the left end

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the elevator from Area 2; the first **autrack** and the first **stronger hornoads** | "The creatures" | the elevator arrives (tried); both kinds fight (tried) |
| 2 | the seal and its pool, `hazarouspool_03`; the cutscene `area3cam01`; `Door002` for a charged shot; `LE_SaveStation_001` | [seal.md](seal.md) | the cutscene is one of those that ours plays; the seal takes the ten DNA (walked) |
| 3 | `Door004`, which opens from one side; an elevator down to `s033_area3b` | [doors.md](doors.md) | |
| 4 | up from the save station: a tall shaft and the hall of **the Beam Burst**; under it two **blob throwers**, a black wallfire | "The Beam Burst", "The creatures" | tried: a block shot out below the hall uncovers it; she rolls into the statue's mouth, and the cutscene plays. These two blob throwers are peaceful and send no bees (one was tried) |

### `s033_area3b`, down and up again

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 5 | **Metroid** `Alpha_002`, Evolved; the first **adamant gravitts** and **ramulkens** | [alpha.md](alpha.md), [ai.md](ai.md#the-ramulken) | the Metroid was beaten (walked); the ramulkens fight (tried) |
| 6 | up a shaft to the elevator back to `s030_area3`; down it to **Metroid** `Gamma_001` | [gamma.md](gamma.md) | it was beaten (walked) |
| 7 | **Metroid** `Gamma_002`, over water, which first waits in the wall; the Teleport Stations, two more save stations | [gamma.md](gamma.md) | it was beaten (walked) |
| 8 | up on the right: **Metroid** `Alpha_003`, Evolved | [alpha.md](alpha.md) | it was beaten (walked) |
| 9 | above lava: **Metroid** `Gamma_003`, Evolved, in its lair | [gamma.md](gamma.md), "In its lair" | it was beaten (walked) |
| 10 | at the bottom of the shaft: **Metroid** `Gamma_004`, Evolved, with three caves | [arenas.md](arenas.md) | it flees and was beaten (walked) |
| 11 | in the middle: a plate to pull off with the Grapple Beam; behind it **the Diggernaut's first scene**. The way on to the right ends at a block that is only pulled off from the elevator's side | "The Diggernaut's first scene" | she pulls it off and sees the scene (walked) |

### `s030_area3`, the middle and the right

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 12 | from the elevator of row 6: autracks, **halzyns**, blocking plants, a third blob thrower, the only one that sends bees; an event in the background | "The creatures", [ai.md](ai.md#the-halzyn) | a halzyn fights (tried); the event plays its actor's animation |
| 13 | **the Grapple Beam**, in the hands of a statue | [grapple-beam.md](grapple-beam.md) | she takes it, and the message comes (walked) |
| 14 | from there on places for the Grapple Beam: seven points to swing from, one to hang from, two blocks to move; bees; `LE_SaveStation_002`; the elevator to `s036_area3c` | nothing | the bees fight (tried); the points to hang and to swing from work, and so do the blocks; `LE_GrappleMov_003` was moved |
| 15 | **Metroid** `Gamma_005`, with three caves | [arenas.md](arenas.md) | it flees twice and was beaten (walked) |

### `s036_area3c`

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 16 | from above: ramulkens, wallfires, three events in the background, **wallfires that spit fireballs**, bees | "The creatures" | the ramulkens work (one was tried in 3b), and so do the wallfires (tried) |
| 17 | **Metroid** `Gamma_006`, in its lair | [gamma.md](gamma.md), "In its lair" | it was beaten (walked) |
| 18 | to the right, along swing points over lava: **Metroid** `Alpha_001`, a normal one | | it was beaten (walked) |
| 19 | to the left, along swing points: **Metroid** `Gamma_007`, with two caves; a door for the Wave Beam | [arenas.md](arenas.md) | it flees twice and was beaten (walked) |
| 20 | the elevator down to `s033_area3b`, shut from both sides on this visit ("On foot") | | arrives (tried) |

### Back to the seal

With ten DNA the pool drains, and the way goes on under it through doors, stronger hornoads and tsumuris to the elevator to Area 4 (walked). A **glowfly's puzzle** lies beside it (walked).

**For later:** a door with a shield for Power Bombs in `s036_area3c`, with the area's one **gunzoo** behind it; one for Super Missiles there; one for the Spazer Beam in `s033_area3b`; blocks for the Screw Attack, Power Bombs and the Baby.

**What the Grapple Beam's steps owe the area:** that a pull is answered by creatures. The blocks that move along, two small ones and a wide one, work (one of the small ones was tried). Plates and blocks to pull off are ported, and so is the swing, for 6 to 16 points in each level (two of `s036_area3c` tried, one after the other), on the way to `Gamma_007` and `Alpha_001` too.

## The Gammas that flee

Such a Gamma fights in one cave for a while, then crawls into a valve in the wall and comes out in another cave, as hurt as it was. Samus has to follow. How the cave is chosen and what a save keeps: [arenas.md](arenas.md). How it flees: [gamma.md](gamma.md), "Fleeing through valves".

## The Beam Burst

Ported: [abilities.md](abilities.md), "The Beam Burst". It is the first thing that gets through the shields of the blocking plant, the black wallfires and the adamant gravitts.

- **Its cutscene**, `energywave01`, plays (tried): [cutscenes.md](cutscenes.md).
- **The hall is hidden at first**, by a black sheet of the scenery over it. That is the original's: it is the shared cover of the five blocks in the ceiling below the hall, the way in from the shaft ([blocks.md](blocks.md)). The power beam breaks them, and with the first of them the sheet goes for good (tried, looked at). Whoever is put into the hall without opening that way stands behind the sheet.

## The Diggernaut's first scene

When the special plate comes off, the level's script turns two models off, takes the beam from Samus and plays `intromanicminerbotarea3`: the machine breaks through the wall. It plays: [cutscenes.md](cutscenes.md), "The Diggernaut". The machine itself is a boss of a later area, and none of its AI is needed here.

## The creatures

3a is `s030_area3`, 3b `s033_area3b`, 3c `s036_area3c`. What each does is told by the names of its classes and settings, and not by a reading of their code.

| what | how many | what it does | records | KB |
|---|---|---|---|---|
| gunzoo | 1 in 3c, behind the Power Bomb door | by its settings: moves on a rail and fires a laser; armored | 0x7868C0, 0x786834, 0x78694C, 0x7867A8, 0x786708, 0x77E74C | 19.0 |
| blob thrower | 3 in 3a | a plant with a shield that sends bees to the left and right; the level's script gives it their paths. Ported: [ai.md](ai.md#the-blob-thrower) | 0x7831FC, 0x7832B4, 0x7830E4, 0x783170 | 10.8 |
| stronger hornoad | 24 in 3a, 9 in 3c | the hornoad that also spits. Ported: [attacks.md](attacks.md), "The stronger hornoad's spit" | 0x786FDC, 0x786EC4, 0x786DAC, 0x786C94 | 7.4 |
| adamant gravitt | 2 in 3a, 15 in 3b | the gravitt's stronger kind, behind a shield that only heat gets through. Ported: [ai.md](ai.md), "The adamant gravitt" | 0x78619C, 0x786110 | 1.8 |

**Ported for this area:** the autrack, 10 in 3a ([ai.md](ai.md#the-machines)); the ramulken, 25 in 3b and 17 in 3c ([ai.md](ai.md#the-ramulken)); the halzyn, 13 in 3a ([ai.md](ai.md#the-halzyn)); the blob thrower, 3 in 3a ([ai.md](ai.md#the-blob-thrower)); the bees, 2 swarms in 3a and 1 in 3c ([swarms.md](swarms.md#how-bees-fly)); the wallfire that spits balls of fire, 4 in 3c ([attacks.md](attacks.md#the-wallfires-ball-of-fire-0x78beb8)).

**Ported, and here again:** gullugg and its stronger kind, moheek, gravitt, drivel, tsumuri, mumbo, parabites, wallfire, blocking plant, rock icicle, glowfly.

## Small things

- **Smoothing** (`CInterpolationComponent`) is ported: [smoothing.md](smoothing.md).
- **Scripts:** beside those above, `GUI.ElevatorStartUseActionStep1InnerArea` 0x2450A8 for the lower screen in a ride, and the same screen's parts at the Beam Burst (0x237674, 0x245B4C). None stops her. A few scripts of creatures fail, as they call parts that aren't ported.
- **Effects:** `FXCreateCustomMaterial` is asked for in 3b and 3c; no other kind is missing in the log.
- **An action's event 151** comes up in many places and isn't ported.

## The purple glow after a pool has drained

**It stays in the original too**, by the levels' files. Not checked against a picture of the 3DS.

When the pool is gone the level gives its rooms the setup `Hazarous_empty`. That setup names other sounds at most: the place for how the room looks is empty, and what a setup leaves empty, "Default" gives ([sub-areas.md](sub-areas.md); compared with the original by the test `sub_areas`). "Default" names the purple look. In `s028_area2c` and `s030_area3` there are no lights of that setup's own either, and the smoke and the patches of mud are scenery of the room that no script turns off. It is so for every such setup in every level with a pool. So ours is right, and the seal of this area will look the same.

## What is missing, in the order for making it

Each row is one hand-in. Rows 1 to 5, 7 and 8, the Gammas in their lairs, those that flee, the stronger hornoad with the adamant gravitt, the autrack, the ramulken, the halzyn, the blob thrower, the Beam Burst's statue with its cutscene, the bees, the wallfires that spit fireballs, and the Diggernaut's first scene, are done.

| | what | KB | points | after |
|---|---|---|---|---|
| 15 | the gunzoo; it can wait until there are Power Bombs | 21 | 5 | |

Some 21 KB in all.
