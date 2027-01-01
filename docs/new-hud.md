# The new HUD

What Samus has, drawn by us in two corners of the view in place of the 3DS's parts ([one-view.md](one-view.md)). `[view] new_hud = true` in [config.md](config.md) brings it; without that nothing of it runs. It reads the game and changes nothing there.

| corner | what | from |
|---|---|---|
| upper left | what she fires now: the beam as a light in its color, or the sign of the missiles that are readied. As the ball her beam is dimmed | her gun part |
| | energy: the two digits, a tank for each hundred, and a bar for the two digits. There is room for ten tanks | the menu's number, as it counts |
| | missiles, Super Missiles, Power Bombs, only those that she can have. The kind that a shot would use up is bright; a number is yellow when she has all that she can carry | the same |
| | Aeion, with what was just used up in red, once she has an ability; its whole length is the most that she can have | the same |
| | the Reserve Tanks that she has, each at the right of what it fills, full or empty | the HUD's signs of them |
| lower left | the cross of the abilities, once she has one: at the top the Scan Pulse, at the left the Lightning Armor, at the right the Beam Burst, below the Phase Drift. The chosen one is filled in yellow while it is ready, one that is on in its own color | the cross's own colors |
| | the Metroid's sign and how many are left | the sign's own colors and lights ([radar.md](radar.md)) |
| | the DNA that she carries, and while a seal is in use its places: as many as it wants, those filled that have got one | the menu's numbers |

- **Everything in the upper corner begins at one edge,** and nothing lies over anything else, whatever she has. `new_hud` tests that at several sizes.
- **Numbers, colors and times are the original's** ([menus.md](menus.md), "The HUD"): they are read each time a picture is made, as they stand in its own HUD then. So a number counts, the energy turns red at a hit, an ability that can't be used blinks and the Metroid's sign pulses as there.
- **It is there when the original's is:** how much of each panel is seen is that panel's own alpha and all of those it lies in, so it goes with menus and scenes, and dims as a message locks the panels. Where our view shows no HUD at all, it shows none either.
- **A seal wants** ten of the DNA at most. Up to five places stand in one row, more in two.

## How it is drawn

`src/upgrades/hud/`: `values` reads the game, `visor` says where everything is, `signs` has the small signs, `canvas` makes triangles of it, `letters` has the letters, `new_hud` puts them together. Only `values` and `new_hud` know the game or the program.

- **Lengths are the design's units:** 1080 are the view's height at a size of 100 percent.
- **Edges are smooth** because each shape has a ribbon around it, one pixel wide, in which it fades. It is made in the window's own pixels each time, so this is so at any size. Bars and lines that lie flat begin and end on whole pixels.
- **Letters** are Saira Condensed, which the setup kit has in the program for its own pages (SIL Open Font License 1.1; the kit's `THIRD-PARTY.md`). Each is made at the size in pixels that it is drawn at, as a text first asks for it, and kept on one sheet. One that the font lacks is its empty box. Digits all take the same room, so a number doesn't jump as it counts.
- **All of it is one draw** over the finished picture, by the program that the game's own HUD is drawn with ([renderer.md](renderer.md)). The sheet goes to the card only as a letter is new.
- Without the letters it can't be shown: the log says so, and the original's parts are used.
