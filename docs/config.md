# Settings, text and the player's folder

## The folder

What belongs to the player goes in one folder, chosen in this order:

1. `--write-dir <folder>`
2. the `MSR_WRITE_DIR` environment variable
3. the user's own folder for the program, `MSR`, where SDL puts it: `~/Library/Application Support` on macOS,
   `~/.local/share` (or `XDG_DATA_HOME`) on Linux, `%APPDATA%` on Windows

With `MSR_NO_USER_FOLDERS` set to anything, the third is refused. Test runs set it, so one that forgets to name a folder
fails instead of writing among a player's files.

## Settings

`settings.toml` in that folder. The program writes a commented one when there is none, and people edit it by hand:

| Setting | Default | What |
|---|---|---|
| `[game] dump` | `''` | the player's dump, as a full path. `--dump` and the page of the first start change it once the dump is found to be right |
| `[game] language` | `'english'` | the language of the game's texts: `'english'`, `'french'`, `'german'`, `'italian'`, `'spanish'`, `'dutch'` or `'japanese'`. Your copy of the game must have the letters for it; if it hasn't, the game says so in its log and goes on in English, or in the first language that it can show. The US cartridge has all of them but Japanese's. Or the name of a column that the player has added to `texts.csv` ([translating.md](translating.md)) |
| `[video] vsync` | `true` | each picture waits for the screen's refresh. Nothing reads it until the program has a window |
| `[video] bloom` | `true` | bright things glow, as on the 3DS ([graphics.md](graphics.md), "The finished picture") |
| `[sound] ahead` | 70 | how much of the sound is ready before it is heard, in milliseconds, 45 to 500 ([audio.md](audio.md), "Mixing in the step"). More helps if it crackles; with less it comes sooner |
| `[sound] all`, `music`, `effects` | 100 | how loud the game is, and in it the music and all the rest, in percent, 0 to 100 ([audio.md](audio.md), "How loud the player wants it"). The pause menu's options and those of a file at the title change them too: Y there |
| `[messages] across`, `down` | 0 | how far the window with a message that teaches something is moved from the original's place, to the right and down, in percent of the view, -100 to 100 |
| `[messages] size` | 100 | how large that window and its text are, in percent, 25 to 200. The middle of its lower edge stays |
| `[map] small` | `true` | the small map in the upper right corner while you play is there ([map-view.md](map-view.md)) |
| `[map] small_width`, `small_height` | 30, 34 | how large it is, in percent of the view's width and height, 5 to 100 |
| `[map] small_across`, `small_down` | 2, 3 | how far it is from the view's right and upper edges, in percent, 0 to 95 |
| `[map] small_zoom` | 110 | how large its squares are, in percent of those on the 3DS, 25 to 400 |
| `[map] small_ground` | 55 | how much its background hides of the game, in percent, 0 to 100 |
| `[map] small_behind` | 40 | how much of it is left while a creature that fights her is behind it, in percent, 0 to 100. 100: it never gives way |
| `[map] whole_width`, `whole_height` | 92, 90 | how large the whole map is, in percent of the view, 20 to 100 |
| `[map] whole_zoom` | 160 | how large its squares get at most, to fill it, in percent of those on the 3DS, 25 to 400 |
| `[map] whole_ground` | 88 | how much its background hides of the game, in percent, 0 to 100 |
| `[map] cursor_zoom` | 60 | how large the whole map's squares are at least, to point at them, in percent of those on the 3DS, 25 to 400. Where the map doesn't fit then, it moves along with the cursor |
| `[map] cursor_speed` | 12 | how many squares its cursor goes in a second while a direction is held, 1 to 30 |
| `[map] cursor_fast` | 30 | the same with the second stick, 1 to 30 |
| `[map] zoom_most` | 240 | how large the whole map's squares get as you zoom in, in percent of those on the 3DS, 25 to 400 |
| `[map] list_height` | 6 | how high a row of the list of pins is, in percent of the view's height, 3 to 12 |
| `[view] one` | `true` | the game's view fills the window and what was on the 3DS's lower screen lies over it ([one-view.md](one-view.md)). `false`: both screens, one below the other |
| `[view] full_screen` | `false` | `true`: the game fills the whole screen. `false`: it is in a window. Alt + Enter changes it at any moment, and on a Mac Cmd + Ctrl + F and the window's green button too; so does DISPLAY in the setup menu. The way it is left is kept here ([renderer.md](renderer.md), "The whole screen") |
| `[view] wide` | `true` | with one view: it is as wide as 16 to 9, with a little more of the world at both sides ([wide-view.md](wide-view.md)). `false`: 5 to 3, as on the 3DS |
| `[view] hud` | `true` | energy, missiles, Aeion, and the counters of DNA and Metroids are seen while you play |
| `[view] new_hud` | `false` | `false`: these as the 3DS draws them. `true`: the new ones, drawn by this program in two corners ([new-hud.md](new-hud.md)); `hud_size`, `hud_across` and `hud_down` then count for nothing |
| `[view] hud_size` | 75 | how large they are, in percent of their size on the 3DS beside a view as high, 25 to 200 |
| `[view] hud_across`, `hud_down` | 1, 2 | how far they are from the view's left and upper edges, in percent, 0 to 95 |
| `[view] menu_size` | 100 | how high a menu is, in percent of the view's height, 25 to 100 |
| `[view] menu_ground` | 70 | how much of the view is hidden under a menu, in percent, 0 to 100 |
| `[view] title_down` | 82 | where the title's line that says what to press is, from the view's upper edge, in percent, 5 to 95 |
| `[view] skip_down` | 88 | where the line that says that START skips a cutscene is (with your own button for START in it), from the view's upper edge, in percent, 5 to 95 |
| `[view] image_bar` | 25 | how long the bar with the number over an image of the gallery stays after a press, in tenths of a second, 0 to 600. 0: always |
| `[view] ride_size` | 45 | how high the map of the world is as an elevator rides, in percent of the view's height, 10 to 100 |
| `[view] ride_across`, `ride_down` | 2, 3 | how far that map is from the view's right and upper edges, in percent, 0 to 95 |
| `[view] sharpness` | 0 | how sharp the game is drawn: so many pixels for each of the 3DS's, across and down, up to 12. 0: as many as the window has room for. That is 4 at most when the game starts, and up to 9 some seconds later if the graphics card has the time; fewer if it is too slow. 1: as on the 3DS, and made larger. 9 fills a 4K screen, and needs a fast card ([renderer.md](renderer.md), "How sharp") |
| `[view] own_programs` | `true` | `true`: where the game is drawn sharper than on the 3DS, each kind of surface gets a small program of its own on the graphics card, made while you play, and the card needs far less time. `false`: one program draws them all. The pictures are the same but for a single pixel now and then ([renderer.md](renderer.md), "Programs of their own") |
| `[view] sharp_letters` | `false` | `true`: letters and the signs of buttons in the game's menus and messages are as sharp as your window, in a font that is much like the 3DS's. `false`: they are the 3DS's own, made larger ([texts.md](texts.md), "Sharp letters") |
| `[view] ride_ground` | 55 | how much its background hides of the view, in percent, 0 to 100 |
| `[new_hud] motion` | `true` | parts of the new HUD move ([new-hud.md](new-hud.md), "What moves"). `false`: it stands still, and only the red of a hit comes and goes |
| `[new_hud] size` | 80 | how large the new HUD is, in percent of its design, 40 to 150 |
| `[new_hud] across`, `down` | 2, 3 | how far it is from the view's left edge, and from its upper and its lower one, in percent, 0 to 50 and 0 to 30 |
| `[new_hud] behind` | 35 | how much of a corner is left while something is behind it, in percent, 0 to 100: for the upper left one Samus, but not as the digits pulse; for the lower left one Samus or a creature that fights her; for the small map such a creature. 100: it never gives way |
| `[new_hud] low_energy` | 30 | without a full Energy Tank and with less energy than this the two digits pulse in red, 0 to 99. 0: they never do |
| `[new_hud] map_width`, `map_height` | 16, 15 | how large the small map is with the new HUD, in place of `[map] small_width` and `small_height`, in percent, 5 to 100 |
| `[new_hud] map_zoom`, `map_ground` | 67, 50 | the same for `small_zoom` and `small_ground` |
| `[new_hud]` colors: `text`, `ground`, `tank`, `aeion`, `aeion_end`, `spent`, `full`, `chosen`, `low`, `missiles`, `super_missiles`, `power_bombs`, `metroids`, `dna`, `power_beam`, `ice_beam`, `wave_beam`, `spazer_beam`, `plasma_beam`, `grapple_beam` | as in a new file | each as `'#rrggbb'`. The colors of a hit, of the Metroid's sign while one is near and of the abilities' signs are the game's |
| `[gifts] bags` | `'play'` | how the gifts that the original has for amiibo are had ([gift-bags.md](gift-bags.md)): `'play'`, a bag for every half hour of play; `'all'`, all lasting ones open at once; `'none'`, as the original without a figure. The page that Y opens in the pause menu's options, and in those of a file at the title, changes it too |
| `[keyboard]` and `[gamepad]`: `a`, `b`, `x`, `y`, `l`, `r`, `zl`, `zr`, `start`, `select`, `up`, `down`, `left`, `right`, `circle_up` and so on, `second_up` and so on, `map`, `ball`, `super_missile`, `switch_beam`, `grapple_beam`, `map_to_samus` | see "Controls" | the keys and the gamepad's buttons that work each control, as a list on one line: `a = ['L', 'Space']`. `[]` is none. On a gamepad also two buttons together: "Two buttons together" |
| `[gamepad] circle_pad` | `'left'` | the stick that is the Circle Pad, `'left'` or `'right'`. The other is the second stick |
| `[gamepad] dead_zone` | 10 | percent of a stick's travel that counts as the middle, 0 to 90 |
| `[gamepad] full_at` | 95 | percent of it that counts as all the way, 91 to 100 |
| `[gamepad] trigger` | 40 | percent of a trigger's travel that presses it, 1 to 100 |

