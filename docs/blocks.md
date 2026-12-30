# Blocks that break

What closes a way until it is shot, bombed or stood on. A level's `.bmsbk` says where each block is, what breaks it and what hides it. In ours: `blocks` (the file, the groups, the switches, breaking and coming back), `block_walls` (the walls around a group), and in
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

- **The names:** a name, a count, and that many numbers of groups, counted from the file's first: those that hide items ([items.md](items.md)) are made before. A sub-area's setup names one of these. Of several with one name the last counts (0x188A44).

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

## Breaking and coming back

**A weapon hits a block.** The place where the shot touched the group's shape says which block it was (0x5B4B04, 0x5B4980): the cell there, on the line between two cells the one that the shot went into, and the nearest for a place outside the grid.
Then, for the beams (0x547980; the other weapons have the same in 0x2E3234):

- One that is broken already does nothing.
- One of a kind that the weapon breaks is broken. For the beams these are `power_beam` and `undefined`. A cover of its own doesn't matter: the first hit breaks it.
- Any other is uncovered, if the rule of the scripts' `SetRevealTilesMode` lets this weapon: "AnyWeapon", "AnyWeaponButBeams", which it is from the start, or for any other text none. The beams are the weapons with one of the bits 0x406003. The shot then ends at it as at a wall.
- A shot that goes through blocks remembers those that held it (0x548410, 0x548528), and does nothing to them a second time.
- `SetBreakableTileWeaponHitLocked` switches all of it off: shots end at blocks and do nothing.

Both rules outlast a level: nothing sets them back.

**The countdown** (0x1218EC, 0x135480, 0x144F88) is stepped by the game right after its own time, before the level's, for each block of the groups that are on, while there is a player who lives. It goes by the speed of time that the Phase Drift changes.

- A broken block with seconds to come back counts them down. When they are over and nothing is in the way, it stands, and the walls are found again. Else it asks again after 0.3 seconds, a weight's block in the next step.
- One that has just come back grows for half a second. While time is slowed down it does so at 0.4 of its speed, however slow time is.
- **A weight's block** breaks at once when someone heavy stands on it (0x2B3654). While time is slow it waits: 0.1 seconds of the slow time, or until time is as fast as ever.

### Under Samus

**A weight's block doesn't hold her.** Its top counts as one that gives way (0x5AB214): what is touched there looks up, and the way to it isn't up. While time is slow (below 1) nothing gives way, and the block is a floor like any other. Else:

- As she lands on it her speed isn't taken (0x2C9384), and it isn't the ground under her (0x2CAD70), so she never stands on it.
- She can't jump off one that held her while time was slow (0x2C50B8).
- **At the end of a move** (0x2CA924, 0x2CA028) all that she touched in it is gone through, and each weight's block among it is told that someone heavy stands on it (0x2B3654). Touched from above counts; at another side that doesn't look down only what is no higher than her place.
  Had she no speed and didn't move to the side, only the block below her middle counts.
- Unless time is slow or she hangs, she then falls: at 300 a second or faster, too late for a jump, and for 0.6 seconds she looks for a gap to fall into.
- **Over a gap** (0x2C9DC0, 0x2DE6F4) the same goes for a block that held her until now, if the other side of the gap is 60 to 140 units away.

**The Screw Attack.** While it is on, Samus breaks the blocks of the kinds `screw_attack`, `power_beam` and `undefined` by touching them (0x5B3048, which her gun part answers). A full charge in a spin breaks none. Her movement asks at four places:

- **At the end of a move** (0x2CA028) each block of such a kind that she touched in it breaks (0x34CEB4), covered or not, and comes back as after a shot. The scripts' rules for weapons aren't asked.
- **On the way** such a block doesn't take her speed (0x5B3070, from 0x2C9384), so she goes on through the gap.
- **As ground** (0x2CAD70) it breaks before she can land on it.
- **As an edge** it breaks and doesn't hold her (0x36EAE8), and as a low edge she doesn't step up on it (0x2C8EF4).

**What is in the way** (0x1D8160): any shape on the layer "BREAKABLE_TILE_BLOCKER" that touches the block's cell; and Samus while she hangs on an edge within 110 to the side of the block's middle, on the side toward the block, and up to 100 below it, 200 while she climbs.

**What is seen of a block** is a copy of the model for its kind, `maps/blocks/breakable_block_<kind>/`, in the large pool (docs/scene.md). As it comes back it grows out of its middle (0x1EB854); placing the copy again (0x1E9680) also makes its bounds as large as it is.

