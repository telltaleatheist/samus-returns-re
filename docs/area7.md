# From the sixth elevator to the ninth area: Area 7

What Area 7 asks of Samus from the elevator that brings her down from Area 6 to the one that takes her to Area 9, and which of the original's code does it. The page before this one is [area6.md](area6.md).

It is one level, `s070_area7`, wide and high. The files know no area between 7 and 9: the second elevator leads to `s090_area9`, and after that comes `s100_area10`, the last one.

- **Walked** (2026-12-30): from elevator to elevator by key presses alone, with nothing set on the way ("On foot").
- **Tried** (2026-12-29): ours ran without a window, with Samus put at one of the level's own starting points, or at a place on the way, and given what she would have.
- **Read:** taken from the level's files, its script, the original's code, and a map of which places are joined, and by which doors and blocks. What doesn't say "tried" or "walked" is only read.

Sizes are of the original's code, in KB: what isn't ported of a class's file.

## In short

**The area can be played through** from the elevator out of Area 6 to the one to Area 9 (walked), and nothing in ours had to be mended for it. It has two Metroids and two seals, and each seal wants the DNA of one: the Zeta opens the first, the Omega the second.

**The Diggernaut comes, can be stunned and loses the drills of both arms** (tried), and attacks in all of its nine ways. Three bombs in the ring around its head kill it, its last scene plays, Samus takes the Power Bomb, and with it she blows the wreck out of the way and goes on through `Door024` (tried, with a Continue on the way too). The whole of it can be played with the buttons alone (tried).

**All else that was tried works:** both seals and their pools, the doors with a shield for missiles and for Power Bombs, and the elevator to Area 9, which loads.

All 20 starting points load without a crash and with less than 0.3 GB. At six of them Samus is soon dead, because they lie in the pools as long as those are full (tried). No player comes to them like that.

## On foot

Walked on 2026-12-30, in 31 minutes of the game's time, some seven of them the fight with the Diggernaut. She began at the elevator with what Area 6's walk ends with: 399 energy, 84 missiles, 1300 Aeion and all that a player must have found by then. The five Super Missiles that she had as well are a guess; she fired none. She ended in Area 9 with 399 energy, 85 of 87 missiles, three of five Power Bombs, and 23 Metroids counted. Played back in one go the buttons end at the same step, in the same place, with the same energy and missiles.

The buttons were found by a program, stage by stage, with many tries from save states: 19,322 for the Zeta and 31,485 for the Omega. The Diggernaut was fought once, without tries, by the player made of rules in [diggernaut.md](diggernaut.md). So the walk shows that the area can be played through, not how hard it is for a player at the first try.

**The recording is from before two changes,** and its buttons lead elsewhere now. It was walked on the builds of commits 181d9d02 and 1e65021b, and played back to the same end on that of 7216a3ee. Since d5f57c0e the Omega gets angry as its second way to fight begins, as in the original ([omega.md](omega.md)). And since bb559d3a the trail of the High Jump Boots draws random numbers, as the original's does, so the creatures do other things from her first high jump on.

**The Omega was fought anew, angry now,** on the build of commit ad3498c6: from the elevator to its door by new buttons, and then with what she had there, 399 energy and 81 missiles. It got angry, and she beat it in 65 seconds without a scratch, with 38 missiles left. A program found those buttons with 30,262 tries from save states, so that says that it can be done, not that it is easy. A simple player who follows [the rules](omega.md) of the test and dodges nothing lost all ten fights from the same door. Beyond the Omega the way wasn't walked again.

1. From the elevator to the left, `LE_SaveStation001`, `Door020`, and up through the tunnels of a glowfly's puzzle to the room of the first seal. The poison closes its right side.
2. Up on the left to `LE_SaveStation005`, `Door010`, through blocks for the Screw Attack and `Door012`, where **the Diggernaut steals the sphere**. Over the top to the right, down through blocks that give way into the Omega's room, which is empty still, and through `Door015` and `Door021` to **`Zeta_001`**.
3. Back through `Door021`, `Door015` and `Door023`, down on the left and through `Door009`, which opens from this side, to the save station and **the first seal**.
4. Down where the poison was, and through **the blocks between the seals** (below). To the right and up past the husk of the Omega, down through blocks that give way to a glowfly's pit and the missile tank `LE_Item_009`, which lies on the way, and through `Door022`, `Door021` and `Door015` to **`Omega_001`**.
5. The same way back, now with the Phase Drift over the blocks that give way, and down to **the second seal**.
6. Back through the tunnels, `LE_GrappleDest_015` pulled off, and down to the lower west: `LE_SaveStation006`, `Door001`, `Door002`, `LE_SaveStation004`, past the black autoads to `DoorManicMinerBot`.
7. **The Diggernaut, the Power Bomb**, the wreck, `Door024`, the ammo recharge, and up the shaft to `Door017`. A Power Bomb breaks its shield, another the blocks behind it.
8. `Door016`, two blocks to pull, and round from below to **the elevator to Area 9**.