- A setting that is missing takes its default. One the program doesn't know, or can't read, is named with its line number
  and skipped.
- Changing a setting from the program rewrites that one value; other lines and comments stay as they are.
- The program reads the part of TOML it uses: `[tables]`, `key = 'text'` or `"text"`, whole numbers, `true` and `false`,
  lists of texts on one line, and `#` comments. In
  `"double quotes"` a backslash starts an escape, so Windows paths are easier in `'single quotes'`.

## Controls

| Control | Key | Gamepad |
|---|---|---|
| A, B, X, Y | L, K, I, J | the right, bottom, top and left face button, by place and not by letter |
| L, R (L held: aims freely, and as a ball holds on to walls with the Spider Ball) | Q, E | the shoulder buttons |
| ZL, ZR, which the game doesn't use | none | none |
| START, SELECT | Return, Backspace | start, none: SELECT does what START does |
| the whole map, which the 3DS has no button for | M | back |
| `ball`: the Morph Ball and back | U | the left trigger (L2) |
| `super_missile`, held: the Super Missiles, as R the missiles | O | the right trigger (R2) |
| `switch_beam`: from the main beam to the Ice Beam and back | F | a click of the right stick |
| `grapple_beam`: the Grapple Beam | G | none |
| `map_to_samus`: on the whole map, back to where Samus is | H | a click of the left stick |
| D-pad | the arrow keys | the D-pad |
| Circle Pad | W, A, S, D | the left stick |
| the second stick | keypad 8, 4, 2, 6 | the right stick |