**The Scan Pulse** is told of each group that is turned (0x1AACA0): [abilities.md](abilities.md), "The Scan Pulse".

**Blocks that no sub-area has** (0x161094) get a group of their own, `bg_SubArea__NO_SUBAREA_RUNTIME`. For the actors there is such a group too, and that is turned on; for the blocks nothing was found that does. On the cartridge no level has such a block.

**Creatures' ways:** a block can fill a polygon of the air that creatures go through ([ways.md](ways.md)), and opens it while it is broken (+0x48, 0x1E51BC).

## Saves

A level's section of the blackboard has two numbers, and each bit that is clear says what is gone: in `PB_AND_SM_0` the blocks of super missiles and power bombs, in the file's order, in `VIGNETTE_0` the shared covers. All
other blocks are whole again whenever the level is loaded. Both have room for 32; the code has names for three numbers more of each, which that room never needs.

- **Written** (0x1AB1F8) with every checkpoint, and as an elevator takes her along, before the next level comes (0x270EA8). A Teleport Station does the same (0x3FB6F8).
- **Read** (0x14C6A8) right after the level's blocks. Every shared cover that isn't gone is put on.

## In ours

- The models are made with the level, where the original makes them once at its start (0x1215BC). Which of two see-through models is drawn first can go by which was made first.
- A group's box and the four lines around it (+0x48 to +0x9C) aren't kept: nothing ported asks for them.

## Not ported yet

- **All that breaks or uncovers a block but the beams, the missiles, the Morph Ball's bombs, the Screw Attack and the Baby** ([shots.md](shots.md), "The ball's bombs"). `Blocks::hit` is there for the first two, `BlockGroup::within` for the bombs, and the Baby breaks a block outright ([baby.md](baby.md)). Not ported are a boss (0x416AF4), creatures with blocks of their own (0x3AD58C, 0x3ACE04), and 0x2B36B4 and 0x14BB90, which set blocks back.
- **The ball's weight.** The ball asks for `Blocks::stand_on` in 0x337A2C, which comes with the ball.
- **The player's life:** the original stops the countdown while her life part's +0x51 is 2.
- What the lower screen's map is told of it is ported: [minimap.md](minimap.md), "Hidden ways". The effects are ported: [effects.md](effects.md), "Fired once".
- **What 0x1BCE0C is told** of each block that stands again: an object of its own at the game object's +0x1464, not the lower screen's map.

**Tests:** `take_blocks_back_0014C6A8` and `keep_blocks_001AB1F8` (what is saved), `samus_dies` and `elevator_in_play` (that a block stays broken after a death, a ride there and back, and Continue), `blocks` (made-up files read, gathered, turned, crossed and changed through 0x14B6DC, 0x14C6A8, 0x161094, 0x188D74, 0x166038 and 0x15D7AC, with everything the groups, walls and models hold compared after each step; blocks touched, stood on, broken and coming back at any speed of time among shapes and beside Samus hanging, through 0x5B4B04, 0x2B3654 and 0x1218EC, with the original's own space and pool), `shots_into_blocks` (all five beams into blocks of every kind, through 0x547980, under each of the scripts' rules), `missiles_into_blocks` (the same for what flies as an actor of its own, through 0x2E3234), `bombs_into_blocks` (the blast of bombs, through 0x2A5554), `blocks_real` (the player's 17 files, each group turned on and off),
`samus_on_blocks` (Samus falls on blocks of weights and bombs, goes over them, stands on them while time is slow and falls through as it is itself again, through her whole step 0x2C6478 with 0x2CA028, 0x5AB214 and 0x2DE6F4; no action has a tag there, so hanging and climbing aren't covered),
`samus_breaks_blocks` (the Screw Attack goes on and off as she falls, runs and is thrown into blocks of every kind, through the same step), `samus_hangs_on_blocks` (the same at the edges of blocks, with her actions), `spin_attack_in_play` (in Area 2 a full charge does nothing to a row of them, and the Screw Attack goes through it, until they are back),
`scenery` (the covers' switch), `level_in_play` and `samus_in_play` (the first level: two blocks close the passage to the right of the ship; Samus shoots them, runs through, and they come back; and one that looks like the floor breaks under her, at once and while time is slow). `script_calls` has the four functions of the scripts.
