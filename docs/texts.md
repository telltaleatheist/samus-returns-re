# Texts: what the game says

Ours is `src/game/text/`. The game's texts are its data: they are read from the player's copy and are nowhere in this
repo. Tests on the player's files show a text only as a hash and a length.

## The language files

`system/localization/*.txt`, one for each language: 8 bytes (`BTXT`, then two numbers the game doesn't look at), then
pairs of a key and a text up to the end. A key is bytes up to a zero, a text 16-bit characters up to a zero.

**Reading one** (0x1345DC) empties the table, then takes the pairs in order.

- A pair with an empty key or an empty text is left out.
- Of two with one key, the first counts.
- A key with `CREDIT_` in it isn't a text but a line of the credits, kept in order. `CREDIT_TITLE` and `CREDIT_SUBTITLE`
  make it a title or a subtitle (0x149024). A title or subtitle that reads `_END_`, or the key `CREDIT_END`, marks the
  end: that line and all after it have a mark.
- The credits read the studio's file, `mse_english.txt`, once more in every language (0x263218). Only its credits lines
  are taken then, and the texts stay.
- A file that isn't there leaves the table empty.

**Which one** (0x11F844, once, at boot): by the console's language.

| console | the game's number | file |
|---|---|---|
| English, Chinese, Korean, anything else | 1 | `us_english` |
| French | 4 | `us_french` |
| Spanish | 6 | `us_spanish` |
| German | 2 | `eu_german` |
| Italian | 3 | `eu_italian` |
| Dutch | 8 | `eu_dutch` |
| Portuguese | 7 | `us_english` |
| Japanese | 5 | `japanese` |
| none | 0 | `mse_english`, the studio's |

A script function changes it later (0x234554, 0x2F3B0C). On a PC no console says which. Ours takes the number of a
console's language (`Texts::start`), from the player's setting (docs/config.md, `[game] language`). Portuguese isn't offered, as its texts are the English ones.

## Buttons

A button of the 3DS is one character in a text, and the font `mlsix14` (which is `digital_medium`) has a picture for each. Looked at in the font's texture:

| | | | |
|---|---|---|---|
| U+26AD | R | U+2632 | the D-pad, down |
| U+262E | L | U+2633 | the D-pad, right |
| U+262F | A | U+2634 | the D-pad, left |
| U+2630 | B | U+2635 | Y |
| U+2631 | the D-pad, up | U+2636 | X |
| | | U+2637 | the Circle Pad |

The other three fonts of that family stop before these. Ours puts the name of the player's own button in their place (`src/game/text/button_signs.h`) as a label lays its text out: 23 of the English texts have such signs, among them those that say what an ability does. A sign stays when the player's button has that letter. Two texts have a picture of a button instead, `@[A_ALT]` in the title's line and `@[START]` in the one about skipping a cutscene, and get the name in the same way. Pictures of buttons: [menus.md](menus.md), "Buttons".

### The four shapes

The font has no cross, circle, square or triangle. Ours draws them (`src/game/text/button_shapes.h`), once the program has told the buttons' signs (`text::g_button_sign`); without that, as in the comparisons, every font is the original's.

- The four fonts share one texture, whose lower right corner is empty. A copy of it, made as the game runs, gets the four there: the light disc of the font's own A and B, as large as those, with the shape in gray. They are worked out from lines and a circle, and come from no picture or font.
- Each is one character, 0xE040 to 0xE043, after those of our own texts' buttons. The game's texts have none of these, and every font of the menus knows them.
- `button_sign` and `button_name` give that character for a button that SDL knows by one of the four signs, so they are in the menus, messages, lessons and the whole map's lines alike. Should the corner not be empty, no font has them, and the words of `button.short.…` and `button.…` stay, such as Crs and Cross.
- The page that sets up the controls has the letters and the button names of the setup kit, not of the game's font, and shows none of these signs.

### Letters that the game never had

A table of the player's own ([translating.md](translating.md)) can have letters that the fonts lack. Those alone are drawn into our copy of the fonts' texture, once for each of the four fonts (`SheetWithShapes::add_letters`, `src/upgrades/more_letters.cpp`). The copy is made higher for them. Without such a table, or with one that has only the game's letters, the texture and every font are as in "The four shapes".

- **From Jura Medium**, whose letters have nearly the same square shapes as the game's. The setup kit's Saira Condensed has the Latin ones too, but is narrower, and thicker than two of the four fonts.
- **Like the font's own:** as high as its H, on the same line, and with lines as thick as the H's. Where Jura's are thinner by more than half a pixel they are made wider, otherwise brighter. Of the places within a pixel each letter gets the one where it is sharpest, as the game's letters were drawn for whole pixels. They are as fine as the game's own, so that a word doesn't change in its middle.
- **The lines stay as high as they were:** an accent above a capital may reach into the line above.
- **No letter is moved closer to another** (kerning), as in the game's fonts.

**The font's file** is `shared/letters/Jura-Medium.ttf`, which the build puts into the program. It is a smaller one, made on 2027-01-01 from `fonts/ttf/Jura-Medium.ttf` (version 5.206) of <https://github.com/alexeiva/jura> at commit fde9a3a1e6d4 (SHA-256 `de15444fbbc02eb095c0b155bc0a03a50e7893ffb2fe32baf215581860f53149`), with fontTools 4.58.0:

```
python3 -m fontTools.subset Jura-Medium.ttf --unicodes="U+0020-A8FF,U+A930-FFFF" --no-hinting --layout-features='' \
    --drop-tables+=GSUB,GPOS,GDEF,DSIG --name-IDs='*' --notdef-outline --output-file=shared/letters/Jura-Medium.ttf
```

- **Left out:** the Kayah Li letters (U+A900 to U+A92F), the hinting, and the tables for kerning and other forms of letters. The other letters are unchanged, and so are the names and the license within the file.
- **License:** the SIL Open Font License 1.1, by the project's `OFL.txt`, which is `licenses/Jura-OFL.txt` here and has to be with every package. A changed file stays under the same license. Jura has no reserved name since its version 2.5, so the smaller file may keep it.
- **The FONTLOG of the project** says: "The glyphs in the Kayah Li range (U+A900 - U+A92F) are dual-licensed under the Open Font License and the GNU Public License, version 3, with the Font Exception." That is why they are left out.

### Sharp letters

With `[view] sharp_letters = true` ([config.md](config.md)) the letters in menus, messages, lessons and the credits are as sharp as the window. That is the default. With `false` nothing of this runs.

- **Only the picture of the letters is another.** The four fonts share one texture. A finer one with the same layout, n by n pixels for each of its own, is read in its place wherever it is drawn with (`GameWindow::lend_letters`). Where a letter stands, how wide it is, its color, fading, clipping
  and the lines that come letter by letter are the game's as before, and no line breaks elsewhere. Our own pages that write in the game's font get it too.
- **The letters are Jura's** (above), each fitted to what is seen of the game's own: in the same place, as wide and as high, with lines as thick as that font's H (`src/upgrades/sharp_sheet.cpp`). In the two thick fonts lines that lie are a fourth thinner, so that an e stays open. Nothing is traced from the game's letters;
  only their sizes are measured, in the player's own copy, as the program runs.
- **Ours are:** the accents, the tail of the ç and « », which Jura's would fill in at that thickness; the signs of the buttons; and an A with a flat top and w and W with round feet, as the game has them (`g_letters_like_games`; without it they are Jura's, with slanted lines). A 0 is drawn as an O, since Jura's has a dot in it.
- **What stays as it was,** only larger: a letter that Jura hasn't got, and the dot that the fonts have for some that they lack, such as æ.
- **n is the smallest whole number that fills the window's height,** 9 at most, the same as "How sharp" in [renderer.md](renderer.md) goes up to. It goes by the window and not by how sharp the game is drawn just then, because the menus are always as sharp as the window. So it is made once as the game starts, and again only when the window's size asks for another n.
  Its smaller sizes are there too, each half the one before, for a game that is drawn less sharp than the window.
