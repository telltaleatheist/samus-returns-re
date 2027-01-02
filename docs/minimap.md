# The map of the lower screen

What the original's map is made of, how it knows where Samus has been, and what of it ours has ([src/game/minimap/](../src/game/minimap/)). Addresses are
the USA release's. All of it was read in the code; what `minimap` and `minimap_real` compare is said at the end.

Ported: its files, where Samus is on it, which squares she sees, and that a save and a checkpoint keep that. So are its signs, its legend and its hidden
ways. How they look and where they are is worked out too (`minimap_drawing`).

## The parts

| Class | What it is | In ours |
|---|---|---|
| `CMinimap`, vtable 0x6E6120, 704 bytes, constructor 0x511D68 | the map in play: one of the pause menu's widgets (+0x550), found by 0x1AE614 and 0x1AE62C. It has the maps of a group of levels (+0x1D4) and shows one (+0x1D8) | `Minimap`, a member of `CIngameMenu`; `g_minimap` |
| `CMinimapScenario`, 0x6E5384, 540 bytes, 0x1B0F20 | one map: its data (+0x134), its grid (+0x13C), ten marks of the player's (+0x1CC) | `MinimapScenario` |
| `CMinimapMark`, 0x6E4EC4, 404 bytes | one of those marks on the screen | not ported: ours has pins of its own ([map-view.md](map-view.md)) |
| `CMetroidRadar`, 0x6E4FEC, 396 bytes | the thing that beeps as a Metroid is near; it looks again at each new square (0x1F4978) | [radar.md](radar.md) |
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

`0x204B2C` sets or takes bit 0. The square then lights up for a step, and its signs change (0x1F5AEC).

## Where she is

Each step of the menus (0x506F30, thirty times a second) asks for the square of a place:

- hers, less 84.656 in height, but for the ball; or
- the camera's, while the map follows it (+0x22A), as the seal is shown; or
- none, while the HUD has it show a square (+0x22B): it is that one (+0x22C, +0x230), and nothing comes to be seen by it; or
- that of the elevator in which she comes into a level (+0x278), and 100 above it.

While she is in the last square, its edges included, she stays in it, also where two overlap. Else the square is worked out from the place (0x1D8C18). If there is none, or she isn't in
it, as squares may be larger or smaller than usual, the eight around it are asked, in this order: right, right above, right below, left above, left below, left, above, below
(0x1EC334). If none has her, the last one stays. If the grid has nothing there, her old column or her old row is tried with the new one of the other.

The map stands still while it is locked (+0x274), as an elevator opens and until the ride is over, and while a level is asked for.

## How it goes to a square and back

As she has enough DNA for the seal, the HUD has the map show that one's square (0x51002C), a while later the seal flashes (0x16B914), and then it goes back to her (0x510704); [alpha.md](alpha.md), "Its DNA", has the times. The way there and the way back take
twice as long as asked for, two seconds each, slowly at both ends (0x1E4B7C). It goes in the same way after the camera (0x51053C). Meanwhile her mark stays where it was. The square of the seal is the first that has a sign of its name (0x18DA68).

What flashes (0x18F484) is a ring about the first sign of that square. It grows from 0.3 to 0.7 of its size, in steps of a twentieth, fades meanwhile, and begins anew three times in two seconds. It begins only if

- the seal is of the same level as that sign, and
- her DNA and what the seal has already are as much as it asks for.

The same is asked, without the sound (0x18C940), whenever a map is shown (0x150980). So the seal flashes from Continue or an elevator on, too, until the map is put away (0x18F2D4). It ends sooner only as she uses a seal (0x50FF88), and then once it is at its faintest.

**The same for a [husk](husks.md):** as a seal shows her where the next Metroid is, the map goes to the square of the husk's sign (0x51019C, 0x18D360), and what flashes there (0x16BD84) is green and about that sign, with the husk's picture in it. Else a husk has no picture on the map. It is there from Continue or an elevator on as well, and ends as that Metroid is met (0x50FF9C). Only one of the two can flash, the seal's first.

In ours the small map does all that ([map-view.md](map-view.md)), and the flash is on the whole one as well.

## The Metroid finder

An amiibo has the pause menu mark the nearest Metroid; in ours a gift bag does it ([gift-bags.md](gift-bags.md)). The code is in `src/game/minimap/minimap_signs.cpp`.

