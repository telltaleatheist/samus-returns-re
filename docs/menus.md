# The menus: how they are built, and what the title screen needs

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000; sizes are in bytes, KB are 1,024. Names are
ours unless quoted. This is the map made before porting. What is ported since is in section 9.

## In short

- **The menus are a tree of widgets**, as in Flash: containers, sprites and labels, each placed relative to its parent. The toolkit is the studio's own.
  It is not Nintendo's layout library, so A Link Between Worlds' (ALBW) menu code doesn't help (section 7).
- **Scripts make the widgets, C++ drives them.** A script lists a screen's parts with their places and pictures. The C++ of that screen then finds
  each part by name and does everything else: its states, its buttons, its movement.
- **Which screen a widget is on is one number**, its own or the nearest parent's that has one. It is set in few places, all listed in section 4.
- **The toolkit is small, the screens are large.** Widgets, text and their manager are about 180 KB of the 1,009 KB; the pause menu alone is 358 KB and
  the main menu 264 KB.
- **For the title and the file menu: about 206 KB** of the menus' own code, 92 of it toolkit, on top of the engine parts in docs/graphics.md.
- **The first screen to aim for is the loading screen**: seven widgets, no text, nearly all of it made by its script (section 8).

**How it was found.** The functions named here were read as decompiled C, except where "Not checked" says otherwise. The game's own compiled scripts
were run in our Lua with stand-ins that print each call; that gave the widget counts. "Ran" sizes come from the two start-up traces of docs/graphics.md.

## 1. The manager

One object, at `*0x76F32C` (made at 0x111784, started at 0x111428). It keeps:

| at | what |
|---|---|
| +0x00, +0x04, +0x08 | the five stages (section 4), 0x3C bytes each; their names; how many (0x44C880) |
| +0x1C | the root container, "Root" |
| +0x24, +0x3C | the list of widgets being drawn anew, and the one being filled |
| +0x70 | the bindings, which hand a value to a widget every so often (0x13AD90) |
| +0x88 | the loaded fonts, one table per stage number (0x44C79C) |
| +0x164 | the fonts' names (0x44C3A8) |
| +0x190 | the tables of symbols (0x44A0FC) |
| +0x230 | the widgets that can have the focus, by number |
| +0x270, +0x274 | the widget with the focus; the one the focus stays inside, if any |
| +0x27A to +0x29C | the touch: the widget under it (+0x294), the one it began on (+0x298), the drag (section 5, "Touch") |

**Its step** (0x126DE4, once per step of the game):

1. undoes slow motion: `dt` is divided by the game's speed, so menus keep their pace
2. tells the scripts when the input device changed
3. the input (0x1381B0, section 5), unless a cutscene or a change of screen holds it
4. the bindings; and if no widget has the focus, the next that can have it gets it (0x14F4E4)
5. numbers the tree anew, if something asked for it (+0x6C)
6. takes the list of widgets to draw anew, sorts it by depth (+0xDC, +0xD8) and calls each one's step (+0x28); section 9, "The manager"

A widget enters that list through 0x1C9F88, once, however many of its properties changed. The widgets' own step (+0x28) runs down the tree from the root.

## 2. The widgets

Each is a class the engine knows by name (docs/reflection.md), so a script can ask for one by its name.

| class | table | what it is |
|---|---|---|
| `CDisplayObject` | 0x6E513C | the base: place, size, color, name, parent. 0xF4 bytes (0x1AFE48) |
| `CDisplayObjectContainer` | 0x6E5548 | holds others |
| `CSprite` | 0x6E5FF8 | one picture from a sheet |
| `CText`, `CLabel` | 0x6E5CA0, 0x6E5DAC | text on one line; text with lines, pages and symbols |
| `CButton`, `CList`, `CSpriteGrid` | 0x6E5EBC, 0x6E5B7C, 0x6E4DB8 | as named |
| `CScene3D`, `CModel3D` | 0x6E6354, 0x6E6240 | a model shown in a menu |
| `CHUD`, `CMinimap`, `CMetroidRadar` | 0x6E5A5C, 0x6E6120, 0x6E4FEC | parts of the lower screen in play |
| `CLowerScreenMenu` | 0x6E5248 | **the main menu** (0x1314 bytes, made at 0x4E437C) |
| `CIngameMenu` | 0x6E4C98 | **the pause menu** |

**Place.** Units are parts of the screen: 0 to 1 across, 0 to 1 down. A widget has its own values and the ones worked out from its parents. When a parent moves,
the ones below are marked out of date (+0xEB) and worked out when next asked for (0x1AFABC, 0x1D8ACC): places add, colors multiply, on and visible need every
parent to be so.

| own | worked out | what |
|---|---|---|
| +0x48, +0x4C | +0x08, +0x0C | which edge or middle X and Y mean |
| +0x50, +0x54 | +0x10, +0x14 | X, Y |
| +0x58 | +0x18 | angle |
| +0x5C, +0x60 | +0x1C, +0x20 | size |
| +0x64, +0x68 | +0x24, +0x28 | scale |
| +0x6C | +0x2C | depth |
| +0x70 to +0x7C | +0x30 to +0x3C | color with alpha |
| +0x80 | +0x40 | stage number; 0x7FFFFFFF means the parent's |
| +0x84, +0x85, +0x86 | +0x44, +0x45, +0x46 | on, visible, in the tree |

Also: event handlers +0x88, running effects (fades, moves, blinks) +0xB8, parent +0xC8, name +0xD0, focus number +0xD4, the shape that takes touches +0xE4.

**The virtual functions that matter:**

| slot | base | what |
|---|---|---|
| +0x28 | 0x4A8408 | step |
| +0x2C | 0x4A83E4 | drawn anew: hand its item to the renderer again |
| +0x34 | 0x4A567C | read a property by name |
| +0x44, +0x48, +0x4C, +0x50 | 0x4A60C8, 0x4A6008, 0x4A6480, 0x4A6EE0 | set one by name: yes or no, whole number, number, text |
| +0x54 | 0x4A7010 | call one of its functions by name, from a script |
| +0x5C | 0x4A6D18 | its stage changed |
| +0x6C | 0x4A84C8 | an event, passed on to one of the slots +0x78 to +0xE4 |
| +0xF4 | 0x4A8194 | what lies under a touch |

## 3. How a screen is made

1. At start the manager loads `gui/scripts/guimanager.lua` and calls its `main`. That names the pictures (`AddSpriteSheetItem`: a sheet's texture and a
   rectangle), the touch shapes and the fonts, and makes the loading screen, the message box and the cutscene's labels.
2. A screen is one script, called a composition. `CreateCompInstanceEx(name, script, properties)` (0x2352B0, 0x44A7FC) loads `gui/scripts/<script>.lua` and
   calls its `Create(name, properties)` (0x44C0A8), which gives back the top widget. A script that is loaded already isn't run again, and its `main` is
   not called here.
   A script that isn't there, or an error in it, gives nothing.
3. `Create` is a long list of `CreateDisplayObjectEx(name, class, properties)` (0x236B5C): 0x44B290 makes the class by name, and 0x18CE4C sets the properties.
   `CreateDisplayObject` (0x23394C) also puts it in a container. When that is no container, or has a child of that name already, the script still gets the new
   widget, which is then in nothing. Functions that take a widget take its path as well (0x238DF0): the names from the root on with dots between, or `[Root]`.
4. The C++ of the screen finds the parts it drives by name (0x4F1108) and keeps them. **The names are what ties the two together**: a missing one is a missing part.

| screen | its C++ | widgets its script makes |
|---|---|---:|
| loading, both screens | none of its own | 7 |
| title, files, options, gallery | `CLowerScreenMenu`, 0x4B2FA0 | 253: 184 sprites, 49 labels, 20 containers |
| pause menu, map and HUD | `CIngameMenu`, 0x45648C | 430: 357 sprites, 33 texts and labels, 39 containers, the HUD |

The C++ makes more by hand, all of the title's upper screen among them: the logo, its flare, the copyright line (0x4B2FA0).

**Two menus in one place.** The normal title screen is made at 0x2AE68C. 0x2AE31C makes the developers' menu instead, from scripts alone (docs/discoveries.md).
The scripts' own menu classes (`menu`, `menu_root`, `msemenu`) serve that one; the player's menus don't use them.

### States

Both big menus are state machines with the same shape. The main menu has **50 states**, the pause menu **30**. A state is 11 functions, some empty (0x4BFD6C):
enter, leave, three kinds of step (at rest, coming in, going out), two for
buttons, and one for each of the four rows a menu can have (0x4C8994). Changing: 0x49E630 for the pause menu; the main menu's step is 0x4E3B60.

## 4. Which screen a widget is on

**A stage** is a name, a number, on or off, a camera, and its screen's width and height (made at 0x127068 and 0x13AB78, all five in 0x111428). The number is
the pass of the renderer that draws it (docs/graphics.md). Pass 0 is the 3D scene.

| stage | number | drawn on | room for |
|---|---:|---|---:|
| "Up" | 2 | upper | 256 items |
| "Down" | 1 | lower | 2,048 |
| "LoadingUp" | 3 | upper | 128 |
| "LoadingDn" | 4 | lower | 64 |
| "SystemErrorMessageScene" | 1 | lower | shares "Down"'s |

The two loading passes are made switched off (0x12AF00). Touches only ever look at the first stage with number 1 (0x1381B0).

**Everything that sets it.** C++ calls 0x4A609C with the number. A script gives `StageID`, a stage's name (0x4A6EE0). Every direct call to 0x4A609C is in
this table, and in the menus' code I found no other write to a widget's +0x80.

| who | upper | lower |
|---|---|---|
| title and files (0x2AE68C, 0x4B2FA0) | game logo, its flare, copyright line; the gallery's pictures, frames, transitions and label; a black fade | the root, so everything else; one label of the gallery |
| gallery (0x4AFC08, 0x4B08CC, 0x4B0A00, 0x4B0B34, 0x4DED74) | pictures, padlock, circles, bars, flare | - |
| another picture of the main menu (0x4C513C) | - | one |
| in play and pause (0x250CAC, 0x228A10, 0x45648C) | **the message window** (`USM…`, 18 parts with its two buttons), **the tutorial window** (`UST…`, 14 parts, docs/tutorials.md), `USSEF`, which holds both, and a fade | the root, so the map, the HUD (energy, missiles, special energy), the ability buttons, DNA and Metroid counts, all pause screens; "press START to skip"; an elevator effect |
| credits (0x262408) | - | background, logo, "press START to skip" |
| ending (0x263B24) | background, clear time, its labels | - |
| start-up logos (0x2DA9D4) | all | - |
| loading (script) | one composition | another |
| messages (script) | the message's container, the frame rate | version number, memory figures |
| cutscene labels (script) | both, one on "Up", one on "LoadingUp" | - |

**In play the upper screen has no HUD.** The captures of docs/graphics.md show the same: the upper screen is the 3D scene alone, and the lower one has everything.
The menus' upper parts are small: a logo, two kinds of window, the gallery's pictures, and fades.

**Sizes.** A stage has the size of its screen, read from the renderer (0x17AC0C): 400 by 240 above, 320 by 240 below. As places are parts of a stage, a widget
moved from one to the
other would be stretched by 1.25 across. Label text is laid out in its stage's pixels (0x50098C asks for the size of one), and fonts are kept per stage.

## 5. Input

0x1381B0 (6,640 bytes) turns the pad and the touch screen into **events**, a number from 0 to 0x29, and hands each to a widget and its parents (0x18E2B8, 0x18C52C).

- **Touch** (up to 0x138698, `menu_touch.cpp`), first: the widget under it, by its touch shape, on the stage "Down". See "Touch".
- **Pad** (from 0x13869C, `menu_input.cpp`): the widget with the focus, or the menus' root. See "The pad".
- The main menu mostly does without this: its states have a function per button, and it keeps its own selected row.

What touch alone can do in these menus wasn't listed. On the PC nothing touches yet ([input.md](input.md)): what takes its place is an upgrade of its own.

### Touch

The place is in parts of the lower screen. Only a widget that can have the focus counts; the focus itself doesn't move to it.

| what happens | event |
|---|---|
| a touch begins on a widget | 0x19 |
| each step on it, the first too | 0x1B |
| it goes off the widget, or ends | 0x1A |
| it ends on the widget it began on | 0x1C after that: a click. It counts as A in that step, so a press of A is left out |
| the step after it began, on a widget that can be dragged (+0xEA) | 0x1E: the drag begins |
| each step of a drag | 0x20, with "v2ParentCenteredPositionX" and "...Y" |
| a drag ends | 0x1A, 0x1F, and no click |

- **A touch belongs to the widget it began on** (+0x298). Others don't answer until it ends; back on the first, it goes on there, without a new 0x19. One that began on
  no widget does nothing.
- **Jumps:** a touch half the screen or more from the last one taken is left out, however long it stays there (0x138310).
- **A drag** (0x14EC50, 0x14ED70) goes on wherever the touch is. The place it gives is the widget's own from when it began, moved as far as the touch. The menus don't move the widget
  themselves: its +0x70 is told the place first and can change it (one class does, 0x50FD4C, not ported). A widget without a parent gets 0, 0.
- The wait before a drag (+0x284) is set to 0 when a touch begins, so it is always one step. A script can start one with `GUI.StartDragNDrop` (0x22B68C, not ported); no script on the
  cartridge has its name.

### The pad

The widget with the focus first gets the step's messages as they are (+0x74; one class does something there, 0x5086DC). Then each message is an event for it, in the
order they came.

| input | event | left out |
|---|---|---|
| A, by the pad's own choice (+0xE68) | 0x11 "Activated", with "uUserIndex" | after A or B, or START |
| B (+0xE70) | 0x12 "Cancel" | after A or B, also after A was let go |
| START | 0x21, with "uUserIndex" | after A, B or START |
| A let go | 0x29 | after A, B or START |
| D-pad | 5 to 8 | once one along the same axis was answered (stopped) |
| R, L, ZR, ZL | 0x13, 0x14, 0x15, 0x16 | never |
| X, Y | 0x17, 0x18 | after A, B or START |
| L3, R3, and three the console has no button for | 0x22, 0x23, 0x26, 0x27, 0x28 | after A, B or START |

"After" is within the same step. So a B that is pressed in the very 30th of a second in which A is let go isn't heard, in the original as in ours (`menu_scripts`, the pad).

- **L3 held** for 0.4 seconds gives event 0x24, once, while the first stick is pushed less than 0.75. This console never holds it ([input.md](input.md)).
- **A stick** asks for a direction when it is past 0.3 and was near its rest the step before (0.15, for the second stick 0.21), and every 0.2 seconds of the game's clock after that.
  Up and down come before left and right. The first stick gives two events, the D-pad's and its own (0xD to 0x10); only an answer to the first counts. It is left out when the
  D-pad was answered. The second stick gives 9 to 0xC.
- **With no answer to a direction,** the focus moves (0x139A78). As the menus start, down and up go to the next and the one before on the list, and left and right do nothing.
- **By place:** with +0x278 set, any direction goes to the best widget that way (0x14F09C). It weighs how straight and how near each is, by the middles; with none that way, it goes to the
  one farthest back the other way. `GUI.SetDirectionalFocusEnabled` (0x23F294) sets it. It isn't ported, and no script on the cartridge has its name.

## 6. Text

**Where the strings come from.**

- One file per language, `system/localization/*.txt`: a short head, then pairs of a key and its text in UTF-16. 0x1345DC reads it into a table and doesn't
  check the head.
- 0x1406CC picks the file, from a number for the console's region and language: US English, French, Spanish; European German, Italian, Dutch; Japanese; and
  `mse_english`, the studio's. On the US cartridge European English, French and Spanish are there, but this function never names them.
- Labels hold keys such as `#GUI_PRESS_START_TO_SKIP`. A key, from `#` on, is looked up and replaced when the text is set (0x503A9C).

**Fonts.** A `.bfont` file is a texture and a list of glyphs. Widgets use four names, and the script `guimanager.lua` ties each to a file by language:
`digital_small`,
`digital_medium`, `digital_hefty`, `digital_big` (0x22157C). Japanese has files of its own. A font is loaded the first time a label on a stage needs it
(0x44C79C, 0x44C8F0, 0x584598).

**A label's layout** (`CLabel`, 0x50098C) goes character by character and is ported: docs/texts.md, "Labels". It breaks lines at spaces when the box is full, ends
a line at `|` and a page at `@|`, and `@[name]` places a small picture in the line, such as a button's. 0x5021FC then lines the
lines up and gives each to a text item of the renderer. Outline, blinking, spacing and a least width per character are properties.