- **It is drawn on a thread,** and the game's own letters are seen until it is there. On an M1 Ultra, over the title:

| window | n | drawing it, on the thread | asking for it, in a step | giving it to the card, in a step | on the card |
|---|---|---|---|---|---|
| 1440 high | 6 | 0.12 s | 1.3 ms | 6 ms | 24 MB |
| 2160 high | 9 | 0.29 s | 1.8 ms | 10 ms | 54 MB |

- **Pictures that the menus have of their own stay coarse:** their frames, the buttons in the corners, and the title's copyright line.

## Texts of ours

Five of the game's texts are about the touch screen in every language. Four of them say how to use what Samus has just got: the Super Missiles, the Morph Ball, the Ice Beam and the Grapple Beam. For these ours has lines of its own, with the buttons that the player uses for it (one-view.md has the list of what each touch did). The help for the pins isn't replaced, as ours doesn't show it. Two more speak of amiibo, and have words about the gift bags in ours ([gift-bags.md](gift-bags.md), "In place of amiibo").

- **A row of `shared/strings.csv` whose key is `game.` and the game's own key** stands in the place of that text, in each language that the row has a cell for. The columns are `en`, `fr`, `de`, `it`, `es`, `nl` and `ja`. Without a row or a cell the game's own text stays: there it is never the English one. `Texts::find` asks for it (`text::g_own_text`, set by `src/app/own_texts.cpp`), so it works for any text that is asked for by its key. The comparisons don't set it.
- `|` ends a line and `@|` a page, as in the game's own.
- **`{super_missile}`, `{ball}`, `{switch_beam}`, `{fire}`, `{aim}` and `{move}`** are the player's buttons. Each stays one character in the label's text (0xE000 on, `text::kOwnSigns`) until the label is laid out, so the line follows when a controller comes or goes. What is shown is what the menus show: the console's small picture for a letter that it had, a few letters for the rest.
- What Samus has is told in two lines at a time, of about 32 letters each. A line with a button is written shorter, as a key's name may be long.
- The six translations are ours, made with the words that the game uses for its things, and not yet checked by a speaker.