**Which one** (0x4E7034): the nearest of the map that is shown, by the places of the signs, measured from the middle of her mark. Walls and ways don't count. Passed over are

- one whose arena is over, or that is in another cave of its arena just now;
- without an arena, one whose group is turned off, as after its death;
- the Omega Metroid of Area 7 and the Queen, until Samus has met them.

In Area 10 the first larva comes before all others, however far it is. If one is marked already, on whichever map, nothing new is marked.

**The mark** (0x16C32C) is the Metroid's picture where its sign is, and a ring about it like a seal's, but red. It goes on for as long as the map is there. She needn't know the square. The original moves the lower screen's map there (state 23 of the pause menu); ours doesn't need that, as its whole map and the pause menu's always reach as far as the mark. While the whole map holds the game still, the rings go on.

**It is kept** in the section `GAME`: `CurrentMetroidID`, the name of its group, and `CurrentMetroidScenario`, its map. So it stays with a checkpoint and a save, and is there again whenever that map is shown (0x150BD4).

**It goes** as that Metroid is beaten or leaves the cave (0x1F58B0 for one in an arena, 0x204CD4 for a larva), once the ring is at its faintest (0x18F6FC).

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

Any of them stops her. The four sides of a square are 8 right, 4 left, 1 up and 2 down: in the lower half of the byte a wall, and in the upper half a way through there
("Hidden ways").

## What is kept

In the section named after the map: `CellsState`, a byte for each place in the grid, and `MarkersState`, the player's ten marks with three bytes each (column, row, kind). Both are
written only if something has changed (+0x138, +0x139; 0x18D56C). What isn't there, or has another length, is as at the start of a game and is written at once (0x18D72C).

- They are written into the game's own blackboard as the map of another level is shown (0x18F2D4), as a level ends (0x150F94), as another level is asked for (0x18F934), and
  into the board that is saved, with each save and each checkpoint that keeps the game's state (in 0x1802E0).
- They are read back as the maps of a group are read (0x16B604), and as the game goes back to a checkpoint or a save (0x5106AC).
- `<first level>_discovered` in the same section is what the map of the whole world goes by; it is set as the map is first shown (0x150980).

## Signs

A sign is of one entity. What it is comes from its kind (above); this is what it shows, and when. The original keeps that in its pictures on the screen, ours beside each sign (`m_shows`,
`m_is_shown`, `m_is_dim`), so that whoever draws the map only has to look.

**The picture that it begins with** (0x1CBC24, once, as the maps are read) is its kind, but:

- an elevator's is `elevatorfull` if there is a square two above it (below it, if its entity's name doesn't end in "up"), else `elevatorfulllength`; as the map is shown both show the first;
- a half of a door that is neither closed nor asks for a weapon has that of the half across from it, mirrored, if that one asks for a weapon. At the edge of the map it has none.

There, four signs are added that no file has: three for the ball that Arachnus leaves, as it lies where he was beaten, and one for a power bomb in `s070_area7`.

**It changes only on the map that is shown**, and only in a square where she has been or that was scanned (0x1F5AEC): all of them as the map is shown (0x16A954), and one square's as she comes into it,
as what is in it changes, or as a script says so. In a square that was only scanned, doors aren't shown. By kind:

| What | It shows | It isn't shown |
|---|---|---|
| a tank (0x1CD118) | `itemdisabled` once taken. Before: `itemenabled` until she was in the square, then its kind; one behind a block (number 5) only once that broke | |
| an ability (0x1CD418) | its kind; once she has it `itemdisabled`, or `spenergycloud` for one that is told from the others (`itemspherehspec`) and gave her the first Aeion ability | Space Jump before the chase is over, the power bomb before the boss of `s070_area7` is beaten, the stolen one after the theft, the ball but where it lies |
| a door with a cover, or for a charged shot (0x1CAA80) | its kind; a plain door once the blackboard has its `_dead`, with the half across | |
| any door with a text (0x1E3FCC) | | once the level's section has that text as true; with it goes the half across |
| an elevator | dim until she has been there, or at its other end | |
| a teleporter | `teleporter` once two are known, before that `teleporteroff` | |
| a Metroid (0x1CB8CC) | `Metroid_A`, and `Metroid_B` once its arena is empty or, without an arena, it is gone | until it was found (`_discovered`), which happens as its fight begins, by the sign for a Metroid nearby (0x1F6750, [radar.md](radar.md)); one that flees to another cave has to be found again ([arenas.md](arenas.md)) |
| a seal (0x1CB700) | `systemmechdna` for the one that she needs DNA for, else `systemmechdnaoff` | |

