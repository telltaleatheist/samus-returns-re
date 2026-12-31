# The first level's tutorials

Three places in the first level teach the player something: to fire a missile, to aim, and to aim while hanging from an edge. Each place is a trigger. Its function is in a script that another actor brings
along ([lua.md](lua.md), "The scripts of things"), and that function calls `OnEnter` or `OnExit` of the same actor's part. The part does the rest.

Ours: `src/game/world/tutorial_component.h`; what is asked for goes through `src/game/world/tutorial_message.h` to the window, `src/game/menus/tutorial_window.h`.

## The parts

All are of `CTutorialComponent` (record 0x792458, table 0x6D2ACC). `OnEnter` is 0x34EB4C (table +0x84), which calls the kind's own +0x80; `OnExit` 0x34EA80 (+0x8C), which calls +0x88.

| | `CTutorialMissileComponent` | `CTutorialAimingComponent` | `CTutorialMissileAimingComponent` |
|---|---|---|---|
| record, table | 0x792584, 0x6DABFC | 0x7923CC, 0x6D9B18 | 0x7924E4, 0x6DEE54 |
| its trigger | `TG_Tutorial_Missile` | `TG_Tutorial_Aiming` | `TG_Tutorial_Shoot` |
| each step inside (+0x54) | message 1 (0x3E49E0) | message 2, or 3 while the aim's button is held (0x3CB708) | once she has hung there for more than 5 seconds in all, message 4 (0x431AB4) |
| done by | a block that breaks (0x5E3C64) | a block that breaks (0x5E3C48) | while she hangs: a block that breaks (0x5E3C74), or the free aim at any angle but straight ahead |

- **Done** is a number at +0x4C that has reached the one at +0x50. The step then takes the message away.
- **As she leaves** (0x34EA98) the message goes too. If it is done, the blackboard keeps that under the level (a yes at the name of +0x30), and the trigger (by its name, +0x34) and the part's own entity are deleted. If not, all is as before,
  and the next visit goes on: the 5 seconds aren't counted anew.
- **As the level begins, or the player is reset** (0x34E4F0) the two are deleted at once if the blackboard says that it was done.
- **Which block, and by what, isn't asked.** The level's blocks have one listener (their +0x94, the game's +0x1464), told of each that breaks (0x19DE74). The part that was gone into last is the listener. The second and third
  stop listening as she leaves. The first listens on until it is done, so a block that breaks elsewhere counts too, but it only begins once (+0x5C): after the second or third took its place, it hears nothing more.

### One name for two

The third part is made (0x4318D0) with the second's name for the blackboard. It gets its own only when an entity is used again (table +0x34, 0x431974), which happens to those of the entity store ([entities.md](entities.md)), and not to a
level's actors. So in play both keep the same: who has done one of them and then loads the level again, finds neither. Ours does the same.

## The message

The big menu of play (`CIngameMenu`, the game's +0x17FC) shows it, by its number, in a window at the bottom of the upper screen:

| what | where | bytes |
|---|---|---|
| show one; another that is there fades out first, and this one waits | 0x48C004 | 436 |
| take it away, and with its argument 1 also one that waits | 0x496658 | 116 |
| fade it in and out, each step | 0x48EC50 | 416 |
| back to nothing | 0x492430 | 84 |
| lay it out by how many lines it has | 0x490B90 | 1264 |

All three parts ask for their message anew at each step. `g_tutorial_message` keeps the number that was asked for last.

### The window

It is 14 widgets of the big menu's 430, made in the middle of the function that makes them all (0x45648C, from 0x458530 to 0x459EA4): a container, a frame of twelve pieces, and the text. The frame has an upper and a lower edge and four rows between them,
each a picture for the left half and the same one the other way around for the right. Ours makes them from a table, in that menu too ([menus.md](menus.md), "The pause menu"), which gives the window its steps. In the original one more container lies between the two (+0x2260), as large as the upper screen.

- **As high as the text:** one to four rows, and the upper edge and the text go up with them. A text of more lines leaves the window as the last one had it.
- **It fades** in 0.2 seconds each way. One that is asked for while another is there waits until that one is gone. A message that is taken away while it still comes turns around where it is.
- **Not ported:** the window stands still while the big menu is open (its +0x140 and +0x25B8). An Alpha Metroid that dies takes the message away at once (0x30A658, of `CAlphaAIComponent`; [alpha.md](alpha.md)).

**Its place** is the original's, at the bottom in the middle, where it hides neither Samus nor the block in the three places. The player can move it and choose its size: `[messages]` in settings.toml ([config.md](config.md)). Its parts are made that much smaller themselves:
a widget moved later doesn't take its container's scale again ([menus.md](menus.md), "Place"), and a label's glyphs have no size of their own in the original, so ours has one more number for it.

5 and 6 are the melee's two. They come from the scripts of the first level (0x2311D0 in its cutscene, [cutscenes.md](cutscenes.md), and 0x23F2D4 after it; taken away by 0x22D478, 0x23D8B0 and, at once, 0x242830), and from the first Metroid (0x30A5AC; [alpha.md](alpha.md), "Held after a counter").

**Buttons.** The texts are the game's, under keys that the menu has for each number. A button is one character in them, which the font draws as a small picture of it ([texts.md](texts.md), "Buttons"). Players here have other controllers, so the window puts the name of the
player's own button in its place, as text. `actions_taught` says for each number which of the player's actions it is about, whatever the text says; `scripts_in_play` checks that the names of their buttons are in the text.

## Tests

- `tutorials`: the three parts in one level against the original's code: 1,500 levels with drawn requests, 47,000 in all. They are made, begin, are gone into and out of, step, hear of blocks, are told what is kept, and go, while Samus hangs or doesn't, aims or doesn't, and the
  blackboard is locked or isn't. Compared after each are the message, all that each keeps, who listens, the blackboard and which entities are to go. Stood in for: the window, the action's tags, finding and deleting an entity, the blackboard's section.
- `tutorial_window`: the 14 widgets as the original's own code makes them, and the five functions, 3,000 calls in a drawn order and each message alone, on made-up pictures and without fonts. The rest of the function that makes the menu is run with its calls left out, so
  that the registers are what they are there. Left out as well is the word that the label is first given.
- `scripts_in_play`: in the first level Samus is put before each place in turn. She fires a missile at a block, aims freely at one and breaks it, and hangs from an edge for over five seconds and then aims. Each function is called once, each message is asked for, seen in a window as high as it is, and taken away, and as she leaves
  the trigger and the part's entity are gone, and the blackboard has it. The block in front of the third edge is broken by the test. The title's menu is there before the level, gone in it, and made anew as the game goes back to the title at the end.
