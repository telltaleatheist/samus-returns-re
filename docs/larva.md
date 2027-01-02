# The Metroids of Area 10

The ten small Metroids before the Queen, `Larva_001` to `Larva_010` in `s100_area10` ([area10.md](area10.md)). Players call them larvae, and so does the code. `src/game/world/larva_ai.h` has the AI and the life part, `src/game/behavior/larva_behaviors.h` the nodes of the tree. How it flies is in [ai.md](ai.md), "Steering".

`larvae` compares it with the original by drawn requests, and `held_player` what the game keeps of Samus meanwhile. `closing_ways_larva` closes polygons on its way meanwhile. `larvae_in_play` is the game itself, from the scene to the broken valve and what comes after it; `drained_in_play` has two of them take hold of her. Both run at three different moments.

## The scene

`intrometroidboss` plays as Samus comes through `TG_Intro_Larva` ([cutscenes.md](cutscenes.md)). As it begins the level's script makes the count of Metroids still to kill ten more. The first Metroid is there as it ends.

## It flies after her

Its tree has two questions before that (`CCanMetroidAttackCondition`, 0x296680): Samus is within the shape of its spawn point, and she is nearer than 100, or it was on the screen for long enough and no wall is between them.

Then `CFollowTargetAction` (0x285B9C) follows her until something ends it:

- **Where to:** to a joint of her model, a little above it, or above her place when her model has none of that name. When that lies in rock, to her place.
- **The way** goes around walls ([ways.md](ways.md)). It is looked for anew when she comes into another polygon of the level, when the Metroid is in the same one as she, at the end of a way, and once a block has come back on it.
- **It gets faster.** Once it has followed her for longer than its settings say (`fTimeToImproveWhenInFrustum`), each second adds 0.06 to how fast it is, times its settings' speed, and 0.58 to how fast it turns. Time out of the picture for longer than 1.5 seconds doesn't count. As it loses her it begins from the start.
- **It turns with "runinit"**, and flies straight on with "run".

## It takes hold of her

Within 100 of her place it takes hold of her (in 0x285B9C), unless another one has: then it circles.

- **It drains her** (0x2855EC). It flies to the same joint of hers and stays there, wherever she goes, or right over her when her model has no such joint, as the ball. Every half a second it does its damage (0x285FC8), the first time at once. She plays no action for that, and the hits don't make her safe from others.
- **The first time in a game she panics** (`larvapanic`, 0x253C50), if she stands on the ground. She stops, and her buttons do nothing until the action itself gives them back (its event 235, [animation-trees.md](animation-trees.md)). She loses nothing until it is over (0x59FF8C). The blackboard keeps that it has happened (`PlayerHasBeenAbsorbedPreviously`), so the saved game does too. If the first one takes her in the air or as the ball, and she stays so, it does no harm for 0.8 seconds, and there is never a panic.
- **Nothing but a bomb frees her.** While its action has the tag "Absorb" its life part lets every hit go by but a bomb's and a Power Bomb's (0x3F36DC). They do it no harm, but it notes them, and in its next step it lets go (0x287278). It lets go too when its action ends, and when another one has hold of her.
- **The others circle** over her as long as one has hold of her: around a place 250 above her, 200 to both sides and 50 up and down. A blow of her melee pushes none of them meanwhile (0x5C53C8). Once she is free each turns before it comes again.

What the game keeps of it is `src/game/world/held_player.h`; there it is `CPlayerInfo`'s, from +0x30 on. **What it changes for her** while one has hold of her:

- the ball gets another collider, `CharacterAbsorbing`: 80 higher, so that the Metroid over it has room, and only once there is that much. When she is free it gets its own again (0x1437CC, 0x185804);
- the Spider Ball lets go and can't hold on, and a bomb doesn't throw the ball (0x33B1D0, 0x3395C4, 0x33EF2C, 0x5B23C0);
- a spin strikes nobody (0x34D41C), and from an edge she doesn't go on as the ball (0x3BB4A8);
- the free aim's laser goes through the Metroid (0x29F608).

A new level sets it all back (0x1438B8), and with it the waters she is in and the count below.

**From the Spider Boost** it takes the ball too, which ends the flight, and then it doesn't heed bombs for a while.

## What harms it

Nothing but the Ice Beam does anything to one that isn't frozen (0x36A4BC). A **Super Missile** at least pushes it aside, for less long when it was pushed less than 2.2 seconds before (0x36A60C). A shot of the **Plasma Beam** goes through it.

**Frozen** it can be harmed by missiles, Super Missiles and the Beam Burst, and by nothing else. Each has a factor of its own (`CTunableCharClassMetroidAIComponent`). The hit also thaws it ([freezing.md](freezing.md)), so it has to be frozen anew for the next one: with plain missiles five times.

## The doors

The level's script tells each Metroid which doors belong to its room and which Metroids are in there (`AddDoorToLock`, `AddSpawnPointToUnlock`). The doors are shut as the first one of the room wakes, or is hit before (0x3A4164). As one dies the game looks whether any of them lives or is still to come; if none does, the doors open (0x3A39D4). While one room's doors are shut no other's can be.

The original's lists have room for two doors and three points, and nothing looks whether there is still room (0x369368, 0x369620): a third door would be written over the count of the points, a fourth point over the flags behind them. No Metroid is given more: in the US release's scripts each of the ten is given two doors and one to three points. Ours have no limit, so the two only part where the original would go wrong.

They are forgotten as she dies (0x3A3984) and as she is put at a start point (0x1663E4), so in the level that is loaded then they are open. A script can open them too (`Game.BossCheckPointManagerForceUnlockDoors`, 0x3A38E8). [checkpoints.md](checkpoints.md), "Before a boss", has the object that keeps them.

## The count

- **How many are after her** is a number of the game (+0x148), and as long as it isn't 0 the sign for a Metroid nearby is red ([radar.md](radar.md)). A Metroid counts from when it follows her until it no longer does and is out of the picture; a frozen one goes on counting (0x36A338).
- **That number is set back** whenever a level is loaded (0x1438B8), so none is counted after she died.
- **Its death** (0x369788) takes one from the Metroids still to kill, adds one to those killed, and calls the script's `OnMetroidDead`, and the Metroid finder's mark goes from the map if it was on this one (0x204CD4; [minimap.md](minimap.md)). With the tenth the script shows the valve before the Queen broken, and switches off its collider. The same is done as the level is loaded with all ten dead.

## After the tenth

It is all the level's script's, and tried:

- **A roar**, `queen_eventroar`, 3.5 seconds later, with the picture shaking. While her input is ignored it waits.
- **Creatures on the way back:** six groups begin, from the first Metroid's room on, and the sub-areas of the rooms take their other setup, `PostMetroids_001`. Both last after a save.
