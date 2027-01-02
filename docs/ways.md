# Where creatures can go

Each level has a `.bmsnav`: its air, cut into convex polygons that lie side by side (`nav_mesh.h`). Creatures that fly find their way around walls through them, and places to go to that aren't in a wall. The original's script
functions call it the NavMesh. It has a generator for it (0x53C2AC), which the scripts can still ask for ("GenerateNavMesh", 0x22D7BC); the game itself reads the file.

## The file

Read by 0x16EE2C, after the level's blocks. All numbers are 4 bytes unless it says otherwise.

1. 8 bytes: "MNAV" and a version.
2. How many corners, and x and y of each.
3. How many polygons. For each:
   - one byte each: the group and the number of the block that fills it, both 255 for none, and a flag (+0x39);
   - how many corners, and which, counterclockwise;
   - if it has any: how many of its edges have something beyond, and for each its number, the polygon there and which of that one's edges it is. Edge 0 goes from its first corner to the second. An edge that isn't named is a wall.
4. If there are corners and polygons: a tree of the polygons' boxes, as the level's walls have it ([collision.md](collision.md)).
5. Routes: for shapes of the level's list, by name ("LS_Route_..."), which corners lie in them, up to 35. A spawn point names one (+0x84), and its walking creatures keep to those corners.
6. Where creatures can land, by the name of a spawn group ("SG_..."): lines, each with its two ends, two polygons and two more numbers, as far as it was looked into. Ours leaves it out: nothing of
   the original that has been read so far uses it.

The cartridge has 17, with 255 to 1124 polygons. A polygon has up to 36 corners.

**A polygon that a block fills** is closed while the block isn't broken (0x191BEC, 0x1E51BC). It is open from the moment that the block breaks until it comes back. The settings of some creatures' AI let them go through closed ones too (+0xC4).

**A point is looked up** (0x1BD584) in the tree's order, by how often a line from it crosses a polygon's edges (0x1D93DC). One in a closed polygon is nowhere, unless who asks goes through those.

## The search

`find_way` (`nav_search.h`; 0x2DC8B4, 0x6B8408, 0x6BF6F0) looks for a way from one place to another, for one of a certain radius. So far the AI of a creature that takes a path asks for it ([ai.md](ai.md)).

1. If both places are in the same polygon, or the first is in none, the way is the straight line. If only the last is in none there is no way.
2. From polygon to polygon it goes on with the one whose way so far, with the straight rest, is shortest (0x6B8408). Closed polygons are left out, unless who asks goes through them.
3. An edge must be at least twice the radius wide, unless one of its ends has no wall (0x5DB598, 0x5DB674). The first polygon may be left through any edge, however narrow.
4. After 150 polygons, or with 150 waiting, it gives up: then there is no way. A polygon can wait more than once, by ways of different lengths. So a place at the far end of a level isn't found, though one could get there.
5. The way through the edges is pulled tight like a string (0x6BEFB0), the radius away from the corners that it goes around.
6. Each place of the way says whether it is at a polygon that the level's file calls narrow. The Baby keeps to the line there ([baby.md](baby.md)). When the way only passes such a polygon the original means to mark the place before it, but marks a copy that it throws away (0x6C04B8).

**A way that is kept** (`FoundWay`) hears when a polygon closes (0x6B7FA8, 0x6B81B4). If it goes through that one, it is no longer good. Who follows it then stands still (0x406D08, 0x445BF4), until whoever found it looks again:

- a Metroid of Area 10 ([larva.md](larva.md)) and the Baby behind Samus ([baby.md](baby.md)) at once, in their next step;
- the Baby on its way to a block, and a creature on its way back to its path, when they begin anew.

The polygon in which a way ends isn't among its polygons, and a way straight through one has none. So it isn't noticed when that one closes. The way that leads a creature to a path that it is to follow keeps none either (0x406184).

## The path along the ground

A creature that walks keeps to a path that is made for it from the walls of the polygons (`find_ground_path`, `ground_path.h`; 0x5A0AD4), when its AI asks (`CAIComponent::find_path_along_ground`, 0x2590FC); how it gets onto it is in [enemy-movement.md](enemy-movement.md). The
hornoads and the moheeks ask in play.

1. A line of 20 through the place where it touches the ground, away from its own place, goes into a wall (0x5AB07C). If it meets none there is no path.
2. From there the walls are followed to both sides (0x5AAA88), around corners and from polygon to polygon (0x5DB818, 0x5DB92C). What a block fills is a wall while it is closed.
3. Each side ends where the path is as long as it may be; where the ground is too steep, which is when its normal's y is below a limit; at the last corner of the route that the spawn point
   names; or back at the beginning, and then the path is closed. At a steep place or a route's end it stops the creature's half width earlier, if the wall before is that long.
4. If one side can't be followed, or the path would go by more than 128 polygons, it is a single point, twice.
5. Otherwise it is the corners between both ends, without those hardly away from the one before, and for each line its length and whether it is the level's or a block's side.

The limit is 0.7 for creatures that go left and right, and -1, none, for those that go along walls and ceilings (0x2590FC).

## Along a polygon

A script can ask for paths of another kind (`SetNavPathPolyGenerationType`, 0x259D98): along the outline of the level's collision that the creature stands on, without the polygons of its air (`follow_polygon`, `polygon_path.h`;
0x25A344). Only the level of Area 4 where the Diggernaut chases Samus does, for the four moheeks on her way: three go round and round a block, and one goes to and fro on a ledge.

1. Without a limit it is the whole outline, closed where that is. If the spawn point has an edge of its own, which the creature doesn't leave, the path goes from where the outline meets that on the one side to where it
   does on the other. It doesn't keep off the edge. The edge under the creature is looked at only on both sides of where it stands. An outline that meets it on one side alone ends at 0, 0; the game has none.
2. With a limit to both sides it ends that far from where the creature stands, around corners too (0x6BEA98, 0x6BEC00). Where it meets the spawn point's edge it ends half the creature's side earlier (0x59BB60). No creature of the
   game has both kinds: the limits of those four are -1, none.

**Who hears of a change:** every creature's AI from when it is turned on until it is turned off (0x25C318, 0x255894), once for each polygon that opens or closes (0x1E51F4). What it does then is in [enemy-movement.md](enemy-movement.md), "On a path along the ground". And each way that is kept, as follows.

## Not ported yet

- The list of landing places at the file's end.
- A path along the edges of the level's collision for a creature that keeps to the ground (0x259DC0), which none asks for.
- The generator.

## Tests

`ways`: made-up files read, blocks broken and mended, points looked up, whole ways between drawn places, and paths along the ground from drawn places
on walls and beside them, all through the original's own functions. `closing_ways_larva`, `closing_ways_back` and `closing_ways_baby`: polygons close and open while a Metroid, a creature on its way back and the Baby follow a way. `ways_real`: the same with the cartridge's 17 files, and the paths of all spawn points there whose creatures stand on the ground. `polygon_path`: paths along drawn outlines, with and without limits and edges, against the original's. `diggernaut_chase_in_play`: three of the four moheeks walk such paths. `ai`: a creature that goes such a way to its path. `spawns_in_play`: a gullugg of the first level goes around a wall. `blocks`: when a block opens and closes its polygon, and that it is told. `gamma_in_play`: a Gamma that walks has a new path after a far block broke.