**An ability that still lies there has a light over its sign,** the picture `itemsphereicon`, three squares wide (0x1CEFCC, 0x1CF27C). The original makes four of them with the map (0x18E534), and no map has more than three abilities.

The two looks of an item have two more each, `...heat` and `...poison`, for a square in the heat (looks 2) and one in a pool's poison (4, and 8 for a level's second pool). Which pool is there is found
as the map is shown and as one goes down (0x16BF5C). One that isn't shown yet for want of a player stays as it was.

**A pool that goes down** (0x509054, 0x4E7D78) loses its color row by row, from the top down. In Area 4 and Area 7 the second pool takes the first one's place, and its squares get the color from the bottom up at the same time. Nothing happens in
the first half second; the rows have the same share each of the rest but for the last half second. A square changes at the map's next step, with its items, and doesn't flash. One that she doesn't know of is passed over. The original has the squares of each
row written out, for each of the ten pools. Ours takes them from the map: they are those whose poison differs before and after. Both come to the same squares in the same order, but for ten places that the original names and where the map has none.
In ours this isn't seen in play so far: each pool that was looked at (Areas 1, 7 and 9) goes down in the seal's scene, in which our map is away. With the map open it was seen only as a pool was made to go down.

**Who says that something changed:** a door that opens (0x32C99C, 100 to each side of its middle and 100 above), a cover that breaks (0x3C6E08; first the side of the hit, and if she has been there only that;
0x413FD4 only that), an item that is taken (0x3AC77C) or uncovered (0x1ABD74), a seal that begins or ends (0x47813C).

## The legend

The blackboard's section `Legend` has a number for each sign: 1 once it was on the map, 2 once she knows what it is, -1 if she used it before it was on the map (0x508B60, plain doors only).
0x1E472C sets them: items are known once taken, doors once opened, stations once used. Doors are there by their right half alone. A door that opens where she hasn't been is known only if it was on the map (0x51030C).

## Hidden ways

A way that a block hides has the bit of its side in both halves of its square's walls. A square with any bit in the upper half has one of sixteen pictures, by which of its ways are open (`m_ways`).

- **Without a wall** a way is open once she was in one of the two squares.
- **With one** it opens as a block breaks that says so (its +0x39; 0x180FC4), as a door opens that stays open, or by a script (0x4E67F0). That is kept in the map's section, `secretX<column>Y<row>ID<walls>`, a number (0x1AFF74).

The original mistakes up for down in the first of these: for a way without a wall that goes up it opens the one in the square below, and the other way around. Ours does the same. In the game's own maps the wrong square never has a picture for it.

## What scripts can do

