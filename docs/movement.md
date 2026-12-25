# How Samus moves: the map

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000; sizes are in bytes, KB are 1,024. Names are ours unless quoted. Of this only
story 1 below is ported. It was read as decompiled C, once; what wasn't read says so.

## In short

- **Two components move her, not one.** `CSamusMovement` (table 0x6CDC74, 3,044 bytes) is Samus on her feet and in the air. `CMorphBallMovement` (0x6D2208, 1,260 bytes) is the ball, in an entity of its
  own. The big function 0x3395C4 (6,216) belongs to the ball: its only caller is the ball's step (0x33CCE4). Samus needs none of it.
- **What stops her at a wall and holds her on the floor is one function**, 0x5432A8 (3,432), "the mover" below. Enemies (0x2B80C4), the ball (0x33D7C4) and two more functions (0x2BD584, 0x2BFAFC) use it too.
- **The mover needs a third kind of test:** how far a shape gets along a way before it touches something (0x5DE638), beside the line and the shape at rest
  ([collision.md](collision.md)), with sums of its own for each pair: 22.3 KB with every pair. The 9.0 KB for boxes are ported.
- **What she is doing is her animation's action.** There is no list of states: the code asks the action for a tag ("Hang", "Spin Jump", "Crouch", "Ignore Jump", 0x1ED38C) and starts another by name
  (0x1E1FF8: "relax", "run", "jumpinit", "spinjumpinit", "fall").
- **On the ground the animation carries her** (0x344EFC); in the air a speed does.

## The classes

| class | table | what it adds |
|---|---|---|
| `CMovementComponent` | 0x6D238C, made by 0x346940 (752) | the speed, the way asked for, the step's frame |
| `CCharacterMovement` | 0x6D15E0, 0x32BEC8 (192) | colliders, standing on the ground and leaving it, the end of a fall |
| `CPlayerMovement` | 0x6CEA6C, 0x2DEF1C (216) | what Samus and the ball share |
| `CSamusMovement` | 0x6CDC74, 0x2CCC88 (1,216) | everything below |
| `CMorphBallMovement` | 0x6D2208, 0x343508 | the ball and the Spider Ball |

The functions in Samus's table that aren't ported are 115, with 22 KB. Her step with everything it calls directly is 162 KB, but only 28 KB of that is movement; the rest is animation, sound, effects and
the sweep. The ball needs 40 KB more.

### What an object holds

| offset | what | from |
|---|---|---|
| +0x30, +0x60 | the way asked for, and how much of it | 0x2C7A18 |
| +0x48 | the way she looks | 0x2C7A18 |
| +0x81, +0x82 | in the air, and whether she was in the last step | 0x344458 |
| +0x90, +0x9C | how fast she really went in the last step, and its length | 0x2CA688 |
| +0x128, +0x150 | speed, and what is added to it each second | 0x345E24, 0x32A6BC |
| +0x148, +0x14C | how long she has been in the air, or on the ground | 0x344458 |
| +0x1B0 | stands on something | 0x32B4A0 |
| +0x1B8 | the mover | 0x2C718C |
| +0x1BC, +0x1C0 | her usual collider, and the one the action asks for | 0x32BC60, 0x1EB9FC |
| +0x1C4, +0x1C6, +0x1C8 | layers: what stops her, normally, in one other case (0x34421C, not read), and for climbing into a gap | 0x2C718C, 0x2C7B54 |
| +0x244 to +0x290 | the registered numbers: speeds of a jump, time after a ledge in which one still can jump, and so on | 0x2C7580 |
| +0x2B4 | the buttons' messages of this step | 0x2C50B8 |
| +0x350 | one more contact that is kept | 0x2C6478, 0x2C7B54 |
| +0x754 | an object that can take over for a time, asked before a jump and after a step (?) | 0x2C6478, 0x2CB7B0 |

## A step

`+0x54` of the table (0x32BC60, 604) does the frame around it, for every character:

1. The contact kept in +0x178 is let go. The action's tag 0x74D920 may name a collider; it is looked up in the entity's colliders and becomes the one in use. So Samus is a narrow box when she stands, a
   wider one when she runs, a lower one when she crouches and a circle in a spin jump.
2. 0x345E24 (216): Samus's slow motion factor, then **the step** (+0xC4), then `speed += added * dt` and what is added goes back to nothing.

The step is 0x2C6478 (1,860). In its order:

| | what | size |
|---|---|---|
| 0x2DCF14, 0x32A0AC, 0x344458 | the last step's values, drag, the times in the air and on the ground | 552 |
| 0x2C50B8 | the buttons and the stick, below | 1,448 |
| 0x2C5A64, 0x2CA810 | times: of a spin jump, a rise, a fall; the greatest height | 1,140 |
| 0x2C8418 | in the air: sideways speed from the stick | 544 |
| 0x2C4AD4 | not read. It is also called from the test for a gap to climb into (0x2C7B54) | 936 |
| 0x2C89AC | on the ground: "relax" or "run" when an action lets her choose (tag "Force Default Action") | 1,180 |
| 0x2C5E70 | looks for a wall to jump off | 1,544 |
| 0x2C8230 | a spin jump ends when she takes aim | 252 |
| 0x2C984C | crouching, and into the ball | 1,396 |
| 0x2C9DC0, 0x2DE6F4 | something under her feet that she slips off: she goes into the air sideways | 1,684 |
| 0x2C4F0C, 0x5A9F44 | gravity, or what the action's "Tweak Gravity" says. While she rises with the button let go it is multiplied by +0x264, so a short press is a low jump. On the ground only its part along the floor counts | 580 |
| 0x344EFC, 0x345384, 0x345634 | how far the animation's own motion carries and turns her | 1,984 |
| 0x2C6E24, 0x5AA040 | friction in the air, without the stick | 668 |
| 0x32A6BC | where she would be: `speed*dt + added*dt*dt/2` and the animation's part, turned and scaled | 760 |
| +0x108, 0x2C718C | **the mover** corrects it, and the speed | 944 |
| +0x98, 0x329E08 | the height of the ground under her, by 0x1F2B28 (ported, `find_ground`), if nothing holds her | 288 |
| 0x32A9B4 | the entity is put there | 104 |
| 0x2CA688, +0x110 | the speed she really had; the end of a fall | 428 |

**The buttons** (0x2C50B8). It goes through the step's messages: input 0x20 is the jump, 0x1000 and 0x2000 are the stick's two axes, 2 is another one that also counts for a spin jump (?). It turns them into a way
(+0xC8 of the table, 0x2C7A18). For the jump it first looks whether she stands before a gap that she can climb into as a ball (0x2C7B54), then whether the action forbids jumping, then calls
+0x128, the jump. Who puts the messages there wasn't looked for.

**The jump** (0x2CB7B0, 2,912): from the ground "jumpinit", or "spinjumpinit" when she is asked to go sideways; its speed upward is one number, or a greater one with the High Jump Boots. In the air it is the
Space Jump, the jump off a wall, or a spin that starts late. She can still jump a little while after leaving a ledge (+0x25C against +0x148).

**Landing.** The mover tells of what it touched. +0x104 (0x2CA39C, 0x2DEB20, 0x32B4A0) is called when +0x1B0 changes: it ends "in the air", picks the action for landing (0x2CA3FC) and calls +0x144 (0x2CC62C), which
clears the times and makes the sound and the dust. The place that sets +0x1B0 when the mover finds ground is one of the mover's callbacks; it wasn't read.

## The mover (0x5432A8)

It is given a shape, the spaces to move in, layers, the direction of the ground, how steep a floor may be (-0.3 for Samus), the place, the way, and the speeds. It goes up to that many rounds (2 for Samus):

1. 0x5440AC (2,436): sweeps the shape along the way through each space (0x5DE638), a little further than it is to go, and collects what it meets, at most 32 contacts, sorted by how far along they are.
2. It goes up to the nearest. Of those, the one flat enough is kept as the ground.
3. 0x5430EC (444): the part of the speed that goes into what was met is taken away, unless a callback says otherwise. What is left of the way is the next round's: so she slides along a wall or a slope.

It gives back the place, the speed and the contacts. 0x32B924 (828) then looks for two contacts against each other: something that crushes her (?).

| part | functions | KB |
|---|---|---|
| the mover itself | 0x5432A8, 0x5440AC, 0x5430EC, 0x544010, 0x544E8C, 0x544A30 | 7.4 |
| its sorting and copying, a library's | 0x6C0D2C to 0x6C4224, 0x541F44, 0x6B7B08 | 4.4 |
| the sweep through a space, and the choice by pair | 0x5DE638, 0x5DE3EC, 0x5DCFEC | 3.8 |
| a box against polygons, a box, a line | 0x5DCDD0, 0x5DC124, 0x5DC688 and what they call | 5.2 |
| a circle against the same and a circle | 0x5DCCD0, 0x5DC3B8, 0x5DC7E4, 0x5DC8FC and what is left | 7.1 |
| capsules and turned boxes | 0x5DCA40, 0x5DCB88, 0x5DCEE8, 0x5DC4FC, 0x5DC250 and what is left | 6.2 |

There is no function for a capsule against a capsule or a line, polygons against polygons or two lines, nor for a turned box against a box, capsule, turned box or polygons.

## What it asks of others

