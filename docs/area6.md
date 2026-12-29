# From the fifth elevator to the seventh area: Area 6

What Area 6 asks of Samus from the elevator that brings her out of Area 4 to the one that takes her down to Area 7, and which of the original's code does it. The page before this one is [area4.md](area4.md).

The files know no area between 4 and 6: the level that they number 5 belongs to Area 4. Area 6 is three levels: `s060_area6`, wide, with both elevators, the seal and the Phase Drift; `s067_area6c`, above it, with the Plasma Beam and the Gravity Suit; and `s065_area6b`, above that, with the Screw Attack. Two elevators join the first with the second, and two more the second with the third.

- **Tried** (2026-12-29): ours ran without a window, with Samus put at one of the levels' own starting points, or at a place on the way, and given what she would have.
- **Read:** taken from the levels' files, their scripts, the original's code, and a map of which places are joined, and by which doors and blocks. What doesn't say "tried" is only read. **Nobody has walked the area yet**, so the order below is the maps', not a player's.

Sizes are of the original's code, in KB: what isn't ported of a class's file.

## In short

**Nothing was found that stops her.** All seven Metroids come, fight and can be beaten (tried), the seal takes their seven DNA and its pool drains (tried), and the elevator below asks whether she wants to go on to Area 7 (tried).

**All four abilities can be taken** (tried): the Plasma Beam, the Screw Attack and the Gravity Suit work; **the Phase Drift does nothing.** Whether the way needs it isn't known: the map shows which places are joined, but not whether she can jump there, or has to stand on blocks that give way under her.

**Two kinds of creatures stand still:** the stronger drivel and the gunzoo.

**Two scenes are passed over:** the one of the Phase Drift and the one of the Gravity Suit.

All three levels load and run from all their 45 starting points without a crash and with less than 0.3 GB. At two of them Samus is soon dead: the one from Area 7 lies in the pool as long as it is full, and at `ST_Gamma_004_Checkpoint` the Metroid is right beside her, who has only the 99 energy of a new game. No player comes to either like that.

## The way

### `s060_area6`, to the first elevator up

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the elevator from Area 4; **the seal**, which wants seven DNA, and its pool, `hazarouspool_06`; `LE_SaveStation_002`; stronger gulluggs and motos | [seal.md](seal.md) | the elevator's place is right, the seal takes the DNA and the pool drains (tried) |
| 2 | to the left and down: ramulkens, a wallfire, a fleech swarm, water; the first Teleport Station | nothing | loads there and is right to look at (tried) |
| 3 | **Metroid** `Alpha_001`, Evolved, between `Door021` and `Door020` | [alpha.md](alpha.md) | beaten (tried) |
| 4 | shafts with meboids, moheeks and chute leeches; through `Door019` to `LE_SaveStation_001` | nothing | the save station's place is right (tried) |
| 5 | below that, through blocks that give way under her: **the Phase Drift**, at a statue | "The Phase Drift" | as a ball she goes in at the statue's back, has it, and the message comes (tried). It can't be used |
| 6 | through `Door016`: a shaft with four **black wallfires**, and the first elevator up | [ai.md](ai.md) | the ride goes, seen from the other end (tried) |
| 7 | far to the left, behind blocks for bombs: the second Teleport Station and **Metroid** `Gamma_004`, Evolved | [gamma.md](gamma.md) | beaten (tried) |

### `s067_area6c`, the lower half

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 8 | from the elevator to the left: autoads, glowflies, `LE_SaveStation001` | [ai.md](ai.md) | loads there and is right to look at (tried) |
| 9 | farther to the left, past a plate to pull off with the Grapple Beam, gawrons and a point to hang from: **Metroid** `Gamma_001`, Evolved, over lava | [grapple-beam.md](grapple-beam.md), [gamma.md](gamma.md) | beaten (tried) |
| 10 | from the elevator up through `Door002`: three **gunzoos**; `Door003` and the Teleport Station; the elevator up to `s065_area6b` | "The gunzoo" | the gunzoos stand still and do nothing (tried) |
| 11 | from the Teleport Station through `Door020`: a block to pull off, one to move, a door for missiles, and **the Plasma Beam** | [abilities.md](abilities.md), [shots.md](shots.md) | she takes it, and it fires (tried) |
| 12 | with it through one of the three `doorcreature` here, `Door014`; then blocks for the Screw Attack; **Metroid** `Zeta_002`, Evolved | [doors.md](doors.md), [zeta.md](zeta.md) | the door opens for the Plasma Beam and not for the Power Beam (tried); the Zeta beaten (tried) |

