# Gift bags

The original gives eight gifts to who owns an amiibo figure and reads it in. Ours has no reader and wants none: the gifts are to be won by playing. This is what the original has, where ours stands, and a cut into stories. **Written so far:** the counting and keeping ("What is written"), the page with the refills ("The page"), its button with our own words ("The button"), the Reserve Tanks ("The Reserve Tanks"), and the Metroid finder ([minimap.md](minimap.md), "The Metroid finder"). The setting is "none" by itself. The original was read in the USA v0 `code.bin` with Ghidra and by disassembly on 2026-12-31, without running it.

## Decided, suggested, open

**Decided:**

- Every 30 minutes of play bring a bag. Common ones hold refills of our own (energy, missiles), rare ones the original's permanent gifts.
- Everything can be had by the time a whole game is played through. A permanent gift stays with that save.
- A bag waits in the menu and pulses softly until it is looked at. Nothing opens by itself, and nothing interrupts play.
- What is in a bag is seen before it is used, and it can be used at any time, in a boss fight too. That refills change the balance a little is accepted.
- It sits where the button for amiibo is. A setting has three ways: won by playing (the default), all open, none. "None" is exactly the original without a figure.
- One screen only.

**Suggested so far,** not decided:

- Super missiles, power bombs, Aeion and the Metroid finder as common bags too.
- 28 bags in an order that is shuffled once for each save: 7 permanent and 21 common, so 14 hours. The Reserve Tanks come in the first half, Fusion Mode and the Gallery in the second. After the 28th only common ones come.
- Bags of a kind stack, with a number. A Reserve Tank asks before it goes in. A refill that would do nothing is refused or asks.

What is open stands at the end.

## What the original has

| figure (its number in the code) | in play, by the pause menu | at the title |
|---|---|---|
| 0 | Reserve Tank for missiles; Gallery: concept art | the same for a chosen file |
| 1 | Reserve Tank for energy; Gallery: music | the same |
| 2 | Reserve Tank for Aeion; Gallery: art of Metroid II | the same |
| 3 | marks the next Metroid on the map, as often as one likes | Fusion Mode |

### Who gives it

- **The page for amiibo** in the pause menu is state 16 (0x4507E8; its step 0x453638 sees which figure it is). Tanks: 0x492484 (energy), 0x495B48 (Aeion), 0x495CD4 (missiles). Each looks whether the tank and the Gallery's part are there already.
- **A tank asks first** (state 27, 0x47782C, "#GUI_AMIIBO_RESERVE_TANK_WARNING"). Yes (0x47F4C4, 0x49AB4C) sets it as there and fills it.
- **The Gallery's part follows the tank** (0x49B64C), **but only if the file's game was finished once** (`GAME_COMPLETED`). Else only a message says so.
- **The Metroid:** state 23 (0x47E86C, 0x483B04) moves the map there, and the mark appears.
- **At the title** state 28 (0x4AC888, its step 0x4AD72C) does the same for a file that is chosen in 47 and 48, and 49 (0x4DF588) gives it. The Gallery wants a finished game there too.
- **Fusion Mode** (0x4DDE10) is set for the file at once, finished or not. But only a new game over a finished one offers the ways to play, so it can't be used before the ending ([menus.md](menus.md), "The ways to play").
- **The page's button** is lit once `AMIIBO_MENU_UNLOCKED` is set, by `Game.UnlockAmiiboMenu` (0x2305B8), after the first larva.

### What each does, and what is missing