### Texts of the player's own

A table of the player's own, `texts.csv`, goes before both ours and the game's: [translating.md](translating.md).

### A language without its fonts

**The fonts for Japanese aren't on the US cartridge**: the menus' script names two others for it (`contm10`, `contm12`), and neither file is there. In that language a label would have no font and show nothing, the game's texts as well as ours. How our Japanese lines look was therefore not seen.

The original takes the console's language as it is (0x11F844, called once by 0x10D6B8), and the script `guimanager.lua` then names the fonts for it; neither looks whether they are there. Ours looks once the script has named them (`src/game/text/language_of_copy.h`): if the copy hasn't all of them, or hasn't the language's texts, it takes English, or else the first of French, Spanish, German, Italian, Dutch and Japanese that has both, has the script name the fonts anew, and says so in the log. Only what is in the copy decides, so a Japanese copy that has these fonts is played in Japanese.

## Keys

`Texts::find` (0x183F70) gives a key's text. For a key without one it gives the key itself between `[!:` and `]`, which
is how a text that is missing shows on the screen. An empty text counts as missing: the US files have 54 of those. In
that form a byte 1 and the byte after it are one kana (0x19157C).

**In a label's text** a key goes from `#` to the next `#`, or to the end (0x503A9C). Both marks go. Keys in the files
are written without the mark. Replaced text isn't looked through again. A label has a switch for this (+0x181).
`Texts::with_keys` is the replacing. The widget, `CLabel`, is in docs/menus.md, "Labels"; how it lays its text out is under "Labels" here.

## Fonts

**A font is a file of measures** (MFNT, `.bfont`): a header of 0x28 bytes, the name of a texture with its glyphs drawn
in it, the name of a glyph table, and 14 bytes for each glyph. Texture and table are resources that the font's resource
holds ([resources.md](resources.md)).

| at | what |
|---|---|
| 0x00, 0x04 | letters, version |
| 0x08 | where the texture's name is |
| 0x0C, 0x10 | the texture's width and height |
| 0x14 | a size, 2 in all four fonts |
| 0x18 | the line's height; at 0 or less the glyphs decide |
| 0x1C, 0x20 | how many glyphs, and where |
| 0x24 | where the glyph table's name is |

A glyph is seven 16-bit numbers: its place in the texture (2), its width and height, how far from the pen it is put (2,
signed), and how far the pen goes on.

**The glyph table** (MUCT, `.buct`) has 8 bytes for each character: the character, and 4 bytes later its glyph's number.
All four fonts share one. Of two entries for one character the first counts (0x550BA0). **A character that isn't in it
gets glyph 0** (0x5DEF44).

**What the game works out of it** (0x584598; ours `Font`): the measures as floats, places as parts of the texture, and
two of its own. The base is the largest of the glyphs' distances down. The line's height is the largest of base less
distance plus height, each with the base as it was when that glyph came, so the order of the glyphs counts; then the
file's own height goes over it.

**By name** (0x44C79C; ours `Fonts`). Scripts give a font's file a name (0x22157C, 0x44C3A8), and menus ask by that name
and a stage of the scene, 0 to 4. A name that wasn't given has no font, even when it is a file's. Each stage has its own
object for a font, all loaded when the name is given. Along with the file the script gives another string, a number from
0 to 2 and a yes or no; ours keeps them, and what they do is not checked.