### `s065_area6b`

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 13 | the elevator; `LE_SaveStation002`; stronger hornoads and ramulkens, and the first of eight **stronger drivels** | "The stronger drivel" | the drivels stand still and do nothing (tried) |
| 14 | on the right through `Door010`, for a charged shot: the energy recharge, blocking plants beside the way, and **Metroid** `Gamma_003`, the only one here that isn't Evolved | [gamma.md](gamma.md) | beaten (tried) |
| 15 | up the tall hall: the ammo recharge, a parabite, blob throwers; at the top on the right **Metroid** `Gamma_002`, Evolved, beside lava | [gamma.md](gamma.md) | beaten (tried) |
| 16 | in the middle through `Door003`, a `doorcreature`: water, blocks for the Power Beam and for bombs, `Door008`, a door for missiles, and **the Screw Attack** | [attacks.md](attacks.md), "The Screw Attack" | the door for missiles opens; she takes it and spins with it (tried) |
| 17 | with it back through the blocks by `Door003`: **Metroid** `Zeta_001` | [zeta.md](zeta.md) | beaten (tried) |
| 18 | on the left: the Teleport Station, `LE_SaveStation001`, points to hang from, and through `Door007` the second elevator back to `s067_area6c` | nothing | the elevator's place is right (tried) |

### `s067_area6c`, the upper half

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 19 | the second elevator; bees; an event in the background; the door for the Spazer Beam | [doors.md](doors.md) | something big goes by behind (tried); the door wasn't tried with that beam in her hand |
| 20 | through `Door008` and a door for missiles: **the Gravity Suit** | [items.md](items.md), "A suit" | she takes it, wears it, and stands in lava unhurt (tried); the scene is passed over |

### Back to the seal

With the seven DNA the pool of `s060_area6` drains, and the way goes on through its bed: fans, blocks to pull, for the Power Beam or for the Screw Attack, the ammo recharge, and the elevator to Area 7. **Tried** are the seal, the pool and the elevator's question; the way between isn't.

There is a shorter way from `s067_area6c` to the far left of `s060_area6`: the last of its three `doorcreature` lies before a second elevator down.

**For later:** two doors with a shield for Power Bombs and blocks for them, before tanks; and in all three levels blocks for the Baby. The Power Bomb itself is in Area 7.

## The Phase Drift

`CAbilityPhaseDisplacement` (record 0x77B060, vtable 0x6D9BD0; 0x3CB8A4 to 0x3CC418, 3.1 KB with 0x5BFB78 and 0x5BFBC4) and her part `CPhaseDisplacementComponent` (0x77B344; 0x40352C to 0x403FE0, 3.6 KB with its initializer), which has the picture. All it does to the world is one number, at 0x70EBF8: how fast time goes for all but the player.

**Much of what reads that number is ported** and takes it for 1: the time of entities, of their effects and sounds, the blocks that hold while time is slowed, what a shot of the Beam Burst costs then ([entities.md](entities.md), [blocks.md](blocks.md), [abilities.md](abilities.md)). Of the 28 places of the code that name it 16 lie in functions that aren't ported; five are the ability's own, seven belong to the baby, the Omega, the queen, Ridley and the Diggernaut, and four are small ones (36 bytes) of the Power, Wave, Spazer and Plasma Beams, which weren't looked into.

**Missing** are: that it can be chosen and begins and ends, its price while it lasts (0x3CB958), the number itself and how it comes and goes (0x403474), and what is seen: by its names 0x4035CC adds a stage to how the picture is drawn, so the world's colors should change (a guess).

## The creatures

6 is `s060_area6`, 6b `s065_area6b`, 6c `s067_area6c`.

**Ported:** gullugg, stronger and electric; moto, stronger; ramulken and the stronger one; moheek; meboid; parabite; chute leech; fleech swarm; wallfire with balls of fire, and the black one; stronger hornoad; blob thrower; blocking plant; autoad; autrack; glowfly; gawron; bee swarm; and of the Metroids the Alpha, Evolved, the Gamma of both kinds, and the Zeta of both kinds.