The four from `ball` to `grapple_beam` stand for touches of the 3DS's lower screen ([one-view.md](one-view.md), "What a touch did"). They do nothing while she lacks what they are for; the Grapple Beam comes into her hand, and the fire button sends it off ([grapple-beam.md](grapple-beam.md)).

Keys have SDL's names, gamepad buttons `south`, `east`, `west`, `north` or SDL's names. A name the program doesn't know is told with its line
number and left out of the list. How they become the console's input: docs/input.md.

### Two buttons together

`grapple_beam = ['rightstick+dpright']` under `[gamepad]` is one button held and another pressed: the one to hold comes first. It works for every control but the directions of the sticks, on gamepads only, and a control's list may have both kinds.

- **The combination wins.** Its second button does nothing else from its press until it is let go, also when the held one is let go before it. Until then the control is held.
- **The held button may have a control of its own.** Some of them wait then: a press counts when the button is let go without a combination. The others go down at once and stay down, also through a combination:

| control | with its button also held for a combination |
|---|---|
| START, SELECT, ZL, ZR, `map`, `ball`, `switch_beam`, `grapple_beam`, `map_to_samus` | waits until it is let go |
| A, B, X, Y, L, R, `super_missile`: abilities, jump, melee, fire, aim, missiles | at once: they can't wait, or are held |
| the D-pad, and keys or buttons for the sticks' directions | at once: held, they go on through a menu and over the map |