Ported: `LockSamusOnMinimap`, `UnlockSamusOnMinimap`, `MinimapOnLevelStartUsingElevator`, `CurrentMinimapVisitAllCells`, `SpecifiedMinimapVisitAllCells`,
`CurrentMinimapVisitAndScanAllCells`, `UpdateCurrentMinimapCellIcon`, `UpdateSpecifiedMinimapCellIcon` (a square's items), the same two with `State` (all its signs), `MinimapUncoverSpecifiedCellSecretRight`
and `Left`, `GetMinimapAreaGameProgress` (how many of a map's tanks were taken, from 0 to 1; no script of the game calls it), and `ScanVisitDiscoverEverything`, which only the menus for testing call. `CurrentMinimapVisitAndScanAllCells` marks a map that isn't shown without keeping it, as the original does.

## How it is drawn

Where ours shows it, and when: [map-view.md](map-view.md).

`map_pictures` ([minimap_drawing.h](../src/game/minimap/minimap_drawing.h)) gives all of the map that is shown as a list of pictures, in the order they lie on each other. All are on one texture, `texturehud`, 512 by 256.
Places and sizes are parts of the lower screen, as the original counts them, from the map's upper left corner; whoever draws the list may put it anywhere, in any size.

**The squares** (0x16A454, 0x16A700) are 10 by 10 pixels, 0x511D68's 0.03125 and 0.041666; the highest row is at the top. In the original they are one widget, a grid of small pictures.

- **Which picture** (0x1AEFE0): one of 16 by its walls (the table at 0x6C85C4; ways that a block hides count as walls), in three sets: poisoned, hot, usual. Squares that look 4 or 8 are of the poisoned set only while that pool has poison. A square she
  doesn't know is the faint grid's.
- **Its color** (0x1AF148): white; six tenths of it where the Scan Pulse saw what she hasn't been in. While a square lights up it is brighter, or comes and goes ("The Scan Pulse").
- The original hands on a quarter of each color (0x6C841C), as all menus do; the console multiplies it by four again.

**The signs** (0x1CBC24, 0x16A954) are in the middle of their square, by the size of their first picture. A door is three tenths of a square to its side. An elevator that goes up begins a square higher, one that goes down a square lower; one
with nothing at its other end is a line two screens long, 0.0125 wide. The place stays when a door gets another picture. Elevators and hidden ways lie lowest, then doors, then the rest.

- **Their color** is their square's (0x1AF310). It goes from sign to sign until one has no picture, a husk for instance; those after it stay as they were made, white.
- So an elevator's dimness is never seen for long: each time a square is colored, that takes its place.

**A way that a block hid** (0x1AF310) has one of 16 pictures by what is open, `secret0000` to `secret1111`, in the color of the lines of its square's set (0x7C418C, 0x7C419C, 0x7C41AC).

**The player's pins:** see "Pins".

**Her own mark** (0x511B24, 0x506F30) is three squares wide around the one she is in, above all else, and comes and goes in two thirds of a second each way, down to a tenth.

## Pins

The player can mark places on a map. In the original that is the pause menu's state 17 (0x47D8C8, 0x481184): the pins are dragged from the lower edge of the lower screen to the map, and back to take them away. The rules are ported and compared, the dragging isn't; ours does it with a cursor and a list ([map-view.md](map-view.md), "The cursor and the pins").

- **Five kinds, one picture** (`Marker_A`) in five colors: red, green, yellow, light blue, blue (0x794C14 to 0x794C54). A kind's byte is 0x80 and one bit of the lowest five.
- **Ten on each map**, of all kinds together (0x4E6794 counts those that are left). A new one takes the first free place (0x4EDE94).
- **One is bound to a square**, not to a point, and there is one in a square at most. It may lie in any square that she has been in or that was scanned (0x489134). One that only lights up under the Scan Pulse doesn't count.
- **It is drawn** half a square above its own, for its tip to be in the middle (0x18D000), over the signs and under her own mark.
- **All of a map's at once** go by a button that asks first (0x4E5DA0); it is dark while there is none. With none left to place, the five are dark.
- **A slip that no map shows:** a free place says column 0 and row 0, and is taken for a pin in that square (0x4E6750), so none could be put there. No map of the game has a square there.

## The Scan Pulse

A list has the squares that light up (+0x154), each with its seconds and whether anything was known of it before. One square may be there more than once.

- **As the pulse charges** (0x4E802C) the 81 squares around her are put into it, up to four away to each side, with 0.15 seconds for each square of distance, and their state goes up by 8. Nothing happens if she is within four squares of the map's edge.
- **If she comes to another square meanwhile** (0x4E9B5C) they are taken back (0x4EB870) and sent out from there. In the original that writes past the map near its edge; ours passes over what lies outside.
- **As the pulse goes off** (0x4E7EA8) the state goes down by 4, and now the seconds count: a square whose time is over is known as shown (bit 1), and lights up for 0.55 seconds less what it was late (0x4EF484). So the light runs outward. While a pool goes down it runs a little faster, 0.5 seconds in place of 0.55.
- **A pale square lies over those 81** (0x508A5C, 0x508C7C, 0x18F3F0). It goes with her while the pulse charges, and stays about the square where that ended until the blocks are hidden again. It is white and very faint: within 0.3 seconds it comes to 0.085 of full, goes back and forth
  between that and 0.025, and is gone 11.4 seconds after it began.
- **Broken off** (0x4EB7FC) they are what they were.
- **While the pause menu is open** nothing lights up (0x49EF60, 0x50867C): the wave's clock is kept, every light ends and the pale square is hidden. As play goes on the wave is sent out anew from where she is, with that clock (0x492E30, 0x4EBDE8). If anything else comes in place of the HUD (0x49E3F4), such as the page of a new item or ability, the wave is over for good, and the squares that it hadn't come to aren't known. Those two pages would keep the clock as well (0x47281C, 0x4967E4), but there is none left to keep.
- **As another map is shown** (0x150980, 0x150F94) the lights of the one before stay as they are in it: only the wave's clock is its own.

## What is left

About 107 KB in all, by the functions' sizes; about half of them are what is described above.

| What | KB | Where |
|---|---|---|
| **How it moves** on the lower screen, but for the way to a square and back: its edges, and the touch | 11 | the rest of 0x506F30, 0x16B774, 0x18EFFC |
| **The map in the pause menu**, of which ours is its own ([map-view.md](map-view.md)) | 21 | 0x49D7E4, 0x5089BC |

Also left out: the scripts' calls
`minimap.SetScenarioSelected` and `SaveCurrentScenarioGameWithAllPreviousMapsCellsVisited` (0x245B90).
The sign of the ball that Arachnus leaves is chosen when the camera of his death is done (0x37DBA8), in `src/game/world/arachnus.cpp`.

## How it was compared

- **`minimap_pins`:** pins placed, removed and asked for in random order on 40 made-up groups of maps, with none, some and all ten there, and where one may lie, by the original's own lines in the middle of 0x489134; each one's color, size and place as well.
- **`minimap`:** 300 made-up groups of maps, read by both; then ways across them, step by step, with the ball, the camera, elevators, locks and jumps; what is kept and what
  comes of it; and all squares seen at once. Damaged files only ours is given.
- **`minimap_real`:** the same with the nine maps of the player's dump.
- **`minimap_signs`:** about 180 made-up maps with a made-up blackboard and inventory, shown by both, and then all that can happen to their signs: squares seen and updated, doors, covers, items, blocks, seals, pools and the scripts. After each
  every sign, every way and the blackboard are compared. **`minimap_signs_real`:** the same with the nine maps of the player's dump.
- **`minimap_pool`:** each of the ten pools goes down twice on the maps of the player's dump, step by step, in 2 to 12 seconds, with what she knows of the map made up: which squares have its color after each step, and with each row what every sign shows.
- **`minimap_wave`:** the Scan Pulse on made-up maps, step by step: what every square's state is, how it lights up, and the pale square's place, size and alpha. It is also paused, and goes on with or without a step of hers between.
- **`minimap_shown`:** one map put away and another shown, 200 times on made-up groups of maps: what is kept, what is taken back, and what is over by it. Each condition is met both ways often enough or is named with why not.
- **`pulse_and_pause_in_play`:** in the first level START is pressed in the midst of a Scan Pulse: the squares wait under the menu and go on after it. The pages of a new item and of a new ability end it for good.
- **`minimap_drawing`**, **`minimap_drawing_real`:** the color and the picture of every square, the color of every way and sign, and where all of them are, on made-up maps and on the nine of the player's dump, in all states; and her mark's color and place
  as time goes. Then the map goes to a seal or after the camera and back, step by step, while she goes on: where it looks, her mark, and the flash with its size, its color and its place, and whether there is one, until it ends; and the same for a husk, with its picture. Where the light over an ability lies is the original's own number. The pictures' sizes are made up; with them the original works out the places itself.
- **`metroid_finder`:** some 800 made-up maps with their Metroids, arenas and blackboard: which one is found from where she is, what is written, where the mark is and how it flashes step by step, and that it goes with that Metroid and with no other. **`metroid_finder_real`:** the same with the nine maps of the player's dump.
- **`metroid_finder_in_play`:** in Area 3 a Gamma Metroid is marked, on the small map, the whole one and the pause menu's; the mark stays through a save, goes as the Metroid flees, and a second one goes as it dies. `larvae_in_play` has the same for the first larva.
- **`doors`** has what a door for a charged shot keeps for the map.
- **`first_level`** counts the squares at the end of its way. That way, step by step, was once given to the original's 0x506F30, too: 11,229 steps, and the same squares after each. So were the 162 things of that way that change signs, with the blackboard of
  that moment: all signs were the same after each.
- **`elevator_in_play`:** a ride locks the map, the other level has its own, and a save brings back what both know.
