# The map over the view

On the 3DS the map is on the lower screen all the time. Here there is one screen, so ours puts it over the game's view, in `src/upgrades/map_view.h`:

- **a small one** in the upper right corner while she plays, with the square that she is in in its middle;
- **the whole one** of the level, or of all of it that she knows, in the middle of the view, on the map's button (M, or the gamepad's back button). It gets as large as its place allows, up to `whole_zoom`.

What is on it, where and in which color is the original's ([minimap.md](minimap.md), "How it is drawn"): `map_pictures` says it and `MapView` draws it, with the original's texture. Only the background and the line around it are ours.
Places and sizes are settings, `[map]` in [config.md](config.md). They are in percent of the view, so they hold for a window of any size. A square is a whole number of pixels wide, so that its lines are all as thick.

## When it is there

| | the small one | the whole one can be opened |
|---|---|---|
| she plays, also in a fight, as she is hit or held by a creature | yes | yes |
| through a door that makes the picture black, until it is light again | yes | no |
| a message that waits for an answer, a menu, a cutscene, another level coming | no | no |
| a station, a ship or an elevator, from her way to its middle until she is free | no | no |
| a scene that takes the controls away (`m_ignores_all`) | no | no |
| the picture goes black, or is | no | no |
| she is dead | yes, until the picture goes black | no |

A cutscene that isn't ported is passed over within one step, and hides the small one for that step.

**The whole one holds the game still.** The main loop asks for no frame of the game until it is closed: no step, no time, no sound that begins. Its own button closes it, and so does B, which goes back in the menus.
What was pressed while it was open isn't shown to the game until it is let go and pressed again, so the B that closes it is no jump. What the game knew as held before and is still held goes on: a charge isn't let go. The sticks count at once
(`PcInput::game_waits`, `game_goes_on`).

## Tests

- **`map_in_first_level`** plays the first level to a door after its first save station, by buttons alone, and says at each place of the table but a cutscene, another level and her death which of the two maps is there. She doesn't move while the whole one is open, and B doesn't make her jump.
- **`pc_input`** has the buttons that are held as it opens and closes, and the settings.
- **`minimap_drawing`** compares what is drawn with the original's.
- Not tested: how it looks. It was looked at in pictures of the first level.