- **On the whole map** the triggers zoom, and a combination works as in play: [map-view.md](map-view.md), "The buttons of the whole map".
- **Pressed the other way round** each button does its own.
- Of two held buttons that both make a combination with the third, the one pressed last counts.
- A button in no combination works as if there were none.
- **Back with the top button or START** opens the setup menu or ends the program (below), so don't use them for a control. Nor is back good as the second button: alone it reaches the game only when it is let go, so it can't be held.

**In the game's messages** a button of the 3DS is named as the player's own (`src/platform/input/button_names.h`): the first in its list, of the gamepad if one is connected, or else the key. A face button has the
name that is printed on it where SDL knows it, and otherwise its place. On a PlayStation gamepad it is the sign itself, drawn by us. The short names of the shoulders and triggers go by the gamepad's maker, LB and LT or L1 and L2; with another maker they are an Xbox gamepad's if its lowest face button is A, and else L and ZL. Two buttons together are named as "X + Y". The names are rows of the table of texts, `button.…`; a key has SDL's name. Where a menu has a picture of a button, a shorter sign stands: [menus.md](menus.md), "Buttons". Both change when a controller is connected or taken away.

## The setup menu

The setup kit's menu (`extern/re-kit`, its DESIGN.md, "The menu inside a game") lies over the game, which stands still under it. Its pages:

| page | what |
|---|---|
| GAME FILES | the dump in use. CHANGE closes the program and starts it again with `--choose-dump`, which shows the page of the first start; the remembered dump stays until another is found right |
| DISPLAY | `[view] full_screen` and `sharpness`, which count at once, and `new_hud`, `sharp_letters` and `wide`, which count from the next start, as the page says (`src/app/setup_menu.h`). A sharpness that isn't among the choices lights none |
| CONTROLLERS | a controller or the keyboard, set up by asking for each button in turn: below. "Controls" in the pause menu's options opens this page |
| REPORT A PROBLEM | opens the page for reports in the browser. The program keeps no log in a file |
| RESET SETTINGS | `settings.toml` as a new player has it, but for the dump and the texts' language. The old one is copied to `Backups` first. Controls, loudness, gift bags, sharpness and full screen count at once, the rest from the next start |
| OPEN MY DATA FOLDER | the folder of `settings.toml` and the saves |

UPDATES and CHECK MY FILES are left out: there is no source for updates, and the dump is checked at every start.

**At the start** the menu's keys are shown on black for five seconds, and how the gamepad opens it, if one is there. The game waits silently and fades in after it; any key, click or button goes on at once and does nothing else. Then the
keys stand in the lower left corner for ten seconds. Without a right dump the page of the first start comes before all that. `setup-kit-settings.json` beside `settings.toml` changes it: `{"splash_seconds": 0, "hint_starts": 0}` turns both off.

Only a run with a window has the menu, and one with `--frames` as well has just the page for the controls, and shows nothing at the start.

### The page for the controls

It is the kit's too (its docs/controls.md), with our list of controls (`src/app/controls_page.h`).

- **The menu opens** with Cmd + Shift + F1 on a Mac and Shift + Alt + F1 elsewhere, with the gamepad's back button held (Select, View, Minus) and its top button pressed. This page opens by itself: after the start when no gamepad that SDL knows is
  there and the file has no keys, and once for each gamepad that SDL doesn't know. A gamepad without a back button has guide in its place. Back alone still opens the map, when it is let go. The page asks for this button last, and the one that the player sets up is the only one then.
- **Opened for want of a gamepad,** it closes as soon as one that SDL knows is plugged in, also while it asks for the keys, and the game goes on with that one.
- **That button and START held for a second** end the program.
- **It asks** for movement (a stick, or four keys), B, Y, X, A, L, R, the D-pad, START and the map, then for the Morph Ball, the Super Missiles, the change of beam, the Grapple Beam, the map's way back to Samus and SELECT, and on the keyboard for the four keys that move the map. These six and
  the sticks can be skipped, by holding any button for a second. On a gamepad each but the stick can be given two buttons together: hold the first and press the second. Last comes the button that opens the page, on a gamepad only; skipped, there is none.
- **What is skipped keeps what it had,** even a key that was just given to something else.
- **Closed without setting anything up,** it doesn't come by itself again: the keys in use go into `[keyboard]`, and an unknown gamepad gets a table with its name.
- **It writes** a list of one key or button for each into `settings.toml`, and leaves every other line as it is. What it wrote counts at once, in the game's messages too.

