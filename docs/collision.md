# Walls, floors and the camera's shapes

A level says what things walk on and bump into in `.bmscd`, and where its camera keeps to in `.bmscc`. Creatures and other things have files of their own in the same format, which
0x35E1A0 reads. All become *colliders*: a shape at a place, on some layers. The code is in `src/game/collision/`.

## The file (0x17DDB8)

| part | what |
|---|---|
| head | 8 bytes, which nothing looks at: `MSCD` and a version |
| count, then each layer of the file | its name, which nothing keeps, and a count of colliders |
| each collider (0x1926BC) | four texts: its name, its kind ("damage" for example), one that is often empty, and its layers; a byte (+0x8A); then the shape |
| the shape (0x1B3CAC) | the name of its kind, its place (three numbers, not for `SEGMENT2D`), and the numbers below. For a name that isn't one there is no shape, and reading goes on after it |

| kind | table | bit | numbers in the file | read at |
|---|---|---|---|---|
| `SEGMENT2D` | 0x6E7530 | 0x01 | both ends | 0x54280C |
| `CIRCLE` | 0x6E74E0 | 0x02 | radius | 0x542670 |
| `AABOX2D` | 0x6E74B8 | 0x04 | width, height | 0x54237C |
| `CAPSULE2D` | 0x6E7508 | 0x08 | radius, length without the round ends | 0x5426FC |
| `POLYCOLLECTION2D` | 0x6E7610 | 0x10 | below | 0x544FC4 |
| `COMPOUND2D` | 0x6E7558 | 0x20 | a count and shapes. It can't be read: the text reader 0x1D0E40 goes back to the file's start first | 0x5428BC |
| `OBOX2D` | 0x6E7490 | 0x40 | angle in degrees, width, height | 0x54201C |

Polygons: a count; for each its count of corners, a number (+0x18, close to 0), whether it is closed, the corners (x, y and what the edge that begins there is made of), and the box
around it. Then the box around all, and a byte that says whether the boxes of the edges follow (0x1919E4): a tree of them, below.

What an edge is made of: 1 almost always, 2 for 607 of 23,318 corners in 17 files, 3 for three and 0 for eight. The ball's movement keeps the number of the edge it is on and of the next one
(0x338B0C, in +0x39C and +0x3A0; 1 on any other shape, 0x33F73C). On 2 and 3 the Spider Ball slides, and overhead it drops (0x33D224; [movement.md](movement.md), "The Spider Ball"), and on 2 one of two sounds plays whose names begin with "spiderball_oil_out"
(0x33D5F4). So 2 is the oil it slides on: over the first Gamma's room (`s025_area2b`) the ceiling is of 2, and seven models `oilmetroid01` hang along it. Samus can't jump off a wall of it either (0x2C5E70). Whoever is told of a contact with an edge gets the number too (0x5CE14C). What sets 3 and 0 apart: not checked.

## The layers (0x1B3F1C)

Names with `|` between them, a bit each: GENERIC 1, AI 2, CAMERA_RED 4, PLAYER_COLLISIONS 8, CHARACTER_PLAYER 0x10, HITTABLE_PLAYER 0x20, CHARACTER_ENEMY 0x40, HITTABLE_ENEMY 0x80,
DAMAGE 0x100, CHARACTER_FROZEN 0x200, HITTABLE_PROP 0x400, GRAPPLE_HELPER 0x800, HITTABLE_ENEMY_NO_AUTOAIM 0x1000, BREAKABLE_TILE_BLOCKER 0x2000, LISTENER 0x4000, ROTATING 0x8000. ALL is
every bit. Another name, such as NONE, gives nothing.

## On the cartridge

96 different files with 748 colliders: 414 of polygons, 210 circles, 98 boxes, 23 turned boxes and 3 capsules. No lines and none made of others.

## A tree of boxes (0x1D1760)

One kind of tree serves both a shape's edges and a space's colliders. It is a list of 0x14 bytes each: a box (least x and y, greatest x and y) and a number. The first box is around
everything. What is under a box stands right after it.

- With the top bit set, the box is one thing's, and the rest of the number says which: for an edge, its polygon in bits 16 and up and the corner it begins at below; for a space, the
  collider's place in the list.
- Without it, the number is where to go on when the box is missed: the place after all that is under it.

