# The map of the lower screen

What the original's map is made of, how it knows where Samus has been, and what of it ours has ([src/game/minimap/](../src/game/minimap/)). Addresses are
the USA release's. All of it was read in the code; what `minimap` and `minimap_real` compare is said at the end.

Ported: its files, where Samus is on it, which squares she sees, and that a save and a checkpoint keep that. **It isn't drawn yet**, and its signs are read
but do nothing.

## The parts

| Class | What it is | In ours |
|---|---|---|
| `CMinimap`, vtable 0x6E6120, 704 bytes, constructor 0x511D68 | the map in play: one of the pause menu's widgets (+0x550), found by 0x1AE614 and 0x1AE62C. It has the maps of a group of levels (+0x1D4) and shows one (+0x1D8) | `Minimap`, a member of `CIngameMenu`; `g_minimap` |
| `CMinimapScenario`, 0x6E5384, 540 bytes, 0x1B0F20 | one map: its data (+0x134), its grid (+0x13C), ten marks of the player's (+0x1CC) | `MinimapScenario` |
| `CMinimapMark`, 0x6E4EC4, 404 bytes | one of those marks on the screen | not ported |
| `CMetroidRadar`, 0x6E4FEC, 396 bytes | the thing that beeps as a Metroid is near; it hears of each new square (0x1F4978) | not ported |
| plain data: a map 0xA4 bytes, a square 0x1C, a sign 0x5C | what the files say | `MinimapData`, `MinimapSquare`, `MinimapSign` |

## The files

They lie loose in `gui/minimaps/`. Both begin with four letters and a version, eight bytes that nobody looks at. Texts end with a zero, numbers have four bytes.

**`<group>.bmsmd`** (`MSMD`, read by 0x1AE714), one for all levels, `c10_samus`:

- how many groups; for each its name and how many maps; for each map:
- its first level's name; two whole numbers (+0x44, +0x48); two floats, where the level lies on the map, in squares; two whole numbers that nobody reads; how many
  squares there will be; two more unread; its columns and its rows, each less one;
- how many further levels it has, two at most; for each its name, where it lies (two floats, in squares), and what is added to its squares' columns and rows.

