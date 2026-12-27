# Items: spheres, abilities and tanks

What Samus finds and keeps. In ours: `power_up_life` (the sphere around an ability), `pickable_component` (the item itself), and `Blocks::hide_item` for one behind a block. What enemies drop is something else: [drops.md](drops.md).

## The sphere

`itemsphere_...` has a life part of its own, `CPowerUpLifeComponent` (record 0x791000). Its actor file names the actor inside.
- **As play begins** (0x39BDC0) it makes that actor, which begins to play too and is off (0x39BDE4).
- **Any harm breaks it** (0x39BF60): its script's `OnOpen` is called, the item is turned on, put where the sphere is and taken into the level, an effect plays 25 above, and the sphere goes 0.06 seconds later.
- **Once she has what is in it** it is off (0x39C298), both as play begins and as the player is reset. So nothing is kept about an open sphere: opened and left alone, it is whole again the next time.

## The item

`CPickableItemComponent` (record 0x791984) of `CPickableComponent` (record 0x7918F8). An actor file gives it (0x3AD090, 0x3ADBB0):

| | |
|---|---|
| a name | an item of hers, or a value of one of her parts |
| a number | how much |
| seconds | how long it lies there; 0 or less for good. In the last second it fades |
| a word | what a second amount gets: `Tank` as much, `Full` all that the first is now, `Custom` a number of its own, anything else nothing |
| a name | that second amount |
| a name | the part, such as `LIFE`. Empty: the names are among her items |
| a text | its name for the message |
| a function | of a script, called with who took it |
| a byte | whether it is an ability |
| and, if there | a byte: it has a message; a byte: it is marked on the blackboard though it is an ability; a name that nothing reads; the number for `Custom` |

**Taking it.** In each step (0x3AD968, 0x347248), once `fTimeToCanBePicked` is over, it asks whether her box and its own meet, and whether her input part is deaf. Then (0x3AC5DC) its script's `OnPickedUp` and `CurrentScenario.OnPickedUp`
are called and an effect plays (0x346D18). One without a message is given at once. With one, play stands still until it is answered ([menus.md](menus.md), "The window that asks"): a tank is given in the next step, an ability by the page of the pause menu that its
message leads to, in ours by the message as it closes.

**What she gets** (0x3AC77C):
- An ability: what she has of it, less its sign, and the number.
- A tank of what she can use already: the number more, and the second amount.
- **A tank of what she has none of yet: the number is taken away instead**, and the second amount stays. So a tank for super missiles that is found before their launcher counts as less than none, and the launcher, an ability, turns it round.
- A value of a part, such as the most energy: the number more, whatever it was.

Then the script's function is called and `guicallbacks.OnPlayerReinit`, by which the HUD hears of it.

**That it was taken** is known in one of two ways. An ability among her items isn't marked: that she has it is enough. Everything else is marked in the level's section of the blackboard ([blackboards.md](blackboards.md)) as `entity_NAME_enabled`, which in spite of its name says that it is gone. Both go
with the checkpoint and the save. As the player is reset it turns itself off if so (0x3AD58C).

**After an ability the game keeps a checkpoint,** "AfterNewAbilityAcquired", at the start point nearest to her: that is where she comes back to after a death. A tank keeps none, so one that is taken after the last checkpoint lies there again.

**The count** behind the title's percentage: `LEVEL_PROGRESS` in `GAME`, one more for each that isn't an ability, and in `GAME_PROGRESS` the most that it ever was.

## Behind a block

The level's list can say which kind of block an item is behind, and which scenery is before that (0x3AD2F8). The item then makes a block of its own, in a group of its own, 50 to the left of its place (0x3ACE04). That is before the level's own blocks are read, whose names count from the first of
the file. Until the block breaks the item is off and not seen. Then it is turned on (0x1ABD74), and `NAME_unveiled` in the level's section keeps that it was found.

## Left out

- The pause menu's page for items, which an ability's message leads to.
- The sound of an item that lies there (0x346F48, 0x346EB8); that an Aeion ability is chosen when none is in use (0x308ED4); which item came last, for the pause menu (0x48EA6C); the map (0x1F5AEC, and as one is found 0x1E472C, 0x1CCF2C).
- The suits' and the Spring Ball's own classes, `CPickableSuitComponent` (0x791A9C) and `CPickableSpringBallComponent` (0x791A10): the first level has none.
- `CPersistenceComponent` (record 0x79186C): it turns its actor off if a named property of the blackboard is set or above 0 (0x39B560), and writes there whether the actor is on (0x39B7E8). In the first level only the Scan Pulse's item has it. Without it that one lies there again after it was taken.

`Game.GetPlayer` (0x224D14) isn't ported, so the abilities' own scripts stop when they ask for it. All they would do is let a cloud beside the item fill up Aeion, once she has an Aeion ability.

## Tests

- `items`: both classes against the original's, 45,083 requests: what a file gives, places at the border of each other's box, taking, giving, what is kept and what is reset.
- `items_in_play`: in the first level, by stick and button: the sphere, the Morph Ball and the passage below, a missile and an energy tank with the HUD, one behind a block, the Charge Beam and `Door004`; back at the checkpoint, and after a save.