| gift | what it does | where it is kept | ported | missing |
|---|---|---|---|---|
| **Reserve Tanks** | fills up once as she runs out: energy at none, Aeion at none, missiles or super missiles after the last one. Then it is empty until she recharges what it is for at a station or the ship | `ITEM_RESERVE_TANK_LIFE_`, `_SPECIAL_ENERGY_`, `_MISSILE_`, each `ACTIVE` and `FULL`: in the save's `GAME`, and in the profile's `SETTINGS` | all of it | nothing |
| **Metroid finder** | marks the nearest Metroid of the level | `CurrentMetroidID` and `CurrentMetroidScenario` in the save's `GAME`; no setting says that a player has it | all of it ([minimap.md](minimap.md), "The Metroid finder") | nothing. State 23 (4.8 KB), which moves the 3DS's map, isn't needed with ours |
| **Fusion Mode** | a third way to play | `FusionMode` in the profile's `SETTINGS`: it belongs to the file, not to one game | all of the mode, and its button at a new game | only that something sets it |
| **Gallery: Metroid II, concept art, music** | three more buttons in the Gallery | `GalleryMetroidIIUnlocked`, `GalleryConceptArtUnlocked`, `GalleryMusicUnlocked`, and a `...Seen` each, in the profile's `SETTINGS` | all of it ([menus.md](menus.md), "The gallery") | nothing |

**Not needed in ours,** as they are about the reader and its figures: state 16 (6.2 KB), 24 (4.9 KB) and 27 (4.8 KB) of the pause menu, and 28, 47, 48 and 49 of the title (14.8 KB). Whether they are ported for preservation is a question of its own. The texts of the original speak of figures, so ours need their own, in `strings.csv`.

The original has no refill among its gifts. But all that ours need is there: `CUsableComponent::fill_life`, `fill_special_energy` and `fill_ammunition`, which the ship and the stations use. The last fills missiles, super missiles and power bombs at once, and each of the three fills its Reserve Tank too; a bag needs them one by one.

## The time played

- **`GameObject::m_time_played`** (+0x3B0), in seconds. It is counted in play and in cutscenes, by at most one second a step (`count_time_played`). It stands still in the pause menu, under a message, and at the title.
- **It is kept with each checkpoint and save** as `TotalPlayTime` in `GAME`, if it differs by a second or more. A new game begins at 0 (`Game.ResetTotalPlayTime`).
- **It goes back after a death,** to what the checkpoint has (`go_back_to`), and with a reload to what the save has.
- **So it can count the half hours:** `floor(time / 1800)` bags are due, less those that were given. No clock of our own is needed. As long as the bags are kept in the same place as the time, both go back together: nothing is won twice, and nothing is lost.
- **Very long games:** it is a float, so past some 73 hours it counts 6 percent too little, past 146 hours nearly twice too much, and past 291 hours at 30 steps a second it stands still. That is the original's. It touches only common bags.

## Where a player finds them

| place | what is there today | what a bag needs there |
|---|---|---|
| the pause menu's second button (`kPauseAmiibo`) | with `'play'` a bag, its number and its pulse ("The button"), dark and passed over until the first bag or `AMIIBO_MENU_UNLOCKED`. With `'none'` the original's sign, dark | nothing |
| behind it, state 16's place | with `'play'` our page (below) | Use for Fusion Mode |
| the page of what she has (R) | the Reserve Tanks, full or empty | nothing |
| the HUD | the three tanks of the original | nothing |
| a file's options at the title | no button for amiibo, as state 28 is missing | with "all open" a list of what the file has, or nothing |
| the Gallery | three buttons, and what is behind them | nothing |
| a new game over a finished one | without Fusion Mode two buttons, not the original's small third one with the amiibo's sign | say how it is won, or leave it so |

The pulse is only in the menu, as decided.

## What is written

`src/upgrades/gift_order.h` has the numbers and the section in the save, `src/upgrades/gift_bags.h` the step in the game that runs. **All numbers are in one table** at the top of `gift_order.cpp`: the half hour, how many bags of each kind, and among which bags a permanent one lies.

| | bags | where |
|---|---|---|
| energy, missiles | 7 each | anywhere |
| super missiles, Aeion, the Metroid finder | 2 each | anywhere |
| power bombs | 1 | anywhere |
| the three Reserve Tanks | 1 each | among the first 10 |
| Fusion Mode, the Gallery's three parts | 1 each | bags 11 to 20 |

