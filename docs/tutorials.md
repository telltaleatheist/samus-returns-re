# The first level's tutorials

Three places in the first level teach the player something: to fire a missile, to aim, and to aim while hanging from an edge. Each place is a trigger. Its function is in a script that another actor brings
along ([lua.md](lua.md), "The scripts of things"), and that function calls `OnEnter` or `OnExit` of the same actor's part. The part does the rest.

Ours: `src/game/world/tutorial_component.h`; what is asked for is kept in `src/game/world/tutorial_message.h`. **Nothing shows a message yet.**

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

The lower screen's big menu (the game's +0x17FC) shows it, by its number:

| what | where | bytes |
|---|---|---|
| show one; another that is there fades out first, and this one waits | 0x48C004 | 436 |
| take it away, and with its argument 1 also one that waits | 0x496658 | 116 |
| fade it in and out, each step | 0x48EC50 | 416 |
| back to nothing | 0x492430 | 84 |
| lay it out by how many lines it has | 0x490B90 | 1264 |

These work on widgets that the menu makes at its start (0x44D0C0), and that menu isn't ported. Ours keeps the number that is asked for (`g_tutorial_message`), which all three parts ask for anew at each step.

5 and 6 are the melee's two. They come from scripts (0x2311D0 and 0x23F2D4; taken away by 0x22D478 and 0x23D8B0) and from a boss (0x30A5AC), none of them ported there.

**Buttons.** The texts are the game's, under keys that the menu has for each number. A button is one character in them, drawn by the font: U+262E, U+2635, U+2636, U+2637 and U+26AD. By the messages they are in, they are L, Y, X, the Circle Pad and R; the font's
pictures weren't looked at. Players here have other controllers, so `actions_taught` says for each number which of the player's actions it is about, whatever the text says. Who shows the message puts the
player's own button for that action in place of the character.

## Tests

- `tutorials`: the three parts in one level against the original's code: 1,500 levels with drawn requests, 47,000 in all. They are made, begin, are gone into and out of, step, hear of blocks, are told what is kept, and go, while Samus hangs or doesn't, aims or doesn't, and the
  blackboard is locked or isn't. Compared after each are the message, all that each keeps, who listens, the blackboard and which entities are to go. Stood in for: the message itself, the action's tags, finding and deleting an entity, the blackboard's section.
- `scripts_in_play`: in the first level Samus is put before each place in turn. She fires a missile at a block, aims freely at one and breaks it, and hangs from an edge for over five seconds and then aims. Each function is called once, each message is asked for and taken away, and as she leaves
  the trigger and the part's entity are gone, and the blackboard has it. The block in front of the third edge is broken by the test.