**`<group>/<level>.bmsmsd`** (`MMSD`, read by 0x1CD974 for a map's first level and by 0x1CE270 for a further one):

- the level's name; a square's width and height; two whole numbers that nobody reads; the map's lowest x and y and its highest;
- how many squares; for each its column and row, its lowest x and y and its highest, its walls, how it looks (the last two are cut to 255), and how many signs; for
  each sign whose it is (an entity's name), a text's name, its kind, a whole number, and its place.

A further level's squares are moved to its place on the map, its size of a square is taken over and its edges aren't. The map is called by its levels' names with
`|` between them, which is also the section of the [blackboards](blackboards.md) that it is kept in. If any of its files is missing there is no such map.

A few levels have a shift of their own in the code (0x1CA010), which is added before a square is worked out.

**What a sign is** comes from its kind and, for a door with a shield, from its entity's name; the bits are `MinimapSign`'s. 0x1CBC24 adds a few that no file has.

**The grid** (0x1CA41C) has a place for each column and row: a square, or none, and its state. If two squares have the same place the last one counts there, but a search
in the list (0x5CB934) finds the first.

## The state of a square

One byte. Bit 0: she has been there. Bit 1: the Scan Pulse has shown it. As the pulse goes out the state is raised by 4, and then by 8, for as long as the square lights up;
those are kept as what they are below.

`0x204B2C` sets or takes bit 0. The original then also lights the square up, and changes its signs (0x1F5AEC).

## Where she is

Each step of the menus (0x506F30, thirty times a second) asks for the square of a place:

- hers, less 84.656 in height, but for the ball; or
- the camera's, while the map follows it (+0x22A), as the seal is shown; or
- that of the elevator in which she comes into a level (+0x278), and 100 above it.

While she is in the last square, its edges included, she stays in it, also where two overlap. Else the square is worked out from the place (0x1D8C18). If there is none, or she isn't in
it, as squares may be larger or smaller than usual, the eight around it are asked, in this order: right, right above, right below, left above, left below, left, above, below
(0x1EC334). If none has her, the last one stays. If the grid has nothing there, her old column or her old row is tried with the new one of the other.

The map stands still while it is locked (+0x274), as an elevator opens and until the ride is over, and while a level is asked for.

## What she sees

- The square that she is in.
- If she has gone farther than one square since the last step: all between, first along the new row and then up or down.
- If she went across a corner: one of the two others that touch it, if she hasn't been there and no wall is in her way. Going right, the one in her old column is tried first, going
  left the one in her new column.
- After she was put somewhere (+0x229: a start point, a teleport, a script that lets go of the map) nothing between is seen.

**Walls.** A square's byte has eight bits, two for each of its sides. Going across a corner looks at four of them:

| She goes | in the square in her old column | in the one in her new column |
|---|---|---|
| right and up | 0xAA | 0x55 |
| right and down | 0x99 | 0x66 |
| left and up | 0x66 | 0x99 |
| left and down | 0x55 | 0xAA |

Any of them stops her. Which bit is which side: not checked, as nothing else that is ported reads them.

## What is kept

In the section named after the map: `CellsState`, a byte for each place in the grid, and `MarkersState`, the player's ten marks with three bytes each (column, row, kind). Both are
written only if something has changed (+0x138, +0x139; 0x18D56C). What isn't there, or has another length, is as at the start of a game and is written at once (0x18D72C).

- They are written into the game's own blackboard as the map of another level is shown (0x18F2D4), as a level ends (0x150F94), as another level is asked for (0x18F934), and
  into the board that is saved, with each save and each checkpoint that keeps the game's state (in 0x1802E0).
- They are read back as the maps of a group are read (0x16B604), and as the game goes back to a checkpoint or a save (0x5106AC).
- `<first level>_discovered` in the same section is what the map of the whole world goes by; it is set as the map is first shown (0x150980).

## What scripts can do

Ported: `LockSamusOnMinimap`, `UnlockSamusOnMinimap`, `MinimapOnLevelStartUsingElevator`, `CurrentMinimapVisitAllCells`, `SpecifiedMinimapVisitAllCells`,
`CurrentMinimapVisitAndScanAllCells`. The last marks a map that isn't shown without keeping it, as the original does.

## What is left

About 111 KB in all, by the functions' sizes; about 25 of them are what is described above.

| What | KB | Where |
|---|---|---|
| **The signs:** what they show and when they change | 23 | 0x1F5AEC, 0x1AFF74, 0x1CBC24, 0x1E472C, 0x1CCF2C, 0x51030C, 0x508B60; the scripts for them (0x243714, 0x24490C, 0x244F38, 0x2451AC, 0x23FC7C with 0x5CB974, 0x240F60, 0x245B90) |
| **Drawing it:** the squares' pictures, where it stands, how it moves and lights up | 16 | the rest of 0x506F30, 0x18E534, 0x18DE44, 0x1AF714, 0x20FAA0 |
| **The map in the pause menu**, with the player's marks | 21 | 0x49D7E4, 0x4966CC, 0x5089BC, 0x4A4138 |
| **The Scan Pulse's wave** over it | 17 | 0x4E9B5C, 0x4E802C, 0x4EB870 |
| **The radar** | 9 | 0x1F4978, 0x1E2FD0 |

Also left out: a square that the HUD has the map show (+0x22B; 0x51002C, 0x51019C), and the scripts' call `minimap.SetScenarioSelected`.

## How it was compared

- **`minimap`:** 300 made-up groups of maps, read by both; then ways across them, step by step, with the ball, the camera, elevators, locks and jumps; what is kept and what
  comes of it; and all squares seen at once. Damaged files only ours is given.
- **`minimap_real`:** the same with the nine maps of the player's dump.
- **`first_level`** counts the squares at the end of its way. That way, step by step, was once given to the original's 0x506F30, too: 11,229 steps, and the same squares after each.
- **`elevator_in_play`:** a ride locks the map, the other level has its own, and a save brings back what both know.
