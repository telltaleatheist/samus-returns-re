# The shared pool of small pictures

What a creature drops is no model but a few small flat pictures that change, move and fade. Their groups are in one object (`*0x76F2A4`, 0x94 bytes, 0x189320), made when it is first asked for. `src/game/graphics/picture_pool.h` has them.

Ported: the groups, their pictures and what these do in a step. Not yet: how strips and movements are looked for by their names and made (0x14D830, 0x1D85EC, 0x13662C, 0x5BC298), and what makes a group: the drops (0x1374B4, [drops.md](drops.md)), 0x356964 and 0x38F61C. So nothing is in the pool so far.

## A group (0x14CFB0)

A group is a number of pictures out of one texture, which is cut into columns and rows. It is one thing of the world's pass, like the pictures of a [shot](shots.md), and gets its place in the order of drawing by the groups made before it (`*0x705518`, a byte). It is made **off**: neither seen nor stepped by the pass until whoever made it puts it on.

**Each picture's color may be drawn by chance** as the group is made: one number for all three colors together, then one for each of red, green, blue and alpha, each added or taken away up to a limit; a limit of 0 or less draws nothing.
The drops draw four or five for each of their 360 pictures at the program's start and then give every picture a color of its own (0x3C8EEC), so nothing is seen of it. Nor do later random numbers depend on it: the game seeds them anew, with 0, when that is over (0x1098FC, [startup.md](startup.md)).

## A step

In play (0x2513FC) after the entities' and the [shots'](shots.md), so while a cutscene plays too, but not while the game is paused. Every group that is on (0x3A8108) steps its pictures (0x2DB6FC) and hands them to the pass. A picture that isn't shown, or whose carrier isn't, gets the size 0. For another:

1. **Its strip** (0x2DB3E4), frames one after the other on the texture, 30 a second times the strip's speed. It gives the size too, which two factors change if they are more than 0.001 off 1. At its end a strip begins again, or else whoever made the group is asked; if nobody says it stays, the next one begins, if there is one.
2. **Its fade** from one color to another. At the end the picture may be hidden; it is seen in this step still.
3. **Its movement** (0x4168B4): for each 30th of a second a shift, and perhaps a size, a turn and an alpha. It ends as a strip does, or goes by the strip's time. What it gives for size and alpha counts from the next step on.
4. **Its place** (0x5AA8C0): its own and the shift. If it hangs on a carrier, the two are scaled by that, and the carrier's place and shift come on top; the turns are added.

A strip or a movement that is given again under the same name goes on where it is.

## Left out

- The other way to fill the corners (the settings' +0x34, the item's +0x2AC). The drops don't use it.
- That the fog doesn't fall on pictures whose light is added (the material's +0xBD): the switch it needs (0x70AE53) is off, and nothing found sets it.
- The carrier's own step (0x3824D4). No drop has one.

## Tests

`picture_pool`: drawn groups, strips, movements, carriers and fades against the original's, request by request and step by step, all bit by bit. Not covered: a strip or a movement whose list is too short, and times that never end, with which the original hangs.