| what | where | ours |
|---|---|---|
| buttons and the stick | the messages at +0x2B4 | `src/game/input` has the queue; the listener on her side isn't there |
| the action: tags, their values, start one by name | 0x1ED38C (247 callers), 0x1ED304, 0x5B33F8, 0x1D988C, 0x1BECA4, 0x1E1FF8, 0x353AF8 | the actions are read from the file (`actor_actions.h`); what plays them (entity +0x15C) isn't ported. 0x1E1FF8 with all it calls: 7.7 KB |
| the animation's motion of the whole body | 0x163DE0, 0x5B3938, 0x5B4078 | not ported |
| her colliders by name | entity +0x1A0: 0x19DEA4, 0x203FCC | colliders and their files are ported; this component isn't |
| the space | scenario +0x4D8 | ported, with the sweep for boxes |
| tunables | `CTunablePlayerMovement` (0x799E98): the slow motion's factors. Her speeds are fields of the component, not tunables | ported |
| what she has: Morph Ball, High Jump Boots, Space Jump, Screw Attack | entity +0x18C: 0x186F58, 0x1C895C | not ported |
| her weapon and aim | entity +0x1A4, +0x1A8 | not ported |
| her place | 0x1D9E7C, 0x1D7200, entity +0x64 | see [entities.md](entities.md) |

**A contact outlives the frame here:** she keeps what she stands on, by a handle to its collider. Ours has a plain pointer there, so `Touch` needs a handle before story 3.

## Cut into stories

KB are of the functions named, from `docs/port-inventory.tsv`.

| | what the player gets | functions | KB | points | needs |
|---|---|---|---|---|---|
| 1 | a box moved along a way stops at what it meets | 0x5DE638, 0x5DE3EC, 0x5DCFEC, a box's pairs | 9.0 | written | |
| 2 | the mover: it stops at walls, stays on floors, slides along slopes; a contact's handle | the mover itself, without the library's sorting | 7.4 | 8 | 1 |
| 3 | a character has a speed, is on the ground or in the air, and has the collider its action asks for | the three base classes: 0x346940, 0x32BEC8, 0x2DEF1C, 0x345E24, 0x32BC60, 0x344458, 0x32A0AC, 0x32A6BC, 0x32A204, 0x32B4A0 and small ones; 0x203FCC, 0x19DEA4 | about 6 | 8 | 2 |
| 4 | **Samus falls and stands on the floor** | 0x2CCC88, 0x2C6478 with the rest left out, 0x2C718C, 0x2C4F0C, 0x5A9F44, 0x329E08, 0x2CA39C | 4.9 | 8 | 3 |
| 5 | an action is started by name, and its tags can be asked for | 0x1E1FF8 and what it calls, 0x1ED38C, 0x5B33F8, 0x1D988C | 7.9 | 8 | the animation trees |
| 6 | **she walks and runs:** the stick, "relax" and "run", the animation carries her | 0x2C50B8 without the jump, 0x2C7A18, 0x2C89AC, 0x2C571C, 0x32A308, 0x344EFC, 0x345384, 0x345634, 0x345A24, 0x345B2C | 6.6 | 8 | 4, 5 |
| 7 | a circle moved along a way stops at what it meets | a circle's pairs | 7.1 | 5 | 1 |
| 8 | **she jumps:** standing, spinning, and lands | 0x2CB7B0, 0x2C8418, 0x2C6E24, 0x5AA040, 0x2C5A64, 0x2CA810, 0x2CA3FC, 0x2CC62C without sound and dust | 7.2 | 8 | 6, 7 |
| 9 | she jumps off walls and slips off what doesn't hold | 0x2C5E70, 0x2C9DC0, 0x2DE6F4 | 3.2 | 5 | 8 |
| 10 | she crouches, and climbs into gaps | 0x2C984C, 0x2C7B54, 0x2C4338, 0x5AA1E0, 0x5AFB00, 0x5AF6BC | 6.5 | 8 | 8 |

**Boxes and circles share less than it looks.** The sweep, the choice and the way through polygons' edges (0x5DD844 and 0x542138 are 0x5DDB68 and 0x5424AC with another sum) are there for story 7 to use: 1.3 of
its 7.1 KB. The sums aren't shared: a circle against a box goes against each side and then each corner
(0x53930C), and by what the others call they too use the lines' tests that are ported and nothing of a box's (0x539A48, 0x53AC20, 0x53A7C8, not read closely). So 7 is as cheap
later as it would have been with 1.

5 can be worked on beside 1 to 4, and 7 beside 2. Standing alone (4) can do without actions: with none, the tests for a tag say no. After these: hanging and the grapple, water, being hit, the ball
(40 KB, a map of its own), and the enemies' use of the base classes.