**At `DoorManicMinerBot` she had 324 of 399 energy, 80 of 87 missiles and all her Aeion.** With that the player made of rules won at the first try and wasn't hit once. At six other moments it won as well, and was hit in one of them, for 150. Missiles get few: it ended with 10 to 23, and picked up on the way what the machine left.

**The way needs the Diggernaut.** `LE_GrappleMov_001` closes the shaft to the elevator, and it can only be pulled from its left. That side is reached through `Door016` or from below past `LE_GrappleDest_012`, which can only be pulled from inside. From the lower west neither came off. The first has a collider for the beam on its left only, and the second takes the beam only when it comes nearly level ([grapple-beam.md](grapple-beam.md)), while from there she can only stand below it. The map knows no other way. So the elevator asks for the Power Bomb.

**The blocks between the seals** are a puzzle with one answer, as far as the tries go. The Spider Ball leads round to a block for bombs from above. She falls through, and has to fire a missile up through the hole at once, before the block is back. Up there, and only there, `LE_GrappleDest_005` can be pulled off through a slit. It closed the way round behind it. The test `area7_between_seals` does it from the first seal to the second.

**What else the way needs:**

- **The Phase Drift**, for the blocks that give way above the Omega's husk, on the way back to the second seal: 3,865 tries without it found no way over.
- **The Spider Ball, the Grapple Beam and bombs**, for the blocks between the seals.
- **The Screw Attack**, by the kind of the blocks below `Door012`; nothing else was tried on them.

**Save stations and Continue:** the game was saved at four stations. After the Continue from each, she stood there with the same energy, missiles, DNA and Metroids, and the pool that was gone stayed gone.

**Death** was tried in each of the three fights. Each time she came back before the fight, with the energy, missiles and Aeion of the checkpoint. With the Zeta and the Omega the fight began anew as she went in; for the Diggernaut that was tried apart from this walk ([diggernaut.md](diggernaut.md)).

**The music** of all three fights came, then that of the victory, then the area's.

**Passed over:** all tanks but that one, the Teleport Stations, `EnergyCharge`, and what is for the Baby.

## The way

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | in the east, the elevator from Area 6; stronger ramulkens and gulluggs, three gawrons that hide in the rock; `LE_SaveStation001` | [ai.md](ai.md) | loads there and is right to look at (tried) |
| 2 | up on the left, through the upper west and the Omega's empty room: **Metroid** `Zeta_001` between `Door021` and `Door022`, not Evolved | [zeta.md](zeta.md) | beaten, leaves its DNA (tried) |
| 3 | **the first seal**, `LE_ChozoUnlockAreaDNA_001`, for one DNA. The first pool is gone, and a second, lower one is there instead | [seal.md](seal.md) | takes the DNA and lets her go (tried) |
| 4 | **the Omega Metroid**, `Omega_001`, between `Door015` and `Door023`. Its room is another one once the first seal is open; before that it isn't there. Its scene plays the first time | [omega.md](omega.md) | its scene plays, it walks to her, its shell breaks and grows back, it has all its ten attacks, it dies and leaves its DNA (tried) |
| 5 | **the second seal**, `LE_ChozoUnlockAreaDNA_002`, for one DNA. The second pool is gone, and with it what closed the lower west | [seal.md](seal.md) | takes the DNA; where the poison was she is unhurt (tried) |
| 6 | the lower west: two save stations, a Teleport Station, electric gulluggs, two **black autoads**, fans and blocks to pull | "The creatures" | the Teleport Station lets her go, the electric gulluggs fly (tried); a black autoad walks, sees her and strikes the ground (tried) |
| 7 | through `DoorManicMinerBot`, for a charged shot: **the Diggernaut** | [diggernaut.md](diggernaut.md) | its scene plays; its head can be worn down, it is stunned, a bomb takes off each arm, three in its ring kill it, and its last scene plays; it attacks with its drills, its lasers, its vortex and its rocks (tried) |
| 8 | **the Power Bomb**, which is hidden from the scene until the Diggernaut is dead | [shots.md](shots.md), "The power bomb" | she shoots the sphere open and takes it, and has it after a Continue (tried) |
| 9 | through `Door024`, gone for the fight, and behind the wreck until a Power Bomb goes off: the ammo recharge, and up to `Door017` with a shield for Power Bombs | [doors.md](doors.md) | the wreck goes, and she walks through `Door024`; the shield of `Door017` breaks and it opens (tried) |
| 10 | a block for Power Bombs, `Door016`, and **the elevator to Area 9** | [smart-objects.md](smart-objects.md), "The elevator" | it asks, goes, and she stands in `s090_area9` (tried) |

