# The new HUD

What Samus has, drawn by us in two corners of the view, and a small map in a third, in place of the 3DS's parts ([one-view.md](one-view.md)). It is there by default; with `[view] new_hud = false` in [config.md](config.md) nothing of it runs. It reads the game and changes nothing there.

| corner | what | from |
|---|---|---|
| upper left | what she fires now: the beam as a light in its color, or the sign of the missiles that are readied. As the ball her beam is dimmed | her gun part |
| | energy: the two digits, a tank for each hundred, and a bar for the two digits. There is room for ten tanks | the menu's number, as it counts |
| | missiles, Super Missiles, Power Bombs, only those that she can have. The kind that a shot would use up is bright; a number is yellow when she has all that she can carry | the same |
| | Aeion, with what was just used up in red, once she has an ability; its whole length is the most that she can have | the same |
| | the Reserve Tanks that she has, each at the right of what it fills, full or empty | the HUD's signs of them |
| lower left | the cross of the abilities, once she has one: at the top the Scan Pulse, at the left the Lightning Armor, at the right the Beam Burst, below the Phase Drift. The chosen one is filled in yellow while it is ready, one that is on in its own color. While the button is held that ends them all, a red cross grows out between them, as there | the cross's own colors |
| | the Metroid's sign and how many are left | the sign's own colors and lights ([radar.md](radar.md)) |
| | the DNA that she carries, and while a seal is in use its places: as many as it wants, those filled that have got one | the menu's numbers |

| upper right | the small map, in the same style ("The small map", below) | the game's map |

- **Everything in the upper corner begins at one edge,** and nothing lies over anything else, whatever she has. `new_hud` tests that at several sizes.
- **Numbers, colors and times are the original's** ([menus.md](menus.md), "The HUD"): they are read each time a picture is made, as they stand in its own HUD then. So a number counts, the energy turns red at a hit, an ability that can't be used blinks and the Metroid's sign pulses as there.
- **It is there when the original's is:** how much of each panel is seen is that panel's own alpha and all of those it lies in, so it goes with menus and scenes, and dims as a message locks the panels. Where our view shows no HUD at all, it shows none either.
- **A seal wants** ten of the DNA at most. Up to five places stand in one row, more in two.

## What moves

It goes by the game's steps, 30 a second, and stands still while the game's time does: in a pause, under a menu, with the whole map open. `[new_hud] motion = false` holds all of it still.

| what | when | how long, in seconds |
|---|---|---|
| the core breathes, and its ring turns | always | 2 for a breath |
| a light runs through the bar of Aeion | always, while there is some | one each 5 |
| the energy turns red and shakes | a hit, as in the original; it shakes by none that the original doesn't shake at | 0.5, the original's |
| the cross of the abilities shakes | a blow takes them from her, as in the original | 0.5, the original's |
| a red trail stays behind in the energy's bar, and then follows | energy is lost | 0.35, and then quickly |
| a tank breaks off in two halves; one fills from below | the number passes a hundred | 0.6, 0.5 |
| the core flashes | a shot of the beam | 0.25 |
| the sign of the missiles jumps, also in the core | one is fired | 0.2 |
| the core's color glides to the next one, and the beam's name stands below the corner | another beam | 2.2 for the name |
| the yellow glides to another ability, which grows for a moment, and its name stands below the DNA | another one is chosen | 2.2 for the name |
| the DNA's sign, or a place of the seal, grows and shines | one more | 0.8 |
| the digits pulse in red | no full tank is left and less than 30 energy (`low_energy`) | 0.41, one tone of the game's alarm |
| all corners stay behind a little, 7 units at most | she runs, jumps or falls | |
| the lower corner goes up, and down again after it | a lesson's window is at the bottom | |

- **The names** are in the game's language: an ability's is the game's own text, a beam's is ours (`game.HUD_BEAM_...` in `shared/strings.csv`), as the game only has sentences about those. It is in capitals, those of Greek and Russian too, and without the mark `#G#` that the Spanish name of the Lightning Armor ends with in the game's file.
  One with a letter that our font lacks isn't shown, as an ability's in Japanese, which the US copy can't be played in anyway ([texts.md](texts.md), "A language without its fonts"). With a table of the player's own, letters that the font lacks come from the same free font as in the game's texts ([texts.md](texts.md), "Letters that the game never had"), as high and as thick as the others.
- **An ability's name doesn't dim** with its corner: it is there for two seconds, as she chose it, and often in a fight. It has a dark ground of its own then.
- **`motion`** (`src/upgrades/hud/motion.h`) sees how the values change from one step to the next and says how far each part is moved; `visor` draws it so. It knows nothing of the game.
- **The alarm** (0x16A0A8) is the original's sound below 50 energy, with a second one below 25. Both files have 6,561 samples at 16,000 a second and are begun again at once, so a tone comes every 0.41 seconds. The HUD counts from when the energy goes below 50,
  and its red is at its fullest in the middle of a tone, where that is the loudest; between two it stays a little red. It doesn't ask the sound player where it is, so the two can be some hundredths of a second apart. The original shows nothing for little energy ([menus.md](menus.md), "Steady harm").
