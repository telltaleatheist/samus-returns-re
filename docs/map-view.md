# The map over the view

On the 3DS the map is on the lower screen all the time. Here there is one screen, so ours puts it over the game's view, in `src/upgrades/map_view.h`:

- **a small one** in the upper right corner while she plays, with the square that she is in in its middle, or on the way to one that the game shows. It is 30 percent of the view wide and 34 high, and shows about 11 by 7 squares, a little larger than on the 3DS;
- **the whole one** of the level, or of all of it that she knows, in the middle of the view, on the map's button (M, or the gamepad's back button). It gets as large as its place allows, up to `whole_zoom`. The same lies between the bars of the pause menu that START opens, where the 3DS has its map ([one-view.md](one-view.md)); there it comes and goes with the menu, and its own button does nothing; the menu's button for the pins gives it the cursor. It is the map of the area that was chosen on the map of the world, if one was ([menus.md](menus.md), "The map of the world"), and her sign is only on her own.

With the new HUD the small one is smaller and has another frame, by settings of its own: [new-hud.md](new-hud.md), "The small map".

What is on it, where and in which color is the original's ([minimap.md](minimap.md), "How it is drawn"): `map_pictures` says it and `MapView` draws it, with the original's texture. Only the background and the line around it are ours.
Places and sizes are settings, `[map]` in [config.md](config.md). They are in percent of the view, so they hold for a window of any size. A square is a whole number of pixels wide, so that its lines are all as thick.

## When it is there

| | the small one | the whole one can be opened |
|---|---|---|
| she plays, also in a fight, as she is hit or held by a creature | yes | yes |
| through a door that makes the picture black, until it is light again | yes | no |
| the pause menu, once it is there | no | it is there |
| a message that waits for an answer, another menu, a cutscene, another level coming | no | no |
| a station, a ship or an elevator, from her way to its middle until she is free | no | no |
| the HUD says that she has enough DNA for the seal, or a seal shows her a [husk](husks.md): the small one goes to that square and back ([minimap.md](minimap.md)) | yes | no |
| another scene that takes the controls away (`m_ignores_all`) | no | no |
| the picture goes black, or is | no | no |
| she is dead | yes, until the picture goes black | no |

A cutscene that isn't ported is passed over within one step, and hides the small one for that step. The small one is gone with the first picture of a scene.

**The whole one holds the game still.** The main loop asks for no frame of the game until it is closed: no step, no time, no sound that begins. Its own button closes it, and so does B, which goes back in the menus.
What was pressed while it was open isn't shown to the game until it is let go and pressed again, so the B that closes it is no jump. What the game knew as held before and is still held goes on: a charge isn't let go. The sticks count at once
(`PcInput::game_waits`, `game_goes_on`).

## The cursor and the pins

The whole map has a cursor, a frame around one square, on hers at first (`src/upgrades/map_cursor.h`). With it the player's pins are placed, by a small list as in Metroid Dread, and not dragged as on the 3DS. What a pin is, how many there can be and where one may lie are the original's rules ([minimap.md](minimap.md), "Pins"), and the save keeps them as the original's does.

- **The stick, the D-pad or their keys** move it, square by square, slantwise too, and on while one is held (`cursor_speed`). It stays in the box around what she knows. A direction that was held as the map opened counts once it was let go.
- **A opens the list** beside the square: the five pins, with how many are left. On a pin it has that one's color chosen; another takes its place, and "Remove this pin" is there too. "Remove all" is there as soon as the map has a pin, and asks first, with no chosen. The colors are dark where none can be placed: on a square that she doesn't know, or with all ten on the map. The frame is gray where A would open nothing.
- **B closes the list first, then the map.** The map's own button closes both.
- **Below the map** stands what lies in the square, by the legend's words, with ??? for what she doesn't know yet, and what the buttons do, with the same small pictures or short names of the buttons as in the menus ([menus.md](menus.md), "Buttons"). An elevator isn't named, as the legend doesn't have it.
- **By the pause menu:** its button for the pins gives the map between the bars the cursor, also that of another area that was chosen on the map of the world. B leads back to the menu.
- **The size** as it opens: a square is at least `cursor_zoom` percent of the 3DS's. A map that doesn't fit then moves along with the cursor. The largest of the game's are, once all of one is known. The buttons below change it.

The list's heading, "remove all" and its question are the game's own texts; the rest is ours, `map.help`, `map.help_more`, `map.no_signs`, `map.pin.1` to `map.pin.5` and `map.remove` in `shared/strings.csv`. **Left out:** the menu's sounds for pins are asked for, but not heard yet, as all of the menus'; the lesson before the first pin, which is about dragging.

## The buttons of the whole map

They are Metroid Dread's. Each is one of our controls by its name ([config.md](config.md), "Controls"), so a player's own button or key for it counts here too. The two lines at the bottom name them for the gamepad that plays, or the keys without one.