**On the way too, before row 2:** the upper west, with the scene in which the Diggernaut steals something (below). Until the first pool is gone there is no other way to the Zeta. The way up past the Omega's husk is that from row 3 on.

**Not on the way:** the second Teleport Station and most of the tanks. Some need a Super Missile, a Power Bomb or the Baby.

## The Omega Metroid

It keeps to the floor of its arena. [omega.md](omega.md) says how it fights. All of it is ported.

**What hurts it** (0x3175A0, 0x31879C):

- **It has a shell over its chest** with a life of its own. While it is whole, hits take from the shell only, each weapon by its own factor. When it breaks, the chest is open. It grows back after a time, or once it has taken so much damage (0x317BF0), but only once.
- **Its mouth** can be hurt only while it is open, by an action's tag. A Super Missile at its head or neck may have it stagger.
- **In the hold** that follows when she strikes it back, other factors count. The Grapple Beam does nothing to it: its AI keeps the empty functions for that ([grapple-beam.md](grapple-beam.md)).

**What it does,** by its settings (file 516):

| | attacks | KB |
|---|---|---|
| near | a bite with three kinds of warning, claws, its tail, a slap at places that the level names, and a leap that crushes her | 11.5 |
| plasma | an arc from above or below, one along the front, a stream | 7.8 |
| the ground | it beats the floor and stalactites come down; and pools of plasma | 9.7 |

It has all of them, as the evolved one of Area 9 has.

**It jumps back from a Power Bomb** (0x296824, 0x29AF3C) if it has the room. She doesn't have one yet here, so that matters only for [Area 9](area9.md).

### What it shares with the Zeta and the Gamma

**Ported, and used as it is:**

- `CBossAIComponent`: the arena, the fight that begins and ends, the doors that lock, the camera, the checkpoint, the music, and the death with its camera from afar or near by ([alpha.md](alpha.md), [zeta.md](zeta.md)).
- `CBossLifeComponent`, `CEnemyMovement` and `CGrabComponent`, all without a class of its own, so it walks as others do. It has none of the Zeta's walls and ceiling.
- The DNA that comes out, the detector, which keeps the Omega secret until the first seal is open ([radar.md](radar.md)), and the places that a level names for an AI.
- `CInitSelectorAttack`, which came with the Zeta's fire: the arc, the front, the stream, the stalactites and the pools are all built on it.
- All of its behavior tree's nodes but the two for the Power Bomb, which are its own.

**Alike, but with code of its own:** the bite with its three warnings, the jump back from a player who stays out of reach.

**New:** the shell, every attack's own part, the stalactites.

## The Diggernaut

97.4 KB in 26 files, the largest creature so far. The machine of the chase in Area 4 is another actor with a movement of its own ([area4.md](area4.md)), so that code doesn't serve here. Its behavior tree has only nodes that are ported. What is made of it is in [diggernaut.md](diggernaut.md).

