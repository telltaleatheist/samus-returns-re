# The wider view

The 3DS's upper screen is 400 by 240 points, 5 to 3. Ours is 426 by 240, as near to 16 to 9 as whole points get: 13 points more of the world at each side, nothing stretched, nothing larger or smaller. `[view] wide = false` in [config.md](config.md) brings 5 to 3 back; so does `[view] one = false`. It is ours, not the original's (`src/game/graphics/beside_view.h`).

**The rules keep 5 to 3.** What the game asks of its view (is this creature on the screen, may it sleep, does this effect go on) is answered for the 400 points as before. What only the wider view has is drawn and nothing else: it isn't marked as seen, takes no step and draws no random number.

## How it is drawn

- **What is at the sides** is found by a second test, with the camera's left and right planes further out. Models, lights and the scenery that stands in many places come from it. They are put after all others, so that where there is room for so many only, these are the ones left out. They are put in the order of drawing apart from the others, too: the original's sorting would else turn round some that are equally far, which shows in what is see-through.
- **The projection** is made wider as it is told to the renderer. The camera's own matrices stay.
- **A material keeps its settings from its first draw on.** One that is drawn first at the sides forgets them after the draw, so that it is kept when the original would.
- **Pictures over the view** (messages, the title) stay in the middle 400 points. A fade covers all of it, and so does the black that the menus lay over the upper screen, as in a pause.
- **The pictures of the story** before a new game keep their width. The two sides are black, or the title's scene would show there.
- **The HUD and the small map** are placed from the view's edges, so they are further out by themselves.

## What stands still at the sides

In the 13 points at each side, as long as no part of it is in the 400:

- a creature is where it is off the screen in the original: asleep, or with a step now and then;
- a model's animation rests;
- an effect (smoke, sparks, a shot's light) isn't seen at all. It comes into view at the 3DS's edge.

## Tests

- **`wide_view`** plays three levels with the same keys, once with either view, and compares after each step every actor, what the camera is said to see, the camera and the game's next random number. It also checks that what the 3DS shows is drawn at the same place in the wider view, and that a fade covers all of it.
- **`pictures_on_stages`** has the graphics card draw one picture over the whole upper screen and looks at the sides.
- Looked at by eye: the first level played through, the menus, and both ends of the rooms of the first three levels. The rock and the dark around the rooms go on at the sides.
