# Shots

What Samus's beams fire. `src/game/combat/shots.h`. The power beam's shots only so far; the other beams use the same records.

## A shot is no entity

The original keeps **fifty records** of 0x1BC bytes (0x10F86C, the object at `*0x76F31C`, made at set-up and never deleted), one for each shot of any beam in the air. `Shots` is that object, `Shot` a record.

- **Taken** (0x273E44): the first that doesn't fly. When all fifty fly, none is fired and nothing is said about it. Missiles and bombs aren't among them.
- **Its number** is that of the beam: 0 power, 1 ice, 2 wave, 3 plasma, 4 spazer (0x2B0A94, 0x24EBB0, 0x278BB0, 0x2C3E14, 0x2CEEA0). 0 and 1 are stopped by what is on the layer "GENERIC", the others fly through it (0x758518);
  all five meet the layers for creatures and things that can be hit (0x1480).
- **They all go at once** only where a cutscene begins (0x182740, 0x1A5664).
- **A level's end leaves them.** Nothing empties the records. While there is no level nothing takes their step, and in the next one the shooter is gone, so a shot is freed at its first step unless its place there is on the screen.

## In a frame

The step of all (0x273E94) comes in play (0x2513FC) **after the entities'** (0x26DBD4), not while the game is paused, but also while a cutscene plays, when the entities stand still. So a shot that Samus fires in her step flies in that same frame.

1. **Too far** (0x548944): more than 1400 from the shooter, or without one, it ends, unless the place 200 behind it is still on the screen (0x5DECBC): then all of its tail would vanish in sight.
2. **Her own speed** (0x548150). A shot takes along the speed that she moves with in its direction. It is given at the start (0x2B0A94), and measured anew in each step by how far she came, but only for a shot that flies exactly along an axis, and only what is more
   than before. So running after a shot never catches up with it, and stopping doesn't slow it.
3. **It flies** 2700 a second, and from its second step on her speed is added.
4. **What is in the way** (0x547980): a line from where it is, *twice* as long as the step. The eight nearest contacts are looked at, the nearest first (0x6BA710), until one stops it. So it ends up to a step before it would touch, at the place where it hits.
   - *The level's walls* (class 0x79BF74): it ends (0x54800C). A wall that faces along with the shot, by more than 0.9, doesn't count when the shooter can move. No such contact came up in the tests, as a line only touches what it goes into.
   - *A creature or a thing* (0x790778): it decides whether the shot ends (0x5482AC). Some count only in the first half of the line, so as far as the shot really gets (its class's +0x45).
   - *Blocks* (0x798340): a block may break; without one there it is as a wall.

## Out of the gun

0x594C6C, at the moment it is fired: the line of (4) goes from behind her muzzle to the muzzle, so that no shot begins beyond a wall she stands at. If something is there, the shot ends at once, though it was fired.

- From 90 behind, by the tunable numbers "Gun".
- While her action has one of the tags "Gun Check Back Hang Distance", "... Analog Distance" or "... Analog Fall Distance" it is 120 to 140. Then a wall between the muzzle and that place is looked for first, from the muzzle backward (0x20B438 on GENERIC and
  HITTABLE_PROP), and if there is one the line begins just before it: she may hang on that wall herself.

## What isn't ported

Each of these is one function of `Shot` that does nothing yet:

| function | what the original does there | where |
|---|---|---|
| `damage` | a creature or a thing is hurt, or lets the shot through; whom it hit already is kept (+0xA0). **In ours it stops the shot and nothing happens.** | 0x5471A0, 0x5476D4, 0x547368, 0x548ABC, the life part's +0x90 |
| `hit_blocks` | looks up the block at the place, breaks or shows it, and may fly on. **In ours blocks are walls**, but no blocks are made yet. | 0x5B4B04, 0x548528, 0x548410, 0x15D7AC |
| `show_hit` | the picture of the hit, one of thirty | 0x547920, 0x274374 |
| `tell_gun_of_wall` | the gun makes the sound of the wall | the gun's +0x74 |

And the pictures of the shots themselves: the rest of 0x273E94, with 0x595DD0 and 0x59613C.

## How it is checked

`shots`: ours and the original's functions over shots among drawn shapes, in every direction, of all five beams, with a shooter that walks, falls, or is no one; and by themselves: from inside a wall and through its corner, the fifty all in use, Samus running
with the shot and away from it, the distance's border to the last bit, the tail at the screen's edges, a level that ends while shots fly. All that a record keeps is compared after each step. `shots_in_levels`: through the walls of five of the cartridge's levels.
Stood in for in both: the action's tags, whose a collider is, and all that the table above names.
