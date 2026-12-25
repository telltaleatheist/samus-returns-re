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

Polygons: a count; for each its count of corners, a number (+0x18, close to 0), whether it is closed, the corners (x, y and a number from 0 to 3, nearly always 1), and the box around it.
Then the box around all, and a byte that says whether a list of boxes follows (0x1919E4). The first of those is around all of them, and each has a number. What that number and those at the
corners are for: not checked.

## The layers (0x1B3F1C)

Names with `|` between them, a bit each: GENERIC 1, AI 2, CAMERA_RED 4, PLAYER_COLLISIONS 8, CHARACTER_PLAYER 0x10, HITTABLE_PLAYER 0x20, CHARACTER_ENEMY 0x40, HITTABLE_ENEMY 0x80,
DAMAGE 0x100, CHARACTER_FROZEN 0x200, HITTABLE_PROP 0x400, GRAPPLE_HELPER 0x800, HITTABLE_ENEMY_NO_AUTOAIM 0x1000, BREAKABLE_TILE_BLOCKER 0x2000, LISTENER 0x4000, ROTATING 0x8000. ALL is
every bit. Another name, such as NONE, gives nothing.

## On the cartridge

96 different files with 748 colliders: 414 of polygons, 210 circles, 98 boxes, 23 turned boxes and 3 capsules. No lines and none made of others.

## What isn't ported

- What the scenario does with them (0x1573BC, 0x157C80, 2.7 KB, mostly lists' code): it keeps a handle to each, in +0x4E0 for `.bmscd` and +0x4FC for `.bmscc`, and then chooses the walls to
  use (0x179D28, 0.3 KB; 0x178FCC, 1.3 KB).
- The space that colliders are put into: adding (0x1B44D4, 480 bytes), taking out (0x1D1EC0 and its other half 0x1D1EF8, 680), a change of layers (0x1D258C, 412), keeping the moved ones in
  order (0x1D2248, 836; 0x1D1760, 648; 0x1ECE90, 408). `use_camera_shape` (0x179BBC, 128) and `settle_camera_shapes` (0x1D2248) need it, so they still do nothing.
- The shapes' other functions: the box around each (0x5DBA48, 0x5DBBE8, 0x5DBCB8, 0x5DBD8C, 0x5DBE58, 0x5DBF4C, 0x5DE164, with 0x5CDFBC and 0x5CE184: 1.6 KB), making them larger (0x54210C,
  0x542408, 0x542780, 0x542B4C: 340 bytes) and copying them (0.8 KB).
- Testing shapes against each other.

Nothing calls the reader yet: that comes with the loading of a scenario.

**Tests:** `colliders` (made-up files with every kind of shape, through 0x17DDB8; damaged files are refused) and `colliders_real` (each of the cartridge's 96 files).
