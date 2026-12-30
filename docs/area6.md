# From the fifth elevator to the seventh area: Area 6

What Area 6 asks of Samus from the elevator that brings her out of Area 4 to the one that takes her down to Area 7, and which of the original's code does it. The page before this one is [area4.md](area4.md).

The files know no area between 4 and 6: the level that they number 5 belongs to Area 4. Area 6 is three levels: `s060_area6`, wide, with both elevators, the seal and the Phase Drift; `s067_area6c`, above it, with the Plasma Beam and the Gravity Suit; and `s065_area6b`, above that, with the Screw Attack. Two elevators join the first with the second, and two more the second with the third.

- **Tried** (2026-12-29): ours ran without a window, with Samus put at one of the levels' own starting points, or at a place on the way, and given what she would have.
- **Read:** taken from the levels' files, their scripts, the original's code, and a map of which places are joined, and by which doors and blocks. What doesn't say "tried" or "walked" is only read.
- **Walked** (2026-12-29): from elevator to elevator with a gamepad's buttons and nothing else, below.

Sizes are of the original's code, in KB: what isn't ported of a class's file.

## In short

**The area can be played through** from the elevator out of Area 4 to the one down to Area 7 (walked), and nothing in ours had to be mended for it. All seven Metroids come, fight and can be beaten (tried), the seal takes their seven DNA and its pool drains (tried), and the elevator below asks whether she wants to go on to Area 7 (tried).

**All four abilities can be taken** (tried): the Plasma Beam, the Screw Attack and the Gravity Suit work, and so does the Phase Drift ([abilities.md](abilities.md)). **The way needs all four** as it was walked, the Phase Drift right behind the place where she finds it.

**No creature stands still** any more.

All three levels load and run from all their 45 starting points without a crash and with less than 0.3 GB. At two of them Samus is soon dead: the one from Area 7 lies in the pool as long as it is full, and at `ST_Gamma_004_Checkpoint` the Metroid is right beside her, who has only the 99 energy of a new game. No player comes to either like that.

## On foot

Walked on 2026-12-29, in 37.6 minutes of the game's time. She began at the elevator with what Area 4's walk ends with. She ended with 399 energy, 84 missiles and all seven DNA given to the seal. Played back in one go the buttons end at the same step, in the same place, with the same energy and missiles.

The buttons were found by a program, stage by stage, with many tries from save states, in the fights too: 29,488 for `Zeta_002` alone. So the walk shows that the area can be played through, not how hard it is for a player at the first try.

It was walked on the build of commit 445fc2b4, and the same buttons lead through that of 6580741f as well, to the same end. **From dd9bdda0 on they don't:** since then a creature lets go of its chosen attack as an attack ends, as in the original (0x2E6820). So `Gamma_001` chooses anew at step 19,845, with one random number more, and from there the fight goes another way. Up to that step everything is where it was. The buttons after it were made for the old fight, and she loses the new one.

1. `s060_area6`: `LE_SaveStation_002`, to the left and down to `Alpha_001`, through `Door019`, and down through the blocks that give way to **the Phase Drift**. With it over the next row of such blocks to `LE_SaveStation_001`, and through `Door016` past the black wallfires to the first elevator up.
2. `s067_area6c`: `Door002`, the gunzoos, `Door003`, and through `Door020` to **the Plasma Beam**. To the left past `LE_SaveStation001` and `LE_GrappleDest_001` to `Gamma_001`, and back to the elevator up.
3. `s065_area6b`: `Door010` and `Gamma_003`; up the tall hall by the Space Jump to `Gamma_002`; `Door003`, `Door008` and **the Screw Attack**; with that through its blocks to `Zeta_001`. Up the hall again, over the top to the left and through `Door007` to the second elevator.
4. `s067_area6c`, above: `Door018`, the one for the Spazer Beam, then `Door007` to `Door009` and **the Gravity Suit**. Back through `Door018`, down the shaft on the left, through `Door015` and `Door014`, and through two walls of blocks for the Screw Attack to `Zeta_002`. The same way back, and through `Door016` to the second elevator down.
5. `s060_area6`, far left: through the water of the big cave in the Gravity Suit to `Gamma_004`. Back to `LE_Teleporter_06A_002`, which takes her to `LE_Teleporter_06A_001`, and to the seal. It takes seven DNA and fills up her energy and missiles.
6. Through the drained bed: blocks for the Power Beam, the ammo recharge, blocks for the Screw Attack, blocks for bombs, `LE_GrappleMov_004` pulled off, and down to the elevator to Area 7.

**What the way needs of what is found here:**