**Not ported:** putting the font into its stage of the scene (0x15B088, 0x19B1B4), and drawing.

**Two slips in the original.**

- **A font frees its texture twice.** When the last use of a font goes, its resource gives the texture's back, which
  frees the texture's record; then the font frees the same record itself (0x54DE84). Tried on the original's code with a
  font and three textures loaded: of the two textures loaded next, both got the one record, so the first showed the
  second's picture. Ours leaves the record to the texture's resource (FIX (bug)). When the game lets a font go while it
  goes on playing: not checked.
- **A glyph table's file is spoiled by its first use.** The game writes an address over the offset at 0x0C, and nothing
  undoes it, as 0x54D8FC has no case for this type. Loaded a second time from a pack that stayed mounted, it reads far
  outside the file. Ours never writes into a file.

## Where the original runs out of room

Each of these is a FIX (A) in ours, which has no such bounds.

- **0x1B2C20 adds to a text by way of the stack.** Up to 511 characters are copied there, where 265 and a zero fit.
  Adding to a text of 266 or more overwrites what the function saved and crashes it, as I saw in the emulator. The
  longest text in the files has 375 characters; it is safe because it is put in whole, with nothing after it.
- A key of 256 characters or more that has no text, a key of 256 or a text of 4,096 in a file, and a file cut off in a
  pair: it reads on in its own memory. The longest key has 55.
- Credits of more than 1,024 lines overwrite the language's number behind them. The files have at most 178.

## Tests

`language_in_play` starts the game in Japanese, and finds it in English with English's fonts; the five others stay.

`help_texts_in_play` opens the page for each of the three in every language, for a gamepad, the keyboard and keys that the player has set, and looks at the lines, the letters, the button, and that nothing is about touching.

- `text_requests`: made-up files and requests, the original's functions against ours.
- `text_requests_real`: the player's own files (`MSR_DUMP`), each of the nine numbers, every key and every text of up to
  265 characters.
- `texts`: what ours does where the original runs out of room.
- `font_requests`: made-up fonts, every measure bit for bit, and fonts by name and stage. The scene's part is left out
  on the original's side.
- `font_requests_real`: the fonts of the player's own copy, every glyph and the characters 1 to 591.
- The files themselves, held and given back: `graphics_requests` and `graphics_resources` in
  [resources.md](resources.md). The original's second freeing is taken out there.

## Labels

`lay_out` (0x50098C) breaks a label's text into pages, lines and pictures. `align` (0x503524) moves the lines of the page
that shows, and `lines_shown` (0x50343C) says how many fit. All lengths are parts of the screen's width or height. The
font and the pictures' sizes are given to it.

**Where a line ends.** At a line break (character 10), and before the character that would make it wider than allowed.
Then the line goes back to its last space, which is left out; without one it ends right there. A line always gets one
character or picture, however narrow the label. A picture must be narrower than the room left, where a character may
just fill it. **A page ends** when it has the label's number of lines, or at `@|`.

**Marks**, when the label's switch for them is on (+0x181, the same as for the keys):

| in the text | what it does |
|---|---|
| `\|` | ends the line, as a line break does |
| `@\|` | ends the page |
| `@@` | an @ |
| `@[name]` | a small picture, 255 pixels wide at most. The label may have an ending for its pictures' names (+0x134, or the second name given with its font): the name with it is tried first, then without. One that isn't found is left out |
| `@[name:0.5]` | the same, with a number that is kept with the picture (-1 without one). What for: not checked |
| `@[1f3]` | a picture by number, 0 to 9, and a hexadecimal number. It gets no room: the function that is asked for its width (0x449E60) always answers that there is none |

**In the lines the renderer gets,** a 9 and the character after it are room to leave free, in pixels: a picture's place. A
character of 1 to 9 in the text itself is kept for the one after it, which is then taken as it is, even if it is a
line break, `|` or @.

**A least width** (+0x18C, in pixels) puts room on both sides of a narrower character. On the left that is a 9 and the
room. On the right the original packs both into one 16-bit character, which isn't that code. What the renderer makes of
it is not checked; ours keeps it.

**Checked:** the 2,872 texts of the US cartridge's eight language files, each with one of its four fonts and in one of
two made-up scales, give the same 7,558 lines as the original, bit for bit, and so do 28 made-up texts with every
mark (`label_requests`). The pictures' sizes and the labels' were made up too, and keys were left as they stand. No text of the files has a
picture by number.