| in the file | what it is |
|---|---|
| `[keyboard]` | the keys. A new file has this table behind `#`: while it isn't there, nobody has been asked for them yet |
| `[gamepad]` | the buttons of every gamepad, as the last one that was set up has them |
| `[gamepad_device.…]`, by the gamepad's number in SDL | that one's own buttons and `circle_pad`. They go before those in `[gamepad]`, so change them here once a gamepad was set up; `name` says which it is |
| `hotkey`, in both | the button that opens the page |
| `[gamepad_mapping]` | how the buttons of a gamepad that SDL doesn't know lie |

Keys are written by their place on a US keyboard, as this file reads them, whatever is printed on them. The page's own words are the kit's and only in English; the names of the controls are rows
of our table, `controls.…`. The menus keep Metroid's: the right button is yes and the bottom one goes back.

### The setup menu's look

`shared/setup-theme.json` gives it and the page of the first start the new HUD's colors (`NewHudSettings` in `src/platform/settings/settings.h`), the kit's own letters, Saira Condensed, and no sounds. It is built into the program, so a change needs a build.

- **Its format is the kit's** (`extern/re-kit/src/sdl/theme.cpp`, `theme_from_json`; `colours` is the kit's spelling). `CMakeLists.txt` names it before the kit is added. Fonts and `notices`, the licenses that a package has to carry, are found from the file's own folder.
- **The HUD takes its letters from there too** ([new-hud.md](new-hud.md)), so another font in the file would change the HUD.
- **Cut corners and the frame** are on the first start's page alone, which draws them itself. The kit's page has rectangles only.

## The first start

Started without an option, the program needs a dump. With none remembered, or one that is gone or wrong, its window opens with a page (`src/app/first_start.cpp`) that says what is needed. Its button opens the system's own file
window. A file can also be dropped on the window.

- **A file that isn't right** is refused with a sentence of its own, and the page stays: it can't be read, it is no 3DS game, another game, another region's release, still encrypted, another version, or damaged (`dump.*` and
  `files.*` in `shared/strings.csv`). The log has the technical reason too.
- **One that can't be read**, as when its drive isn't connected, can be tried again with a second button, which is then the one that is lit. The page shows its whole path, or the two ends of a long one.
- **The right one** goes into `[game] dump`, and the game begins in the same window. Until then the remembered one stays there. The file itself stays where it is and is only read.
- **With the keyboard:** Enter or Space presses the button that is lit, and Up, Down and Tab light the other. **With a gamepad:** the button that is set as the game's A, which the page names, and also the lower one, the right one
  and Start; the D-pad lights the other. The system's file window itself can't be worked with a gamepad.
- **No file window** where the system has none to give: the page says so, and dropping the file still works.
- **Where no window can come**, as `strings.csv` is missing, the player's folder can't be made or there is no graphics card that it can draw on, the system's small message window says so (`src/app/told_in_box.cpp`), besides the
  log. Not in test runs, nor when the program wasn't to show a window.
- **`--choose-dump`** shows the page although the remembered dump is right, to take another. Closed without one, the program ends and keeps the one it had.
- With `--frames` there is no page: a run that ends by itself doesn't wait for a player.

The page stands before any file of the game is open. So its letters and colors are the setup kit's, those of the setup menu. The kit's own setup window isn't used: it is another window, and it searches the computer and
copies or downloads, none of which is needed for one file that is read where it is.

`first_start` tests the page without a window, with made-up files and a stand-in for the system's file window. The way from the page into the game was walked on a Mac on 2027-01-01, in
the card's picture without a window and with made-up events: a dump dropped, one dropped after another whose files were refused as damaged, and a remembered one that was gone and came back. Each time the picture after 600 steps
was the one of a plain start, to the byte. The game's first picture comes 15 ms after the page's last, and the first that isn't black after 0.4 s. **Not checked:** the file window itself, a file dropped with a mouse, the
small message window, and all of it on a screen.

## Text

Every line the program shows is a row of `shared/strings.csv`, copied beside the program: `key`, `context` (a note for
translators), then a column per language (`en`, `fr`, `de`, `it`, `es`, `nl`, `ja`; so far only the `game.` rows have more than English). Code names the key. `{places}` are named, so a translation can reorder them, and an
empty cell shows the English. The one line outside the table is the one that says the table is missing. The setup kit's
short technical reason for an unreadable file is shown as the kit words it.

A row whose key begins with `game.` is one of the game's own texts in our words: [texts.md](texts.md), "Texts of ours".
The player can change any of the game's texts in a table in the folder: [translating.md](translating.md).