- **The Phase Drift**, for the row of blocks that give way behind its statue: 4,650 tries without it found no way over.
- **The Plasma Beam**, for `Door005`, `Door014` and `Door016` of `s067_area6c` and `Door003` of `s065_area6b`, each with a `doorcreature`. With it in her hand `Door018`, the one for the Spazer Beam, opened too, by four shots.
- **The Screw Attack**, for the blocks before both Zetas and in the drained bed. They build up again behind her, so she needs it on the way back as well.
- **The Gravity Suit**, for the cave before `Gamma_004`. The Space Jump doesn't work in water, and no way over it was found without the suit. So this Metroid came last.

**Only from one side:** `LE_GrappleDest_001` of `s067_area6c` and `LE_GrappleMov_004` of `s060_area6` were pulled off from the left. `LE_GrappleMov_003` didn't come from the one place that was tried, on its left; blocks for the Screw Attack above it lead past.

**Death** was tried in the fight with each of the seven Metroids. Each time she came back before the fight, with the energy, missiles, Aeion and DNA of the checkpoint, and the fight began anew as she went in, with the Metroid's whole life. After a death in the brambles of `s067_area6c` she came back at the save station.

**The music** of a fight came with five of the seven, then that of the Metroid's death, then the area's. After a return it was listened for with the Alpha and both Zetas, and came again. With `Gamma_001` and `Gamma_002`, both in the caves with lava, the caves' own goes on through the whole fight. That is the original's: its list of the fights' music has no row for a Gamma in `s067_area6c`, and one without a piece for `Gamma_002`.

**Passed over:** the tanks, the Teleport Stations of the other two levels, and what is for later. The counters weren't looked at on this walk.

## The way

The order is the maps', not the walk's.

### `s060_area6`, to the first elevator up

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the elevator from Area 4; **the seal**, which wants seven DNA, and its pool, `hazarouspool_06`; `LE_SaveStation_002`; stronger gulluggs and motos | [seal.md](seal.md) | the elevator's place is right, the seal takes the DNA and the pool drains (tried) |
| 2 | to the left and down: ramulkens, a wallfire, a fleech swarm, water; the first Teleport Station | nothing | loads there and is right to look at (tried) |
| 3 | **Metroid** `Alpha_001`, Evolved, between `Door021` and `Door020` | [alpha.md](alpha.md) | beaten (tried) |
| 4 | shafts with meboids, moheeks and chute leeches; through `Door019` to `LE_SaveStation_001` | nothing | the save station's place is right (tried) |
| 5 | below that, through blocks that give way under her: **the Phase Drift**, at a statue | [abilities.md](abilities.md) | she has it, its cutscene plays and the message comes (walked) |
| 6 | through `Door016`: a shaft with four **black wallfires**, and the first elevator up | [ai.md](ai.md) | the ride goes, seen from the other end (tried) |
| 7 | far to the left, behind blocks for bombs: the second Teleport Station and **Metroid** `Gamma_004`, Evolved | [gamma.md](gamma.md) | beaten (tried) |

### `s067_area6c`, the lower half

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 8 | from the elevator to the left: autoads, glowflies, `LE_SaveStation001` | [ai.md](ai.md) | loads there and is right to look at (tried) |
| 9 | farther to the left, past a plate to pull off with the Grapple Beam, gawrons and a point to hang from: **Metroid** `Gamma_001`, Evolved, over lava | [grapple-beam.md](grapple-beam.md), [gamma.md](gamma.md) | beaten (tried) |
| 10 | from the elevator up through `Door002`: three **gunzoos**; `Door003` and the Teleport Station; the elevator up to `s065_area6b` | [attacks.md](attacks.md), "The gunzoo's laser" | the first one flies, fires at her and can be beaten (tried) |
| 11 | from the Teleport Station through `Door020`: a block to pull off, one to move, a door for missiles, and **the Plasma Beam** | [abilities.md](abilities.md), [shots.md](shots.md) | she takes it, and it fires (tried) |
| 12 | with it through one of the three `doorcreature` here, `Door014`; then blocks for the Screw Attack; **Metroid** `Zeta_002`, Evolved | [doors.md](doors.md), [zeta.md](zeta.md) | the door opens for the Plasma Beam and not for the Power Beam (tried); the Zeta beaten (tried) |