**Drawing.** A sprite and a text item are drawn by 0x58B3E0 and 0x58B7D0 in the flat pass (0x582A6C, 0x58F2C4), both ported: docs/graphics.md, "The flat pass".

## 7. What ALBW can't help with

- **Its menus are on Nintendo's layout library** (`nw::lyt`), with that library's files, text boxes and fonts, and ALBW has ported it. None of the 374 functions the
  two games share (`tools/library_matches.tsv`) is in this game's menu code, and `code.bin` holds no name of that library or its file types. docs/graphics.md
  has the same result for the drawing: none of ALBW's 15 layout functions match.
- So the tree, the layout, labels, the font file and the menus' scripts have to be ported here from nothing. ALBW's font code reads another format.
- What carries over is below the menus: the renderer, input from SDL, the test tools, and how ALBW brought a second screen into one view, as experience.

## 8. How big, and what comes next

**The whole interface, 1,009 KB**, by what it serves (inventory; the split of code with no source file known is by address and rough):

| part | KB |
|---|---:|
| pause menu, `CIngameMenu` | 358 |
| main menu, `CLowerScreenMenu` | 264 |
| manager and low helpers | 103 |
| widgets 55, labels and text 24 | 79 |
| the rest: HUD 30, map 20, ending 15, 3D in menus 20, registration, item lists | 205 |

**What the title and the file menu need**, own code that ran and isn't ported, without the 3D scene, modes, sound and graphics:

| # | story | KB | needs |
|---|---|---:|---|
| 1 | The manager, its stages, the base widget and the container: place, properties by name, effects, events, the redraw list | 46 | the renderer's scene as a hook |
| 2 | Sprites and the sheets they come from | 8 | 1 |
| 3 | Text: language files, fonts, `CText`, `CLabel` | 21 | 1 |
| 4 | Input and focus | 7 | 1 |
| 5 | What scripts call: the 81 `GUI` functions (18 KB; 13 ran, 5 KB) and a widget's four (3.9 KB) | 9 | 1, MSR-48 |
| 6 | **The loading screen on both screens: the first picture of ours from the game's own script** | - | 2, 5, graphics story 5 |
| 7 | The main menu is made: finds its 190 or so parts, adds the upper screen's (0x4B2FA0 alone is 49 KB of the same few calls) | 59 | 2, 3, 5 |
| 8 | The main menu's states: the title | 13 | 4, 7 |
| 9 | the file list | 26 | 8, the save slots |
| 10 | a file's own menu | 17 | 9 |
| | **sum** | **206** | |

- **In order:** 1, then 2 to 5 **side by side** (different files, and none calls another except through the base), then 6 as the proof, 7, then 8 to 10 one
  after another.
- **7 can be split in two**: the lower screen's parts and the upper screen's.
- **1 to 4 need no script and no picture to be tested**: a widget's values, a label's lines and the event a button makes can be compared in the emulator tests.
- **A title without its file menu** is 1 to 5, 7 and 8: 163 KB. **The loading screen alone** is 1, 2 and 5: 63 KB.
- **Not in these numbers:** the mode MAINMENU itself (docs/game-object.md, story L), saving (F there), the 3D scene behind the title.
- The numbers are upper limits for the functions counted (whole functions, though only some of a function may run) and lower limits for the story: branches
  that never ran call more.

**After the file menu:** what never ran of the main menu, 133 KB (options, gallery, amiibo, erase and copy); the pause menu 358, the map 20, the HUD 30; the
messages; the credits and ending.

## 9. The widget and the container, as ported

`src/game/menus/`: `placement`, `display_object`, `display_container`, `effects`, `widget_properties`, `widget_calls`, `event_handlers`, `sprite`, `stage`, `menu_manager`. Compared with the original function by function in `tests/menus/`, on trees of
made-up widgets.

### Place

- **A child's place follows only what changed.** It is scaled and turned with the parent only if the parent has been scaled or turned since it was last drawn
  (0x1D8ACC, the flags at +0xE0); otherwise it is only added.
- **Turning assumes the lower screen's shape.** Places are parts of a stage, so a turn first makes them square: by 0.75 and 1.33333, 240 to 320 and back
  (0x1EC178, 0x212E00). The upper screen has another shape, so a widget turned there comes out skewed.
- **An edge** (+0x48, +0x4C) says which part of the widget its X or Y places: 0 its origin, 1 its middle, 2 the near edge, 3 the far one. The far edge ignores the
  number and lies on the parent's (0x1D897C).
- **A new stage number** (0x4A609C) has the widget and all below it drawn anew. It doesn't mark the values worked out from the parents as old, so
  +0x40 keeps the old stage until something else changes.
- **What lies under a touch** (0x4A637C): the box has the widget's own size and scale, without the parents' scale, and it **doesn't turn with the widget**. The
  original does turn the point back by the widget's angle, then compares the one it had before. A touch shape gets the unturned point too.

### The tree

- A container refuses a child whose name it has already (0x1B11F4). Widgets without a name count as having the same one.
- Adding before a place that isn't in the list (0x4F02A0) gives the widget its parent and leaves it out of the list.
- 0x4F0EDC deletes the children whose name does **not** begin with a text. If the manager deletes at once, only the first of them goes: the walk ends
  when its place has left the list.
- A path such as `Box.One` is followed name by name (0x4F0458). An empty one gives the widget itself.
- A widget doesn't notice when it is deleted without being taken apart (0x14FFCC): its effects are left over.

### The manager

`menu_manager` and `binding`. Compared in `tests/menus/test_manager.py`.

- **Its step** (0x126DE4) hears no input while the game is being saved, another mode has been asked for, or +0xE60 is set, unless the menus themselves pause the
  game (+0xEE0, +0xEE1). The scripts are never told of another input device: the pad's name is always the empty one (0x5CCCE4), as the manager's own is.
- **Drawing anew** (0x13A11C) goes from the highest order number to the lowest, that is from the back to the front. A widget asked for in the meantime is taken in the next round of the
  same step, sorted among those that are new. One stays on the list for the next step if it still needs it (+0xEC), is of the kind that always does (+0xF0), or has an
  effect that isn't over.
- **Two widgets can have the same order number**: a script can give it, and one that is made during the step has 0 until the tree is numbered again. Then the order is what the
  library's sort leaves (docs/lists.md, "Sorting").
- **Deleting** (0x18C774) is put off for a widget that is on the list while the manager works through it: it stays in its parent until the end of the step, and is only noted by a
  pointer that knows when it is gone. So the walk of 0x4F0EDC goes on over such a child, and stops at the first one that does go at once.
  The other way to empty a container (0x4F0814) waits for its children to go: for a container that isn't on the list itself but has a child there, it never ends. A script
  gets there only by the widget's function `DestroyChildren`, and no script on the cartridge has that name, nor `DestroyChildrenWithoutPreffix`. Whether the C++ does it: not checked.
- **Bindings** (0x2470E4, `GUI.Bind`) hand a value from a component's messages or a blackboard to a widget's property or a script's function, every so many seconds. **No
  script uses them**: none in the RomFS holds the words `Bind`, `Unbind` or `ForceRefreshBinding`. The list and its step are ported; the two sources, the two targets and what makes a
  binding from a script's table are not (0x4EFE04, 0x4F3A90, 0x4F5D3C, 0x4F4178, 0x4A4F9C, 0x4A5408, 0x5067A4).

### The stages

`stage`, and `menu_manager` for the list of them. Compared in `tests/menus/test_stages.py`.

- A stage's size in pixels is the one of its pass (0x17AC0C), and everything else about its shape follows from that when it is set up (0x13AB78).
  Eight small functions turn places from parts of a stage to pixels and back, or round them to whole or half ones (`stage.h`).
- **A new stage clears the world's layer for a moment.** The list copies it from a stage that is then thrown away, and a stage thrown away
  empties the pass it has the number of (0x13ACCC): 0, the world's. At the start nothing is shown there.
- "SystemErrorMessageScene" is set up last and shares pass 1 with "Down", so it is its layer and camera that stay (0x175A28, 0x175B10, 0x150770).
- What a stage asks of its layer and its camera is in `scene_layers.h` (docs/scene.md, "What a layer holds").

### States

A widget can have a state machine from a file at +0xCC. **It is left out**: 28 functions, 6.7 KB (0x4A4F90 to 0x4A54B4, 0x4EF444 to 0x4EFEB4, 0x4F34C4 to 0x4F42C0).
Five of the functions in those ranges are the bindings' (0x4A4F9C, 0x4A5408, 0x4EFE04, 0x4F3A90, 0x4F4178; "The manager").
None of them ran on the way to a file's own menu, and none of the 53 GUI scripts holds the word `SetState`. +0xCC is always null in ours, and then setting a
state does nothing (0x4A892C). It leaves 0 in r0; the property `State` answers yes all the same (0x4A6F8C), and the other callers read don't look at it.

### Effects

`effects.h`. A widget's step (0x4A8408) steps its effects while it is on. There is at most one of each kind: it is found by its name, made the first time
anything asks for it, stays when it is over, and is used again when that kind is started anew.

**There is room for three (+0xBC), but there are four kinds, and a sprite has a fifth.** The fourth goes over the pointer to the parent, the fifth over the
pointer to the states. The original does read them back as effects:
the step, the search by name and the deletion (0x14FFCC) all go by the count. It also reads it as the parent. Ours has a place for both
([fixes.md](fixes.md)).

| effect | made, stepped | what it does |
|---|---|---|
| `BlinkFX` | 0x4A54B8, 0x506A40 | the color goes to another and back, evenly, over and over; at the end the widget gets its own back |
| `FadeFX` | 0x4A8944, 0x5049C8 | the color goes to another and stays |
| `TransformInterpFX` | 0x4A80D0, 0x4EF0E4 | place, angle, depth and scale, any of them, go to others; evenly or slowing down. An angle takes the shorter way round |
| `ShakeFX` | 0x4A82B0, 0x516BB4 | the place goes up and left and back along a curve (docs/game-object.md, "Easing") |
| `UVAnimFX`, sprites only | 0x506364, 0x516DCC | the sprite goes through the frames of its picture, once or over and over |

- **A color part below 0** leaves that part of the widget's color alone (0x5003E8).
- **A shake moves by whole pixels of the lower screen**, 320 by 240, on the upper screen too. The original has the numbers written in; ours asks
  `lower_screen` for them.
- **A widget shaken again while it shakes** goes back to where it was before the first shake (0x4A8310).
- Asking whether a widget fades (0x4A8828) makes the effect.

### Properties and calls by name

`widget_properties.cpp`, `widget_calls.cpp`. Scripts and layouts reach a widget by name: names compare by their hash, capitals and all.

- **Setting** (0x4A60C8 yes or no, 0x4A6008 whole number, 0x4A6480 number, 0x4A6EE0 text) answers whether the name is known **with that type**. A known name
  answers yes even when nothing changed, or when there is no stage of the name given.
- `LeftX`, `RightX`, `CenterX` and `X` set the same number, and which edge it counts from; so do the four for Y.
- **Reading** (0x4A567C) knows other names than setting: `ScaledSizeX`, `Path`, and `Global...` for the values worked out from the parents. `ColorA` can be
  set, not read. **`FadeTime` is set as a fade's length and read as how far it is** (+0x2C, +0x28), and reading it makes the effect.
- **Setting up** (0x18CE4C) starts a widget and then sets all the values of a table; a widget that was set up before is taken apart first.

A call by name (0x4A7010, for a container 0x4F0854 first) answers with a `CallAnswer`, which has the kind of the value and whether there is one. The original puts
it on the script's stack itself and answers how many it put there.

| call | takes | answers |
|---|---|---|
| `ForceRedrawNoUpdate`, `ForceRedraw`, `ApplyAutosize` | nothing | nothing |
| `SetColor`, `SetEnabled`, `SetState`, `ResetCurrentState` | four numbers; yes or no; a text and yes or no; yes or no | nothing |
| `InterpolatePosTo`, `ScrollUp`, `InterpolateAngTo` | x, y, seconds; y, seconds; angle, seconds | nothing |
| `Shake` | curve, strength, seconds | nothing |
| `SetEventHandler` | an event's name, a function's name | nothing |
| `SetSortKeyOverride`, `CleanSortKeyOverride` | a number and yes or no (the children too); yes or no | nothing |
| `IsCenterInAABB` | x0, y0, x1, y1 | yes or no |
| `GetAABB`, `CalculateGlobalAABB` | nothing | a table: `x0`, `y0`, `x1`, `y1` |
| `AddChild` | a widget | yes, or no when it is gone; yes also when a child had that name and nothing was added |
| `DestroyChildren`, `DestroyChildrenWithoutPreffix` | nothing; a text | yes |
| `GetNumChildren`, `LogChildren` | nothing | a whole number; nothing |
| `FindChild`, `FindDescendant` | a name; a path | the widget, or **no answer at all, not nil**, when there is none |

- **Values of other types**, or too many or too few: nothing is done and there is no answer, as for a name it doesn't know.
- **More than the original can pass on** (0x228618 gives up at its 16th): it promises one value and gives none, so the script gets what lies on top of its stack.
- **`IsCenterInAABB` doesn't look at the middle.** It goes half the size back from the widget's origin, up and left (0x4A77A8), not forward.

### Events

`widget_event.h`, `event_handlers.h`. 0x4A84C8 hands an event to a widget: first to the function for its kind, then to the handlers for that kind (0x4A8D04).

- 28 of the 43 kinds have a function. In the two classes here only four do anything: on, off, `Selected` and `Unselected`, the last two for the states.
- **The newest handler comes first** (0x1CA378 adds in front). Each has the phases it wants: down, at the widget, up. `SetEventHandler` takes the last two.
- **A handler that stops the event**, or whose call ends the widget, is the last one called. One added during a call waits for the next event.
- A handler can have a condition; when that no longer holds, it is taken out instead of called.
- The original keeps a table of 11 lists by kind. Only the end of a widget goes through the whole table (0x4A8B98), so ours is one list
  ([fixes.md](fixes.md) has what happens when an event comes during another).

**Sending an event** (0x18C52C, `send_event.cpp`). It goes down from the topmost parent to the nearest one (phase 1), to the widget itself (2), and up
again from the nearest to the topmost (4). It ends when someone stops it or its widget is deleted.

- **Values by name** can come with it (+0x08), a `NamedValues`: whether the focus went backwards ("SelectedBackwards", event 2), the pad's number ("uUserIndex", events 0x11 and 0x21).
- **Two flags of the event** (0x18E2B8): +0x0D, whether it goes up again, is always set there; +0x0C says whether it deletes its values when it ends (0x18E3D4). Ours has neither:
  the values are the sender's.
- **The parents are one list in the manager** (+0xEA0), for all events. When a widget answers an event by sending another, the first one goes up again through the
  parents of the *second*.
- **When a parent does that,** on the way down or up, the original goes on from a node that was just freed. Where that leads depends on its heap. Ours goes on over the list
  it was using.

### What the widgets ask the manager

Those of the redraw list, deletion, the focus and the stages are the manager's, in `widget_requests.h`. The others are declared in `menu_calls.h` and do nothing yet.

| call | behind it | the original |
|---|---|---|
| `redraw_later` | the list of widgets drawn anew (section 1) | 0x1C9F88 |
| `sort_widgets` | the order is worked out again before the next redraw | 0x1C9F7C |
| `add_to_focus_list`, `take_from_focus_list` | the widgets that can take the focus | 0x1C9DDC, 0x169CF0 |
| `focus_number_changed` | the same list, by number | 0x44A53C |
| `delete_widget` | deletion, put off when the widget is being drawn anew just then | 0x18C774 |
| `send_event` | an event made and handed down and up the tree ("Events") | 0x18E2B8, 0x18C52C |
| `send_focused` | the same for event 2, with whether the focus went backwards | in 0x169A98 |
| `holds_point` | whether a point is in a touch shape ("Shapes") | 0x6BE234 |
| `stage_called`, `stage_name` | the stages by name and number | 0x44C880, 0x18C730 |
| `touch_shape` | the touch shapes by name ("Shapes") | 0x44BB80 |
| `script_handler` | a handler that calls a script's function; ours does nothing when called | 0x316968, 0x4F3C74 |
| `put_text_on`, `take_off` | what a label draws its lines with, in the layer that its stage shows (scene.md, "What a layer holds") | 0x449774, 0x449AD0 |
| `put_picture_on`, `take_off` | a picture there; `items::` in `label_items.h` leads to its setters | 0x449964, 0x1F451C |
| `lower_screen` | the size of the stage "Down" in pixels | numbers in 0x516BB4 |

### The focus

- **The list** (0x1C9DDC) holds the widgets of the tree that are `m_focusable`, by their focus number; equal ones in the order they came. Those with a number
  below 0 are at the end, and the focus never goes to them by itself (0x14F4E4).
