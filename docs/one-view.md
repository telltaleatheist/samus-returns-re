# One view

The 3DS has two screens and we have one. The upper screen's view is as large as the window allows, and what the game draws on the lower one lies over it (`src/upgrades/one_view.h`). `[view] one = false` in [config.md](config.md) brings the two screens back, one below the other.
The game knows nothing of it: it draws both screens as before, and touches neither rule nor time.

| the game shows | what of the lower screen is seen | where |
|---|---|---|
| play, a scene, a message | the HUD's upper panel: energy, tanks, missiles, and once she has an ability Aeion and the cross of the abilities, which is at the left on the 3DS and below the rest here ([menus.md](menus.md), "The HUD") | the upper left corner; not while the whole map is open, not in a cutscene (it goes by itself in one that can be skipped, as in the original; the 3DS keeps it on the lower screen in the others, where it would lie over the scene here), and not while the picture is black or becomes so, but for a door that does it for a moment: there it stays, as the small map does |
| the title | the line that says what to press | below the game's name, `title_down` |
| a cutscene, once START was pressed | the line that says that START skips it: the game's own text, in which the player's button stands where the 3DS's START has its picture ([texts.md](texts.md), "Buttons") | low in the middle, `skip_down`, but never over the view's edge |
| the files, the story, the pause menu, the questions after her death | all of it | the middle, and the view is darkened under it. Between the bars of the opened pause menu, where the 3DS has its map, lies our whole one ([map-view.md](map-view.md)), and over its corner, as there, what was found in the area. On its other pages our map isn't there. In the legend a row goes out where it would come under a bar |
| an elevator's ride | the map of the world | the upper right corner, on a dark ground of its own; smaller than `ride_size` where the question before the ride would lie under it, and then as small until the ride's end |
| the program's start, a level that loads | all of it | the middle. No level of ours takes a step to load, so nothing of it is seen |

- **Messages** are on the upper screen in the original too, so nothing is done for them.
- **The lower screen's own background** would hide the whole view. It isn't seen (`Background`, `BackgroundLogo`; in play by `m_ground_unseen`), and the view is darkened in its place, coming and going in a quarter of a second.
- **The small map** is a part of its own: [map-view.md](map-view.md).
- **The view is 16 to 9** and shows a little more of the world at both sides than the 3DS: [wide-view.md](wide-view.md). With `[view] wide = false` it is 5 to 3, as on the 3DS, with a bar of 3 percent at each side in a window of 16 to 9.
- How the lower screen's picture is put over the view: [renderer.md](renderer.md), "The window".

## Tests

- **`first_level`** and **`map_in_first_level`** compare at each step what lies over the view, and how dark the view is under it, with places worked out by hand, and name what came one after another (`came` in their lines): the title, the files and the story, the whole map, doors, the pictures that go black, and both ends of an elevator's ride.
- **`settings_renderer`** has the see-through touch screen: half hidden, light that is added, hidden, and nothing drawn (graphics card).
- **`cutscene_skips_in_play`** has the place of the line about START.
- **`pc_input`** has the settings.
- Not tested: how it looks. It was looked at in pictures of the first level.