- **`[gifts] bags`** ([config.md](config.md)) is `'none'`, `'play'` or `'all'`. With `'none'` nothing is read or written. `'all'` does nothing yet.
- **Each step in play** compares what is due by the time played with what was given (`GiftBags::step`). While the board takes no values, the bag waits for a later step.
- **In place of what she can't use yet,** and of a permanent gift that is there already, come energy and missiles in turn. After the order's end its common bags come again in the same order.
- **As the game is finished** the last save gets a mark (`g_before_finished_save`), and going on from it brings all permanent gifts that are missing. So they are had by going on with the file, not on the title.
- **The shuffling has its own numbers** (`GiftRandom`), seeded by the clock. The game's (`crt::random`) aren't touched.

| in the section `GIFT_BAGS` | |
|---|---|
| `Version` | 1. A section with a higher one is left as it is, byte for byte, and no bags come in that game |
| `Order` | a letter for each bag |
| `Given` | how many were given |
| `Energy`, `Missiles`, ..., `Music` | how many of that kind wait |
| `LookedAt` | the letters of the kinds that were looked at |
| `Finished` | the ending's gifts are still to come |

**A damaged section never costs a save.** Each value is taken only if it has the right kind and can be true. What can't is made anew: a number of a kind is 0, the number that was given is what is due, and the order is shuffled again. Then every permanent gift that should have come and isn't there comes again, so at worst some refills are lost. The log says so. The rest of the save isn't touched.

**Tests:** `gift_order` has the order, the times, a time that goes back, the file, 216 damaged sections, a later version and the game's random numbers. `gift_bags_in_play` has the same in the game: `'none'`, an old save, the way back that a death takes, the last save, a copied file, a new game over the old one, and going on after the ending. The time is set there, not waited for.

## The page

`src/upgrades/gift_page.h` is what is seen, `GiftBags::can_use` and `use` in `gift_bags.h` what a bag does.

- **The second button opens it** in place of state 16, which isn't ported (`g_open_gift_page` in `ingame_menu.h`). With `'play'` the button is lit from the first bag on, also when all are used up (`g_has_gifts`). If the first larva unlocked it before any bag came, the page says that there is none.
- **It lists the kinds that wait** with their numbers, in the order of the table above. A yellow mark means that a kind wasn't looked at before this time; opening the page counts as looking at all of them. What can't be used now is darker. Below stands what the chosen one does, and then what A and B do, or why it can't be used.
- **Up and down choose,** by the D-pad, the Circle Pad and the keys for them, and around at the ends. A uses one bag, and the page stays open. B leads back to the menu. While it is open the game stands still, and its sound goes on, as on the page for how loud it is.

| a bag of | fills | can't be used while |
|---|---|---|
| energy | all energy | it is full |
| missiles, super missiles, power bombs | all of that kind | it is full, or she has none of that kind yet |
| Aeion | all Aeion | it is full, or she has no ability that needs it |
| the Metroid finder | nothing; it marks the nearest Metroid on the map | one is marked already, on whichever map, or none is left on this one |
| a Reserve Tank | puts it in, full; it asks first | she has it |
| a part of the Gallery | nothing; it opens that part | never |
| anything else | nothing yet: the stories below | always, so far |

- **A Reserve Tank asks before it goes in,** as in the original: it stays until a new game. A says yes. B leads back to the list, and nothing else does anything meanwhile.
- **A part of the Gallery opens at once,** before the first ending too, and goes into the file in the same step. Until the next press the page then says where it is: at the title, in this file's options. One that came back with a death can be used again and changes nothing.
- **The Metroid finder** marks one Metroid, and the page then says so. While one is marked another bag would do nothing, so it can't be used.
- **One kind only, and no Reserve Tank.** The stations and the ship fill all kinds of missiles and bombs at once, and the tanks too.
- **It counts at once,** in a boss fight too. What was used goes into the game's blackboard with what it filled, so a death brings both back to the last checkpoint, and a save keeps both.
- **The texts** are the rows `gifts.` in `shared/strings.csv`.
- **Test:** `gift_page_in_play`. In Ridley's fight the page is opened by a gamepad and gone through by its buttons, its stick and by keys; each refill, the three parts of the Gallery, each reason why not, that he waits and then goes on, a death, a save. `metroid_finder_in_play` has the Metroid finder's. The page was looked at in one view with none, some and all kinds.