**The fight has three stages** (its AI's +0x1C0):

1. **Its head has a life for each stage** (0x3D92B8). Missiles, Super Missiles, the Beam Burst, the Plasma Beam and bombs count; other shots don't. They touch it only while its laser turns. When it is used up the machine is stunned, and the head has some of it again (0x3D9CF8).
2. **In the first two stages the drills of its arms lie on the floor meanwhile.** A bomb in one puts that arm out, and the next stage begins (0x3DD86C). It doesn't matter which arm is first. If she is too slow the machine gets up again.
3. **In the last stage its head hangs there and a ring around it turns** (0x3DCF68), by a sixth at a time. It has three places that draw a bomb in (0x3D8F60). With all three gone it dies, a scene plays, and the wreck stays.

**What it does** (file 484):

| | attacks | KB |
|---|---|---|
| its drills | whips them from one side to the other, turns them, or drives them into the floor, which sends a wave along it | 10.0 |
| lasers | from its eye round the room, in a way for each of the first two stages; and eight at once that go through all | 18.7 |
| a vortex | draws her in and holds her. Bombs are drawn in as well, and hurt it | 7.1 |
| rocks | throws them in waves, alone or with a laser that aims at her | 15.6 |

**After so many attacks comes one in which it is easy to hurt** (0x3DBFD4): the turning laser or the vortex. Its settings give the least and the most for each stage.

**A Power Bomb** that goes off is told to it (0x3DA914). That is what makes its wreck fall apart ([diggernaut.md](diggernaut.md), "Its end").

**The wall** `LE_ManicMinerWall` (0x4438F0) doesn't come down with the machine: the wreck hangs in it until a Power Bomb goes off. As the level begins it looks at two notes, `manicMinerDead`, which the script writes, and `manicMinerDisassembled`.

## The other scenes

All of this area's scenes are made ([cutscenes.md](cutscenes.md)).

`manicminerbotstealorb` plays, as Samus goes through `Door012` in the upper west for the first time: the machine draws a sphere out of a statue's hands, the Power Bomb by its sign on the map.

## The creatures

**Ported:** stronger gullugg and the electric one; stronger ramulken; stronger hornoad; gawron; adamant gravitt; glowfly and the puzzle's; tsumuri with acid; stronger drivel; bee swarm; the black autoad ([ai.md](ai.md)); and the Zeta.

Tried here: a stronger drivel bombs her and can be beaten; the puzzle's glowfly comes out of its hole and runs; the tsumuri walks and its acid stays; the adamant gravitts lie buried.

## Small things

- **The second Teleport Station's starting point** doesn't let her go at the start of a new game, as in [area4.md](area4.md).

## What is missing, in the order for making it

Each row is one hand-in that can be shown to work by itself. Row 1 opened the way to the second seal. Rows 2 to 4 give her the Power Bomb. After row 1 or 2 the rows for the two bosses don't touch each other, so two can work side by side. The points are guesses, by the sizes and by what the Zeta took.

| | what | how it shows | KB | points | after |
|---|---|---|---|---|---|
| 1 | **done:** the Omega, first part: its scene, AI and settings, the shell, the mouth, the hold, its death, and the jump back from a Power Bomb, without which its tree isn't built | it comes, walks to her, its shell breaks and grows back, it dies and the second seal opens | 11.9 | 8 | |
| 2 | **done:** the Diggernaut, first part: its scene, AI and settings, the head's life, the stun, the two arms | its head can be hurt, it goes down, and a bomb takes off one arm and then the other | 32 | 8 | |
| 3 | **done:** the Diggernaut, second part: the last stage, with the ring and the camera for it (0x419D38) | three bombs in the ring end the fight | 11.5 | 5 | 2 |
| 4 | **done:** the Diggernaut, third part: its death's scene, the wall, the wreck | the Power Bomb lies there, `Door024` opens, and all is so after a save too | 2.4 | 3 | 3 |
| 5 | **done:** the Omega, second part: bite, claws, slap, tail and leap | each one hits her, and the bite can be struck back | 8.0 | 5 | 1 |
| 6 | **done:** the Omega, third part: the arc, the front and the stream of plasma; and the arc that an action goes on with (in 0x316FE8) | each one hits her | 7.8 | 3 | 1 |
| 7 | **done:** the Omega, fourth part: the stalactites and the pools, with what the pools light up (0x316C98) and what the camera shows for the stalactites (0x5C2428); and the whole fight played | they fall and hurt her | 9.7 | 3 | 1 |
| 8 | **done:** the Diggernaut, fourth part: its drills, and which attack comes next | each one hits her, the wave too | 10 | 3 | 2 |
| 9 | **done:** the Diggernaut, fifth part: its lasers | they go round the room, and she can get out of their way | 18.7 | 5 | 2 |
| 10 | **done:** the Diggernaut, sixth part: the vortex | it holds her, and a bomb in it stuns the machine | 7.1 | 3 | 2 |
| 11 | **done:** the Diggernaut, seventh part: the rocks, and the laser that goes with them | they fall in waves | 15.6 | 5 | 2 |
| 12 | **done:** the black autoad | it walks and gives its shocks | 0.3 | 1 | |
| 13 | **done:** the scene in the upper west | it plays once | | 2 | |
| 14 | **done:** the area on foot, from elevator to elevator; the way needs the Diggernaut | it was walked | | 8 | 4 |

Some 154 KB and 62 points in all: 19 for the Omega, 32 for the Diggernaut.

## What comes after: Area 9

One level, `s090_area9`, with three Omegas, one of them evolved: [area9.md](area9.md). By its map the evolved one can't be reached without the Power Bomb, so a game needs the Diggernaut beaten at the latest there, whatever the elevator of Area 7 asks for.
