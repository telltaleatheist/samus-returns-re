# The Baby Metroid

It hatches after the Queen's fight in Area 10 ([area10.md](area10.md)) and follows Samus from then on. `src/game/world/baby_creation.h` makes it, `baby_ai.h` says where it means to be, `baby_movement.h` how deep in the picture it flies, and `src/game/behavior/baby_behaviors.h` has the nodes of its tree.

**Ported:** its scene, that it is made and comes along, and that it follows her. **Not ported:** the walls of crystal that it eats, and what it does as she uses something and at her ship. There it only waits, and the log says so once.

`babies` compares it with the original by drawn requests. `baby_in_play` is the game itself, from the scene to the next level, at three different random starts.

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

`CBabyHatchlingFollowAction` (0x295E80, 0x2946D8) looks for a way around walls and steers along it as the Metroids do ([ai.md](ai.md), "Steering"). It looks anew when its goal comes into another polygon, when both are in the same one, and at a way's end.

- **How fast** (0x294C78): the more the farther it is from its goal, up to its settings' distance. It changes its speed more slowly within 200 of her, and still more slowly while its goal comes to it.
- **It keeps to the line** through narrow places.
- **It runs** while she is in the air.

**While she stands it plays** (0x2953F0). Each time that its action tells it so, it may draw: something of its own, or a turn to her other side. After a special one comes a turn, if it knows only one special one. It does neither while she aims freely, moves fast, or stands at something that she can use. It hardly ever plays the same one twice in a row: five draws try for another.

## It jumps

When Phase Drift ends, the Baby is far behind: it was slowed and she wasn't. Then it jumps to the last place on its way to her that is wholly out of the picture (0x3CD8F8), and hurries for a second. It doesn't jump when the picture has all of it, nor when the way has no such place.