- **A widget can have the focus** (0x169C70) when it is in the tree and focusable, and is the focus root or anywhere inside it. Without a root every one can.
- **Moving it** (0x169A98): the old one gets event 3, the new one event 2. Given one that can't have it, the old one loses it and nobody gets it, until the
  next step.
- **A new root** (0x449D70) takes the focus from a widget outside it. It also lets go of the widget under the touch, but asks whether the widget *with the
  focus* is outside, not the touched one: with the focus inside, a touch outside goes on.
- **While the list isn't empty**, the text of the pause screen is hidden (0x126AEC).

## 10. Picture sheets

`src/game/menus/sprite_sheet.h`. A menu shows a picture by its name. The name leads to an item: a rectangle, or several (frames), on a sheet. A sheet is a
texture's name and its size in pixels. The manager holds two tables of them, `SpriteSheets`:

| in the manager | table |
|---|---|
| +0x1A8 | the sheets by name (0x44A244, 0x449F74), each with a table of its own items |
| +0x1D4 | the items of all sheets by name (0x1C9F5C), where a sprite looks for its picture (0x1AE520). Of two with one name, the first |

The table itself (`src/game/base/name_table.h`) has 11 buckets, chosen by the ELF hash of the text, and keeps the order things were added in.

**From scripts:**

| `GUI` function | what it does |
|---|---|
| `AddSpriteSheet(name, width, height)`, 0x22B52C | adds a sheet, its size rounded; nothing if there is one of that name |
| `AddSpriteSheetItem(name, sheet, values)`, 0x230D3C | adds an item with one frame. A sheet that isn't there is made, `TextureWidth` by `TextureHeight`. `""` is the sheet `[ALIAS]` |
| `SetSpriteSheetItemFrameProperties(name, frame, values)`, 0x244CF8 | sets one more frame. The list of frames then ends with it, so frames are set in order |
| `SetSpriteSheetItemAlias(name, other, tell)`, 0x23C1E0 | takes the item `name` on the sheet `[ALIAS]` away and, if `other` is there still, makes it again from that one's first frame |
| `DestroySpriteSheetItemAlias(name, tell)`, 0x23FA2C | takes it away |

**Taking an item away** (0x44B8E8): it goes out of the table of all by its name, and the one on the sheet named is deleted. With `tell`, every widget hears of it
first through its slot +0x3C, so that a sprite can let go of it. An item of the same name on another sheet doesn't come back into the table of all.

**A frame's values** (0x4EE14C), each later line over the one before; what isn't given stays (at first the whole sheet, no angle):

1. `InitFromSpriteSheetItemFrame0`: the first frame of the item of that name, and its sheet too.
2. `UOffset`, `VOffset`, `UScale`, `VScale`: the corner and the size, in parts of the sheet; `AngleOffset`.
3. `UPixelOffset`, `VPixelOffset`, `UPixelScale`, `VPixelScale`: the same in pixels, whole numbers only. One written with a point is passed over.

**Checked:** made-up calls against the original's own functions, every number the same (`script_calls`). The ten scripts of sheets on the cartridge give both the
same 30 sheets and 431 items, up to ten frames each, with no error. They ask for 432: one item is named twice on one sheet, and the second is refused.

`DestroySpriteSheet` (0x230FC8, 0x44A904) takes a whole sheet away with its pictures. A picture goes out of the table of all only when the one of that name there
points to this sheet, so one that was made from another sheet's (`InitFromSpriteSheetItemFrame0`) keeps its name there, and an alias of a picture of this sheet
loses its name and stays on `[ALIAS]`. The original then has pointers to what it freed; ours keeps those pictures and sheets while something points to them
([fixes.md](fixes.md)). `GetSpriteSheetItemProps` (0x23BE8C) takes a picture's and a stage's name and answers `ScaleX` and `ScaleY`, the size of the picture's first
frame in parts of the stage. All sheets go when the menus end (0x139BA0, `remove_all`). **Not checked:** what the heap is for that some screens give with an item (+0x30).

### Sprites

`src/game/menus/sprite.h`, `CSprite`. It has all that a widget has, and a picture (+0x154, by its name at +0x140), the texture it is on (+0x104) and the frame
that is shown (+0x118).

- **`SpriteSheetItem`** finds the picture by name and takes its sheet's texture and its first frame. The name of the picture it has does nothing, an empty name
  does nothing, and a name that isn't there takes the picture away.
- **`Image`** sets a texture without a picture.
- **`UOffset`, `VOffset`, `UScale`, `VScale`, `UVAngleOffset`, `USelMode` and `VSelMode` don't say that the frame changed** (0x504E94, 0x505CF0): the widget is drawn
  anew, but the new value shows only once something else changes the frame, the size or the scale. `FlipX`, `FlipY` and `SpriteScaleTilesTexture` do say so.
- `BlendMode` is `AlphaBlend` or `Additive`. The two `SelMode`s are `Scale`, `Ini`, `Center` or `End`. Another word leaves what there is.
- **Its size**, when it fits itself to its picture (every sprite does from the start): the first frame's part of the sheet in pixels, whichever frame is shown.

| call | takes | answers |
|---|---|---|
| `GetSpriteImageLocalScale` | nothing | a table: `x`, `y`, the size above |
| `ReleaseSprite2D` | nothing | nothing: the texture goes, the picture stays known |
| `PlayUVAnimation` | from which second, frames a second, over and over or not | nothing |
| `SetAutoRotateVelocity` | a number | nothing |

A picture that is taken off its sheet while a sprite shows it: the sprites are told if the script says so, and let go of it. If not, the original goes on with a
pointer to what was freed; ours keeps the picture until the last sprite lets go ([fixes.md](fixes.md)).

**How it is drawn** (0x504FFC). A sprite with a texture has one picture in the pass of its stage, made when it is first drawn or has another texture (0x505928). The texture is found
by its name in small letters; the pictures in a label's text (0x50062C) take the sheet's name as it is, so a sheet written with capitals shows in sprites only. After that a sprite
tells its picture only what changed: its place, on a whole pixel (on a half one when it is turned), its size, angle, color and part of the texture.

- `SelMode` is about a picture that isn't as large as its widget: `Scale` stretches it, the others cut it (or go past its edge) at the start, in the middle or at the end.
- `SpriteScaleTilesTexture` makes the part of the texture as many times larger as the widget is scaled, so that it repeats.
- `FlipX` and `FlipY` come last and start from the whole frame, so what was cut or repeated that way is lost.

**Checked:** the drawing against the original's own (`sprite_redraw_00504FE4`), and sprites and a label's picture made by a script, each on its screen in the game's own frame
(`pictures_on_stages`). **Left out:** a sheet's file is first loaded into the heap that came with the item, if any (+0x30); and
a second way of being drawn, as one of many in something shared (+0xFC, +0x100), with what it does when the sprite goes on or off (0x5066F0, 0x504BD0), and the
functions of the shared thing that it calls (0x5528FC, 0x5528A4, 0x5528D0, 0x552874, 0x5529BC, 0x552E84).

**Nothing was found that sets +0xFC.** The constructor (0x1B152C) makes it null and +0x100 -1; 0x505A20 sets +0x100, and only when +0xFC isn't null. Searched in the
code: every single store with an immediate offset of 0xFC between 0x44A000 and 0x50A000 (two, both in other classes), every `add` of 0xFC to a register between
0x456000 and 0x509000 (only 0x505648, in the sprite's own drawing, is on a sprite), and, over the whole code, the functions that store a word, two words, a float or
a run of registers there; none of those was seen to be about a sprite, by their class or file. The six functions above are called from the sprite alone. **Not checked:** a
store through a computed offset.

### Buttons

**The game shows a button in 31 places as a picture of its own**, all sprites of two sheets: 12 in the title's menu, 17 in the pause menu, 2 in the window that asks. They are A, B, X, Y, L, R, the Circle Pad (`LS`), two sides of the D-pad, and `A_01` and
`B_01`. Seven in each menu belong to its list of the controls. The sheets have three more that no script or function names: the D-pad's other two sides and START, which one text does. A button in a text is a sign of the font: [texts.md](texts.md), "Buttons".

**Ours shows the player's own button there** (`button_sign.h`), in the picture's place and color, once the program has told the signs (`text::g_button_sign`). Without that, as in the comparisons, the sprite is the original's in all.

- The original's picture stays when the player's button has the same on it: all of them with a Nintendo controller.
- Another of the four letters is another picture of the same sheet: with an Xbox controller B stands where A was. It comes from the player's own copy.
- Anything else is a text: LB, L1, [L] for a key with one letter. Letters smaller than the font's can't be read on this few pixels, so a name is short instead, "RS" for the right Shift, by the rows `button.short.…` and `button.key.…` of `shared/strings.csv`. One
  that still has no room is cut. Of two buttons together only the second is there, with a plus before it: "+Rgt". A line of text has both, "R3+Rgt". A PlayStation controller's cross, circle, square and triangle are signs drawn by us, one character each: [texts.md](texts.md), "The four shapes".
- When a controller comes or goes, `run_game` tells the menus (`buttons_changed`): each such sprite reads its button anew, and each label with a sign is laid out anew.

What the pause menu and the lists of the controls show was looked at with their parts turned on by hand, before either could be opened.

### Shapes

`src/game/menus/touch_shape.h`. A shape is a closed line of points on a stage, with a name; a widget takes one by `ClickableAreaShapeID` in place of its own box.

- `LoadShapes(name)` (0x224AA0, 0x449AF4) loads `gui/scripts/<name>.lua`, has its `main` run, and unloads it. That calls `CreateShape`.
- `CreateShape(table)` (0x225E94) takes `ID1`, `X11`, `Y11`, `X12`, `Y12` and so on, then `ID2`, `X21`: the numbers of the shape and of the point with nothing between
  them, so `X111` is both point 11 of shape 1 and point 1 of shape 11. It ends at the first number without an ID that is a text. A shape without a first point,
  or with an X that has no Y, isn't made, and nor is any after it.
- A name used again hides the first shape (0x44B6D4, 0x44BB80), which stays for the widgets that have it.
- **Whether a point is in one** (0x6BE234): not when it is more than 0.1 outside the shape's box; always when it is within 0.001 of a corner. Otherwise the original looks
  along a line that goes 100,000 across and 100,000 down, finds the nearest side that it meets, and answers by which way that side faces. So the order of the
  points counts: a shape given the other way round is inside out. A second way, by counting the sides beside the point, is there for callers that ask for it; the
  menus don't.

The shapes in the player's own copy: one script, 14 shapes of 4 to 8 points, all of them made.

### Symbols

`src/game/menus/symbol_tables.h`. The manager's list at +0x190 holds tables of symbols by number. `AddSymbolTable(number, name)` (0x22B5DC, 0x44A0FC) reads
`gui/symbols/<name>.uct`, whose first two numbers are the first character and the last. What follows them isn't known. `AddSymbolGlyphTable` (0x233660) takes
three texts and only makes the list longer.

**Nothing uses them:** no script names `AddSymbolTable`, the cartridge's own file list has no `gui/symbols` and no `.uct`, and the one function that looks a symbol up (0x449E60,
from the labels) finds the table and still answers 0. That one isn't ported; it belongs to the labels.

## 11. Labels

`CLabel` (src/game/menus/label.h) is a text with lines, pages and pictures. How its text is broken up is in docs/texts.md, "Labels".

- **Laying out is put off.** A new text, font or stage only marks the label (+0x11C); its next `redraw` lays it out, if it is on and in the tree. 0x5021C8 does it
  at once. Coming into the tree or leaving it marks it too, and leaving frees its lines.
- **The first values** (0x502D50): in the middle, at most 0.95 of the screen wide, `digital_hefty`, marks on, and as large as its text (`Autosize`).
- **Three fonts set the line height**, in pixels: `digital_medium` 15, `digital_hefty` 16, `digital_big` 18. `digital_small` leaves the one that was set.
- **A text that comes out the same changes nothing**, not even the text that was given (0x503A9C). So after a change of language the older one is looked up again.
- **Letter by letter:** +0x194 is how many glyphs show, over the lines in order, -1 for all; the label then puts the number there itself. 0x5033E4 sets it.
- **What it draws with:** a line of text for each line (`line_items`; docs/scene.md, "What a layer holds") and a picture for each picture. The pictures aren't ported: `label_items.h` and
  `menu_calls.h` list what is asked of them, functions that do nothing yet.
- **Colors are a quarter:** a widget's color goes to the items times 0.25 (the number at 0x6C841C), kept between 0 and 1. A picture in a label is also 0.925 as bright.
- **A quirk:** when lines from a later one on are shown (+0x184), the lines move up and the pictures in them don't. Nothing seen sets that number to anything but 0.

**`CText`** (src/game/menus/menu_text.h) is the simple one: one line as it stands, without keys, marks or pages. A 9 before a character makes that character's number
the pixels to the next one. It takes a text of at most 127 characters: more run over the room it copies them through (0x1B1388).

**By name** (`label_properties.cpp`), beside every widget's own:

| name | type | of | does |
|---|---|---|---|
| `Text` | text, whole number | both | the text |
| `Font` | text | both | `digital_hefty` and the like |
| `TextAlignment` | text | both | `Left`, `Centered`, `Right`; anything else changes nothing |
| `EmbeddedSpritesSuffix` | text | label | what its pictures' names may end in; counts from the next time it is laid out |
| `Outline`, `IgnoreTextWidthAutosize` | yes or no | label | the font's outline; `Autosize` leaves the width alone |
| `CurrentPage` | whole number | label | one that isn't there changes nothing |
| `MaxLinesPerPage`, `MaxVisibleLines`, `MinCharWidth`, `LineHeightOverride` | whole number | label | lays it out anew |
| `MaxTextWidth` | number | label | in parts of the screen |

Scripts call `GetCurrentPage` and `GetNumPages` (a whole number) and `SetParseSpecialCharacters` (yes or no: whether `@` and keys mean something) of a label.

**Checked:** 610 steps (`label_steps`: texts, fonts, pages, places, orders, names, calls) tell the items the same and leave the two widgets the same, bit for bit, on
both processors. Fonts, pictures and keys were made up. **Not checked:** a first line other than 0 (+0x184).

## 12. How the main menu is made

**Ported:** the root of it (`main_menu.cpp`: 0x2AE68C, 0x2AEE3C, and of the class its constructor, its destructor and what it does when it is
entered and left), how code finds and makes a part (`menu_parts.cpp`), and all of 0x4B2FA0 (`on_start`: `main_menu_parts.cpp`, and `main_menu_states.cpp` for
the messages, the handlers and the states).

- **The root** goes under the menus' root as the first child, on stage 1, and is then switched on. The widget that its script makes (+0x15C) is its child (added at
  0x4B3208). The root switches it on and off when it is entered and left, deletes it when it goes, and it gets the focus.
- **The root's name and values** stand in the code (0x2AE68C), and in ours too (see "The data"). `MainMenuMode::enter` (0x2AF0B4) makes the menu, and `leave` (0x2AF43C) takes it away as a level begins.
- **A sprite made in code** (0x1AE520) isn't made at all when no sheet has its picture. A container (0x6ACBD4) always is. Neither puts what it makes into a container, and
  neither goes through the classes' names as a script's does.
- **Three textures** are loaded by the constructor (0x4AC2A0) and held until the menu goes. The tests have no resource manager, so there nothing is loaded: not tested.
- **A button's record** (0x98 bytes, 0x4C1364) has the widget that is chosen or touched, one or two pictures on it, and three sets of three colors. What picks a color from a
  set isn't read yet. **A large button's** (0x6C bytes, 0x4C84B0) has its base, its mark for something new, its label, ten colors and the names of two pictures.
- **A file's record** (0x158 bytes, in a list at +0xFE4) has its container and background, eleven colors, the names of two pictures and 23 parts of the script's. Four texts and
  ten numbers in it and a pointer to the file's data start empty: "The three files' data".
- **The gallery on the upper screen** is made in code: a background of one picture mirrored to four quarters, and four quarters of the gallery's picture
  (`gallery_quarter.cpp`, 0xF8 bytes each at +0x978), each with an image, a frame of eight pictures, and a padlock with two circles and two sets of lines. A quarter has three
  states (0x4B2008): nothing is seen, locked, and its image. The first 0x94 bytes of a quarter are how far its opening is ("The gallery").
- **The large buttons' marks** start switched off. The original asks a byte of the record first that it never set (docs/fixes.md).
- **The states** (+0xFCC) are a list of 50 records of 0x58 bytes, copied from constants at 0x6C6164: 11 member functions each, 241 different ones in all, 111,744 bytes. In
  18 states all 11 are the common ones, which other states have too for what they don't need. Ours holds their addresses in the original; which are ported: see "The main menu's step".