- **A beam that was found in a scene** has its name shown once the HUD is back. Not so after another game was loaded.
- **Without motion** the digits are red with little energy and don't pulse. The red of a hit still comes and goes, a name is there or isn't, and the lower corner is at once above a lesson's window.
- **After a menu, a scene or a loaded game** everything is where it belongs at once: what changed meanwhile isn't shown as if it happened now.

## What the 3DS's HUD has and this hasn't

| there | here |
|---|---|
| the buttons for the beams and missiles that she could touch | only what she fires now, in the core. What a touch did is on buttons ([one-view.md](one-view.md)) |
| the small button for the pause menu | START does it |
| the seal's sign with "4 / 8" | a place for each DNA that it wants |
| the flares of the numbers as they grow, and the Aeion bar's pulse and flare while it fills | the numbers count as there, and are yellow at the most; the bar grows as there |
| an Aeion bar that gets longer with her most | the bar is always as long, and full is her most |
| the light beside the DNA while she takes some out of a Metroid | the sign grows and shines at each |
| a life bar of a boss | there is none there either, as far as the HUD's code is known ([menus.md](menus.md), "The HUD") |

Two things are as on the 3DS though they may look wrong: as she dies the number stays at what she had before the last hit, and during a scene that can be skipped the corners go by themselves, in others at once.

## The small map

With the new HUD the map in the upper right corner ([map-view.md](map-view.md)) is smaller: 16 percent of the view wide and 15 high, about 10 by 5 squares, where the other one is 30 by 34. Its frame, with the cut corner, and its ground are the HUD's, and it is as far from the view's edges. It moves with the other corners.

- **What is in it** is as ever the game's own, with its texture, and so are when it is there, where its middle is and that the map's button opens the whole one. It never grows.
- **Its settings** are `map_width`, `map_height`, `map_zoom` and `map_ground` in `[new_hud]`. They are apart from `[map]`, as a settings file that was written before has that one's values in it. `[map] small = false` takes it away here too. They don't change with `size`.
- **The whole map** has the same frame and ground, but for the one over the pause menu. Its place and its ground's darkness stay those of `[map]`.
- **The squares' size:** 67 percent of the 3DS's 10 points is 20 pixels at 720 lines and 40 at 1440. Smaller ones, 50 percent, show more, but signs of 15 pixels at 720; larger ones, 85 percent, show only 8 by 4 squares.

## The whole map's words

With the new HUD the words on the whole map are in its letters too: what lies under the cursor, the lines that name the buttons, the list of the pins, and the names while a Teleport Station is chosen. So they are smooth at any size, where the game's font was made for the 3DS's small screen.

- **The buttons' signs** are shapes of ours (`src/upgrades/hud/words.cpp`): a disc with A, B, X, Y or one of PlayStation's four, a longer one with L or R, the D-pad's cross, and a disc with four arrows for the stick, whose plain disc in the game's font would look like the circle's here. Any other button is named by letters, as ever.
- **A line with a letter that our font lacks** stays in the game's font, the whole of it, as every line in Japanese. With a table of the player's own that isn't so for the letters that the free font has, such as Greek and Russian ones.
- **The map's own squares and signs,** and the pins' pictures, are the game's.
- A line is as high as in the game's font and mostly shorter. Without the new HUD, and over the pause menu, all is in the game's font.

## When something is behind it

A corner goes down to 35 percent (`behind`) while something is behind it, and comes back after, by the same rule as the small map ([map-view.md](map-view.md), "When a creature is behind it"), each for itself:

| corner | for |
|---|---|
| upper left | Samus alone, so that the energy can be read in a fight; and not at all while she is nearly dead (`low_energy`) |
| lower left | Samus, and a creature that fights her |
| the small map | such a creature, as ever |

## How it is drawn

`src/upgrades/hud/`: `values` reads the game, `visor` says where everything is, `signs` has the small signs, `motion` what moves, `canvas` makes triangles of it, `letters` has the letters, `words` the lines with buttons in them, `new_hud` puts them together. Only `values` and `new_hud` know the game or the program.

- **Lengths are the design's units:** 1080 are the view's height at a size of 100 percent.
- **Edges are smooth** because each shape has a ribbon around it, one pixel wide, in which it fades. It is made in the window's own pixels each time, so this is so at any size. Bars and lines that lie flat begin and end on whole pixels.
- **Letters** are Saira Condensed, which the setup kit has in the program for its own pages (SIL Open Font License 1.1; the kit's `THIRD-PARTY.md`). `shared/setup-theme.json` names them, so another font there changes the HUD too. Each is made at the size in pixels that it is drawn at, as a text first asks for it, and kept on one sheet. One that the font lacks is its empty box. Digits all take the same room, so a number doesn't jump as it counts.
- **All of it is one draw** over the finished picture, by the program that the game's own HUD is drawn with ([renderer.md](renderer.md)). The sheet goes to the card only as a letter is new.
- Without the letters it can't be shown: the log says so, and the original's parts are used.
