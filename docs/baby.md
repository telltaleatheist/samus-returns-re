# The Baby Metroid

It hatches after the Queen's fight in Area 10 ([area10.md](area10.md)) and follows Samus from then on. `src/game/world/baby_creation.h` makes it, `baby_ai.h` says where it means to be, `baby_movement.h` how deep in the picture it flies, and `src/game/behavior/baby_behaviors.h` has the nodes of its tree.

**Ported:** its scene, that it is made and comes along, that it follows her, that it eats walls of crystal, what it does while she uses something and in Ridley's fight, and that it drains him ([ridley.md](ridley.md), "The Baby drains him"). After `ridley3` it should be beside Samus, which comes with that scene.

`babies` compares it with the original by drawn requests. `baby_in_play` is the game itself, from the scene to the next level, at three different random starts, and `baby_eats_in_play` is the same with walls of crystal in both levels. `baby_waits_in_play` has a save station, a recharge, a Teleport Station, an elevator and the path behind the ship, at three random starts too. `surface_first_crystal` opens a wall by a gamepad's buttons alone. The whole way back is told in [area10.md](area10.md), "On foot, from the Queen's room to the ship".

## How it comes

**It belongs to Samus, not to a level.** A part of her actor, `BABYHATCHLINGCREATION`, makes it with her in every level (0x42F154), out of sight. It is turned on if she has the item `ITEM_BABY_HATCHLING`. So it is there after Continue and in the next level without anything of its own in a save.

**The scene** `metroidhatchlingintro` plays as Samus comes far enough to the left of the Queen's room, and only once. In its last step `SpawnBaby` gives her the item and turns the Baby on where the scene leaves it. Everywhere else it begins at its goal beside her (0x14DF74).

## Where it means to be

Its AI's step (0x3CE668) looks for a place beside her and takes the first one that lies in a polygon of the level ([ways.md](ways.md)).

- **As she stands or walks** (0x18B0F0, 0x1ACC74): behind her at the height of her head, then at her middle, then at her feet; the same three before her; then over her; then where she is. As it plays on her other side the first six change places. While she climbs, the side stays the one that it was.
- **With the ball** (0x18B4F4, 0x1ACEB4): behind and over it, behind it, over it, where it is. On a wall or a ceiling, over it is away from that.
- **How far** beside and over her: in its settings.

**The place goes on, and doesn't jump** (0x18AEE4), by 800 a second and never more than 250 behind her. It passes over rock at once.

**How deep** in the picture it flies is a number of its own, which goes to a new one little by little (0x3A384C). An action of it can have its own depth instead, by a tag.

## How it follows

`CBabyHatchlingFollowAction` (0x295E80, 0x2946D8) looks for a way around walls and steers along it as the Metroids do ([ai.md](ai.md), "Steering"). It looks anew when its goal comes into another polygon, when both are in the same one, at a way's end, and once a block has come back on it.

- **How fast** (0x294C78): the more the farther it is from its goal, up to its settings' distance. It changes its speed more slowly within 200 of her, and still more slowly while its goal comes to it.
- **It keeps to the line** through narrow places.
- **It runs** while she is in the air.

**While she stands it plays** (0x2953F0). Each time that its action tells it so, it may draw: something of its own, or a turn to her other side. After a special one comes a turn, if it knows only one special one. It does neither while she aims freely, moves fast, or stands at something that she can use. It hardly ever plays the same one twice in a row: five draws try for another.

## It jumps

When Phase Drift ends, the Baby is far behind: it was slowed and she wasn't. Then it jumps to the last place on its way to her that is wholly out of the picture (0x3CD8F8), and hurries for a second. It doesn't jump when the picture has all of it, nor when the way has no such place.

**The picture** is the original's here, 400 by 240 points. So in the wide view ([wide-view.md](wide-view.md)) the Baby may appear within the strips at the sides.

## It eats walls of crystal

Those are blocks that only the Baby breaks ([blocks.md](blocks.md)).

**It looks for one at each step** (0x3CDD7C), and takes the block that it has the shortest way to. The block must be wholly in the picture, and so must the whole way there with the Baby's own size around it. The picture is the original's 400 by 240 here too. It looks for none while Samus uses something, stands at something that she can use, or is held.

**It sets out only while she hardly moves** (0x297CEC): slower than 10 a second. Her tree's file can also ask that it has had a block for some time.

1. **It keeps to that block** (0x298238): it looks for no other until it is there, and its place beside her doesn't change how deep it flies.
2. **It flies there** by the way that was found (0x29BFCC, 0x29BB54), slower toward the end, and keeps to the line in narrow places.
3. **It eats it** (0x29AD9C): the block breaks at once, and it looks for the next one in the same moment. Four blocks take it some two seconds.

**Nothing remembers it.** The blocks stay broken while the level is there. After a death, after Continue, and when she comes back from another level, the walls are whole again: a save keeps only what Super Missiles and Power Bombs broke ([blocks.md](blocks.md), "Saves").

## While she uses something

`CBabyHatchlingOnUseAction` (0x2937A4, 0x2930E8) runs for as long as she uses a station, a recharge, an elevator or a Teleport Station.

- **Where:** its goal is beside her hand then, and in a moving elevator at a joint of the elevator itself (0x18B0F0). It flies straight there, faster in the elevator.
- **What it plays:** an action for this, once. At a Teleport Station it is another as she goes and another as she comes.
- **It goes on while she is held.** As something holds Samus, all other creatures' AIs are off ([smart-objects.md](smart-objects.md)). The Baby's stays on (0x2BF120), so it rides along in the elevator.
- **"She uses something"** is one of ten actions of hers that plays, also at its last moment (0x168B84). So it doesn't look away between two of them (tried).

## Beside the original

In the emulator (2026-12-30), from a save that ours wrote after its scene:

- **As she runs** it lags 462 behind her place in the original and 461 in ours.
- **At the first wall of crystal** it sets out at the same place, begins to eat at the same place and depth, and is done with four blocks within 0.2 seconds of the original's time. Which of two blocks equally near it takes next goes by where it came from, in both.
- **In the elevator** its place, its goal and its depth were the same to 0.001 in most steps until the next level begins.

What it plays while she stands is chance and wasn't compared.

## In Ridley's fight

In the first part the level's script ties the Baby to Ridley's hand, by its model. As the scene before the second part ends, the script (`OnBeforeEndRidleyStage2`) gives it the action `ridleystage2`. The action's track has the tree run `CBabyHatchlingSamusShipAction` (0x2986D4, 0x298554).

- **It is behind the ship, far back in the picture,** on the level's path `BabyHatchlingSamusShipPath`.
- **It goes along as she does:** where she is in Ridley's room, without 1400 at either end, is where it is on its path (0x5A5C84). It gets there little by little.
- **It plays one of three actions** the whole time, never the same one twice in a row.
- **Ridley's room** is asked of the last boss that came out, so of his AI (0x1208B0, 0x34A990; `ridleys_room` in `src/game/world/ridley_room.h`, [ridley.md](ridley.md)). The Baby's own tests give one of their own, as wide as the surface around the ship.