- **State 11 is where it starts** (0x4A92A0), and it goes on to **state 12, the title** (0x4AC268). That one switches on the logo, its flare and the copyright line, and its label
  is "#GUI_MSG_PRESS_START" (0x4C228C). State 29 shows a message.
- **The messages** (24 records of 0x20 bytes at +0x1000) are the texts state 29 can show, chosen by the number at +0xFA0: a text's key, whether the background's circle keeps its color as the message
  comes and as it goes (0x4CC24C), and the state after it (0x4C21B8). Five have no text in the code. The byte at +0x1C goes on to +0x145 with the change of state.
- **The handlers:** 18, all for a touch (event 25, at the widget itself): the four lower buttons, the four large ones, the three files' backgrounds, the intro's text and the large text, the
  message's button, up and down, and the gallery's arrows. Each calls a member function of the menu (vtable 0x6E5518, 0x6AD01C). Those aren't ported, so in ours a touch only says so in the log.
- **Not there yet:** the members that no ported code uses.

0x4B2FA0 is 50,128 bytes and makes 2,096 calls to 80 functions (counted by script from the disassembly). It
is run from 0x2AE68C, which makes the menu's root widget (0x1314 bytes, constructor 0x4E437C) and then calls 0x4A92A0. That 0x4B2FA0 is
reached through the vtable of class 00795B34 comes from the inventory. There is no loop over data: every part is written out.

| from | bytes | calls | what it does |
|---|---:|---:|---|
| 0x4B2FA0 | 1,948 | 80 | five properties, the composition from its script (0x44A7FC), three sprites made in code |
| 0x4B373C | 3,436 | 110 | the 24 messages in the menu itself (+0x1000 on) |
| 0x4B44A8 | 17,544 | 785 | 106 parts found by name (0x4F1108), checked for their class and kept; 13 button records among them |
| 0x4B8930 | 5,868 | 222 | the upper screen: 14 parts made in code and put into their containers |
| 0x4BA01C | 588 | 14 | a picture sheet's item with seven numbers (0x6BCCCC), and the gallery's bars (0x4DED74) |
| 0x4BA268 | 2,384 | 90 | two labels (0x503D30) and a sprite made in code, two parts found |
| 0x4BABB8 | 1,592 | 65 | 11 more parts found, two button records |
| 0x4BB1F0 | 1,776 | 33 | three file slots, 0x158 bytes each, put into a growing list |
| 0x4BB8E0 | 8,528 | 573 | the slots' parts: 72 found, each kept in its slot (0x17D308 gives slot n) |
| 0x4BDA30 | 756 | 21 | 18 event handlers (0x6AD0CC) |
| 0x4BDD24 | 5,708 | 103 | the 50 states, copied from constants into a list (0x4BFD6C, 0x6B08A8) |

The borders are to the nearest call; the sum is the whole function.

**The repeated shapes**

- **Find:** name, 0x4F1108 in a container, class check (0x1EB828 with 0x18E528, 0x12726C, 0x127200 or 0x13AB6C), a counted handle (0x1BFBEC,
  0x6A60F8, 0x17CD88 or 0x6A605C) stored in a member. 194 times. Often one setter follows, mostly the color (0x1CA2E8, 43 in all).
- **Make:** 0x1AE520 (12 times) or 0x6ACBD4 (6), then the same setters with constants (0x4A609C, 0x1AF928, 0x1AF8C8, 0x1AFBE4, 0x1AF714,
  0x1AF9FC, 0x4A6070, for sprites also 0x1CA2E8 and 0x50660C) and 0x1B11F4 into a container.
- The compiler wrote the handle's null check out at each use: the decompiled body has 326 of them. In ours that is one accessor.

**How much is repetition.** The finds, makes, string records, handlers and constant records fill about 47 of the 50 KB. By statement, not byte, what is
left as logic of its own is: the property set at the start, the class checks' "not found" way (the member becomes empty, nothing fails), the three
slots' list, the gallery's bars, and the calls to 0x4B0B34, 0x4B2008 and 0x4DED74.

**The data.** The names, places, sizes and colors of the parts and the paths of the textures that stand in the game's code stand in our source, with their
addresses (Owen, 2026-12-24). What is in the game's files (pictures, texts, sounds, scripts) is read from the player's copy.

**Called and not ported** (bytes; the ones under 70 left out)

- Handles: four getters of 156 and three assignments of 96 with the same body, one template each in ours.
- Around it: 0x4DC018 1,092, 0x4DF0FC 416 and 0x4E070C 172, which 0x4A92A0 calls.

**A cut into pieces**

1. The helpers: handles, find, make, setters in one go, and 0x2AE68C with the root's constructor. About 6 KB. Ported.
2. The lower screen's finds and button records, 0x4B44A8 and 0x4BABB8, with the start at 0x4B2FA0. 21 KB. Ported.
3. The slots and their parts, 0x4BB1F0 and 0x4BB8E0, with the slot's own functions. 13 KB. Ported.
4. The upper screen, 0x4B8930 to 0x4BABB8, with 0x4DED74, 0x4B0B34 and 0x4B2008. 17 KB. Ported.
5. The messages, the handlers and the 50 states. 10 KB. Ported.

1 comes first; 2 to 5 don't call each other, but 3 to 5 fill members that later states read. A test can run the original once over a made-up tree and
compare every widget and member at the end.

**Not checked:** what the button records' fields mean, what the functions that 0x4A92A0 calls do, and whether every part the function looks for is in the script.

### The main menu's step

**Ported** (`main_menu_step.cpp`, `main_menu_title.cpp`, `main_menu_file_screen.cpp`): the start (0x4A92A0), the step (0x4E3B60), the change of state (0x4E40A0), and of the states' 241 functions those that the title
needs: enter, step and leave of state 11, all of states 12 and 13, and the common ones that do nothing or only give the script's widget the focus.
`CLowerScreenMenu::call_function` calls them by their address. For one that isn't ported it writes "The main menu needs a part of the game that isn't there yet" with the address in the log.