So a search goes along the list once: it steps by one, or jumps where the box is missed. A list is halved along the axis on which the middles of its boxes are spread more (0x1F71C8), at the
mean (0x1F70E0); if a third or less would stand on one side, it is sorted (0x1FF10C, 0x1FEEEC, 0x20C860) and halved by count.

## The space (0x1923F4)

The level has one space for what `.bmscd` gives and one for the camera (the scenario's +0x4D8 and +0x4DC, made at 0x178E5C). A space has:

- **a list of all its colliders** (+0x04);
- **a tree** (+0x24) of those that are meant for it (the collider's +0x8C), by their places in a second list (+0x40), and all their layers in one number (+0x20). Adding one or taking it out marks
  the tree old (+0x3C), and makes it anew at once if +0x1C says so. 0x1D2248 makes it anew;
- **up to four groups** (+0x58) for the others, each for some layers, with a plain list. The level's walls have four: "Hittable" (0x1CAB), "Navigable" (0x25B), "Damage" (0x100) and
  "BreakableTileBlocker" (0x2000). A collider stands in each group it shares a layer with.

A collider keeps the box around it (0x1ECE90) and whether it is old (+0x8E). Adding is 0x1B44D4, taking out 0x1D1EC0, a change of layers 0x1D258C.

**Listeners** (+0x0C): whoever asks is told when a collider changes (0x1ED054): its layers (0x1D2730), or its shape, for a wall of blocks that is found again. Samus asks it of what she hangs from.

**The walls in use:** colliders are kept by name (+0x4E0). One name's are in the space at a time: "collision" at first, or what the save's blackboard has as "ActiveScenarioCollider"
(0x179D28). A sub-area's setup may name others (0x178FCC), and `use_camera_shape` (0x179BBC) does the same for the camera.

## How things are tested: the map

The line is ported, and circles, boxes, capsules, lines and polygons against each other, and turned boxes against all of them but polygons, for which there is no function. Sizes are in bytes, from `docs/port-inventory.tsv`.

**A shape against the space: 0x1BD84C (1088)**, called by 43 functions (creatures, bosses, what Samus does). It takes the space, layers, a shape, its place, someone to tell (or none) and flags.
It puts a box around the shape, goes along the tree, and for each collider that is on (+0x8A), shares a layer and isn't the shape itself, tests the pair. Then it does the same with the plain
list of the first group that is for all the layers asked for (0x1ECC44, 588). The answer is a number: bit 0, something is touched; bit 1, stop looking. Whoever is told
of a contact answers with the same bits; with nobody to tell, the first contact ends it.

**A line against the space: 0x20B438 (952)**, called by 33 functions, among them the ball's movement (0x3395C4) and the one that finds the ground under a thing (0x1F2B28, 924, called by 13). It is
built in the same way, with 0x213C50 (536) for the group and 0x2182F0 (512) for one shape.

**Two shapes against each other: 0x1FBB34 (3504)**. It adds the bits of the two kinds and picks a function by the sum. Most of its size is putting the two in order; flag 2 says that they
were swapped. 16 functions call it, among them some of creatures and bosses, which test two shapes without a space.

| | line | circle | box | capsule | turned box | polygons |
|---|---|---|---|---|---|---|
| **line** | none | 0x1FD6D0 | 0x1FCF90 | 0x1FD7E8 | 0x1FD33C | 0x1FDD74 |
| **circle** | | 0x1FD4A0 | 0x1FD0C0 | 0x1FD5B8 | 0x1FCCFC | 0x1FDAA8 |
| **box** | | | 0x1FC8E4 | 0x1FCE60 | 0x1FCA14 | 0x1FD908 |
| **capsule** | | | | **none** | 0x1FD1D8 | 0x1FDC08 |
| **turned box** | | | | | 0x1FCB78 | **none** |
| **polygons** | | | | | | 0x1FDF10 |

**Two turned boxes** are a slip of the original's (0x1FCB78): it turns the first by the places of both, one after the other, and the second not at all. It is right only as long as the second's place isn't turned. Ours does the same.

A pair without a function never touches; nor does a shape made of others. Each function (190 to 420) works out where the two are and calls the one that does the sums:

| pair | the sums |
|---|---|
| line and circle | 0x210D48 (1052), also used by five others |
| line and box, turned box, capsule | 0x20FE68 (964), 0x21022C (1032), 0x21070C (1596) |
| line and line | 0x211164 (428) with 0x213098 (424), for the edges of polygons |
| circle and circle, box, capsule, turned box | 0x208544 (964), 0x2066D8 (2116), 0x208908 (1160), 0x206F1C (2048) |
| box and box, capsule, turned box | 0x20524C (1400), 0x20771C (1576), 0x2057C4 (1792) |
| turned box and capsule, turned box | 0x207D44 (2048), 0x205EC4 (2068) |
| polygons and line, circle, box, capsule | along the tree of edges: 0x20B144 (756), 0x20AB58 (772), 0x20A88C (716), 0x20AE5C (744); without a tree, each edge: 0x2118B4 (436), 0x2114DC (504), 0x211310 (460), 0x2116D4 (480) |
| polygons and polygons | 0x208FB8 (2244), edge by edge |
| a point inside polygons | 0x213240 (1764), when no edge is touched and the polygons are solid (+0x8C) |

**A line against one shape** (from 0x2182F0): line 0x2181F0 and 0x21E644 (256, 408), circle 0x217FF4 and 0x21B6F4 (232, 420), box 0x217EF4 and 0x21E2C0 (256, 900), capsule 0x2180DC and
0x21B9C4 (276, 1000), turned box 0x217CE8 and 0x21B898 (308, 300), polygons 0x217E1C and 0x21C31C (216, 688).

What to know about it (`src/game/collision/line_tests.cpp`):

- An edge or a line shape is touched from one side only: with the edge going from a to b, by lines that come from its left. So lines go out of a wall freely.
- A line that starts inside a circle, a box or a capsule doesn't touch it, and one that starts exactly on a box's side doesn't either. One of no length touches nothing.
- Where a line meets an edge within a hundred-thousandth of its ends, the edge beside it is looked at too, and the contact counts only if the line goes in there and doesn't just brush the
  corner (0x21F31C). At a corner two edges may both be told.
- Contacts are told in the order of the tree and the lists, not of distance; whoever wants the nearest keeps it (0x6B93CC).
- With nobody to tell, polygons answer "touched" and not "enough" (0x545740), other shapes both. The answer in the end is the same.

A contact is 0x2C bytes (copied at 0x2174C4, handed on at 0x208EFC and 0x2177F8). From polygons it comes with the number of the edge, by which 0x213924 finds the polygon.

What to know about two shapes (`src/game/collision/shape_tests.cpp`):

- The sums are done where one of the two stands: the other is moved by the difference of their places. Contacts are then moved back, with a z halfway between the two (0x2177F8).
- Which of the two comes first is fixed for each pair. If the asker's shape is the other one, the contact's two directions change places. For two circles the original asks for a box to
  come first, so they always change places.
- Flag 1 says that only outlines count. Without it, a shape inside the other gives one contact with neither direction, at its middle or halfway between the ends of a line; two circles give
  (0, 1) and (0, -1).
- **A line that is wholly inside a box isn't noticed** (0x20FE68), with or without the flag; in a circle it is, by where it starts.
- A circle that only just touches a box doesn't count (0x213B84); one that just touches another circle or a line does, and so do two boxes.
- The directions, before any change of places: with a line and a circle, the line's left and away from the circle; with a box and a line, the box's side and the line's left; with a box and
  a circle, the box's side and away from the circle; with two circles, toward the first one's middle and away from the second's, but if they only just touch, from the first to the second
  and back; with two boxes, up or down and sideways, by which of them reaches further.
- A line shorter than 0.001 both ways touches nothing.
- **With polygons** (`src/game/collision/polygon_tests.cpp`) each edge is tested as a line, in the order of the tree or of the lists, and every contact says which edge it is with. Its first
  direction is the edge's left and its second the other shape's, as above. For a line against polygons that holds only with a tree; without one they are the other way round.
- An edge that is wholly inside a circle is told of as inside it. If no edge is touched and the polygons are solid (+0x8C, set for the shapes of a level's list only, 0x167658), the other's middle is looked for inside them
  (0x213240): a line goes from it up and to the right for 100,000 each way, and the nearest edge it crosses says by its side whether the point is inside. A corner within 0.001 counts too. The
  contact then has no edge and no directions, though it claims to have them.
- **Two polygon shapes** are tested edge by edge without the tree (0x208FB8). Then, solid or not, whether the first corner of one is inside the other, even if edges cross and enough is known.
  The contacts come out in the wrong place unless both shapes stand in one: the sums are done where the second is, and the first's place is added.
- With two polygon shapes in a space, the edge is the asker's, but what it is made of is looked up in the collider's list (0x5CE14C).
- **A capsule** is tested as its top circle, its bottom circle and its two straight sides (0x208908, 0x20771C, 0x21070C), of each circle only the outer half. It never has more than four contacts, two with a line,
  and one that is within 0.001 of the height of an earlier one is left out, even if it is on the other side: against the walls of a shaft as wide as she is, one of two at the same height is told.
- A line, or an edge of polygons without a tree, that is wholly inside a capsule is told of as inside it. With a tree, as in the levels, it never is (0x1FDC08 always asks for outlines only).
- A pair that isn't ported is named in the log once and counts as not touching.

### Who is told

What the callers want of all the contacts (`src/game/collision/find_contact.h`):

- **The nearest** (table 0x6E75C4, 0x6B93CC): the one closest to a place, and of two as close the first. A twin of it (table 0x6E75D0, 0x6B955C) keeps the one farthest from it. Two more listeners keep the last one and end the search (table 0x6E759C,
  0x6B91C0), or keep up to 32 (table 0x6E7674, 0x6B9DB4).
- **The ground under a thing** (0x1F2B28): nothing is moved step by step. A line goes down from the middle of the thing's box, or from less high if the caller says so, to some way under its lower
  side, and the nearest contact is the ground if it isn't too steep. "Down" is a direction the caller gives. It hands back the contact and where the thing's place would be for its lower side to be
  on the ground. So only what is under the middle counts: the sides may reach into a wall or over a ledge, and it is the caller's to look after that.
- **Two colliders** (0x1F3480): their boxes, then their shapes, with nobody told. The original's function takes Samus's collider as the second (0x1A5654, 0x1EB9FC; not ported).
- **A wall between two points** (0x158E4C): a line shape against the layer GENERIC, and the answer is whether the count of contacts is **odd**, of 32 at most. With closed walls that says that one of the
  points is in the rock and the other isn't. Its one caller (0x136B58, something that flies to Samus) switches its mark for being in the rock (+0x7C) by it.

- **Whose polygons hold a point** (0x159030): of some layers, and not one given collider. Each polygon is asked alone (0x1700FC), and where the shapes stand isn't taken into account: the camera's are
  never moved. The last one that holds it is the answer.

A contact keeps its collider by a handle, which is empty once the collider is gone (0x213F08, 0x208DF4, 0x541FE4): `src/game/base/handle.h`, the same as an entity's. So it can be kept from one frame to
the next, as Samus's movement does.

### A shape moved along a way

How far a shape gets before it meets something (0x5DE638, `Space::test_way`) is a third kind of test beside the line and the shape at rest. Whatever walks is held by it; [movement.md](movement.md) has
the map. `src/game/collision/way_tests.cpp` has the pairs of boxes, circles and capsules: against each other, polygons and, but for a capsule, a line.

- It looks at the colliders whose box meets the box around the shape at the start and at the end of the way. 0x5DCFEC chooses the function by the sum of the two kinds, as 0x1FBB34 does. Each contact's
  share is how much of the way is gone by then, and no order is kept: whoever asks looks for the least.
- The sums make one thing larger and the other a point: the line of the box's middle is tested against the other box with half the mover's size added on each side (0x538FD8), or against the outline of
  the places where the box touches the edge (0x53B314): four corners for an upright or level edge, six for a slanted one. Of that the side that is met first counts.
- **An edge is met from its left only**, and not by a box that moves along it to within 0.00001. So a box on a floor isn't stopped by the floor it slides on. A box that touches an edge at the start and
  moves into it meets it, with a share of 0; one whose middle is past the outline already doesn't, and gets out unhindered.
- **A box that touches another box at the start, or is in it, never meets it** (0x21E2C0), whichever way it goes. Only a gap between them makes a contact.
- A way of no length meets nothing.
- The place of a contact with a slanted edge is the mover's corner that stops there, or the edge's end where it meets a side. For two boxes it is worked out from the middle by always adding half the
  mover's size to the right or up, and then brought back onto the box that stands still: on that box, but not always where the two touch.
- A contact's normal points away from what stands still and the other direction into it; if a line is moved against a box, the two are the other way round. If polygons are moved against a box, the original
  moves the box along that way instead (0x5DCDD0).
- **A circle** goes as its middle against the other made larger by its radius: a box with round corners (0x539A48), an edge moved out to its left, or else its round ends (0x53AC20). Against polygons the
  normal is always the edge's, even at an end; at a box's corner it is made level or upright, whichever it leans to, never slanted. The other direction, into what was met, does slant there.
- A circle that is past an edge's line with its middle doesn't meet that edge. A box moved against a circle (0x53930C) is worked out as the circle moved the other way.
- **A capsule** is a circle at its top, one at its bottom and a box as wide between them. Against an edge (0x53B1DC) the box is asked first and counts only if what stops it is its straight side; then the top,
  if what it meets isn't below it, then the bottom, if that isn't above it. Against a box (0x53AACC) and a circle (0x53B014) the two ends are asked first. The first that counts is told, not the nearest.
- Of the box between its ends only the straight sides count, never a corner or the flat top: against a circle the direction into it has to be level (0x53B014), against a box level to within 0.001.
- **A turned box** is upright in its own axes, so the other shape and the way are turned into those, and the contact back (0x5DC250, 0x5DC4FC). A line meets it whichever of the two is moved. A circle does only when the circle is moved: a turned
  box that is moved goes through circles. A Zeta's head is one, and a missile in flight a circle.
- The original has nothing for a capsule against a capsule or a line, two lines, polygons
  against polygons or a line, nor for a turned box against anything but a circle and a line.

**Ways for creatures to walk** are worked out from the walls while the game runs: 0x53C2AC and what only it calls, most of 0x53B994 to 0x541914 (25 KB) and of 0x5CDD88 to 0x5DE218 (55 KB). It has a
space of its own. That is a matter of its own, not of testing shapes. Not read closely.

### Cut into stories

Sizes are of what no earlier story has.

| | what | KB | points |
|---|---|---|---|
| 1 | a line against the space and against every kind of shape: 0x20B438 | 10.4 | written |
| 2 | a shape against the space, the choice by pair, and lines, circles and boxes among themselves: 0x1BD84C, 0x1ECC44, 0x1FBB34 | 14.3, of which 3.5 is the swapping | written |
| 3 | polygons with lines, circles, boxes and polygons, and a point inside: what a wall needs, with lines against lines | 10.5 | written |
| 4 | capsules with everything, polygons included | 7.5 | written |
| 5 | turned boxes with everything | 10.9 | written |
| 6 | who is told: the nearest contact (0x6B93CC, 0x6B91C0, 0x6B9DB4), the ground under a thing (0x1F2B28), two things' colliders (0x1F3480), a wall between two points (0x158E4C) | 2.8 | written |

2 needs nothing else. 3 needs 2; 5 needs 2; 6 needs 1 and 2. For a Samus who stands on the floor: all but 5. The
level files have 23 turned boxes, and the lightning of a Gamma is one.

## An entity's own

`CCollisionComponent` (table 0x6D3360, `src/game/world/collision_component.h`) has a character's colliders. It reads them from its file when it starts, puts them where the entity is, and adds them to the
level's space when it is turned on. After that they go along each step, or, if its settings say so, only when the entity is put somewhere. A collider is put somewhere once a step at most. Of two named
"Left" and "Right" the one for the side that the entity doesn't face when it begins to play is on no layer any more (0x35F99C).

An actor file can make more, by the call `CreateCollider` (0x35EA28, 0x35E4B4): five texts (name, kind, bone, layers, shape), then the shape's numbers as in a collider file. The cartridge's 400 files do so
55 times, with circles and boxes. **A quirk:** after them it looks for one more byte, whether the space keeps it in its tree. But each read of a call's values begins at the first again, so it gets the name's
first letter, and any name says yes. The two calls that have the byte say yes too.

**On a bone:** 31 of those calls name a bone of the entity's model, and so do collider files, for Samus's head for example. Such a collider goes where the model has that bone at the moment when it is put
somewhere (0x1EBF04, 0x19DFBC): by the model's place and its joints as they were last moved. The scene moves them after all parts have stepped, so the collider is a step behind what is drawn, unless
the model's own step came first and moves them at once. While a model is hidden its joints rest, and the collider with them. The bone's scale is taken out, if none of its three parts is 0. Without a
model, or without that bone, the collider stays where it was.

**What an action does to them** (0x35F810), looked at in each step and whenever they are turned on or begin to play:
- **"Modify Collider State"** puts some on more layers and takes some off others, as long as the action has the tag. It has four pairs of texts: kinds of collider with "," between them, and layers with "|". They count in the order enabled, disabled, enabled (2), disabled (2), from the layers the
  colliders have now (0x360F7C). If one tag follows another directly, it starts from the file's layers instead, and both that enable count before both that disable (0x360244). When the tag is over the file's layers are back (0x35FFF0).
- **"Disable Colliders"** takes all out of the space, and puts them back afterwards if they were in it, or would have come in meanwhile.

**One that is made as it plays** (0x35E4B4, taken away by its name at 0x35F6B4) can stay where its shape says instead of going along: a moheek's electric ground does ([attacks.md](attacks.md)).

While its creature is frozen, a tag "Freeze In Frame" goes before the first of these and is read in the same way ([freezing.md](freezing.md)).

## What isn't ported

- Shapes made of others: always empty here, since no file can give one, so their box (0x5DBF4C) and scaling (0x542B4C) have nothing to do.
- Not compared with the original: choosing walls with a blackboard to keep their name in (the third argument of 0x178FCC).

**Tests:** `colliders` (made-up files with every kind of shape, through 0x17DDB8; damaged files are refused) and `colliders_real` (each of the cartridge's 96 files). `shape_boxes`: the box around every
kind of shape at three places each, and the shapes scaled and copied. `collision_spaces`: a random row of adding, moving, changing layers, taking out and choosing walls and camera shapes; both
spaces' lists, groups and trees are the original's after each step. `colliders_by_action`: 700 creatures with drawn colliders, whose action changes among four drawn tags and none while they step, are renewed and are turned on and off; stood in for are the action's tags (0x1ED304, 0x1ED38C) and the way into the space (0x35ECA0). `lines_in_space`: 7,200 lines in drawn spaces with every
kind of shape, many of them exactly at corners, ends and sides, of no length or not a number; every contact told, in its order, is the original's. `lines_in_levels`: 1,500 through the walls of
five of the cartridge's levels. `turned_boxes`: 6,000 more with turned boxes among circles, boxes, lines, capsules and each other, some turned by their places; near half of them two at a time. `shapes_in_space`: 6,000 circles, boxes and lines among others of their kind, with corners, sides and middles put exactly or nearly onto each other, some of
no size or not a number, with each flag. `shapes_and_polygons`: 6,000 more with polygons among them, of one corner to nine, open and closed, solid and not, with a tree and without; half of them two
at a time without a space (0x1FBB34). `shapes_in_levels`: 1,000 of the cartridge's circles and boxes in the walls of five of its levels, made solid. `capsules_in_space`: 6,000 capsules, circles,
boxes and lines among each other and 6,000 capsules and polygons, as the two before. `samus_in_levels`: 1,000 of the cartridge's three capsules in the walls of five of its levels. `contacts_found`: what the three listeners keep, the ground under things, pairs
of colliders and walls between points, 720 of each in drawn spaces, and lines through 31 to 40 things. `contacts_found_in_levels`: 500 each of the last three in the walls of five of its levels. `boxes_on_their_way`: 4,200 ways
in drawn spaces, two in three of them of boxes and the rest of lines and polygons, 600 each from afar, touching at the start, corner exactly to corner, along an edge, inside at the start, of no length and not a number.
`boxes_on_their_way_in_levels`: 1,050 of the first five kinds for the cartridge's boxes in the walls of five of its levels. `turned_boxes_on_their_way`: 4,200 of all seven kinds with circles and lines moved among turned boxes, and those moved among them. `round_shapes_on_their_way`: 4,200 of all seven kinds
for circles and capsules among everything. `samus_on_her_way_in_levels` and `samus_moves_in_levels`: as the two for boxes, with the cartridge's three capsules, two of them Samus's. `moves_in_space`: 5,000 steps of the mover
([movement.md](movement.md)), up to 8 in a row, with every option, a state that goes on, numbers that aren't, up to 40 things at the same distance, and boxes that rest on another for 40 steps. `moves_in_levels`: 40 of the cartridge's boxes
that fall and slide in the walls of five of its levels for 60 steps each.