**The evolved Zeta** is the Zeta with other numbers, another model and more sounds: the same classes, and the same settings by name. So it came for nothing (tried).

### The stronger drivel

Eight in 6b, and more in Area 7. It hangs under ceilings like the drivel, and has a bomb of acid of its own, which bursts and leaves a cloud (guessed by the names in its files). Its nearest ported relative is the drivel ([ai.md](ai.md), [attacks.md](attacks.md)).

- its AI, `CDrivelStrongerAIComponent` 0x783B0C, and the settings 0x783A80: 3.9 KB;
- its attack, `CDrivelStrongerAcidBombAttack` 0x7839F4, and the settings 0x783968: 4.8 KB;
- the bomb's movement, `CDrivelStrongAcidBombMovement` 0x793514, and the settings 0x793494: 4.2 KB.

As they are made their script fails at `AddPresetLogicPath`, a function of the AI that isn't there.

### The gunzoo

Five in 6c, and one in Area 3 ([area3.md](area3.md)). A machine that flies along a path and shoots with a laser along a rail (guessed by the names).

- its AI, `CGunzooAIComponent` 0x7868C0, and the settings 0x786834: 5.5 KB;
- its laser, `CGunzooLaserAttack` 0x7867A8, and the settings 0x786708: 11.0 KB;
- its movement, `CGunzooMovement` 0x78694C: 1.4 KB;
- the node of its tree, `CGunzooFollowPathAction` 0x77E74C: 1.1 KB.

## The two scenes

- **The Phase Drift's** (`phasedisplacement`): one take, begun and ended by the level's functions of the same names as at the statues before. Beside the Beam Burst's the file is the same number for number, and so is the cast, but that the ball stands for the game's own, as in the Lightning Armor's. It can't be skipped.
- **The Gravity Suit's** (`gravitysuit`): five takes like the Varia Suit's, with the same numbers and the same cast, but that she wears the Varia Suit in the first.

Both should only have to be let play (`kPlayed`, [cutscenes.md](cutscenes.md)). **Not looked at:** whether their actors' actions ask for a kind of event that isn't ported.

## Small things

- **Scripts:** `Game.HUDAvailabilityGoOff` 0x237674, `Game.SetIgnoreHUDAvailabilityActivationByAbilityComponent` 0x245B4C and `GUI.ElevatorStartUseActionStep1InnerArea` 0x2450A8 do nothing yet. They are for the lower screen, and none of them stops her.
- **What the Plasma Beam does to an Alpha or a Gamma** whose skin keeps it off should be seen as an effect of its own ([alpha.md](alpha.md), "Left out"). She has that beam from here on.
- **The Teleport Stations' starting points** don't let her go at the start of a new game, as in [area4.md](area4.md).

## What is missing, in the order for making it

Each row is one hand-in, and as far as is known none of them opens the way. The points are guesses, by the sizes. No row waits for another.

| | what | KB | points |
|---|---|---|---|
| 1 | the area on foot, from elevator to elevator, in stretches: it says whether the way needs the Phase Drift | | 8 |
| 2 | the Phase Drift: the ability, the slowed time and its picture | 6.9 | 5 |
| 3 | the stronger drivel and its bomb of acid | 12.9 | 3 |
| 4 | the gunzoo | 19.0 | 5 |
| 5 | the scenes of the Phase Drift and the Gravity Suit | | 2 |

Some 39 KB and 23 points in all.

## What comes after: Area 7

One level, `s070_area7`. All its 20 starting points load without a crash (tried); at six of them she is soon dead, and why wasn't looked at. What isn't ported there, from its files alone:

- **the Diggernaut's fight,** the largest by far: 95 KB in 24 files, with its attacks, its laser, its rocks and the wall of its arena (2.4 KB more);
- **the Omega Metroid:** 53 KB in 22 files, and with it a Zeta that has been met before;
- **the black autoad** (1.4 KB), **the glowfly of a puzzle** (1.3 KB), and the stronger drivel again.

The Power Bomb is there, and two seals. It needs a page of its own.