- **It steps by a 30th of a second**, whatever time has passed. Only on the way from another state than 35 to state 34 or 35 does it take the time it is given.
- **A change** begins with 0x4E40A0, which sets +0x144 (a change), +0x146 (the old state isn't left yet) and +0x145 (as asked). From then on a step calls the state's fourth or fifth function
  in place of its third: the fifth when +0x145 and +0x146 are the same. Once the old state's has done its part it calls 0x4C8994, which sets +0x14C to 2. The next step does nothing, the one
  after leaves the old state (its second function), enters the new one (its first) and calls the new one's fourth or fifth, until that calls 0x4C8994, too, which ends the change.
  Asked to, 0x4E40A0 leaves and enters at once instead.
- **What was pressed or touched during a change** is kept (+0x150, 1 to 19) and done at its end (0x4C8994, 1,356 bytes). Only the first one is kept, and only once the
  old state is left: what comes before that is lost.
- **State 11** waits a tenth of a second. Everything is black at the program's start; after a game the logo's background shows at once.
- **State 12, the title,** comes within half a second (0x4D5990), then its label goes from full to a tenth and back in 1.5 seconds (0x4C5538, with the curve 0x1E4B7C). A leads on to the files (0x4C82E0).
  Nothing else does anything there, a touch of the lower screen and START included. Left alone it stays: its step only moves the label's alpha, and counts nothing else.
- **Now and then the two models behind the menu move** (+0x1310, 16 to 20 seconds, one of four animations, never the last one again). In states 11, 12 and 13 that time is set so high that it never comes.
- After a run with `--frames` the program says which state the menu was in: 12 is the title.

### The main menu's buttons

**Ported** (`main_menu_input.cpp`). The menu itself has the focus's events come up to it from its script's widget, and stops each one there, whether or not it does anything. So the focus never
moves, and which file or button is chosen is the menu's own business (+0xF50, +0xF64).

| what | address | kept as | what it does |
|---|---|---:|---|
| A | 0x4AC7A0, touched 0x4C543C | 1 | the state's own function for it (+0x30 of the state) |
| B | 0x4E4028, touched 0x4C54B8 | 2 | the state's own (+0x28) |
| L, R | 0x4E41D4, 0x4E42A8 | 3, 4 | in state 28 one of the amiibo's two texts of help, state 29 |
| right, left | 0x4D17F0, 0x4CBF0C, also touched | 5, 6 | in states 30 to 33 the gallery's next or last image ("The gallery") |
| up, down | 0x4C7E44, 0x4CB688 | 7, 8 | in the 12 states with the large buttons the next one that is there; in state 13 the next file (0x4AA400); in state 37 the next file that isn't the one copied. All go around the end |
| a large button | 0x4CB2F4, 0x4CB39C, 0x4CB448, 0x4CB4F4 | 9 to 12 | chosen by the first touch (0x4C41B8); the state's own function for that row by the second |
| a file | 0x4CBA04 | 13 to 15 | in state 13 chosen by the first touch, accepted by the second, as by A (0x4CB9E0). In state 37 the first (0x4CE6EC) isn't ported |
| copy, erase | 0x4CB5A0, 0x4D1708 | 16, 17 | in state 18, on to state 36 or 22 |
| the text's arrows | 0x4AF668, 0x4C1004 | 18, 19 | in state 28 (0x4C20A0, 0x4C81B0, not ported) |

- **A state that isn't ported isn't gone to.** `CLowerScreenMenu::can_go_to` looks whether the functions that the change needs are there. If one isn't, the log names it and the menu stays
  where it is, as it would hang in a change that never ends. Nothing has to be taken out later: the check passes by itself once a state's functions are in `find_function`. A test that
  compares the press alone turns it off (`s_stays_out_of_unported_states`).
- The sounds are group 4's ([audio.md](audio.md)), which no pause holds.

### The three files' data

**Ported** (`main_menu_files.cpp`, `file_summary.cpp`): the title's other change (0x4D3518), what puts a file's data on its button (0x4C5EE8), and a number as a language writes it (0x2F3BC4).

- **The mode MAINMENU keeps a record for each file** (0xA4 bytes at +0x60, +0x104, +0x1A8; as made, 0x13389C, there is no file), and +0x258 says that they are read. The names that the values have
  in a saved file come from what reads them (0x3F8B98).
- **What the original does** (0x26FAA8, as the mode is entered): it gives a job to a thread of its own (0x2F749C, kind 5; the thread's 0x134900), which reads every file of the save (0x3F8A04,
  0x3FA2D4). Once it is done, the game copies what was read to the three records and sets +0x258 (0x116CB0, its part from 0x117154, 0x133BCC).
- **Without a file** the list of the save's files is empty, or can't be had (0x3FA330, 0x3FA344). Both ways the job's result is 0 with nothing in its list (0x3FABD8, 0x3FAC30), the copying is passed over
  (0x11717C) and +0x258 is set just the same (0x117D44 to 0x117D80). The records stay as they were made. Ours comes to the same.
  It then also calls the script function `slots.OnRetrieveSlotsInfoFinished` (0x117D94), for the scripts' own list of files, which ours doesn't: no part of the main menu that was read asks for that list.
  A save that can't be opened at all gives the result 5 and a message instead (0x3F8A30, 0x116D6C); ours has no such case. Whether a cartridge that was never played comes to that, or is formatted before: not checked.
- **Ours** has no second thread: `read_save_summaries` reads the three folders in the step that asks. A save that is damaged has a look of its own there: [saves.md](saves.md), "What ours does".
- **What is taken from a file** (0x3F8B98, `file_summary.cpp`): there is one only if the save's section `PLAYER` has `LevelID`, `ScenarioID` and `StartPoint`. The percent is the sum of nine areas' progress in the section `GAME`, of 150 in all.
- **From the title to the files** takes a quarter of a second, in which the logo, its flare, the copyright line and the middle fade; the way back is the same the other way round. The first time,
  each file's data then goes to its button.
- **If the files aren't read by then,** the pop-up comes with "#GUI_SAVE_DATA_CORRUPT", without its button, and stays until they are, three seconds at least.
- **A file shows** its letter; the energy past the whole hundreds, with a picture for each hundred, full or empty; the three reserve tanks; the Metroids left; normal, hard or fusion; the time; the
  percent, with a decimal below 100. A completed game has two more marks. An empty one has the letter and the label for a new game.
- **The numbers** follow the language: a comma in German, Italian and Dutch, and in German a space before the percent sign.

### The file screen

**Ported** (`main_menu_file_screen.cpp`, the buttons in `main_menu_input.cpp`): state 13 is entered (0x4C29EC), left (0x4C112C), stepped (0x4C5B38) and changed (0x4D6730, 0x4D3AEC);
another file is chosen (0x4AA400), one is accepted (0x4CB9E0, 0x4CBA04), and B leads back to the title (0x4C86B0).

- **It comes in a quarter of a second** (0x4D6730): the upper bar from above, the lower one from below, the files from the right. The way back to the title is the same the other way round. From states 22 and 38
  only the files that aren't chosen come, from the left. To and from what can be done with a file (0x4D3AEC) the chosen file stays and the others go to the left.
- **From the title** the first file is chosen. From another state the one that was chosen still is.
- **The chosen file** (0x4AA7FC) comes and goes once a second, by the menus' curve. The two lines around it (0x4DA958) and Samus's picture beside it do the same. The two lines also go around a large
  button; which of those are narrower depends on the state.
- **When another file is chosen,** the lines go in an eighth of a second and come at the new one in another, while both files' colors change over a quarter. An accepted file flashes: in a tenth of a second
  to the brightest look, in another down again, then to its faintest. The lines start from
  where they are, but by the plain share of the way and not by the curve, so they jump a little. Going down has the sound "hud_up", going up "hud_down" (0x4AA764 to 0x4AA7E0). The two marks of a completed game don't join in: at each of these borders they jump.
- **An accepted file** leads to state 18 when there is a game in it, to state 14 when not (0x4CBBEC).
- **The lower buttons** (0x4D0E28) take a quarter of a second to their colors. A pressed one flashes first. As the screen comes, the ones to copy and to erase have the "on" colors.
- **The corners of the upper bar** (0x4E1D30) move apart for a wide title: from 0.3125 to 0.625 of the screen's width.

### The scene behind the menu

The room `s010_cockpit` is loaded like any level ([level-loading.md](level-loading.md)). Its own script starts "relax" for Samus, her ship and the planet (`SetEntityAction`), and takes the baby away (`DisableEntity`). Without
"relax" the planet stands in its model's own place, far off and small. The menu asks for the rest (`main_menu_calls.cpp`):

- **The view** (0x4C5C04) is a camera's file with 18 options, the same each time but for five: how fast it goes there, whether it is there at once, whether it goes round, and the script's function at its end. `exterior.bccam` at the title,
  `enter.bccam` as a file is accepted, whose end calls the script for the view inside, and `zoom.bccam`. The room's script plays `exterior.bccam` too, a little before.
- **Actions** (0x1E1FF8) of the baby at the title, as the file screen is left and as a file is accepted; and every 16 to 20 seconds one of four for Samus and her ship, never the same twice in a row.
- **The baby is there** (0x1B9B64) from the moment a file is accepted, if that game was completed.
- **What it does then** it chooses itself (`CMenuAnimationChangeComponent`, 0x420D94; `src/game/world/menu_animation.h`). Each time an action of its ends it begins one of "relax1", "relax2", "relax3" and "exit", by chance, and the same may come again. While "exit" plays it begins none: what follows that is in its file.
  `menu_animation` compares it with the original's over 4,000 drawn ends, and `ending_in_play` watches it for a while behind the file of a finished game.

### What the title still misses

The calls below are in ours as functions that do nothing (`main_menu_calls.h`, `game_steps.h`). What a player misses by each:

| in the original | bytes | what a player misses |
|---|---:|---|
| 0x16C948 | 604 | the sounds of the buttons |
| 0x1B237C | 240 | the end of the sound that a page of the story types with |
| 0x4C1570 | 464 | the title's music, and that of the file screen when it isn't come to from the title |
| 0x51D388 | 172 | a setting of the sound player, with 5 and 1 on coming to the title and 5 and 0 on leaving it; what is heard of it: not checked |
| 0x26C724 | 1,584 | the camera "MainCamera", through which the scene behind the title is seen |
| the scenario asked for (0x143918, then 0x116450) | 2,144 and what it calls | the room and the models behind the title (`s010_cockpit` of `c50_gui`). It is asked for, but nothing loads it |
| 0x1AE62C, 0x18F934 | 16, 48 | nothing seen at the title. The map writes into the game's blackboard where Samus has been ([minimap.md](minimap.md)), and that is then locked until the scenario has loaded. Ours doesn't lock it, as nothing would open it again |
| 0x26E958 | 216 | the saved profile (its files are "game" and "pkprfl"); what is in it: not checked |
| 0x6B37C4, 0x15197C, 0x523790 | 72, 8, 156 | nothing at the title: an object that it seems reads amiibo, not checked |
| 0x39AEC4, with 0x122E90 | 124, 56 | a number of a shader, set to 0; what is seen of it: not checked |
| 0x13CEE4 | 16 | a byte of the renderer (+0x238) that says a menu is open; what is seen of it: not checked |

Of 0x163BF4 (328 bytes, on the list of husks at 0x76F278) ours has all but two flags of the seal: [husks.md](husks.md).

### The large buttons

**Ported** (`menu_buttons.cpp`, which the pause menu shares, and `main_menu_big_buttons.cpp`): one is chosen or accepted (0x4C41B8, 0x4D6F38), glows (0x4D74F4) and is placed with its text and mark (0x4C840C). There are four, each a base, a text and a mark for what
is new. Most screens after the files use them.

- **They behave as the files do**, with the same times: another one chosen has the lines go in an eighth of a second and come at the new one in another, while both change color over a quarter; an accepted one flashes and
  ends faint; the chosen one comes and goes once a second.
- **The lines around them** are 0.85 of the screen wide and a little off the middle in states 14, 18, 22, 38, 40, 41, 42, 44 and 46, and as wide as the screen in the others.
- **The sounds** of up and down are swapped, as on the file screen.

### From an empty file to the game

**Ported** (`main_menu_new_game.cpp`, `main_menu_story.cpp`): states 14 and 35, and of 34 the way of a new game.

- **State 14 comes in half a second** (0x4E0994): in the first half the chosen file moves up to the first one's place and its frame opens downward, in the second the message and the button come. The way back is the
  same the other way round, while the upper screen's black comes over it. On to the story (0x4DFF3C) it takes a second: the bars and the middle go in the first quarter.
- **Play** (0x4E30C8) also starts the tune "m_prologue99" (0x1B5CB0).
- **The story** (0x4CA968) has ten pages, and each goes through six parts (+0xF6C): it begins; its text and its picture are put there; both come in half a second; the text types itself out, 33 letters a second,
  with the sound "hud_typingtext" over and over; it rests; and it goes in half a second.
- **A** (0x4D15B8) shows the rest of a page that is typing, and leads on from one at rest, with the sound "hud_text". While a page comes or goes it does nothing. **B does nothing** in the story (its function there is 0x4AE43C, which is empty): there is no way back to the files.
- **The texts** are "#GUI_CUTSCENE_OPENING_1" to "_10" (0x7960E4), read from the player's copy. The first page has no picture and the upper screen stays black. The nine others have one each (0x4D70E4, 0x4D71C8), in three sprites from three
  textures: the left eye's, the right eye's, and one for both. The page before's are freed as the next one's are asked for, the last ones as the state is left (0x4C76E4).
- **The small sign that A leads on** stands below the text, halfway to the label's end, while a page rests, and comes and goes three times in two seconds (0x4CA3A8).
- **From the last page to the game** (0x4DBE48) it takes three quarters of a second: text, picture and circle go in the first half second or so, then the logo's background comes.
- **The calls for the music** (0x4C1570, 0x1B5CB0) do nothing in this test, which has no player of it, and those for the scene behind the menu (0x4C5C04, 0x1E1FF8, 0x1B9B64) do nothing in this test, which has none. It compares that they are made, in order, and with what (`on_menu_call`).

The sizes are in bytes; each state's functions are enter, leave, step, the two changes, B, A and the rows.

| state | what it is | its own functions | bytes |
|---:|---|---|---:|
| 14 | an empty file accepted: "#GUI_MSG_NEW_FILE_CREATION" and one large button, "#GUI_PLAY" | 0x4D9A90 2,820, 0x4D662C 260, 0x4DD144 120, 0x4E0994 1,300, 0x4DFF3C 740, 0x4DD4F4 132, 0x4E30A8 32, 0x4E30C8 372; three rows of 4 | 5,788 |
| 35 | the story's text, ten pages (+0xF68, 0 to 9), 33 letters a second; A shows the rest of a page, then the next page | 0x4C91B8 560, 0x4C76E4 184, 0x4CA968 1,628, 0x4DD264 4, 0x4DBE48 464, 0x4D15B8 336 | 3,176 |
| 34 | the game starts, all of it in the enter function | 0x4A94C0 3,856 | 3,856 |

- **The way:** B in state 14 leads back to 13. Its button (0x4E30C8) sets +0xF9C, moves the camera in ("zoom.bccam") and goes to 35. There is nothing else to choose. A on the last page in 35 goes to 34 (0x4D16D4).
- **The menu's own helpers that they need:** 0x4C41B8 1,308 (a large button is chosen) with 0x4D6F38 428, 0x4C840C 164, 0x4D74F4 1,636; for 35, 0x4CA3A8 276, 0x4D70E4 228 and 0x4D71C8 508. That is 4,548, and 17,368 with the three states.
- **Outside the menu:** 0x1B237C 240 (the typing sound is stopped), 0x1B5CB0 932, 0x15454C 1,180, 0x172CA4 516 and 0x1510D8 264 (sound and music, it seems), and the calls of the table above, which can stay as they are.
- **State 34** (0x4A94C0) first ends the sound: a flag of the player is taken back (0x1510D8), the music ends within a second (0x172CA4), and all of it goes down to nothing in 0.4 seconds. Then the chosen file goes one of three ways:
  - **Without a game, and Play was pressed** (+0xF9C). Ported, about 0.6 KB of the 3.8. The profile gets its name, `profile0` to `profile2` (0x26CD54), and is begun (0x26D13C): the five boards are emptied, the script `Init.InitDefaultSettings` fills the settings, and the
    version goes into the profile's GAME as `CreatedBuildVersionNumber`. Then the script `Init.CreateAndInitNewGame` gets the difficulty. It calls `Game.SaveNewGame` and `Game.ResetTotalPlayTime`, and `Game.LoadScenario` (0x229AB0), which asks for INGAME, unless that is on, and for the level.
  - **Without a game, but not by Play:** 0x26C11C, 0x116CB0, and six flags of the reserve tanks into the profile's SETTINGS, which written out are most of the function. Then the same script. That is a new game over the one in the file: "A new game over a file", below.
  - **With a game:** its "ProfileID", 0x26C11C, the mode INGAME, then 0x26FA3C (108). Ported: [saves.md](saves.md), "Going on".
- **0x26C11C** (532) empties the boards and has a thread read the profile's file. **0x116CB0** (4,460) is no step of a new game: it returns at once unless a save or a load has just ended (+0x3B4 on, +0x3B5 off), and then tells the scripts and MAINMENU what came of it. By its kind (+0x3DC): 2 read,
  3 saved, 4 deleted, 5 the three files' summary, which is most of it.
- **Nothing is written by the start of a game itself:** 0x26D13C writes the file (0x26C330) only when its last argument isn't 0, and here it is. `Game.SaveNewGame` does have the original write (0x26C330 with 2). Ours too: [saves.md](saves.md).
- **What the first level's own script then asks for:** its cutscene, which ours passes over ([cutscenes.md](cutscenes.md)), so Samus stands on the ship at once; that the player can't steer meanwhile (`Game.SetPlayerInputEnabled`, 0x23AF9C); and the ship's part ([smart-objects.md](smart-objects.md)).
- **Checked:** `menu_scripts_of_the_dump` starts a game for each file, with each difficulty and in three modes, by two script functions made up for it, and compares the boards byte by byte, the request, the mode, the profile's name and the time played; and LoadScenario with six sets of arguments in each mode. Stood in for: the sound,
  and the wait for a save that is being written (0x11FB00). `new_game_in_play` goes by a gamepad's A alone from the title into the first level, with the game's own scripts, of which none fails, and Samus walks.
- **An existing file** goes to state 18 instead: the next part.

### A file with a game

**Ported** (`main_menu_game_file.cpp`): state 18, twelve functions, 13,484 bytes (enter alone 8,224).

- **The screen comes like an empty file's** (0x4DDF60, by 0x4D42D0): half a second, the file's button up to the first one's place and open downward. It shows all that the small one did. The change isn't over before the profile's file
  is read (+0x155). Ours reads it at once.
- **Three large buttons:** go on ("#GUI_CONTINUE"), a new game in this file ("#GUI_NEW_GAME"), and the options. B leads back to the files; the lower screen's two others copy the file and erase it.
- **A mark on "new game"** (0x4CC6CC): the game was completed, and Hard Mode, or Fusion Mode once that is unlocked, wasn't looked at yet.
- **A mark on the options:** the menu for amiibo is unlocked and wasn't opened, one of the gallery's images has more than was seen of it (0x4D810C), or the game was completed and the credits weren't opened. For an image the options first show a message
  (14 in state 29), once while the program runs (+0x157).
- **The gallery's eleven images** (0x3FA034): nine areas', one for all of them, and the last. Each has 0 to 4 quarters, by the area's steps from the save's section `GAME_PROGRESS`. The last one is there once the tenth is whole and was seen whole.
- **Go on** (0x4E0EA8) takes a second (0x4DD578): the bars and the circle go first, then the logo's background comes, and state 34 starts the game.
- **Copy and erase have no button in the original:** they are only touched (0x4CB5A0, 0x4D1708), and the menu's functions for X and Y do nothing. **In ours X copies and Y erases,** by the player's own buttons for those two, and only on this screen. What to press
  stands beside each picture (`make_key_signs`); a touch does the same as before. X and Y are the 3DS's names: by their places an Xbox controller's Y copies and its X erases, and so its signs say.
- **A damaged file** in ours: its text says so on the large button, there are no three buttons, and only erase and B do anything ([fixes.md](fixes.md)).
- **Checked:** `menu_scripts_of_the_dump` compares all of it: each file and back, each way on, entering from ten states with eleven kinds of marks, and both changes to and from eleven states at twelve times of their way. Stood in for: the reading of the
  profile, which `new_game_in_play` has.

### The options of a file

**Ported** (`main_menu_options.cpp`): state 23, eleven functions, and state 27, the way to the credits, six.

- **Two to four large buttons** (0x4AED80): the controls ("#GUI_CONTROLS") and the gallery ("#GUI_GALLERY") always; the menu for amiibo ("#GUI_AMIIBO") once an amiibo was used; the credits ("#GUI_CREDITS") once the game was finished. They stand in the middle by how many there are. The first is
  chosen, or the one that the player comes back from. B leads back to the file (18).
- **Marks:** the amiibo's and the credits' buttons are marked the first time that they are seen, and that goes into the file at once (`AmiiboButtonSeen`, `CreditsButtonSeen`), without its game being saved. The gallery's is marked until its new images, or what an amiibo opened there, were looked at.
- **The original waits until the profile is written** (+0x155). Ours writes it beside the game, and the menu goes on ([saves.md](saves.md)).
- **The controls in ours are our own page** where keys and gamepads are set up, as in the pause menu, in place of the list of the 3DS's buttons (state 24): [fixes.md](fixes.md). It lies over the menu, which waits, and the options are there again as it closes.
- **How loud the game is** has no place in the original's page. As in the pause menu's options Y opens ours, and a line under the buttons says so ([audio.md](audio.md), "How loud the player wants it"). It has room below a fourth button, too, which only an amiibo leads to.
- **The credits** (0x4AD42C) take half a second to darken the menu. They are another place then, with small scenes behind the names, and end with a picture of Samus without a time: the first time the first of those that the player has earned with this file (`SuitsUnlocked`), and each time after it the next, around, while
  the program runs. START twice passes over the names. Then the title comes.
- **State 27** is what would be seen while the names go by over the menu itself: the bars, with a title and the button to go back. That is for a file whose game isn't finished, and such a file has no button for the credits. So it is seen for no more than a moment.
- **Not ported:** the amiibo's menu (28). So ours doesn't show its button ([gift-bags.md](gift-bags.md), "In place of amiibo").
- **Checked:** `menu_scripts_of_the_dump` compares both states with 24 kinds of files, from and to each state that they tell apart, at ten times of each change; every button; which picture comes for each of the three files; and all of it in a row. Our own page isn't in that. `file_options_in_play` goes by keys alone from a
  finished file to both of our pages, to the gallery, back, and twice through the credits to the title.

### The gallery

**Ported** (`main_menu_gallery.cpp`, `gallery_quarter.cpp`): state 26, its menu, and state 30, the images of the areas. States 31 to 33, what an amiibo opens there: `main_menu_gallery_extras.cpp`.

- **Its menu** (0x4AE440) has one large button for those images ("#GUI_CHOZO_STORY"), and one each for three more kinds that only an amiibo opens, and in ours a gift bag ([gift-bags.md](gift-bags.md)). A button is marked while something behind it is new. B leads back to the options.
- **Which images there are:** ten, and an eleventh once it was seen (`m_image_count`). How many quarters of each are won is in "What a file says". It begins with the first image that has a new quarter, else with the first one.
- **Left and right** go through them, on the pad, the stick or the arrows (0x4CBF0C, 0x4D17F0); at both ends it stops. The screen goes black for an eighth of a second to each side (`m_gallery_part`, step 0x4C46D4). One more press meanwhile is kept, B also (`m_kept_input`).
- **A quarter that isn't won shows a padlock and nothing else:** its part of the image isn't given to the sprite at all (0x4CEDC4). One that is won is shown in blue.
- **New quarters open** as their image comes, one each half a second, 3.2 seconds each (0x4AFD5C): the padlock blinks and goes, lines close in and open, and the image flashes in. No button does anything meanwhile. Each counts as seen when it is open, and that goes into the
  file at once (`..._CHOZO_SEEN`).
- **With all four seen** the image becomes whole a second later, in its colors (0x4D5BEC).
- **The tenth image leads to the last one** (0x4DC8A8): two seconds after it is whole it turns red, and out of the black comes the eleventh, for twenty seconds with its own music. It is then marked as seen, and the menu of the gallery comes. Someone who leaves the program before that finds the
  tenth image locked again, and it opens anew: 0x3FA034 counts it as not seen until the last one was.
- **What it sounds like:** its own tune in place of the menu's; the sounds behind the menu are hushed until it is left.
- **In the one view** an image fills the view as on the 3DS, and of the lower screen only the way back and the number between its arrows are seen, small at the bottom, and only for a moment ([one-view.md](one-view.md)).
- **A slip of the original's that stays:** going from one image to the next it lets go of the sheet for both eyes of the new one, not of the old one. So those stay in memory until the menu goes; nothing of it is seen.
- **Checked:** `menu_scripts_of_the_dump` compares both states: the menu with each set of what an amiibo opens, from and to each state, every button; the images with none, some and all quarters, both ends, presses at thirteen times of a change, new quarters in one to three images, one that becomes whole, the
  tenth with the last one, and what goes into the file. `gallery_in_play` goes by keys alone from the title to an image whose quarter opens, one that becomes whole and one that is locked, and back.

**What an amiibo opens** is the same for all three (`enter_extras`, `step_extras`): 37 pictures of Metroid II (0x4C779C), 35 of concept art (0x4C1BC4) and 21 pieces of music (0x4AC328).

- **It begins with the first one,** and left and right go around at both ends. That it was seen is in the file as soon as it opens, without its game being saved (`GalleryMetroidIISeen`, `GalleryConceptArtSeen`, `GalleryMusicSeen`).
- **Between two pictures** it is black, as between the areas' images. Between two pieces only the name on the upper screen fades out and in. One more press meanwhile is kept, B also.
- **A piece plays** in place of the one before, each of which fades within 0.2 seconds (0x4CEC7C). The pictures leave the menu's tune as it is. B in the music ends the piece and gives the menu its tune back (0x4AEC7C).
- **Each picture is a sheet of its own** (0x4CA258). The one before is let go of with the next, and the last one on leaving.
- **In the one view** the pictures are as the areas' images. Over the music the bar stays, as there is nothing to look at.
- **Checked:** `gallery_extras_of_the_dump` compares all of each kind and around both ends, presses at eleven times of a change, B at six, which sheets are there, the pieces asked for with their fades, and what goes into the file. `gallery_extras_in_play` goes from three gift bags to the title and into each
  and out again, the pictures by keys and the music by a gamepad. Nothing of it was heard: only what is asked to play was looked at.

### A new game over a file

**Ported** (`main_menu_questions.cpp`): the states 39 to 41, and what they share with later ones.

- **State 39** warns ("#GUI_MSG_NEW_GAME_WARNING"). Only A does anything, and leads on.
- **State 40** asks ("#GUI_MSG_NEW_GAME"), with Yes and No, and No is chosen. **State 41** asks once more ("#GUI_MSG_NEW_GAME_CONFIRMATION"). B and No lead back to the file (18). The text and the buttons take a quarter of a second to come and to go; the bars stay.
- **Yes to the second** (0x4E3814): the difficulty is Normal, the file counts as one without a game, and the story begins (35), as from an empty file.
- **When state 34 then starts the game,** the file's profile and its last save are read first (0x26C11C with 1 and 1), and only the six values of the reserve tanks are taken back. So what the profile has stays with the file: that the game was completed, what is unlocked, and which
  buttons and images were looked at. What becomes of the old save: [saves.md](saves.md).
- **After a completed game** the first Yes leads to the ways to play instead (42), and from there to 41, 43 or 45: the next part.
- **Checked:** `menu_scripts_of_the_dump` compares the three states from and to each state that they tell apart, at thirteen times of each change; the buttons in them; all of it in a row; and the start of the game with the reserve tanks there and not. `new_game_in_play` goes that way by buttons.

### The ways to play

**Ported** (`main_menu_ways.cpp`, and the texts and questions in `main_menu_questions.cpp`): the states 42 to 46, and 29.

- **State 42** has three large buttons: Normal, Hard and Fusion. Normal is chosen as it opens, or the one that a No or B leads back to. B leads back to the file (18).
- **Hard is marked as new** until this screen was open once, and so is Fusion once it is there. That it was seen goes into the file at once (`HardModeButtonSeen`, `FusionModeButtonSeen` in the profile's `SETTINGS`), and only the profile is written (0x26C330 with 0): the
  finished game that the file still has stays as it is ([saves.md](saves.md)).
- **Fusion is there only if the profile has `FusionMode`,** which an amiibo gives. Otherwise the third button is a smaller one with the sign of the amiibo and no name. It leads to a message about them, 1 in state 29, or 12 if their tutorial was played, and that to their menu (28). **In ours that
  button isn't there,** as state 28 isn't ported, and the two others stand in the middle ([gift-bags.md](gift-bags.md), "In place of amiibo").
- **Normal asks at once** (41). **Hard and Fusion say first what they are** (43 "#GUI_MSG_HARD_MODE", 45 "#GUI_MSG_FUSION_MODE"), where only A does anything, and then ask (44, 46). No is chosen each time, and No and B lead back to 42. Yes takes the difficulty (0, 1, 2) and begins the story.
- **State 29** shows one of the messages in the middle, with a button for A, a quarter of a second to come and to go. Which state comes after it is the message's own; one that would lead to 42 leads to the options if it was asked for there (+0xFAD).
- **Checked:** `menu_scripts_of_the_dump` compares the six states from and to each state that they tell apart, at several times of each change, with Fusion there and not and with the marks seen and not; their buttons; and what is written into the profile. `ways_to_play_in_play` begins a game in each of the three by keys alone, and reads the file on the disk.
  Fusion Mode is given there by the test, as nothing in ours does it yet.

**What the ways change in play.** Read from the functions that a search of the code found asking for the mode (11, the game's +0x1859 to +0x185C, beside the scripts' own, which nothing but the debug menu uses) and from the cartridge's scripts and tables, of which none asks for it:

| what | Hard | Fusion | in ours |
|---|---|---|---|
| Harm to Samus, but not that of the level itself ([life.md](life.md)) | 2 times | 4 times | yes |
| Her suits, as herself and as the ball ([entities.md](entities.md)) | | her Fusion suits | yes |
| Her picture on the status page and on the page of a new suit | | the Fusion suit's | yes |
| The picture at the credits' end | by the mode and the time | one for the mode | yes |
| What the file shows in the menu | its name | its name | yes |
| Her suit, which flies off in pieces as she dies ([checkpoints.md](checkpoints.md)) | | the Fusion suit's | yes |
| Her model in the scenes of the Gravity Suit and of the Baby's hatching ([cutscenes.md](cutscenes.md)) | | the Fusion Gravity Suit's | yes |

Nothing else changes. The enemies' life, what they drop, where things are and how the creatures behave are the same in all three.

- **The two scenes** bring a model of their own. Their files call `LoadModelByFusion` (0x3A839C) with two names, and it takes the second in Fusion Mode. Both were seen in play ([whole-game.md](whole-game.md), "In Hard Mode and in Fusion Mode").
- **The scene of the broken Chozo statue** names three Fusion models too, in fields that nothing in the code asks for. Samus's own part takes the right ones there by itself (0x404068; read, not seen).
- **A key `HardMode`** is there beside `HardModeButtonSeen` (0x7084C4, 0x7084C8), and nothing in the code asks for it. In the file the mode is `Difficulty` alone.

### Erasing a file

**Ported** (`main_menu_questions.cpp`): state 22.

- **It asks twice, in one state:** "#GUI_MSG_ERASE_THIS_DATA", and after Yes the state is entered from itself and asks "#GUI_MSG_ERASE_THIS_DATA_CONFIRMATION". No is chosen both times. B and No lead back to the file (18).
- **After the second Yes** (0x4E39B8) the file is erased (0x26D2C4), with a sound of its own, and the menu goes back to the three files. The file closes within half a second. What it showed fades in the first half, and "new game" comes in the second.
- **The change waits** until the file is gone (+0x155). Then MAINMENU empties what it shows of it (0x133B64, 0x150210). Ours erases at once: [saves.md](saves.md), "What ours does".
- **If it can't be erased,** ours goes back to the files too, and the file is still there. In the original nobody is told after an error, so the change would never end (read, not tried).
- **Checked:** `menu_scripts_of_the_dump` compares the state from and to each state that it tells apart, at ten times of each change, its buttons, and all of it in a row for each file. Stood in for: the wait, and the save's going. `files_at_title` erases a damaged file, by touch and by buttons alone.

### Copying a file

**Ported** (`main_menu_copy.cpp`, and the files' part in `main_menu_file_screen.cpp`): the states 36 to 38.

- **State 36** says to choose a file ("#GUI_MSG_COPY_HELP"), over the one that is copied. A leads on, B back to the file (18).
- **State 37** shows the three files. The one that is copied is faint and can't be chosen; up and down pass it over. The first of the other two is chosen at the start (+0x154). A on an empty file copies at once, on one with a game it leads to the question. B leads back to the file.
- **State 38** shows the file that would go and asks ("#GUI_MSG_OVERWRITE"), then once more, entered from itself ("#GUI_MSG_OVERWRITE_CONFIRMATION"). No is chosen both times. B and No lead back to the choice.
- **The copy is made as the screen goes** (0x4AC00C): at the end of the change to the files (13), which then waits until it is done (+0x155). The menu takes over what it shows of the one file for the other (0x4DC728, 0x4C003C), and that one is the chosen one. Ours copies at once: [saves.md](saves.md), "What ours does".
- **If it can't be copied,** ours goes back to the files too, which are as they were.
- **A damaged file** can't be copied. Over one, ours asks as over a game; the original has it as empty.
- **The music** ends in half a second (0x172CA4) as the copy is made.
- **Checked:** `menu_scripts_of_the_dump` compares the three states for each two files, from and to each state that they tell apart, at ten times of each change; their buttons; and all of it in a row, onto an empty file and one with a game. Stood in for: the wait, and the save itself. `files_at_title` copies by buttons alone onto an empty
  file, onto a damaged one, and where nothing can be written. `saves` stops the copy at each of its steps.

## 13. The pause menu

`CIngameMenu` (0x2990 bytes) is there all through play: it holds the lower screen's HUD and map, what is seen in a pause, and the questions before the game is left or goes back. It is made as the mode INGAME is
entered (0x250CAC) and has the focus from then on. **Ported so far: play with Samus's energy and missiles** (below, "The HUD"), **what START opens, with its options and questions** (below, "What START opens"), **the page of what Samus has** (below, "What Samus has"), **that of her Aeion abilities** (below, "Her Aeion abilities"), both as they come for something new (below, "The pages for what is new"), **the map of the world and the legend** (below, both by these names), the window that asks (below), and the window with the tutorials' messages ([tutorials.md](tutorials.md)). Ours makes the menu at the same moment and takes it
away as the mode is left (0x24EFA0).

- **Its screen is made by a script**, `hud`, whose `Create` calls `GUI.CreateHUDRoot` (0x228A10), which makes the composition `IngameMenuComposition`. The widget on top of that is a `CHUD` ("The HUD").
- **As play is left, the script goes too** (0x24EFA0; not to the pause menu, nor while a level loads). From then on the scripts' `hud` is nil, and `guicallbacks`, which asks for it first, does nothing: going on with a file, Samus is there before the new menu. The script `WeaponSelector`, which the original loads and unloads with it, isn't loaded: its name stands in the code for that alone.
- **`on_start` is 82 KB** (0x45648C). Ours finds the parts that the questions show, and by the original's list those that they hide, and turns off what isn't to be seen at the start. **Left out:** all that it makes in code
  but the black of the upper screen (`TopScreenFade`), so the map, the page of the controls, the amiibo reader's two windows and the text that says how to skip a scene; and all that
  it sets on parts of the states that aren't ported.
- **The buttons are the main menu's**: the large ones in their wide kind, without marks (0x474468, 0x491260, 0x491B58, 0x492EDC), and the small ones (0x485F18, 0x48672C).
- **A touch** of a button does nothing in ours.
- **What isn't ported of the HUD, and the map, isn't seen in ours**: they would show the pictures and numbers that their files begin with. The map isn't seen under the questions either.

### Its states

There are 29, in a table of the menu's own (+0x2654, filled by 0x46CC14), each with eleven functions, as the main menu's (section 12). Ours has 1, 2, 3, 6, 7, 8, 9, 10, 11, 12, 18, 19, 20, 22, 25, 26 and 28. One that is asked for and isn't there isn't gone to, and the log
names it. The step (0x49DFDC) goes by a 30th of a second, not by the time that has passed.

- **State 1, at rest** (0x44D00C, 0x49EE4C, 0x47265C), is where the menu begins and where every way out of a question leads. After most states the HUD and the map come back (0x473710, 0x47B374), after a question only the round
  background. That background takes a quarter of a second to come and go.
- **State 2, play with the HUD** (0x49E70C, 0x49E3F4, 0x44CC48, 0x472264), comes after it, but **not by itself**: something has to bring it. That is a script (`Game.HUDIdleScreenLeave`, 0x233EB4), which nearly every start point of the
  levels names, so it happens at a checkpoint, and which the script of the ship calls once Samus has left it; the way back from her death (0x24F23C); the end of an elevator (0x2427D0); the end of a save station's use (0x4058A4). `Game.HUDIdleScreenGo` and the elevators' start lead back to
  state 1. A mark (+0x24C1) makes state 2 come from state 1 as soon as no cutscene plays: `GUI.ForceIdleCinematicControlledOn` and `Off` set it and take it back, and a cutscene that can be skipped sets it as it sends state 2 away. Through one that can't be (0x59C40C) state 2 stays, and with it the window that the lesson about the counter shows.
  **Not ported** of what brings it: the places in which a Teleport Station's part and one for changes of level do so (0x3FB8A4, 0x3AFF8C). The two for the elevators' first step (0x2450D8, 0x24280C) bring state 26 (0x49AEBC): "An elevator's ride".
- State 2 holds the window with messages, too: it has its steps there, and a message is dropped as such a cutscene, a script or Samus's death ends the state.
- **Coming and going** (0x49E630) works as in the main menu with one more choice: whether the menu stands still for one step more between the two states.

### The HUD

`CHUD` hears of changes and the menu has the numbers. It is one of those who listen in the game ([game-object.md](game-object.md), "Who listens"): in ours to Samus's energy (0x4F88BC), to each hit that takes some (0x4F7808), to her secondary guns (0x4F9A54), to her Aeion (0x4FB15C) and to what she has (0x4FA29C, for "ITEM_MAX_LIFE" and "ITEM_ADN").
Scripts call 15 functions of it (0x4F6EE4): those for the energy, for the secondary guns (`UpdateSecondaryGunsInfo`), for the Metroid DNA (`UpdateDNACounter`), for Aeion (`UpdatePlayerSpecialEnergy`, told once with one value and nothing without), for steady harm, for `LockEnabled` and `UnlockEnabled` work, the others do nothing in ours.

- **Three panels** come and go with state 2, by its time: the upper from above, the lower from below, the one at the side from the right (0x472264). They aren't seen before.
- **A number counts** to its new amount (0x478D54, 0x47F864). It waits for 0.15 seconds, in which its flare comes, and then goes 2.5 in each 30th of a second. A loss of 75 or a gain of 150 and more is counted faster, by how much it is.
  The flare is red for a loss and white for a gain; when the number is at the most that she can have, it shines yellow once more.
- **The energy** is the last two digits, of the amount rounded up, and a tank for each hundred (0x49CE54): full or empty, as many as her most allows, ten at most. A change of less than 0.00001 isn't one (0x4F9994).
- **Missiles, super missiles and power bombs** have a number, an icon and a mark each (0x4F9A64). A kind is seen only if she can have any of it. The one that a shot would use up now is bright and marked; the others are at 0.6 of it.
  Fewer are shown at once, more are counted up to as the energy is (0x478E98, 0x47FBC4), from half a missile in each 30th of a second on. With all that she can have, the number is yellow and the icon another one.
  They are asked for as she readies one or puts it away, and by scripts: after each shot, each pickup, and when she is made, revived or set back.
- **At the bottom are three counters** (`ingame_menu_counters.cpp`), in the lower panel:
  - **The Metroid DNA that she carries** (0x4F7B4C, 0x49E3DC) counts as the missiles do, without the yellow shine at the end, as there is no most. While she takes DNA out of a Metroid, the light beside it comes and goes twice a second (0x47BB30).
  - **How much DNA the seal in use has got, of how much it wants** (0x47813C), as "2 / 5": only while one is in use, from the moment that a script leads her to it until its pool is empty. The first time it is there at once, later it counts (0x471798, 0x4787D8, 0x4743A4).
  - **The Metroids that are left** (0x169FC0): the whole number less those she has beaten, written at once. The whole is 40, which is set here the first time that it is asked for, and a script makes it more (`Game.IncrementMetroidTotalCount`, 0x23FDD4). It is written as a level's map is there, as play goes on after a menu or
    the credits, and as she takes in a Metroid's DNA. Two bosses do so too (0x31DF14, 0x369BBC), which aren't ported.
  - **The Metroid's sign** lights up, pulses and beeps when a Metroid is near: [radar.md](radar.md).
  - The panel's frame and its button for the menu, which needs a touch, aren't shown in ours, as the upper panel's frame isn't.
- **Aeion has a bar** (`ingame_menu_aeion.cpp`; 0x49E2A4, 0x470CF8, 0x46D95C, 0x47A6C0), with 140 steps for the 2,200 that she can have in the end. A dark line under it is as long as her most, a yellow strip as what she has, at least one
  step if there is any at all.
  - **Less** is shown at once; what is gone stays in red behind it and shrinks by 30 steps a second.
  - **More** waits for 0.15 seconds, in which the strip gets brighter, then grows by 2 steps in each 30th of a second and pulses, with a sound (`gui/hud_energytuto.wav`) that gets higher the fuller it is. At her most a flare (`FlareSE`) shines.
    Its end takes a quarter of a second (0x1E490C). If more comes meanwhile, only its pitch changes, and it still ends.
  - **A strip in blue at its end** is what the Scan Pulse would take, blinking. Its alpha (+0x2564) is 0, and nothing was found that sets it, so it isn't seen in ours.
  - **It is hidden until she has an ability**, and so is the cross (0x1AF6D4), by the script that begins the HUD. Three functions change its container's color: 0x49883C makes it clear and 0x48ACC0 brings it back, in the scene in which she gets the Scan Pulse
    (`Game.ScanningPulseTutorialSE_XY`, 0x2401B4), which has emptied her Aeion before. 0x46AA94 shakes it as a wave takes her abilities ([abilities.md](abilities.md), "What is seen of that blow").
  - **The scene of the Scan Pulse** has four functions for scripts. `Game.ScanningPulseTutorialSE_XY` makes the bar and the cross of her abilities (+0x264) clear, and they come back within a second (0x48ACC0), also while the HUD comes or goes. `..._A` (0x23F5B0, 0x4984B4) shows
    at once what she has. `..._B` (0x23F5D0) fills her up and `..._C` (0x23F5F0, 0x498810) has the bar grow as fast as ever again; no script of the game calls these two, as the message does both itself.
- **An ability that does nothing** (0x4F9744) has its icon in the cross go red and fade in half a second: to the dark blue of one that can't be used, or for a Scan Pulse that goes on and can't be broken off to its own light blue. When that happens and what is heard is in [abilities.md](abilities.md), "The buttons".
- **The button held ends all that she has on**, and a red cross grows between the four signs meanwhile (0x4F7CE0): once she has two or more of the abilities, used or not (0x5AD460), from 0.3 seconds to 1.3, in 14 pictures. `generic/cancelpowers_hum.wav` gets louder with it and fades in a tenth of a second as the button is let go or the cross is whole.
- **The cross of her abilities** (0x4FA808, 0x4F8930, 0x4FA3D0): a frame and an icon for each of the four, at the top the Scan Pulse, at the left the Lightning Armor, at the right the Beam Burst, below the Phase Drift. One that she lacks has no icon, the chosen one a bright frame. The icon
  is dark while it can't be used, faint while it is ready, and full while it is on. While a blow has taken them from her the icons go from dark to a dull red and back, a little more than once a second. Then a glow lies over it too, which grows as it charges and pulses while it is active.
- **The alarm** (0x16A0A8): a sound that goes on while the energy shown is below 50, and is louder and has a second one with it below 25. It is silent without energy, outside state 2, and until the state has come.

- **Steady harm** has four states of its own (0x4FC67C, 0x6A96B0, 0x6A97A4), and none of them shows anything in play:
  - 0, nothing; 2, something goes on harming her, by the scripts' `OnContinuousDamageStart` and `...End`. Their functions are empty.
  - 1, her energy is low: a light, `UpperScreenHighlight`, which has nothing in it ("A hit", below), pulses in red, 0.35 seconds each time (0x4F8740). That needs the flag +0x1F4, and a value at +0x1EC that isn't below her energy. The constructor (0x4FD444) sets the second to -1
    and leaves the first out. **Nothing was found that sets either.** Searched: all stores to these offsets in the menus' code, the HUD's code for sums that give them, the registered fields (it has none), and the three places that take a widget as
    a `CHUD` (0x109E74, 0x251C84, 0x45648C). Not searched: a store by an address worked out elsewhere. With -1 there the HUD is in state 2 as soon as it has her energy.
  - 3, a hit, for a time (`StartImpactDamageAnimation`): it keeps the time and does nothing with it. No script of the game calls it. The HUD itself asks for the same state as she is hit.

  Ours has it all, preserved. What calls `OnContinuousDamageStart` in the end is a tsumuri's trail ([attacks.md](attacks.md)).
- **A hit** (0x4F7808) is told after the new energy, so the number already counts as its color changes: of each one that takes energy from her, also of the one that kills her ([life.md](life.md)).
  - **The number and the row of tanks turn red** at once (3, 0.25, 0.25) and fade back to white in half a second. The red flare behind them is the number's own, for a loss. A hit within that time begins it anew.
  - **Both shake** by 0.01 for half a second, unless the hit is one that she doesn't react to. Lava, heat, poison and brambles are all of that kind, in every level, and so are the fleech swarm, the larva that drains her, a tsumuri's trail if its settings say so, and the inside of the Queen.
    So steady harm makes them red again each time that it takes some, every half second in the levels' places, and they never shake.
  - **The light is empty.** With the shaking, `UpperScreenHighlight` gets red (1, 0.4, 0.4) and fades to black in half a second. But the HUD's script makes it as a container without anything in it, and nothing puts anything there: its name is in no other script and at three places in the code (this one, and where her energy is low), which only color it.
    So nothing is seen of it, on the 3DS or in ours. The four pieces of the panel's frame (`BackgroundOrnament...`) lie beside it, not in it.
  - Last it asks for state 3 of the steady harm, for half a second. That does nothing, as said above: no rumble, no sound.
  - It draws no random number. `hud_of_the_dump` compares made-up hits, one within another too, `player_life` when it is told, and `hit_seen_in_play` is a hornoad's hit and the poison in the game itself. In the emulator (2027-01-01) both look alike: the number red and white again, each half second in the poison, and the panel's frame stays blue.
    She had no tanks there.

- **The buttons for what she fires** (`ingame_menu_weapons.cpp`) stand at the right of the 3DS's lower screen, one below the other: two of Samus's and, apart from them, the ball's.
  - **Which there are** (0x48AE28): the first gun of each of her three groups of beams; while missiles are readied, her three other guns instead. One that she hasn't is a dark frame without a picture. A gun's picture is `Icon_` and its name.
  - **When it looks:** as play begins or goes on after a menu, when another gun fires from now on (0x4F888C, told by 0x2A9680, but not as the ball becomes Samus or she the ball), when the Beam Burst begins or ends (0x4F9A28), when she gets the Ice Beam, the Grapple Beam or Super Missiles
    (0x4FA29C), and when a script asks (`UpdateWeaponsSelector`).
  - **During the Beam Burst** a fourth, as high as two, takes the place of the first two, with a picture of its own. The third stays.
  - **The lit one** is the gun that fires. It flashes for 0.6 seconds as it is chosen, then comes and goes, as a menu's button does (0x475A00); while the ball plays it stands still.
  - **What can't be used now** is dimmed to 0.4, three a second (0x49C12C): Samus's two while the ball plays, the third while she doesn't. While missiles are readied the third shows her Power Bombs, if she has some and no third such gun, and then it
    is dimmed for Samus and glows for the ball.
  - `weapon_buttons_of_the_dump` compares all of it with the original's code, with drawn guns and the Beam Burst on or off.

**Not ported**, and not seen in ours:

- the map (0x5089BC).

`hud_of_the_dump` makes the menu by the dump's scripts in ours and in the original's code, brings the HUD, sends it away and has cutscenes come between, and compares after each step the state, the number, the panels, the ten tanks and each sound
that is asked for, over changes of energy, missiles and Aeion by chance and by hand, and of her DNA, the seal in use and the Metroids by hand. `seal_in_play` has a seal's counter come, count and go, and `gamma_in_play` a Metroid less. `drops_in_play` sees her energy go down with a hit and up with what an enemy drops, and her missiles go down with a shot, and the bar of Aeion with what is used up and up with a drop, and `samus_dies` that the HUD is back after her death.

### The Reserve Tanks

What they do is in [gift-bags.md](gift-bags.md), "The Reserve Tanks". `src/game/menus/ingame_menu_tanks.cpp` has what is seen.

- **Three pictures** in the HUD's upper panel, full or empty, and nothing for one that she doesn't have. They are set as play begins or comes back out of a menu (0x1E2FEC).
- **One that is filled flashes** white for 2 seconds, then yellow for a quarter, in which its picture becomes the full one: so at a station. One that was full already doesn't. As the HUD comes back, all flashes end (0x4966CC), so one that is put in on the page of gifts is just there. Without that there would always be a glow where the tanks are: the screen's own file has the three lights shine.
- **One that is used fills her up while the game waits** (0x498F50, by the number at +0x25B8). The upper screen gets dark but for the upper panel, and the other panels are locked:

| | what happens | it ends |
|---|---|---|
| 0 | the numbers are to count to none; those of a kind of missiles lose their light | at once |
| 1 | they count, and the screen gets dark, to 0.8 in 0.4 seconds | when all of it is done |
| 2 | the tank flashes red for 2 seconds, less and less, and is empty | with that |
| 3 | what it is for counts up, with a sound that rises with it | with that |
| 4 | the screen gets light again, and the panels are unlocked | when both are done |
| 5 | the game goes on | at once |

- **All of it takes** some 4 to 5 seconds. START does nothing meanwhile, and isn't kept. Nothing else can unlock the panels (0x47BD2C). The time played runs on.
- **She has what it gave from the first step on.** Only the HUD counts later.
- **As play begins or comes back** a full tank for missiles or Aeion is used at once if she has none (0x48A420, 0x48EB2C). For Super Missiles only if she can have more than one: the original compares with one.
- **If it was used as a save station began,** it fills her up as the station lets her go (0x49ADC8).
- **The hum of the button that ends all abilities stops** as it begins (0x4FC730).

`reserve_tanks_of_the_dump` compares it step by step with the original's code; `reserve_tanks_in_play` plays each of the three.

### The lock of the panels

For a while the HUD's parts can't be used: as she rides an elevator, uses a station or a seal, takes a Metroid's DNA, or dies. The menu keeps it (`lock_panels` 0x480BD8, `unlock_panels` 0x47BD2C). A lock names which of the four stay lit: the upper panel, the lower one, the buttons at the side, the map.

- **What is seen:** what doesn't stay lit is dimmed to a half in a quarter of a second, and gets clear again as fast (0x49BB2C). In the one view the panels are dimmed as well, and the small map with them, which is ours ([map-view.md](map-view.md)); it isn't there at all while she uses something.
- **What doesn't work meanwhile:** START opens no pause menu (0x488CA4), no panel can be touched, and Samus's guns hear no button (0x2A7FE0). The alarm of low energy is silent (0x16A0A8).
- **Who locks**, and what stays lit:

| Who | Stays lit |
|---|---|
| an elevator, a Teleport Station and a save station as she comes, a tank's message, an elevator's ride inside an area by script, a deadly hit while her action doesn't let her die yet | nothing |
| a place that fills up energy or missiles, her ship | the upper panel |
| a seal as she comes, and the message that she has no DNA for it | the lower panel |
| a seal's pool while it goes down | the upper panel and the map |
| a Metroid's DNA as she takes it | the upper and the lower panel, then the lower one and the map |
| the HUD as it says that she has enough DNA, or as a seal that wants more shows her a [husk](husks.md) | the map |
| the message about a new ability | nothing, or the upper panel if a script shows it |
| a script, `Game.HUDAvailabilityGoOff` | what it says |

- **Who unlocks:** above all her abilities, whenever she may use them again (0x306410, by 0x47BD24), which is how most of what she uses ends. A script or the taking of DNA can forbid them that (0x49DFD0, `SetIgnoreHUDAvailabilityActivationByAbilityComponent`), and then has to unlock by itself. Besides, the messages of a tank and of no DNA as they close, `Game.HUDAvailabilityGoOn`, the end of the DNA's taking, and the pages of the pause menu and of a new thing as play comes back.
- An ordinary question, as an elevator's, and the Scan Pulse's messages lock nothing by themselves.
- **After a ride inside an area** the script locks once more as she arrives (0x2427D0); her abilities end it as she steps off.

**Left out:** the button for the menu, which goes out too (+0x29C, 0x492D74, 0x485F18) and which ours doesn't show.

**Tests:** `hud`, `message_window` and `pause_menu` compare the lock itself, its light and the messages with the original's code; `usables`, `seal`, `pool`, `abilities`, `guns` and `player_life` who locks and unlocks. `panels_lock_in_play` goes through an elevator, a place for missiles, a save station, the messages of no DNA and of a tank, a script, a Metroid's DNA and her death, and presses START after each; `seal_in_play` and `teleporter_in_play` do so after theirs, and `new_game_in_play` sees her ship lock and unlock. No test covers the small map's dimming.

### The window that asks

`GUI.LaunchMessage` (0x2290DC, 0x454150) shows a text in the middle of the upper screen: a message, or a question with a button for yes, one for no, or both. The ship and all else that is used shows its messages so. Ours: `message_window.h`, a part of the menu.

- **It is given three texts**: what it says, and the names of the scripts' functions for yes and for no. An empty name means that there is no such button. Without either the player couldn't close the window, but no script does that: of the cartridge's 244 only `Usable`
  calls it, three times, and each names a function for yes.
- **Its size goes by the text** (0x48D844), in whole steps of two pixels, and never below 82 by 16 for the text. Nine pictures make the frame. The corner at the bottom left is another one when there is no button for no.
- **It comes in a quarter of a second and goes in another** (0x48A604). A and B do nothing but in between; one that is pressed while it comes is kept until it is there.
- **Play stands still from its first step to its last** (+0xEE0 of the menus' manager), and the time played doesn't count (+0x25D4). The function of the answer is called once it has gone (0x48EE24), and may show the next one at once: so the ship says that
  it is done, then asks, then says that the game is saved.
- It has its steps in state 2 alone. Its buttons listen to a touch, as all do, but the upper screen has none.

**It also tells what is new,** with no button for no. Its text is then the bolder of two:

| | asked for by | text | the button for yes comes after | piece of music |
|---|---|---|---|---|
| a tank (0x495264) | the item; `GUI.LaunchMessageItemAdquired` 0x23DF28 | its key, and the same key with `_DESCRIPTION` | 3 seconds | `tank_jingle` |
| an ability (0x49A388) | the item; `LaunchMessagePowerUpAdquired` 0x240798 | its key | 6.4 seconds | `sphere_jingle_placeholder` |
| the same | `LaunchMessageAbilityAdquired` 0x240690, which keeps a checkpoint too | its key | 6.4 seconds | `special_ability2_32` |
| the Scan Pulse (0x487470, 4) | `LaunchMessageSequence` 0x236C40 | three of its own, one after another | 6.4, 3 and 3 seconds | `special_ability2_32` |
| amiibo (0x487470, 1) | the same, by the first level; in ours only while gift bags are won, and with our words ([gift-bags.md](gift-bags.md)) | its own | is there at once | none |

- The seconds count once the window is there (0x4887A8), in steps of a 30th. An input that is kept from before does nothing by then. It comes with a flash: twice as bright, and back.
- All but amiibo's have the other sounds fade as in a menu. A tank's closes with a sound (`generic/obtencion.wav`) and gives them back by `guicallbacks.OnPickableItemHide`. After an ability's or a suit's page the same sound comes as play goes on (0x47026C), if an item was taken (+0x2630, 0x3AC664), and not after a message of the scripts, such as the Scan Pulse's.
- **An ability's button leads to the pause menu's page for items** (state 12; for the Scan Pulse 11, for special abilities), by the script that it was given. The window stays, clear, until that page comes (0x49E3F4), and the page gives her the item (0x49C84C): "The pages
  for what is new".
- **One text, "#GUI_USEDNA_CANNOTUSE", has the counter of her DNA blink in red** (0x454150, 0x4887A8): a seal wants DNA and she has none. It blinks one and a half times a second, with a quiet sound each time (`gui/hud_nodna.wav`), and what she does with her abilities ends.
- As the second of the Scan Pulse's texts is there, her Aeion is filled up, half as fast as else (0x4984F8).

- **With the Scan Pulse the statue's room has another piece of music** (0x2DF470): its sub-area gets the setup `After_ScanningPulse`, which the level's music file knows, as the window opens. That is kept on the blackboard, so it is the same after a save is loaded. And where the
  Morph Ball was the map shows a place to fill up Aeion (0x1CCF2C) once hers is filled.

**Each of them stops the hum** of the button that ends all abilities (0x4FC730): the HUD doesn't step meanwhile, so it would hum on. The same is done as play is left for a menu and as a blow takes her abilities.

**Left out:** what the Scan Pulse's messages do to a mark of the game's (+0x180).

`message_window_of_the_dump` compares its making, the other setup of the Scan Pulse's room, its layout for 409 sizes, and 40 messages with A and B before, during and after them; and when play counts the time. `new_game_in_play` has the ship ask. And 11 messages about what is new: when each button comes, the flash, the texts in a row, the checkpoint. An ability's goes on to its page and out of it. The pieces of music aren't compared, and filling up Aeion isn't. `items_in_play` has the
ones that the first level brings, answered by a gamepad's A.

### An elevator's ride

State 26 ([ingame_menu_ride.cpp](../src/game/menus/ingame_menu_ride.cpp); 0x46A354, 0x46F7CC, 0x453ED0) shows the map of the whole world on the lower screen, while the question and the ride are on the upper one.

- **Nine areas** ([world_map_areas.h](../src/game/menus/world_map_areas.h)), each with its picture, name, colors and Samus's place on it. An area is seen once she has been there: as a level loads, `<first level of the area>_discovered` is set in the area's section of the game's values (0x150980), and 0x14F5AC shows the areas and shafts for which it is. The first surface's shaft waits for the surface as it is at the end.
- **The area she is in glows** in its own time (0x4916D4: twice as fast as a large button counts), and her mark on it gets brighter and back.
- **A light runs along the elevator's shaft**, down or up, in 29 steps (`ElevatorFX`, made in code), and the shaft shines with it, most in the middle. The nine shafts are made wider and get their picture as the menu is made (0x465974 to 0x4662AC); the file has narrow ones of one color.
- `GUI.ElevatorSetTarget` (0x22ED00, 0x47621C) says which shaft and which way. `HideElevatorStateShowHUDState` (0x242894, 0x49AE90) leads to play with the HUD.
- **Ours finds the area by the level that is there**; the original asks the map of the level. **Left out:** that the map of the level fades (+0x548), and the marks of the teleporters, which are switched off.

`ride_state_of_the_dump` compares the state in all areas but one, there in place of it a level that the map doesn't have, with the light both ways, changes at any moment, and what is known.

### What START opens

**State 7** ([ingame_menu_pause.cpp](../src/game/menus/ingame_menu_pause.cpp); 0x49EF60, 0x49E4D0, 0x44DE58, 0x473C68, 0x470468) is the opened pause menu: the map, five small buttons below it, and L and R at the top for the pages of what she has.

- **START opens it** in state 2 (0x488C30), if the game says that it may (0x24FB80): not while the game is paused, a cutscene plays, the picture fades or a door moves the camera, nor while she is dead, hears no buttons or plays an action with the tag "Ignore Start Button".
  It asks for the mode MAP_MENU (0x24F168), in which the world stands still and the sounds fade ([game-object.md](game-object.md)); play with the HUD asks for INGAME again as it has come back (0x46FEAC). START or B closes it.
- **The D-pad's left and right** go along the buttons and around (0x495E64, 0x492610): the map of the world, amiibo, the markers, the legend, the options. It reads the pad itself, so the stick doesn't do it: on the 3DS that moves the map. Amiibo's is dark and passed over until "AMIIBO_MENU_UNLOCKED" is set.
  The one that was chosen is kept while a page is open, and forgotten once the menu is closed.
- **Ported of the pages: the options, the map of the world** (state 10)**, the legend** (18)**, what Samus has** (R, state 9) **and her Aeion abilities** (L, state 8, once she has the Scan Pulse). Amiibo (16) isn't, so its button stays dark. With the gift bags it opens our page for those instead ([gift-bags.md](gift-bags.md), "The page" and "The button"), and is lit from the first one on, or always with all open. **The button of the markers, the map's pins, opens our map with its cursor** in place of state 17, where they are dragged over the lower screen ([map-view.md](map-view.md), "The cursor and the pins"; what the original's page does is in [minimap.md](minimap.md), "Pins").
- **The line at the top names the area** (0x46DB44): one of nine texts by the first level of the map that is shown, `#GUI_AREA_AREA_1_TITLE` and so on; without a map it is the level's own, `#SCENARIO_` and its name in capitals.
- **Beside it stand what was found and the marks** (0x485FD0): the items that were found in the area ([items.md](items.md), "The count") as a share of all that are there, 14, 14, 18, 21, 21, 23, 12, 13 and 14 from the surface to area 8, and how many of the ten marks she has put on the map (0x4E6794 counts those that are left).
  On the map of the world both are said of the area that is chosen there.
- **State 3, the options** (0x44FDB8, 0x44E02C, 0x452444, 0x479E38, 0x476F9C), has four large buttons: the controls, back to the checkpoint, back to the save, and leaving the game. **The first opens our own page for the controls** in place of the 3DS's list ([fixes.md](fixes.md)). Y, which does nothing there in the original, opens ours for how loud the game is and how the gift bags are had ([audio.md](audio.md), "How loud the player wants it").
- **States 19 and 20 ask before a restart** (0x4549D4, 0x44D5B4), and are state 6 with other texts, "no" chosen first. After a yes the menu goes to rest, and from there (0x44F90C, 0x451178) the game goes back as after a death: to the checkpoint (0x27067C) as it was, or to what the last save has (0x270CB8), which is in memory
  all the time ([checkpoints.md](checkpoints.md)). **No file is read or written for either.**

- **In state 1 START skips a cutscene** (0x2ED658; [cutscenes.md](cutscenes.md), "How one is skipped"), when the HUD is to follow. The first press brings the text `PressStartToSkip` over the lower screen, which comes and goes in half a second (0x49B470). It is the game's own, with the player's button for START in it.

**Left out:** that START closes the developers' menu; the game's own map with its cursor and its hints (0x49D7E4, 0x47AD90), of which ours shows its whole map with a cursor of its own instead; the messages that open the amiibo's and the markers' pages the first time (state 22; the markers' tells how to drag them); what becomes of the sounds and the music at a restart (0x1510D8, 0x57A988, 0x172CA4, 0x51CA14); and a touch of any of it.

`pause_menu_of_the_dump` compares all this with the original step by step, with what each button does, what is kept while the menu changes, and which restart is asked for; the map and the game around it are stood in for. `pause_in_play` has a gamepad open and close it in the first level, sees that she and the clock stand still, goes through the options,
each question with no and with yes, and the title, and compares the bytes of the save's files before and after.

### What Samus has

**State 9** ([ingame_menu_status.cpp](../src/game/menus/ingame_menu_status.cpp); 0x4527C4, 0x4506E0, 0x455278, 0x47F5E4, 0x47A644) is the page that R opens: Samus in the middle, what she has around her, how much of it above, and a text about the one that is chosen below.

- **R opens it** from state 7 (0x476DD4) and **L goes back** there (0x476C08), each with a flash of its sign and a sound. **B and START leave the menu** and go on with the game (0x46DA34, 0x488C34).
- **19 things** in a grid of four across and five down, with one place left empty: the beams and missiles at the left, the bombs, suits, the ball's things and the jumps at the right. The Power Beam and the missiles are always there; of the others each whose amount is above 0. An empty place can't be chosen.
- **The stick chooses** (0x48F50C, 0x48CB54, 0x484814, 0x48C390), and in the original only the stick and a touch (0x490028). It goes to the first thing straight ahead, else to one in the lines beside that, the nearest line first, from one step ahead on for each line that it is away.
  - Three of these looks can't find anything, by slips in the original, which are kept: going left, three and four lines down; going up, three to the left; going down, one to the right.
  - **With 1,528 of the 131,072 sets of things that there can be, the original's stick can't reach all of them** from the Power Beam. The slips aren't why: without them it is the same 1,528. The looks beside begin a step further ahead for each line, so what lies more across than ahead isn't seen from anywhere.
  - **In ours each thing can be reached** ([fixes.md](fixes.md)): where the original finds nothing, right goes to the next thing in the order of reading and left to the one before, down and up the same by columns, and none of them around the end. Where the original finds something, ours finds the same.
  - **The D-pad's left and right**, which do nothing here in the original, go through the things in the order of reading. So the page can be used with the D-pad alone, and on a keyboard with the arrows as well as with W, A, S and D, which are the stick.
  - What was chosen is chosen again as the page comes back, until the menu closes (+0x2490).
- **The text** (0x476490, 0x493374) comes by 33 letters a second, with a sound that goes on as long. **A** shows the page whole, then the next (0x46B510); the **D-pad's up and down** turn the pages (0x473EA8, 0x479D08), and the two arrows show whether there is one. While there is another, a sign blinks. In English 14 of the 19 texts have two pages or more, the Grapple Beam's five.
- **The counts:** energy, rounded up as the HUD has it; Aeion, only once she has an ability; missiles, super missiles and power bombs, each only if she can have any.
- **Her picture** is that of the suit: the Gravity Suit's, else the Varia Suit's, else the first; in Fusion Mode another one.
- **The reserve tanks** (0x1E2FEC) are full or empty, by "ITEM_RESERVE_TANK_LIFE_ACTIVE", "..._FULL" and so on in the game's blackboard. The HUD's own come by the same function.
- **In our one view** it lies in the middle of the darkened view, as every page does, and our map isn't seen meanwhile.

**Left out:** touches; that the 3DS's map moves back to where she is as the menu closes (0x492E30). If it was another area's it is hers again (0x150980).

`status_page_of_the_dump` compares the page with the original step by step, with nothing, something and all, each count and picture, the text with one page and more, what each button does, and where the stick leads from each thing for 252 sets of things. Ours alone is asked with every set whether the stick reaches each thing. The texts themselves aren't there: their pages and letters are set by hand.
`pause_in_play` opens it by a gamepad in the first level, with what a new game has and then with more, and sees that the texts are the game's.

### Her Aeion abilities

**State 8** ([ingame_menu_abilities.cpp](../src/game/menus/ingame_menu_abilities.cpp); 0x48DFA4, 0x489F44, 0x491080, 0x49B198, 0x49AD94) is the page that L opens, once she has the Scan Pulse: the four abilities in a cross, as the D-pad chooses them in play, and a text about the one that is chosen.

- **The stick chooses the one that lies its way**, from wherever it was (0x498078, 0x49A9E8, 0x49B034, 0x49CCB0): up the Scan Pulse, left the Lightning Armor, right the Beam Burst, down the Phase Drift. What she hasn't is an empty place.
- The Scan Pulse is chosen first, and later the one that was chosen last, until the menu closes (+0x248C).
- **The text, its pages, B and START** are as on the page of what she has. **R** goes back to the map.
- In ours the D-pad's left and right go through the abilities here too.

### The pages for what is new

**States 12 and 11** (0x47281C, 0x4967E4) are the same two pages as an ability's window leads to them, by the scripts' functions `Game.GoToStateItemStatus` and `Game.GoToStateItemSpecialAbilities` (0x47BC98, 0x49AE04).

- **What is new is chosen**: the item that was given last (+0x2460, set by 0x48EA6C). Nothing else can be chosen.
- **Only B leads out, and only once the last page of the text was read** (0x493374, 0x46B510). Until then its button is gray. START, L and R do nothing. A and the D-pad's up and down turn the pages.
- State 12 first gives her the item (0x49C84C) and settles the HUD's numbers. Her energy is rounded to the nearest here, and up on the page that R opens.
- Each page's end calls a function of the scripts (`guicallbacks.OnStateItemStatusExit`, `OnItemSpecialAbilitiesExit`), which brings the sounds back.
- For something that isn't on the page B can be pressed at once in ours, as it would never come else ([fixes.md](fixes.md)).

`new_item_pages_of_the_dump` compares the three states with the original: every set of abilities that begins with the Scan Pulse, the stick and each button, and each new thing with its text read page by page. `pause_in_play` uses them by a gamepad and a keyboard in the first level, and `items_in_play`, `varia_suit_in_play` and `arachnus_in_play` take something new and read its page.

### The question after Samus's death

**State 25** (0x46AB58, 0x453FC0, 0x46FE30, 0x487000, 0x4806AC) asks whether to go on: "#GUI_GAME_OVER_TITLE" and "#GUI_GAME_OVER_TEXT", with "#GUI_CONTINUE" and "#GUI_QUIT". **State 6** (0x44E194, 0x49FCD8, 0x450650,
0x477258, 0x474068) asks whether the player is sure to leave: "#GUI_QUIT_TITLE" and "#GUI_QUIT_CONFIRMATION", with "#GUI_YES" and "#GUI_NO".

- Each comes in a quarter of a second: the bar at the top from above, the one at the bottom from below, the middle from the side. The one that follows comes from the right, and the one that is gone back to from the left.
- "Go on" is chosen at first, and "leave" for a player who comes back from the second question. That one begins with "no".
- Once the first question is there, the game's own picture fades to black in another quarter (0x14369C), and the player's input is held for as long.
- **The answers are done in state 1**, by its step (0x44F90C), which looks at the state before. After state 25 the game goes on at the checkpoint (0x471570, then 0x24F23C). After state 6 the scripts' `logiccallbacks.OnQuit` is called with an empty text,
  and then the mode MAINMENU is asked for (0x4512BC). On that way the end after her death is already over (0x49FCD8).
- State 6 is that of the pause menu's own way out, too. Then the upper screen's black goes from 0.8 to whole as play comes.

### After the first finished game

**States 28 and 22** ([ingame_menu_ending.cpp](../src/game/menus/ingame_menu_ending.cpp)) tell what a file has won. The surface's script asks for 28 two and a half seconds after the scene that follows the credits (`GUI.MainMenuGoToState`, 0x22ED88, which means this menu, whatever its name says). A file that was finished before goes to the title at once (`Game.GoToMainMenu`, 0x229858).

- **State 28** (0x4762AC) shows nothing and goes on to 22.
- **State 22** (0x46B718, 0x454824, 0x4708A8, 0x489928, 0x485498, 0x473FC0) shows one message with a button for A: first that the harder mode is there, then that the gallery takes amiibo. Each comes and goes in a quarter of a second. Leaving the first leads to 22 again with the second (+0x2538). B does nothing.
- **State 1 then goes to the title** (0x44F90C), as after state 6's yes, but without calling `logiccallbacks.OnQuit`.
- **In our one view** the message lies in the middle over the dark view, as every page does.
- **What they promise isn't all there in ours:** the harder mode is ("The ways to play"), and so is the gallery; amiibo aren't, so the second message has our words about the gift bags, or doesn't come ([gift-bags.md](gift-bags.md), "In place of amiibo").

State 22 has more messages, for the first use of amiibo and of the markers. Those aren't ported.

`ingame_menu_of_the_dump` compares both states with the original step by step. `ending_in_play` goes from the credits' end to the title and the files by the keyboard, for a first finish and for a second.

### Its buttons

| Button | In state 25 | In state 6 |
|---|---|---|
| A (0x44FD3C) | go on, or the second question (0x4720DC) | leave, or back to the question before (0x4524D4) |
| B (0x49E5B0) | nothing (0x472260) | back to the question before (0x4525C0) |
| up, down (0x4796E0, 0x484368) | the other button | the other button |

"The question before" is state 25 after her death, and else state 3, the pause menu's options.

**A button pressed while a state comes is kept** (+0x14C) and done as soon as the state is there (0x471904), only the first of them. One pressed while a state goes is lost.

`ingame_menu_of_the_dump` presses them all in ours and in the original's code, in both states and in the midst of a change, and compares every widget after each. `samus_dies` does it in play, with a gamepad.

### The map of the world

Our whole map opens this page too, and what Samus has: then the way out leads to play and not to the pause menu ([map-view.md](map-view.md), "The buttons of the whole map").

**State 10** ([ingame_menu_world_map.cpp](../src/game/menus/ingame_menu_world_map.cpp); 0x46DFAC, 0x455834, 0x4711A8, 0x48BD08) is what the first of the five buttons opens: the areas where she has been, with their elevators, and her sign on the one where she is.

- **The area whose map was shown is chosen first**, and named at the bottom. The surface's elevator is there once she knows the surface's other part.
- **The stick or the D-pad goes from area to area** (0x4796E4, 0x48436C, 0x484FD8, 0x488A10, 0x44EA68). Each way leads from an area to one other or to none, by a fixed list, and never to one that she doesn't know: with some of the areas there can be no way on.
  What was found there and its marks are said at once. The one that is chosen flashes as it is, and glows (0x4916D4).
- **A shows its map** in the opened pause menu, with its name, what was found and its marks. **B** goes back to the map that was there before. START, L and R do nothing here.
- **As the menu closes the map is hers again**, from whichever page (0x49E4D0, 0x489F44, 0x4506E0).

**Left out:** touches (the first chooses an area, the second accepts it, 0x483CC0); the marks of the teleporters, which take the color of their area; the place that the 3DS's map moves to, as ours shows all that she knows of the area ([map-view.md](map-view.md)).

### The legend

**State 18** ([ingame_menu_legend.cpp](../src/game/menus/ingame_menu_legend.cpp); 0x451428, 0x44F9FC, 0x4540F8, 0x47BDB0) lists the map's signs, up to 31, each with what it is.

- **A sign has a row once it was on the map**, with "???" until she knows it. That is kept on the board, in the section "Legend": 1 or 2 ([minimap.md](minimap.md)). She herself and her ship are always there.
- **With more than six rows the list moves** (0x49CF8C), by the stick, faster the further it is pushed, or by the D-pad's up and down, and glides on for a moment. The stick counts from a quarter of its way.
- **B** goes back. Nothing else does anything.
- In ours a row goes out where it would come under the bar above or below: over our view these have no ground of their own. That is `fade_under_bars`, and only with `m_ground_unseen`, so not in the comparison.

**Left out:** touches; the map of the level, which lies behind the list on the 3DS, and its signs that the list goes on (0x47AD90).

The comparisons of the pages have no texts of the game, and there a key comes out as itself, so that which text stands where is compared too.
`world_map_page_of_the_dump` compares both pages with the original step by step: each area as the one where she is, which one is chosen first, what A and B leave shown and that play has her own again, where each way leads from each area with 60 sets of known ones, and the legend with 0 to 31 signs, scrolled by the stick and the D-pad.
`pause_in_play` does both by a gamepad and by a keyboard in the first level.

## Not checked

- What the slots of `CButton`, `CList`, `CSpriteGrid` add; how `CScene3D` draws.
- The full list of the event numbers.
- The names of the 50 states; which state each file screen is.
- Which font file goes with Japanese for each name.
- The property reader also knows a `ScreenIdx`; none of the 53 GUI scripts holds that word.
- The counts of widgets come from scripts run with stand-ins, so parts made only under a condition may be missing.
