# Blocks that break

What closes a way until it is shot, bombed or stood on. A level's `.bmsbk` says where each block is, what breaks it and what hides it. In ours: `blocks` (the file, the groups, the switches), `block_walls` (the walls around a group), and in
`level_loading_steps` what they need of the level.

## The file

Eight bytes of head, which nothing looks at, then two lists (0x14B6DC). A text ends with a 0.

- **The groups:** room for how many blocks, how many sets, and a byte: 1 for one group, 0 for a group for each block. A set is the name of its kind, a count, and its blocks:

| | |
|---|---|
| 3 floats | the place. Only the group's first block gives the depth |
| a number | 1 sets +0x39 |
| a number | nothing looks at it |
| a float | the seconds after which it comes back, 0 for never |
| text | the scenery that covers it |
| text | scenery that covers several blocks |

- **The names:** a name, a count, and that many numbers of groups. A sub-area's setup names one of these. Of several with one name the last counts (0x188A44).

**The kinds** (0x179F3C): `power_beam`, `bomb`, `missile`, `super_missile`, `power_bomb`, `screw_attack`, `weight` and `baby`; any other name is the kind `undefined`.

The cartridge's 17 files have 735 groups with 1,908 blocks. 538 break under weight, 331 by the power beam, 330 by the baby, 324 by bombs, 309 by the screw attack, 40 by missiles, 25 by power bombs and 11 by super missiles.
1,574 have a cover of their own and 181 a shared one. 1,502 come back. Two groups have blocks of more than one kind. The largest has 32 cells, and none has more than two walls.

## A group

Blocks stand in cells of 100 by 100. The nearest line between cells is found for each place (0x163F50, 0x164170), the group's lower left cell is its origin, and a grid says which block is in which cell.

**A block** is covered, standing or broken (+0x38). It starts covered if it has a cover of its own, else standing.

### The walls

A group is one shape among the level's (layers 0x40A: Samus, creatures and shots meet it), and that shape has a line around each part that hangs together and one around each hole in a part (0x1BBE5C). They are found again whenever a block breaks or comes back.
Cells that only touch at a corner don't hang together. A hole's line goes the other way round, and its number (+0x18) is the group's depth where a part's is 0: that looks like a slip, but every group of the cartridge is at depth 0.

A covered block is a wall like one that stands.

## Turning a group

0x188D74 is asked with a sub-area's name, and again until it says it is done: the first call lists the groups, and each one after that turns 31 of them, from the last. As with [scenery](scenery.md), any other name goes on with the one under way.
For a crossing 0x166038 leaves out what the other sub-area has too.

- **On** (0x186844, 0x1A63CC): the group's shape goes into the level's space. A covered block turns its cover on, a standing one shows its model. A shared cover is turned as it is remembered.
- **Off** (0x1A62A8): the models and covers go, and the block keeps the time.
- **Broken blocks while a group is off** go on counting: on again, a block whose time is over stands, and one whose time isn't has less left. Not those of super missiles, power bombs and the baby: they stay broken.

**A block changes** (0x15D7AC): the cover of one that is broken or uncovered goes at once, not in portions, and so does the shared cover, which stays away from then on. For each of them that is remembered with one of 32 bits.

**What is seen of a block** is a copy of the model for its kind, `maps/blocks/breakable_block_<kind>/`, in the large pool (docs/scene.md). As it comes back it grows out of its middle (0x1EB854); placing the copy again (0x1E9680) also makes its bounds as large as it is.

**Blocks that no sub-area has** (0x161094) get a group of their own, `bg_SubArea__NO_SUBAREA_RUNTIME`. For the actors there is such a group too, and that is turned on; for the blocks nothing was found that does. On the cartridge no level has such a block.

## In ours

- The models are made with the level, where the original makes them once at its start (0x1215BC). Which of two see-through models is drawn first can go by which was made first.
- A group's box and the four lines around it (+0x48 to +0x9C) aren't kept: nothing ported asks for them.

## Not ported yet

- **What breaks a block.** Shots, bombs, Samus's weight and the others ask for it through 0x15D7AC; a shot ends at a block but doesn't change it (0x548410), and nothing else calls it either.
- **The countdown** by which a broken block comes back and a weight's block gives way (0x144F88). The game's step 0x10C688 calls it through 0x1218EC and 0x135480 for each group that is on, if there is a player whose life part isn't in state 2.
- **What is in the way** of a block that comes back (0x1D8160): ours takes it that nothing is. It asks for shapes of layer 0x2000 in the block's place, and for Samus.
- **Effects and sounds** of a change (0x180FC4).
- **Saves** (0x14C6A8, written by 0x1AB1F8): they keep a bit for each block of super missiles and power bombs, which are there broken when it is clear, and one for each shared cover. Until then every block is there and all covers are on.
- **The lower screen's map** of blocks (0x1BCE0C).
- **What the Scan Pulse shows** when a group is turned on (0x1AACA0): it comes with that ability.

**Tests:** `blocks` (made-up files read, gathered, turned, crossed and changed through 0x14B6DC, 0x14C6A8, 0x161094, 0x188D74, 0x166038 and 0x15D7AC, with everything the groups, walls and models hold compared after each step), `blocks_real` (the player's 17 files, each group turned on and off),
`scenery` (the covers' switch), `level_in_play` and `samus_in_play` (the first level: two blocks close the passage to the right of the ship).