### `s065_area6b`

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 13 | the elevator; `LE_SaveStation002`; stronger hornoads and ramulkens, and the first of eight **stronger drivels** | [attacks.md](attacks.md), "The stronger drivel's bombs" | the first one flies, bombs her and can be beaten (tried) |
| 14 | on the right through `Door010`, for a charged shot: the energy recharge, blocking plants beside the way, and **Metroid** `Gamma_003`, the only one here that isn't Evolved | [gamma.md](gamma.md) | beaten (tried) |
| 15 | up the tall hall: the ammo recharge, a parabite, blob throwers; at the top on the right **Metroid** `Gamma_002`, Evolved, beside lava | [gamma.md](gamma.md) | beaten (tried) |
| 16 | in the middle through `Door003`, a `doorcreature`: water, blocks for the Power Beam and for bombs, `Door008`, a door for missiles, and **the Screw Attack** | [attacks.md](attacks.md), "The Screw Attack" | the door for missiles opens; she takes it and spins with it (tried) |
| 17 | with it back through the blocks by `Door003`: **Metroid** `Zeta_001` | [zeta.md](zeta.md) | beaten (tried) |
| 18 | on the left: the Teleport Station, `LE_SaveStation001`, points to hang from, and through `Door007` the second elevator back to `s067_area6c` | nothing | the elevator's place is right (tried) |

### `s067_area6c`, the upper half

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 19 | the second elevator; bees; an event in the background; the door for the Spazer Beam | [doors.md](doors.md) | something big goes by behind (tried); the door opens (walked) |
| 20 | through `Door008` and a door for missiles: **the Gravity Suit** | [items.md](items.md), "A suit" | she takes it, wears it, and stands in lava unhurt (tried) |

### Back to the seal

With the seven DNA the pool of `s060_area6` drains, and the way goes on through its bed: fans, blocks to pull, for the Power Beam or for the Screw Attack, the ammo recharge, and the elevator to Area 7. The walk went through it.

There is a shorter way from `s067_area6c` to the far left of `s060_area6`: the last of its three `doorcreature` lies before a second elevator down. It leads to the cave before `Gamma_004`, and was taken on the walk.

**For later:** two doors with a shield for Power Bombs and blocks for them, before tanks; and in all three levels blocks for the Baby. The Power Bomb itself is in Area 7.

## The Phase Drift

`CAbilityPhaseDisplacement` (record 0x77B060, vtable 0x6D9BD0; 0x3CB8A4 to 0x3CC418, 3.1 KB with 0x5BFB78 and 0x5BFBC4) and her part `CPhaseDisplacementComponent` (0x77B344; 0x40352C to 0x403FE0, 3.6 KB with its initializer), which has the picture. All it does to the world is one number, at 0x70EBF8: how fast time goes for all but the player.

**It is ported**: [abilities.md](abilities.md), "The Phase Drift" and "Left out". How the world looks meanwhile is in [graphics.md](graphics.md), "While time is slowed". What reads that number: the time of entities, of their effects and sounds, the blocks that hold while time is slowed, what a shot of the Beam Burst costs then ([entities.md](entities.md), [blocks.md](blocks.md), [abilities.md](abilities.md)). Of the 28 places of the code that name it only seven lie in functions that aren't ported: those of the baby, the Omega, the queen, Ridley and the Diggernaut.

## The creatures

6 is `s060_area6`, 6b `s065_area6b`, 6c `s067_area6c`.

**Ported:** gullugg, stronger and electric; moto, stronger; ramulken and the stronger one; moheek; meboid; parabite; chute leech; fleech swarm; wallfire with balls of fire, and the black one; stronger hornoad; stronger drivel; blob thrower; blocking plant; autoad; autrack; gunzoo; glowfly; gawron; bee swarm; and of the Metroids the Alpha, Evolved, the Gamma of both kinds, and the Zeta of both kinds.

**The evolved Zeta** is the Zeta with other numbers, another model and more sounds: the same classes, and the same settings by name. So it came for nothing (tried).

## Small things

- **Scripts:** `Game.HUDAvailabilityGoOff` 0x237674, `Game.SetIgnoreHUDAvailabilityActivationByAbilityComponent` 0x245B4C and `GUI.ElevatorStartUseActionStep1InnerArea` 0x2450A8 lock the lower screen ([menus.md](menus.md), "The lock of the panels").
- **What the Plasma Beam does to an Alpha or a Gamma** whose skin keeps it off should be seen as an effect of its own ([alpha.md](alpha.md), "Left out"). She has that beam from here on.
- **The Teleport Stations' starting points** don't let her go at the start of a new game, as in [area4.md](area4.md).

## What is missing

Nothing that is known keeps her from going through. What stays open is under "Small things".

## What comes after: Area 7

One level, `s070_area7`, with the last Zeta, the Omega Metroid, the Diggernaut and the Power Bomb: [area7.md](area7.md).