## The button

`src/upgrades/gift_button.h` dresses the pause menu's second button once a step, after the menu (`g_dress_pause_menu`). It does so only with `'play'`.

- **A bag stands in place of amiibo's sign.** Its shape is made by a few lines of our own code when it is first needed. It takes the color that the menu gives the original's sign, so it is dark, lit or chosen as the other buttons are.
- **A number stands beside it** when two or more bags wait, of all kinds together. It is right as soon as a bag was used: the menu behind the page is drawn once more then (`GiftPage::menu_changed`), though it stands still.
- **It turns yellow and back in two seconds** while a kind waits that wasn't looked at. Opening the page ends that. It begins anew each time the menu is opened and counts the menu's steps, so the tests see it at a step that they know. In play nothing pulses.

### In place of amiibo

Nothing of amiibo is behind the original's buttons and texts in ours, so none of them promise it. `g_gifts_now` says what is there instead; where nobody sets it, as in the comparisons, all is the original's.

| place | with `'play'` | with `'none'` |
|---|---|---|
| the message after the first larva | our words: bags wait in the pause menu, one for every half hour | it doesn't come; all is as after its answer |
| the pause menu's second button | as above | the original's sign, dark and passed over |
| the second message after the first finished game, that the gallery takes amiibo | our words: all lasting gifts are there, and wait in the pause menu | it doesn't come |
| a file's options at the title | no button | no button |
| the ways to play without Fusion Mode | two buttons, in the middle | the same |

The two texts are the rows `game.GUI_AMIIBO_AVAILABLE` and `game.GUI_ENDING_AMIIBO_GALLERY_AVAILABLE` ([texts.md](texts.md), "Texts of ours"). `'all'` is as `'none'` so far.

**Tests:** `gift_page_in_play` has the sign, the number, the pulse and the message, with bags and without. `ending_in_play`, `ways_to_play_in_play` and `file_options_in_play` have the other places with `'none'`. Our words after the ending weren't seen in play.

## The Reserve Tanks

`src/game/world/reserve_tanks.h` has what they are, [menus.md](menus.md), "The Reserve Tanks", how the HUD shows them.

- **Each has two switches** in the game's blackboard, whether she has it and whether it is full. How much each holds is in the game's own numbers (`CTunableReserveTanks`), missiles and Super Missiles apart. She never gets more than she can have.
- **All happens in the very step** in which she would have none:

| | when | but not |
|---|---|---|
| energy (0x382A18) | within the hit that takes the last of it, so she never counts as dead | in a place of hazard, or where it is hot without the Varia Suit |
| Aeion (0x168724) | in the call that would leave her none | during the scene in which she gets the Scan Pulse, for which a script locks it (0x237714) |
| missiles (0x252170, 0x2F82B8) | as the last missile or the last Super Missile is counted | |

- **An ability asks for what is left with what is in the tank** (0x5BD534): it stays ready, and one that goes on isn't ended, as the tank can still fill her up. The Scan Pulse doesn't (0x5B9574): it costs all at once, and she needs it without the tank.
- **What gets through the Lightning Armor** when she has too little Aeion for it is less with a full tank.
- **They are filled again** at the stations, each what it recharges, and at the ship, all three.

**Tests:** `player_life`, `special_energy`, `abilities`, `lightning_armor`, `guns` and `usables` have the tanks among all that they compare with the original's code: there and full, each by chance, and locked, or where one doesn't help. `reserve_tanks_in_play` puts the three in out
of their bags, has her live on once and die the second time, uses up her Aeion and shoots her last missile, and goes through a save and two deaths. That a new game over an old one has none is in `new_game_in_play`.

## Keeping our own counts

**A section of our own in the game's blackboard,** beside `GAME`:

- **It goes along by itself** with checkpoint, death, save and copy, as the time does: these take over whole sections (`take_from`, `copy_from`). A new game empties the board, so it begins its own count. It has to be marked as changed when it is written, as `Blackboard::set` does.
- **What we have now can read it.** A file is a count of sections, each with its id; `Blackboard::read` adds each one, known or not, and writes it back. A section that no package names goes into the default package's file. By the code the original does the same (0x24C0F4, 0x1A4534), so the save should go back to a console; that wasn't tried.
- **With the setting at "none"** nothing reads or writes it, and a game that never had bags has the original's files byte for byte. One that had them keeps the section unread, and it goes on when the setting is turned back.
- **Not in the profile's `SETTINGS`:** that doesn't go back after a death, so bags and time would drift apart. **Not in a file of our own** in the save's folder either: that would need its own copying, erasing and keeping of the save before.
- **The order itself is kept,** not only a number that it is made from. So a later change of how it is shuffled doesn't change a game that is under way. It must not come from the game's own random numbers, or play would differ from the original's.
- **Gallery and Fusion Mode go into the profile at once,** as in the original, and so don't go back after a death, though their bag does. Opening it again then changes nothing. If the file has them already from an earlier game, a common bag takes their place.
- **Reserve Tanks need nothing more:** the original keeps them with the save. A new game over an old one takes them away, as in the original.
- **A save from before the bags** has no section. The order is made then, and all bags that its time is worth are due at once.

## The stories

Until the last one the setting stays at "none" by itself, so that nobody finds a bag that can't be opened.

| | story | points | what a player gets |
|---|---|---|---|
| 1 (written) | Bags are counted and kept: the order, the half hours, the section, the setting. Tests with death, reload, copy, an old save, and "none" byte for byte | 3 | nothing to see yet |
| 2 (written) | The page behind the second button, with the refills | 5 | the first bags: a refill for whenever it is needed |
| 3 (written) | The button's number and pulse, and our own text after the first larva | 2 | sees that something waits |
| 4 (written) | Reserve Tanks fill her up, and their bag asks before it goes in | 3 | a second chance at no energy, and no empty launcher |
| 5 (written) | The tanks in the HUD, their flash and how they fill her up there | 3 | sees what is left in reserve |
| 6 (written) | The Metroid finder, marked on our map | 5 | no more searching for the last one |
| 7 (written) | The Gallery's art: states 31 and 32, their place in the one view, their two bags | 3 | two collections of pictures |
| 8 (written) | The Gallery's music: state 33, its place, its bag | 3 | a music player |
| 9 | Fusion Mode's bag, and what the third button says without it | 2 | the hardest way to play |
| 10 | "All open", the title's side of it, and the default to "won by playing" | 2 | everything at once for who wants that |

31 points. 1 to 3 already make a game of it. 4 comes before 5, as the HUD only shows what 4 does. 6 to 9 don't rest on each other.

## Open

Each with what I would do without an answer.

1. **Is what opens only after the ending worth winning before it?** In the original the Gallery's parts can't be had before the ending, and Fusion Mode can't be used before. *Default:* the Gallery opens at once; Fusion Mode is kept, and its bag says that it waits for the next new game after the ending.
2. **Are 14 hours too long?** Someone who is done sooner misses permanent gifts. How long a whole game takes wasn't checked. *Default:* the permanent ones all lie within the first 20 bags, 10 hours, and what is still missing is given with the ending.
3. **Are super missiles, power bombs and Aeion in it, and the Metroid finder?** *Default:* yes, all four. A kind that she can't use yet isn't drawn; energy or missiles take its place.
4. **How much does a refill fill?** *Default:* all of its one kind, but not the Reserve Tank.
5. **What of a bag that would do nothing?** *Default:* it can't be used, and the page says why.
6. **Does an old save get all its bags at once?** *Default:* yes.
7. **What does "none" do with what was won already?** *Default:* tanks, Gallery and Fusion Mode stay, as they would after a figure; bags that weren't opened wait unseen.
8. **What does "all open" open?** *Default:* the three tanks can be put in, the finder is there without limit, Gallery and Fusion Mode are open; no refills. It is written into the save only as each is used.
9. **Are the pages for the figures ported for preservation?** *Default:* no, as with the 3DS's other hardware; they are noted here.
