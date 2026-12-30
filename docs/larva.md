# The Metroids of Area 10

The ten small Metroids before the Queen, `Larva_001` to `Larva_010` in `s100_area10` ([area10.md](area10.md)). Players call them larvae, and so does the code. `src/game/world/larva_ai.h` has the AI and the life part, `src/game/behavior/larva_behaviors.h` the nodes of the tree. How it flies is in [ai.md](ai.md), "Steering".

`larvae` compares it with the original by drawn requests. `larvae_in_play` is the game itself, from the scene to the broken valve, at three different moments.

**Left out:** that one takes hold of Samus within 100 and drains her, that the others circle over her meanwhile, and her panic. Until that is there it hovers over her head and does no harm.

## The scene

`intrometroidboss` plays as Samus comes through `TG_Intro_Larva` ([cutscenes.md](cutscenes.md)). As it begins the level's script makes the count of Metroids still to kill ten more. The first Metroid is there as it ends.

## It flies after her

Its tree has two questions before that (`CCanMetroidAttackCondition`, 0x296680): Samus is within the shape of its spawn point, and she is nearer than 100, or it was on the screen for long enough and no wall is between them.

Then `CFollowTargetAction` (0x285B9C) follows her until something ends it:

- **Where to:** to a joint of her model, a little above it, or above her place when her model has none of that name. When that lies in rock, to her place.
- **The way** goes around walls ([ways.md](ways.md)). It is looked for anew when she comes into another polygon of the level, when the Metroid is in the same one as she, and at the end of a way.
- **It gets faster.** Once it has followed her for longer than its settings say (`fTimeToImproveWhenInFrustum`), each second adds 0.06 to how fast it is, times its settings' speed, and 0.58 to how fast it turns. Time out of the picture for longer than 1.5 seconds doesn't count. As it loses her it begins from the start.
- **It turns with "runinit"**, and flies straight on with "run".

## What harms it

Nothing but the Ice Beam does anything to one that isn't frozen (0x36A4BC). A **Super Missile** at least pushes it aside, for less long when it was pushed less than 2.2 seconds before (0x36A60C). A shot of the **Plasma Beam** goes through it.

**Frozen** it can be harmed by missiles, Super Missiles and the Beam Burst, and by nothing else. Each has a factor of its own (`CTunableCharClassMetroidAIComponent`). The hit also thaws it ([freezing.md](freezing.md)), so it has to be frozen anew for the next one: with plain missiles five times.

## The doors

The level's script tells each Metroid which doors belong to its room and which Metroids are in there (`AddDoorToLock`, `AddSpawnPointToUnlock`). The doors are shut as the first one of the room wakes, or is hit before (0x3A4164). As one dies the game looks whether any of them lives or is still to come; if none does, the doors open (0x3A39D4). While one room's doors are shut no other's can be.

They are forgotten as she dies (0x3A3984) and as she is put at a start point (0x1663E4), so in the level that is loaded then they are open. A script can open them too (`Game.BossCheckPointManagerForceUnlockDoors`, 0x3A38E8). [checkpoints.md](checkpoints.md), "Before a boss", has the object that keeps them.

## The count

- **How many are after her** is a number of the game (+0x148), and as long as it isn't 0 the sign for a Metroid nearby is red ([radar.md](radar.md)). A Metroid counts from when it follows her until it no longer does and is out of the picture; a frozen one goes on counting (0x36A338).
- **The original sets that number back** whenever a level is loaded (0x1438B8). Ours leaves that function out, so a Metroid that follows her as she dies goes on being counted.
- **Its death** (0x369788) takes one from the Metroids still to kill, adds one to those killed, and calls the script's `OnMetroidDead`. With the tenth the script shows the valve before the Queen broken, and switches off its collider. The same is done as the level is loaded with all ten dead.

## Not ported

- That it takes hold of her: see above.
- That the mark goes that an amiibo has put on the map (0x204CD4), as ours has none.
- **The noise and the creatures** that come with the tenth are the level's scripts' and were not looked at here.