| control | what it does |
|---|---|
| the stick, the D-pad | the cursor goes square by square |
| the second stick | the same, 2.5 times as fast (`cursor_fast`) |
| `map_to_samus`, a click of the left stick, or H | back to her square; from another area's map to hers |
| `super_missile` and `ball`, the triggers, or O and U | larger and smaller. ZL and ZR do it too, if they have a button |
| A | the list of pins |
| Y | lights up one kind of sign after another, then none |
| X | the game's map of the world |
| R | the game's page of what she has |
| B, or the map's own | closes it |

- **The zoom** goes by steps of 1.3 times and glides from one to the next in about 0.15 seconds. Held, it goes on. It ends at all that she knows, and at `zoom_most`; on its way it always stops at the size that the map opens with. It is kept until the program ends, for every map as far as that one allows it. The place that the map opens at isn't: that is always hers.
- **Y goes through the kinds in the legend's order.** Each sign of the kind has a white frame that blinks slowly, all else is dimmed, and its name stands at the lower left. A door's two halves are one kind. Only signs count that lie on squares that she knows and that the legend names to her: nothing says what else there is. With none the lower left says so for a moment.
- **X and R leave the map** for the pages of the game's own menu, by the way that START goes, without the pause menu in between (`CIngameMenu::open_page_of_map`). They do nothing while START couldn't open it. B there, and L or START on R's page, lead back to this map, and the game doesn't go on in between. A on an area shows that area's map here, without her on it. Closed, the map is hers again.
- **Over the pause menu** they lead to the same pages, and from there back to the pause menu as ever.
- **A button that is also held for a combination** acts when it is let go, and a zoom by it can't be held; `super_missile` acts at once. A combination's second button does nothing here by itself. So with `lefttrigger+dpright`, the left trigger held and right don't move the cursor.
- While the list of pins is open only the list answers.

With the new HUD the whole map has its frame, ground and letters too ([new-hud.md](new-hud.md), "The whole map's words"); over the pause menu it stays as it was.

## When a creature is behind it

A creature that fights her can be behind the small one: the first Metroid begins its fight there. While one is, the map gives way (`src/upgrades/behind_map.h`): 40 percent of its background, its squares and its line are left (`small_behind` in `[map]`; 100: it never gives way). The mark of where she is stays as it is. It gives way to nothing while the HUD has it show the square of a seal or a husk.

- **Which creature:** a boss while its fight is on; any other that is alive and has her as its target.
- **Where it is seen:** the box around those of its colliders that can be hit, put on the view by the world's camera. The size that a creature has of its own can be much less: 80 for the first Metroid, which is about 240 long. For one that can't be hit just then it has to do.
- **Not to flicker:** it counts from 2 percent of the view beside the map, and as it leaves until it is 5 percent away and half a second is over. The map goes within 8 steps and comes back in 24.

It only looks at the game and changes nothing in it.

## The choice of a Teleport Station

On the 3DS the station to go to is touched on the lower screen: first an area on the map of the world, then a station on the area's map (0x493598, 0x47C024). Here it is chosen on the whole map, by buttons (`src/upgrades/station_choice.h`):

- **It opens as a station asks for it** (`g_station_that_asks`, in the place of 0x499C24) and holds the game still, as the whole map does.
- **The stick or the D-pad goes from one station to the next**, right or down, or to the one before, left or up: area after area, and in an area from the left to the right. Only stations that she found are there, without the one that she stands in. The map is that of the station's area, as far as she knows it, with a frame around the station.
- **A** goes there, **B** stays: the station's script is told as the menu does it (`OnTeleportAccept` with the name and the level, 0x487AC8; `OnTeleportCancel`). What was held as it opened, the A that said yes, doesn't count.
- **The names** of the areas and the line that says what to do are the game's own texts. The line with the buttons is ours, `map.station_choice` in `shared/strings.csv`, with the buttons as the menus show them.

As it closes, the map is that of her level again, and she is on it. **Left out:** the menu's sounds, and the lesson before the first choice, which is about touching.

## Tests

- **`map_pins_in_play`** has the cursor and the list in the first level, by a gamepad and by keys: pins placed, changed and removed, the tenth and an eleventh, all of them at once, kept with a checkpoint and back from it, and the way over the pause menu. Also the buttons: the zoom to both ends, the second stick, back to her, a kind lit and none that she hasn't seen, both pages and back, and another area's map. **`minimap_pins`** compares the rules with the original's.
- **`teleporter_in_play`** has the choice, by the gamepad's buttons.

- **`map_in_first_level`** plays the first level to a door after its first save station, by buttons alone, and says at each place of the table but a cutscene, another level and her death which of the two maps is there. She doesn't move while the whole one is open, and B doesn't make her jump.
- **`map_gives_way`** has the first Metroid in play: the map gives way each time it flies behind it, stays so as it moves along the edge, and is as ever once it is away. It also looks at how much of each part is left, at her mark, and at the setting 100.
- It also has a frame of another look: nothing is drawn in the corner that it cuts off.
- **`pc_input`** has the buttons that are held as it opens and closes, and the settings.
- **`minimap_drawing`** compares what is drawn with the original's.
- Not tested: how it looks. It was looked at in pictures of the first level.
