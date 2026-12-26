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
5. Which polygons a spawn point has, by its name.
6. Where the creatures of a spawn point can land, by its name: two ends of a line, two polygons and two more numbers.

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

## Not ported yet

- The two lists at the file's end, and who asks for them.
- That a creature hears when a polygon closes or opens (0x191BBC tells those who are listed by 0x5414F4 and 0x5415B0; for a creature it is 0x2BB3F8).
- The generator.

## Tests

`ways`: made-up files read, blocks broken and mended, points looked up, and whole ways between drawn places, all through the original's own functions. `ways_real`: the same with the cartridge's 17 files. `ai`: a creature that goes such a way to its path. `spawns_in_play`: a gullugg of the first level goes around a wall. `blocks`: when a block opens and closes its polygon.
