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

**The count** behind the title's percentage: `LEVEL_PROGRESS` in `GAME`, one more for each that isn't an ability (LEVEL is the first level of the map that is shown, 0x270C3C, so that all levels of an area count together), and in `GAME_PROGRESS` the most that it ever was.

## Behind a block

The level's list can say which kind of block an item is behind, and which scenery is before that (0x3AD2F8). The item then makes a block of its own, in a group of its own, 50 to the left of its place (0x3ACE04). That is before the level's own blocks are read, whose names count from the first of
the file. Until the block breaks the item is off and not seen. Then it is turned on (0x1ABD74), and `NAME_unveiled` in the level's section keeps that it was found.

## A suit

`CPickableSuitComponent` (0x791A9C) is an item but for what happens as she takes it (0x3ADF48). She is given it, the picture goes white within half a second, in which her buttons do nothing, and comes back in two. It stays where it is until its script says that it is over (`OnItemEnd`, 0x3AE070).

That script stops the game and lets it go on after half a second, by the menus' clock. Then the suit is gone and its cutscene begins. Until the cutscene is over Start does nothing in play; ours keeps that, but nothing asks for it yet, as the buttons are ignored then anyway.

`CPickableSpringBallComponent` (0x791A10) differs as she comes into the level or back to a checkpoint (0x41A930): it isn't there once she has one, and lies at `SpringBallPosition` in the level's section, if that is kept.

## Left out

- The pause menu's page for items, which an ability's message leads to.
- Which item came last, for the pause menu (0x48EA6C).

What was taken and says so only by the ability itself stays away by another part: [entities.md](entities.md), "There only once".

An Aeion ability is chosen as she takes an item, when none is in use (0x308ED4): [abilities.md](abilities.md). The abilities' own scripts run. All they do is let a cloud beside the item fill up Aeion, once she has an Aeion ability.

## Tests

- `items`: the item's part, the suit's, the Spring Ball's and that of the sphere against the original's, 46,392 requests: what a file gives, places at the border of each other's box, taking, giving, what is kept and what is reset.
- `varia_suit_in_play`: heat hurts her; the sphere, the suit, the white picture, where the cutscene ends, her model, the checkpoint; and the heat does nothing. `gravity_suit_in_play`: the sphere, the suit, its cutscene, her model. `landmarks`: how a script puts someone at a landmark, against the original.
- `items_in_play`: in the first level, by stick and button: the sphere, the Morph Ball and the passage below, a missile and an energy tank with the HUD, one behind a block, the Charge Beam and `Door004`; back at the checkpoint, and after a save.
