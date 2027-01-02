# One view

The 3DS has two screens and we have one. The upper screen's view is as large as the window allows, and what the game draws on the lower one lies over it (`src/upgrades/one_view.h`). `[view] one = false` in [config.md](config.md) brings the two screens back, one below the other.
The game knows nothing of it: it draws both screens as before, and touches neither rule nor time.

| the game shows | what of the lower screen is seen | where |
|---|---|---|
| play, a scene, a message | the HUD: its upper panel with energy, tanks, missiles, and once she has an ability Aeion and the cross of the abilities, which is at the left on the 3DS and below the rest here; and below the panel, at the right of the cross, what the 3DS has at the bottom of its screen: the DNA that she carries, with how much the seal in use has got, and under it the Metroids that are left ([menus.md](menus.md), "The HUD") | the upper left corner; not while the whole map is open, not in a cutscene (it goes by itself in one that can be skipped, as in the original; the 3DS keeps it on the lower screen in the others, where it would lie over the scene here), and not while the picture is black or becomes so, but for a door that does it for a moment: there it stays, as the small map does |
| the title | the line that says what to press | below the game's name, `title_down` |
| a cutscene, once START was pressed | the line that says that START skips it: the game's own text, in which the player's button stands where the 3DS's START has its picture ([texts.md](texts.md), "Buttons") | low in the middle, `skip_down`, but never over the view's edge |
| the credits | nothing, but the same line once START was pressed, where that can end them. The 3DS has a blue ground with the game's sign on its lower screen, all the while | as in a cutscene, `skip_down` |
| the files, the story, the pause menu, the questions after her death | all of it | the middle, and the view is darkened under it. Between the bars of the opened pause menu, where the 3DS has its map, lies our whole one ([map-view.md](map-view.md)), and over its corner, as there, what was found in the area. On its other pages our map isn't there. In the legend a row goes out where it would come under a bar |
| an image or a piece of music of the gallery | the button to go back, and its number between two arrows | small at the bottom, next to each other on a dark ground of their own, so that the image is seen. They fade out when nothing is pressed for 2.5 seconds (`[view] image_bar`), and are there again with any press and with another image; while quarters open they stay away. Over the gallery's music they always stay. The 3DS has a title and frames around them, which aren't seen |
| an elevator's ride | the map of the world | the upper right corner, on a dark ground of its own; smaller than `ride_size` where the question before the ride would lie under it, and then as small until the ride's end |
| the program's start, a level that loads | all of it | the middle. No level of ours takes a step to load, so nothing of it is seen |

- **The HUD is ours by default:** `[view] new_hud = true` draws the same things in two corners in place of the 3DS's parts: [new-hud.md](new-hud.md).
- **Messages** are on the upper screen in the original too, so nothing is done for them.
- **The lower screen's own background** would hide the whole view. It isn't seen (`Background`, `BackgroundLogo`; in play by `m_ground_unseen`), and the view is darkened in its place, coming and going in a quarter of a second.
- **The small map** is a part of its own: [map-view.md](map-view.md).
- **The view is 16 to 9** and shows a little more of the world at both sides than the 3DS: [wide-view.md](wide-view.md). With `[view] wide = false` it is 5 to 3, as on the 3DS, with a bar of 3 percent at each side in a window of 16 to 9.
- How the lower screen's picture is put over the view: [renderer.md](renderer.md), "The window".

## What a touch did

In play (state 2 of its menu) the lower screen was touched for what no button of the 3DS does. "Button" is one of ours that reaches it today: the controls `ball`, `super_missile`, `switch_beam` and `grapple_beam` ([config.md](config.md), "Controls").

| touched | what it did | address | ported | button |
|---|---|---|---|---|
| the map, in the left 70 percent of the screen | Samus becomes the ball, as two pushes down ask for it; the ball becomes Samus, upright where there is ground, in place of the crouch that a push up gives. Not in a cutscene, while her input is ignored, or as the ball holds on to a wall | 0x510748, a tap on the map (vtable +0x80 of `CMinimap`) | yes | `ball`: L2 |
| the map, dragged | it moves under the finger | 0x50845C, 0x50FD4C, 0x508274 | no | the second stick moves it (0x49D7E4). Ours has a map of its own ([map-view.md](map-view.md)) |
| the first weapon button | the main beam; while R is held, the missiles | 0x4901DC | yes | `switch_beam`, a click of the right stick; R1 |
| the second one | the Ice Beam; while R is held, the Super Missiles | 0x490390 | yes | `switch_beam`; `super_missile`, R2 held |
| the third one | the Grapple Beam, not while R is held | 0x490544 | yes | `grapple_beam`, on G and on no button of a gamepad |
| a fourth one | the same as the first. When it is shown isn't checked | 0x490720 | no | the same |
| a weapon button that is chosen already | it blinks, with a sound | 0x491260 | the blink's function, not from here | none |
| the small button for the menu | the pause menu | 0x4851F0 | no; START's way is (0x488C34) | START |

- **Every touch needs** the play's state and panels that aren't locked, as they are under a message; the weapon buttons also that no other state is coming and that the Grapple Beam isn't drawing her, which keeps the gun from changing (+0xDB of it).
- **Our buttons go the same ways** (`src/game/menus/touch_in_play.h`, `src/upgrades/lower_screen_buttons.h`), so the game's rules decide what comes of them: without the item nothing happens.
- **R2 is R with the second button touched.** While it is held her input part hears R, and as soon as the missiles are ready the Super Missiles are chosen; when it is let go the missiles are chosen again, so that R1 is theirs alone. Without Super Missiles, and as the ball, it does nothing.
- **The click is the game's own action `SwitchGun`,** which has a button that the 3DS doesn't have ([input.md](input.md)). It goes to the next group of beams that she has: the main beam, the Ice Beam, the Grapple Beam and around. While missiles are ready it goes through those.
- **The Grapple Beam's gun** comes into her hand by its button, and by itself as she aims at what it takes hold of. The fire button sends the beam off ([grapple-beam.md](grapple-beam.md)).
- **What the HUD shows of it:** which kind of missile a shot would use up is marked ([menus.md](menus.md), "The HUD"). What she fires is shown by the button of the 3DS that is lit, small and left of the missiles, once she has a beam besides the main one: the beam, and while missiles are readied their picture. With the main beam alone nothing is shown; the new HUD shows it from the start ([new-hud.md](new-hud.md)). As the ball it is dimmed, as on the 3DS. The other buttons are only on the lower screen as the 3DS has it.

## Tests

- **`first_level`** and **`map_in_first_level`** compare at each step what lies over the view, and how dark the view is under it, with places worked out by hand, and name what came one after another (`came` in their lines): the title, the files and the story, the whole map, doors, the pictures that go black, and both ends of an elevator's ride.
- **`settings_renderer`** has the see-through touch screen: half hidden, light that is added, hidden, half faded, and nothing drawn (graphics card).
- **`cutscene_skips_in_play`** has the place of the line about START.
- **`pc_input`** has the settings.
- **`lower_screen_in_play`** presses each of the buttons in "What a touch did", on a gamepad and on the keyboard: without the items, with them, as the ball, on the whole map, in the pause menu and while her input is ignored. R2 fires a real Super Missile. The functions for the touches were read, not compared with the original's.
- Not tested: how it looks. It was looked at in pictures of the first level.
