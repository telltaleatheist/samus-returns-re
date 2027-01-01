# How Samus moves: the map

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000; sizes are in bytes, KB are 1,024. Names are ours unless quoted. Of this only
stories 1 to 4 and 7 below are ported. It was read as decompiled C, once; what wasn't read says so.

## In short

- **Two components move her, not one.** `CSamusMovement` (table 0x6CDC74, 3,044 bytes) is Samus on her feet and in the air. `CMorphBallMovement` (0x6D2208, 1,260 bytes) is the ball, in an entity of its
  own. The big function 0x3395C4 (6,216) belongs to the ball: its only caller is the ball's step (0x33CCE4). Samus needs none of it.
- **What stops her at a wall and holds her on the floor is one function**, 0x5432A8 (3,432), "the mover" below. Enemies (0x2B80C4), the ball (0x33D7C4) and two more functions (0x2BD584, 0x2BFAFC) use it too.
- **The mover needs a third kind of test:** how far a shape gets along a way before it touches something (0x5DE638), beside the line and the shape at rest
  ([collision.md](collision.md)), with sums of its own for each pair: 22.3 KB with every pair. The 9.0 KB for boxes are ported.
- **What she is doing is her animation's action.** There is no list of states: the code asks the action for a tag ("Hang", "Spin Jump", "Crouch", "Ignore Jump", 0x1ED38C) and starts another by name
  (0x1E1FF8: "relax", "run", "jumpinit", "spinjumpinit", "fall").
- **On the ground the animation carries her** (0x344EFC); in the air a speed does.

## The classes

| class | table | what it adds |
|---|---|---|
| `CMovementComponent` | 0x6D238C, made by 0x346940 (752) | the speed, the way asked for, the step's frame |
| `CCharacterMovement` | 0x6D15E0, 0x32BEC8 (192) | colliders, standing on the ground and leaving it, the end of a fall |
| `CPlayerMovement` | 0x6CEA6C, 0x2DEF1C (216) | what Samus and the ball share |
| `CSamusMovement` | 0x6CDC74, 0x2CCC88 (1,216) | everything below |
| `CMorphBallMovement` | 0x6D2208, 0x343508 | the ball and the Spider Ball |
| `CEnemyMovement` | 0x6CD730, 0x2BCD40 | the creatures ([enemy-movement.md](enemy-movement.md)) |

Her step with everything it calls directly is 162 KB, but only 28 KB of that is movement; the rest is animation, sound, effects and
the sweep. The ball needs 40 KB more.

**Slowed.** In water and in what else slows ([triggers.md](triggers.md), "Water, and what slows") the player has less time of their own: 0.6 of it as Samus, 0.8 as the ball. A step and its actions go by that time. Besides:

- a jump, a throw by a bomb and the fastest she rises and falls are 0.72 of what they are (`slow_down_impulse_factor`);
- a run into a jump and the ball's fastest on the ground are times the same factor as the time;
- she can't jump off a wall (0x2C5E70), and the Space Jump doesn't jump again in the air (0x2CB7B0);
- an action with the tag "Ignore Slomo In Low Water" is only slowed once her chest is under (0x5B3584).

An action that carries her is asked how far for the whole time (0x344EFC with 0x2DD92C), since the action's own clock slows it.

**Ported** are the first four, in `src/game/world/movement.h`, `character_movement.h`, `player_movement.h` and `samus_movement.h`. The first three can't be made alone, there or here. What they leave out, since what it needs isn't there:

- what the ball's movement alone has as Samus takes over from it (+0x4D0, in 0x2C7140), seven events that no action of the actor files has (0x344918), a place corrected by the model's height (0x343E20), and the calls "OriginPos", "OriginAng" and "ConfrontedTo".

**A step** goes through them in this order: what she met and was asked for in the last one is put away and the times count (0x345E24); gravity is added (0x344184); where she would be (`StepFrame`, 0x32A6BC);
the mover, with 0x32B3FC and 0x32B740 as its listener; the entity is put there; the speed she really had (0x2CA688); on the ground or in the air; the end of a fall (0x32A204). The parts are the base
classes', the order is each class's own.

**Between two things** (0x32B924): when a contact of a move with an enemy, or in the air one with something frozen, has another contact against it, the enemy is remembered for 0.05 seconds. In the
last round of a move a character between two contacts that face each other loses all speed (option +0x0C is 2, 0x32AEBC); a contact with one that is remembered doesn't count for that. Whoever steps the
character asks for it, and doesn't on the ground.

### What an object holds

| offset | what | from |
|---|---|---|
| +0x30, +0x60 | the way asked for, and how much of it | 0x2C7A18 |
| +0x48 | the way she looks | 0x2C7A18 |
| +0x81, +0x82 | in the air, and whether she was in the last step | 0x344458 |
| +0x90, +0x9C | how fast she really went in the last step, and its length | 0x2CA688 |
| +0x128, +0x150 | speed, and what is added to it each second | 0x345E24, 0x32A6BC |
| +0x148, +0x14C | how long she has been in the air, or on the ground | 0x344458 |
| +0x1B0 | stands on something | 0x2CAD70, 0x32B4A0 |
| +0x1B8 | the mover | 0x2C718C |
| +0x1BC, +0x1C0 | her usual collider, and the one the action asks for | 0x32BC60, 0x1EB9FC |
| +0x1C4, +0x1C6, +0x1C8 | layers: what stops her while she goes through creatures (0x34421C), what does otherwise, and what is ground | 0x2C718C, 0x2CAD70 |
| +0x84, +0x11C | how long she still goes through creatures, and whether she does now | 0x344394 |
| +0x244 to +0x290 | the registered numbers: speeds of a jump, time after a ledge in which one still can jump, and so on | 0x2C7580 |
| +0x2B4 | the buttons' messages of this step | 0x2C50B8 |
| +0x340 | the name of the collider that can be hit now: standing, running, crouching or in a spin | 0x2CA9B4 |
| +0x350 | the wall beside her that she touched in the last step (`m_wall`) | 0x2C9384, 0x2C7B54 |
| +0x74C | how she moves: as usual, from the Grapple Beam, or hanging from an edge ("Samus hangs from an edge"); +0x754 is the one now | 0x6A9D88, 0x2CB7B0 |

## A step

`+0x54` of the table (0x32BC60, 604) does the frame around it, for every character:

1. The contact kept in +0x178 is let go. The action's tag 0x74D920 may name a collider; it is looked up in the entity's colliders and becomes the one in use. So Samus is a narrow box when she stands, a
   wider one when she runs, a lower one when she crouches and a circle in a spin jump.
2. 0x345E24 (216): Samus's slow motion factor, then **the step** (+0xC4), then `speed += added * dt` and what is added goes back to nothing.

The step is 0x2C6478 (1,860). In its order:

| | what | size |
|---|---|---|
| 0x2DCF14, 0x32A0AC, 0x344458 | the last step's values, drag, the times in the air and on the ground | 552 |
| 0x2C50B8 | the buttons and the stick, below | 1,448 |
| 0x2C5A64, 0x2CA810 | times: of a spin jump, a rise, a fall; the greatest height | 1,140 |
| 0x2C8418 | in the air: sideways speed from the stick | 544 |
| 0x2C4AD4 | she turns round at once (`turn_round`). It is also called from the test for a gap to climb into (0x2C7B54) | 936 |
| 0x2C89AC | on the ground: "relax" or "run" when an action lets her choose (tag "Force Default Action") | 1,180 |
| 0x2C5E70 | looks for a wall to jump off | 1,544 |
| 0x2C8230 | a spin jump ends when her gun has been in one of its states (2, at +0xB0) for longer than a set time. It asks the gun, not the aim | 252 |
| 0x2C984C | crouching, and into the ball | 1,396 |
| 0x6A9D88 | the step of the way she moves now: as usual she takes hold of an edge there, below | 364 |
| 0x2C6C1C | standing up from crouching, or running off, right after gravity | 520 |
| 0x2C9DC0, 0x2DE6F4 | she has just walked off an edge, and the other side is 60 to 140 units away at the same height: she is pushed on and down, so that she falls in. Else her speed off an edge, by the action | 1,684 |
| 0x2C4F0C, 0x5A9F44 | gravity, or what the action's "Tweak Gravity" says. While she rises with the button let go it is multiplied by +0x264, so a short press is a low jump. On the ground its part along the floor is taken off, so she stands still on a slope | 580 |
| 0x344EFC, 0x345384, 0x345634 | how far the animation's own motion carries and turns her | 1,984 |
| 0x2C6E24, 0x5AA040 | friction in the air, without the stick | 668 |
| 0x32A6BC | where she would be: `speed*dt + added*dt*dt/2` and the animation's part, turned and scaled | 760 |
| +0x108, 0x2C718C | **the mover** corrects it, and the speed | 944 |
| +0x98, 0x329E08 | the height of the ground under her, by 0x1F2B28 (ported, `find_ground`), if nothing holds her | 288 |
| 0x32A9B4 | the entity is put there | 104 |
| 0x2CA688, +0x110 | the speed she really had; the end of a fall | 428 |

**The buttons** (0x2C50B8). It goes through the step's messages: input 0x20 is the jump, 0x1000 and 0x2000 are the stick's two axes, 2 is another one that also counts for a spin jump (?). It turns them into a way
(+0xC8 of the table, 0x2C7A18). For the jump it first looks whether she stands before a gap that she can climb into as a ball (0x2C7B54), then whether the action forbids jumping, then calls
+0x128, the jump. Who puts the messages there wasn't looked for.

**The jump** (0x2CB7B0, 2,912): from the ground "jumpinit", or "spinjumpinit" when she is asked to go sideways; its speed upward is one number, or a greater one with the High Jump Boots, and with them the jump shows a trail at the ground (the action's event 19, 0x2C872C: the effect "highjump", only while she rises, and neither from a spin's Space Jump nor while she hangs). In the air it is the
Space Jump, the jump off a wall, or a spin that starts late. She can still jump a little while after leaving a ledge (+0x25C against +0x148).

**Landing.** The mover tells of what it touched. +0x104 (0x2CA39C, 0x2DEB20, 0x32B4A0) is called when +0x1B0 changes: it ends "in the air", picks the action for landing (0x2CA3FC) and calls +0x144 (0x2CC62C), which
clears the times and makes the sound and the dust. What sets +0x1B0 is below, "Who listens".

## Samus falls and stands

Ported: `CSamusMovement` in `src/game/world/samus_movement.h`, with a step of its own (0x2C6478) in the order of the table above.

- **Two capsules.** Once she leaves the ground she uses the collider "CharacterNotSupported" (0x2CA39C; the start-up code names it at 0x619908): shorter, its feet higher. She is
  put into play with the usual one, "Character", and keeps it until she first leaves the ground.
- **After a round of the mover** (0x2CAD70) the ground is looked for under her: 20 units down when she stands, hardly any in the air, and further by as much as the usual capsule reaches lower. In the air she only lands
  if she isn't on her way up from it.
- **Landing with the short capsule**, she is moved down by the difference, as far as there is room, and the usual capsule is tried there at 0.99 of its size. If it fits she stands. If not, she is
  put back where the step began, without speed, and stands with the usual capsule all the same; but if what is under her is a creature, or something frozen, it is remembered for half a second as crushing her, and
  she stays in the air.
- **Gravity** is 3,700 units per second, each second, 2.5 times as much while she rises without the jump held. She falls at 1,800 at most, before the step's gravity is added.
- **Only a corner in her way** (0x2DEE30, 0x2DE15C): when what she meets is at the very end of her box, or an edge that turns away close by, she loses only what she has of speed beyond this step's gravity.
- **An action can say otherwise** of gravity (0x5A9F44, "Tweak Gravity") and of how the air slows her when no way is asked for (0x5AA040, "Tweak Air Friction"). In a spin she keeps 600 units per second to the side.
- **What stops her from below** takes the sideways speed it would add, down to what she had (0x2C9384).

**Left out by name:** 0x2C8230, the ball (below), her aim's state (the usual one, 1, is taken for granted; its constructor asks for it, 0x2A22B4), and
0x2DD7F4 and 0x2DDD08 (round ground), the factor on the fastest fall (at 0x2C69B4),
being put on the ground (0x2C5660, 0x2C4318, 0x2C4920). The blocks that break under her weight, and those that she breaks by touching them:
[blocks.md](blocks.md), "Under Samus" and "The Screw Attack".

## Samus jumps

- **The button.** Her movement hears her input part (0x2C6BBC), 20 messages at most, and empties the list in each step. A press jumps, in the step in which it comes, before gravity and the way are worked out;
  a press and a letting go in one step still jump. A press from before she lands isn't kept: she has to press again. "Ignore Jump" on her action forbids it.
- **From the ground**, or up to 0.1 seconds after leaving it: "spinjumpinit" with a way asked for, else "jumpinit". Her speed upward is one number, or a greater one with the High Jump Boots.
  In a spin without a way asked for nothing happens.
- **High or low:** gravity counts 2.5 times on the way up in each step without the button held.
- **In the air**, later than that: a press starts a spin, which gives her no height. In a spin, with the Space Jump, she jumps again, if 0.4 seconds have gone by since the last time and she isn't going up.
  A press that comes too early sets those seconds back to 0.
- **The stick in the air** (0x2C8418) gives her at once the speed of her way, 400, or 600 in a spin, where she goes on to the side she looks to. It never makes her slower. Turning back she keeps her speed, to the other side.
- **When the stick does nothing in the air** (0x5AA430, 0x5AB1C0): for 0.2 seconds after she runs or walks off an edge, for 0.6 after she drops into a gap, and while her action says "Ignore Air Movement".
- **A steep wall that she touches in the air** (in 0x2C9384) is remembered for 0.05 seconds: the stick doesn't push her that way.

### Off walls

- **Before each move she looks for a wall** (0x2C5E70), in a spin only, and not once she has the Space Jump. The box is beside her, on the side she looks to: as high as her spin's collider, three quarters as wide.
  There is a wall when at least two of the touches are upright (a normal less than 0.1 up or down) and none is oil. With touches but no such wall, what she had found in an earlier step still counts;
  with no touch at all it is forgotten.
- **Only the first four touches count** (0x6B9EF0). A floor or ceiling that the box reaches takes two of them.
- **A press then** (0x2CBA24 to 0x2CBBB4) asks for room on her other side: a box 112 wide and 56 high, its middle 56 from hers. When that touches fewer than two things she turns round, goes "spinfall", and gets the speed
  of a jump from a run, away from the wall and up. When there is no room the press does nothing, nor does it start a spin.
- **The stick does nothing** (+0x2E8, 0x5AA430) until she has gone down for 0.06 seconds, and until then she keeps looking away from the wall, whatever way is asked for (+0x2E9, 0x5AA020).
- **Oil** (0x2CBEF0 to 0x2CBFF8, `slip_on_oil`): the last touch with oil is kept (+0x38C, +0x3C4). A press then shows drops of oil there, at her own height, and one of two sounds is drawn (0x5A9C7C); she doesn't jump.
  It counts for one press, and once she is out of the spin too, as nothing forgets it until the next spin beside something. A wall that leans by more than 0.001 shows nothing.

**Left out by name:** her gun and aim (which may keep her from a spin and are told of a jump; the gun may end a spin, 0x2C8230:
"Where she aims"). With the Screw Attack a spin jump and a Space Jump each draw from the shared random sequence for
their sound (0x2CBD10, 0x2CC1C4). For the spin it changes nothing: both of its sounds are the same file.

### She jumps at a low gap

**The jump button into a gap that only the ball fits** (0x2C7B54, `find_gap`): instead of the jump she climbs in and is the ball inside. The game asks this before anything else that a press does, so "Ignore Jump" doesn't forbid it. All of this has to hold:

- a way is asked for, she is on the ground, her action doesn't say "Hang", she isn't in the free aim, and nobody holds her;
- **she stands at a wall on that side** (`stands_at_wall`): she touched it in the last step, within the height of her collider, its normal more than 0.9 to the side; or she has come to rest, and her collider moved 30 that way (from 1 behind her) meets one. By the second she may be a little away from it. If she looks the other way she is turned round at once, unless her action turns her anyway: then it counts only if she will look there when it ends (0x345280);
- she has the Morph Ball;
- **the ball has room** at the end of "climb1m2mb" and half the way across, as for a climb; if not, at those of "climb2m2mb", and there is an edge there that she could hang from (0x2C4338). The animations' own motion says how high that is: a gap whose floor is one block up, or two. The edge must be the level's: beside a block or a thing that stands there the higher one is refused;
- **she herself has no room there**, with her collider as it is, at the end or half the way back. Otherwise she just jumps.

Then her speed goes and the action begins as when she becomes the ball in any other way (0x2CA734). Both take 14 frames, and carry her 92 ahead and 16 or 116 up. If her gun charges, the charge ends early in it, by event 93 of these two and of "hangclimb2mb" (0x35A248): a full one is fired, one that isn't is lost. Compared by `guns`.

**In the game's levels** there are hundreds of such places. In all 17 levels she was put before 412 low gaps that a program found in their collision files, with room for her outside, and pressed the button. She went in at 247, each time as the ball, and could move on. At 146 of the others a block or a thing stood in the gap or where she was put; of the 19 left, five were looked at, and at each something was in the way or she was before it in the wrong state. That covers both heights, gaps that end one block in, water (there it takes longer, as all she does), and having the Space Jump, the Screw Attack and the High Jump Boots.

## Samus hangs from an edge

`src/game/world/samus_hanging.cpp`. She has four ways to move, each an object with a number: as usual (1), by what the Grapple Beam holds (2, [grapple-beam.md](grapple-beam.md), "She hangs", "She swings" and "She pulls"), hanging (3) and dead (4). The dead's steps as the usual one's,
but after the step it begins no fall (its table's +0x18, 0x3CB620). One steps in each of her steps, right after
gravity (0x6A9D88). One that asks for another is left at once and the other steps too, ten times at most; what the jump button asks for between the steps comes at the next one.

**An edge is only a shape** (0x2C4338). She looks at a point 40 ahead of her, by how far the stick is over, and 63.5 above her place, with a circle that is 1.05 times as wide as
she is (+0xC0 of the entity, 42 with her own files). It has to touch exactly two things that stop her: a top that is level and a wall that is upright, each to within 8 degrees (0.99), the wall on the side she
goes to. With more than two a circle half as wide is tried. If either belongs to someone, a creature or a door, it is no edge. The corner is where the two would meet. Then there must be something under a circle as wide as she is
that is moved onto the top, and nothing in one half as wide beside the wall.

**She takes hold** (0x36EAE8) in the air, on her way down, with the stick to a side, unless

- her action says "Hang", "Grapple" or "Ignore Hang", she is dead or she aims straight down;
- she let go less than 0.2 seconds ago (+0x2D8);
- she is in the fight with the Queen ("queen") or Manic Miner Bot ("manicminerbot"): one of them is the last boss that was taken out of the store and is still there ([entities.md](entities.md), "Left out");
- the wall is a block that gives way under her weight;
- the game says that edges don't hold (its +0x12E, 0x1F2A60): she is in a trigger that harms her, and it isn't water, brambles, heat or lava ([triggers.md](triggers.md));
- there is a floor within 250 below the corner. That line is tested as a shape (0x5DE218), so it also counts what it begins in.

Her place becomes the wall's side at the corner's height less 63.5, her speed goes, and she counts as on the ground from then on. She plays "hanginit", or "hanginitback" when she looks away from the wall. Her own actions for
hanging have a tag "Tweak Fall End Action" that names nothing, which keeps the landing from starting another.

**While she hangs** (0x3BB73C) she stays as long as her action says "Hang". Her place isn't corrected by the level. She raises her gun ("hangshotfireinit") only while it charges. The edge's collider tells her when it changes
(+0x0C of a collider, 0x1ED054): then the edge is looked for again, and if it is gone she falls.

**The stick** does nothing until it was let go since she took hold, and since she last aimed freely (0x3BABD4), each axis by itself: back in the middle, or over to the other side. Then up climbs, down lets go, and to the wall
climbs, or lets go if it is below the middle.

**She climbs** (0x3BB4A8) unless she let go less than 0.2 seconds ago or her action says "Ignore Hang", "Ignore Climb" or "Climbing", and only if there is room (0x5AA1E0). For that the game takes the joint "DC_RootMotion" at the first
and the last frame of "hangclimb" (0x5B3F14): how the action will move her, after what is left of the turn of the one at play. Her collider, a tenth smaller (0x5AFB00), must touch nothing at two places: all the way up but only half the way across, and at the end. If it fits, "hangclimb"
starts and its own motion carries her up. She counts as landed at once, and she hangs until the action stops saying "Hang", with her own files at frame 12 of 20.

The place where she will stand is kept, and an event of kind 161 puts her there (0x3BAE5C); no file on the cartridge has one. Kind 169, at the end of "hangshot", plays "hangshotend" unless the gun's +0xC8 is set. Where Samus doesn't fit, the ball is tried: if she has it, and its collider has room at the same two places of "hangclimb2mb", she plays that and becomes the ball on the edge. The first level asks for it on the way around `Door004`.

**The jump button** (0x3BB024) goes by where she aims: to the front or up on a slant with the stick over, she jumps off with a spin; with no aim or up, she climbs; else she lets go ("hang2fall"). When she lets go she
looks to the wall, unless she aims down on a slant.

**As the ball takes her place** she lets go at once (0x2C83D8). That is the only time her state (+0x754: usual, hanging, on the Grapple Beam) changes outside of her own step: what is asked for elsewhere, as when she dies (0x2CC310) or
lives again (0x2CC600), comes in her next step (+0x785).

**A low edge** (0x2C8EF4) needs no hanging: in the air, when a move has ended without ground under her, she looks at what she touched last. She steps up if

- it is the level's walls or a block's, upright or level to within 0.1, and she looks toward it. With the stick over she also has to go toward it; and if the way to it is nearly straight down (below -0.9), her carried speed and the speed of her way together must not go toward it;
- her action doesn't say "Hang", "Climbing" or "Ignore Hang", and she let go 0.2 seconds ago or more;
- the place from which "borderup" would carry her onto it is no farther from her than half her width, to the side, up and down. With her own files that is 34 beside what she touches and 119 above it, so her feet are 7 below;
- there is room for "borderup" as for a climb (0x5AA1E0).

Then her speed goes, and in the next step (0x36E3D4) she is put there, turned to the edge, plays "borderup" and counts as landed. The bosses' fights and the triggers' switch don't forbid it.

While a Metroid drains her she can't go on from an edge as the ball ([larva.md](larva.md)).

## Samus crouches

- **The stick pushed down** on the ground (0x2C984C): below -0.924, the cosine of 22.5 degrees, and with no way asked for, "relax2crouch" starts, or "relax2crouchshot" while an action with "shot" in its name plays. It takes a fresh
  push: one that she lands with, or that is still held from before, does nothing (+0x305) until the stick is no longer down.
- **Pushed up** (0x2C6C1C): any way up will do, but again only a fresh push (+0x307). "crouch2relax" starts, or "crouch2relaxshot".
- **A way asked for** while she crouches starts "runinit", or "run" where a turn ends ("Turn End") on the side she looks to. While she turns ("Turn") it waits.
- **A jump** goes from crouching as from standing.
- **Only what can be hit gets lower.** The collider that stops at walls stays the standing one, and neither function asks whether there is room above her. In the drawn runs under ceilings too low for her to stand, ours, which
  has no such test, and the original did the same.
- **Pushed down twice** within 0.4 seconds (the end of 0x2C50B8, from 0x2C5568; +0xBA4 to +0xBB8) asks for the ball. Asked for on the ground without the item, it costs a step: she crouches one step later. Down here is more than
  45 degrees off level with the stick all the way out; the stick must come back to half its way in between, and a push up starts the count again.

## Where she aims

Ported: `CAimComponent` in `src/game/world/aim_component.h` (entity +0x1A8, "AIM") in its usual state, the free aim and the lock ("She aims freely" and "She is locked on a creature" below), and which animation her body takes for it (`CSamusBaseAnimationNode::choose`, 0x3BA7A8).

- **Five directions and none** (+0x174): 1 up, 2 up on a slant, 3 ahead, 4 down on a slant, 5 down; 0 is none. An action has an animation for most of them, by the names "up", "frontup", "front", "frontdown" and "down", and "Default" for
  none. When it lacks the one for where she aims, it plays "Default" and her body says 0.
- **When it is asked:** at the end of each step of the aim (0x2A21B4, by its usual state, 0x29F228), after the stick, the buttons and the times, and again each time a half of her body chooses its animation.
- **By the stick's angle** (0x5A7724): up from 67.5 to 112.5 degrees, on a slant from 22.5 to 67.5, up or down. Straight down counts in the air and while she hangs. In the air up and down stay until another direction is asked for. While
  a push up has just made her stand up, it is ahead (0x5A9E4C).
- **Ahead** she aims with the stick all the way out to the side, but on the ground only with a gun of the second kind in use, or in an action that says "Ignore Aim Blend To Default" and when she aimed somewhere before. After a slant that
  holds for 0.45 seconds more, unless the actor file says another time.
- **An action can say it** ("Force Aim Direction", with a number), and an action's events can: kind 3 holds ahead for a time, kind 179 lets go of it (0x2A1138).
- **Four states** (+0x38): 1 usual; 2 aiming freely, while L is held; 3 locked on a creature that she has struck back; 4 off, which only waits.

**Her gun** (`gun_component.h`, "GUN", entity +0x1A4) fires the power beam, and tells the aim before and after a shot, whose recoil then plays: [shots.md](shots.md), "From the button to the shot".

**Left out by name**, with the sizes of the original's code:

| what | functions | bytes |
|---|---|---|
| of the lock: what a script sets | 0x22DB04 | done |
| what else her movement hears of an action's events: for a time she keeps the side she looks to (kind 76; "After a drag" below) | 0x2C86B4, without its other kinds | done |
| turning round as she becomes the ball | 0x2CA734, 0x2A1A94 | done |

**Ported, but not happening in play yet: the end of a spin jump by her gun** (0x2C8230). With the gun's +0xC8 set and its state (+0xB0) at 2 a spin becomes "fall" after 0.1 seconds, and she stops. What that state is isn't known. The power beam alone brings neither
about, so a spin goes on until she lands or does something else.

**Where her movement and the camera ask the aim and the gun.** Each asks the real ones now, except where it says otherwise:

| where | what it asks | |
|---|---|---|
| the buttons and the stick (0x2C50B8) | for 0.04 seconds after L is let go she stands still on the ground, and that push down is used up | done |
| counting pushes down (from 0x2C5568) | none count while she aims freely or is locked on | done |
| crouching and the ball (0x2C984C) | only in the usual state; else that push is used up. In the air, when the stick is pushed down anew: whether she aims down | done |
| standing up (0x2C6C1C) | not in the free aim, and by the stick alone only in the usual state | done |
| turning round (0x2C571C) | "relaxanalogwideturn" in the free aim or locked on | done, and the gun is told (0x2AC8B8) |
| "relax" or "run" (0x2C89AC) | L held keeps "run" from being forced, unless the action says "WhileAimPressed" | done |
| a jump (0x2CB7B0) | in the free aim straight up, with "fallanalog"; the gun's +0xB0 at 2 with +0xDA keeps her from a spin | done |
| a jump begins (0x2CC388) | in the free aim a sound; the lock ends (0x2A1370), the gun takes back a shot that waits (0x2AB1A0) | done |
| landing (0x2CC62C) | in the free aim sounds and dust, one puff at each foot, `groundlanding.bcptl` on the floor below `DC_Floor` (`CFXComponent::set_off_on_floor`); the gun is told (0x2AD274) | done |
| her step (0x2C6478) | with the gun's +0xC8 set, "Set Action If Charging" names an action | done |
| what she touches (0x2C9384, 0x2CAD70) | whether the gun's state lets her go through a creature | creatures aren't ported |
| the camera (0x3366C0 to 0x336750) | in the free aim or locked on it looks 150 to the side and as high as the region allows, by the angle | done |

In water (the game's +0x124 is above 0) she aims ahead whenever the stick is pushed to the side. With no way to aim she aims ahead while the Grapple Beam is out (the end of 0x5A7724).

### She aims freely

While L is held (state 2, `begin_free`, `step_free`, `end_free` and `turn_to` in `aim_component.cpp`):

- **Which state is wanted** (0x5A72A8) is asked after the stick and the buttons are heard, and again in each state's step. L held gives the free aim when the action for it may play; it ends when L is let go, when an action says "Ignore Aim", or when her
  action no longer says "Analog Aim". A step may ask for another state, whose step then comes at once, up to ten in all (0x6A6388).
- **Four actions, one for each way she can be** (0x2A045C): "fallanalog" in the air, "hanganalog", "crouchanalogwide" and "relaxanalogwide". Their time isn't time: it is the angle, a whole turn from start to end, so the animation is held (0x1E1F48) and set
  to where she points.
- **The angle** (+0x100) follows the stick without its dead zone; with the stick less than a third of the way out it is ahead, on the side she faces (0x5A7CE8). As she fires it goes to a creature near there: "What is near her aim", below. It goes there faster the farther off it is, by "m_fAnalogModeDefaultInterp" of the actor file
  (0x2A1C5C).
- **Hanging, a stretch of the turn is closed** (+0x108, 0x5A7B7C): that of frames 45 to 75 of the action. It comes out at the nearer end.
- **Leaving** (0x29F244): "fall", "hangaimend", "crouchshot" or "relaxshot", or a turn round when she points behind her. After "hangaimend" and a turn she keeps her angles. When she lets go in the air pointing up past
  straight up, on the side she has turned from, "fallanaloginvert" (0x70F3AC) is asked for first.
- **The tag "Crazy"** (0x70F390) is read in one place, 0x5A756C: the lock's end in 0x5A72A8, below.
- **She lowers the gun by herself.** In the player's own file "relaxshot" and "crouchshot" have an event of kind 182 on their last frame, 35. It reaches her movement through the callbacks part (0x357CA8), and the start of "relaxshotend" or "crouchshotend"
  is its answer (0x2C86B4), unless the gun's +0xC8 is set.
- **L first, then the stick:** a push up that comes before L makes her stand up from crouching, as in the original.

### What is near her aim

With L held a shot that would go a little beside a creature goes to it (`auto_aim.cpp`, called by `about_to_fire`, 0x2A1858). In the usual aim, without L, nothing of this happens: there she aims in five directions only.

- **When:** only as she fires, with the stick at least a third of the way out. While she only aims, 0x5A7CE8 looks for nobody.
- **At one already:** a line from her muzzle ("DC_Shot") as long as "m_fAutoAimLength" of the actor file (2500 in hers), along the stick. If the first that it meets is a creature with an AI, she turns to nobody.
- **Else who is near** (0x5A68C8): a line across her aim, "m_fAutoAimWidth" (50) to each side, is moved along that way. Of the eight nearest that it meets, the first counts that is somebody's, on the screen, and not on the layer "HITTABLE_ENEMY_NOAUTOAIM".
- **Near her that strip narrows to a point** (0x5A65C0): two edges go from her muzzle to where the strip is "m_fAutoAimConeLength" (210) away. One who is met outside them counts only if the edge on that side meets that one first.
- **Walls don't count:** only the two layers of creatures are looked at, so she also turns to one behind a wall.
- **How far she turns** (0x5A82F8, 0x5A7C48): at once to where the strip met it, not to its middle.
- **Letting go:** what she turned stays while the stick rests, and then goes by as much as the stick moves, or by half of that while it moves to the side that she turned to.

The same is asked by the end of the lock, for where the stick points (0x5A72A8), and by the laser, below.

Checked by `near_aims` against the original, with drawn creatures about her, and in the first level by `near_aim_in_play`.

### The laser

It shows where a shot would go, while she aims freely or is locked on (`aim_laser.cpp`, 0x29F608, in each step after she has turned). It is an effect of her actor file that is a model one long, "lasertarget", or "lasertargeautoaim" while she is locked
on: [effects.md](effects.md). Its length along itself is all that is set, and its width, so it always goes straight ahead of her gun: it doesn't bend to a creature.

- **From her muzzle** ("DC_Shot"), or from what is up to 120 behind it: with her gun in a wall it doesn't begin beyond that.
- **To the first that it meets** of walls, creatures and what can be hit, up to 3000 away. A creature on the layer "HITTABLE_ENEMY_NOAUTOAIM" ends it as a wall does.
- **It looks another way when a shot would hit a creature:** when it touches one with an AI, nearer than 1400 or partly on the screen; or when a shot would be turned to one near the aim. That is looked for in every third step only, and what was found
  stays between. Without the stick it is looked for straight ahead. Locked on, it is while the aim is within 0.3 of where it goes to.
- **How it looks** is in the tunables, `CTunableAim`: a color, how much of it, a second color and the width, each for the two cases.
- **It is away** when an action says "Cant Fire", from a shot until "m_fLaserDeactivationTime" (0.4 seconds) after it, as a blow begins, as she becomes the ball, and as the free aim ends.
- **At what the Grapple Beam takes hold of** it calls that gun and takes its colors: [grapple-beam.md](grapple-beam.md).
- **"lockon"** (0x70F380) is switched on with it while it goes to a creature. It is one of particles in her file, and takes the first color.

A gun may hold it back after a shot (its vtable +0x20): the Grapple Beam's does while the beam is out. Each time it comes, her script plays a sound softly ("OnAnalogAimingLaserCreated").

Checked by `aim_laser` against the original over drawn aims, and in the first level by `near_aim_in_play`.

### She is locked on a creature

After a blow in time ([melee.md](melee.md)) she aims at what she threw back without L, and follows it (state 3, `wanted_when_locked`, `begin_locked`, `step_locked`, `end_locked` and `aim_at_locked`):

- **Who** (+0x254) is set by the blow (0x302DFC, by 0x2A1370) when her ability part's settings say so. It lasts until she strikes again (0x2A181C), jumps (0x2CC388), is hit (0x2A1330), an action's event says so (kind 111), or the lock ends.
- **It begins** (0x5A72A8) as soon as her action lets the free aim's action play, or at once out of the free aim, if that one is alive or not dead for longer than "m_fAutoAimLockAfterDeadTime" of the actor file. A lock that would end in the same step isn't begun.
- **Her body** takes the four actions of the free aim, and their time is the angle again. The angle goes to the target by "m_fAutoAimLockOnInterp" (0x5A7C48), and never waits in the stretch that is closed while she hangs.
- **Where to** (0x2A0D50, 0x5A82F8): to that one's place, or a joint that its AI names, from a point near her that each of the four actions has. As she fires she turns there at once, and to where a creature whose action says "Flying" will be a little later
  ("m_fAutoAimLockOnPredictionTime"), as far as its action still goes.
- **It ends** when the stick points more than 0.3 away from there (into the free aim with L held, else at any push), when the creature has neither the tag "Crazy" nor "Can Be Grabbed" any more and isn't frozen, or when it is gone. With L held the free aim follows, but not
  while she points behind herself. Without L she lowers the gun with "crouchshotend" or "relaxshotend".
- **The charge that the blow gave her** goes when she hasn't fired after 0.4 seconds, or 0.8 after the lesson about the counter (0x22DB04, the gun's +0xD4), and in any case when the lock ends.

How the camera draws near meanwhile is in [scene.md](scene.md), "When a blow strikes back".

Locked on the Queen (0x1203A0) she has the Grapple Beam chosen for her, or as soon as the gun can be changed (0x2A8A58, [grapple-beam.md](grapple-beam.md)).

Checked by `samus_locks` and `samus_locks_in_first_level` against the original, and in the first level by `melee_in_play`.

### What the ball needs

Ported is the way there and back, below, the ball while it rolls, the Spider Ball and the Spider Boost. Bombs are in [shots.md](shots.md), "The ball's bombs". Not ported: becoming the ball by a hit.
Sizes are bytes of the original's code.

- **When** (0x2C984C): on the ground, down twice, or down once more while she crouches; in the air by the same asking or by one push down anew while she aims straight down (+0x2D4; "The ball out of a jump" below). She needs the item "ITEM_MORPH_BALL" (0x1C895C), no "Ignore Morphball" on
  the action, nothing left of a short wait (+0xBBC), no faded crossing under way, and a ball that isn't already the player (0x5A46E4).
- **How:** she plays "crouch2mb", or "fall2mb" in the air, and **an event of kind 4 in that action** asks for the change (0x2C86B4, whatever state she is in). In a spin, whose action says "Instant Morphball Conversion", "spinfall2mb" starts and the change is asked for at once. **Fire pressed in such an action** is handed to the ball's gun (0x2AC304, "2mb" in the name), whose part "FIRE" keeps one shot until the ball is the player: it lies as a bomb there. With R held it is a power bomb, if she has the item for those.
  Before the action starts (`begin_ball`, 0x2CA734) her gun gets ready (0x2AAA18): she aims straight ahead, and a full charge is fired, while one that isn't full is lost. Not while she hangs, nor on her way into a narrow gap, whose action has an event for the charge.
  Then she turns round if she aims freely behind her (0x2A1A94), and the trail of a high jump ends (0x1C5C40).
- **The change of players**, 4.6 KB. She becomes the ball: 0x2CA734 (220) starts the action, 0x1F2074 (232) asks for the change. The ball becomes Samus: 0x1A52D8 (228). Asked for in the player's own step it waits until that is over
  (+0x1858 of the game's object). Then 0x1E12AC (452) does it: to the ball 0x1E0E34 (644), to Samus 0x1E09B8 (1,148) if 0x1EB4AC (892) finds room for her standing. 0x1FAA80 (224) and 0x1FAB60
  (440): how the two colliders lie to each other. Ported.
- **A place with room near one**, 0x5AF6BC (1,092, table +0xD4, three tries), ported. Called in the change of players (0x1EB654 and 0x1EB780, in 0x1EB4AC) and where a character takes another collider (0x185860, in 0x185804, which the ball's own code
  uses at 0x33D1DC). So it belongs to the ball, not to climbing. Three more calls through +0xD4 (0x3A056C, 0x519C78, 0x4A85F4) weren't looked into.
- **Climbing into gaps**, 4.0 KB: 0x2C7B54 (1,756), 0x2C4338 (1,512; hanging calls it too, 0x36E6F0 and 0x36EAE8), 0x5AA1E0 (592; also 0x2C8EF4, 0x3BB4A8) and 0x5AFB00 (284; also 0x398514, 0x399A7C), all ported: "She jumps at a low gap", above.
- **The ball's own movement**: 99 functions, 51 KB, nearly all between 0x337970 and 0x343A1C. It moves in one of five ways (+0x284): 1 rolls; 2, 4 and 5 are the Spider Ball, on a surface, on oil and on something
  round that turns; 3 flies off by the Spider Boost. **Plain rolling reaches about 21 KB of it**, below, 4 KB of that to make it. Another 25 functions, 5 KB, from 0x33629C to 0x337450 aren't called from there: a neighbor's.

Each function with its size. "Part" says how much of a function rolling reaches, roughly. Ported are the rows up to "falls, lands"; "The ball rolls" below says how it goes.

| for rolling | functions |
|---|---|
| made, freed, settings | 0x339580 (68) create, 0x343508 (1,284) constructor, 0x343A1C (476) and 0x343A0C (16) destructor, 0x33DF50 (1,828) the registered fields; and 0x340BE4 (984) and four small ones, the tunables |
| begins, ends | 0x33D17C (96) hears the input part, 0x337970 (188) set back, 0x343218 (148) turned on, 0x33F3E0 (120) plays no longer, 0x33D5AC (72) takes over from Samus, 0x340068 (4) and 0x343180 (36) reset and a new level, 0x338AD4 (56) stops, 0x33CC68 (124) and 0x33C170 (152) input ends and begins, 0x33C15C (20) may run, 0x342DF0 (136) dies: she is Samus again |
| the step | 0x33CCE4 (1,176, part 200: the rest is an animation in something that holds her), 0x33B980 (1,868, part 1,300), 0x33C40C (656) times, 0x3413B0 (172) the speed she really had |
| the stick | 0x3395C4 (6,216, part 1,500: the rest steers the Spider Ball round corners), 0x33E674 (444) the way asked for |
| speed | 0x3376E8 (648) toward the way asked for, 0x339420 (352) gravity, 0x33B0D4 (252) friction in the air, 0x342AA0 (168) and 0x342974 (300) off an edge into a gap, 0x340100 (588) turns the ball as far as it rolls |
| the level | 0x33D7C4 (1,072) the mover, 0x337A2C (1,696, part 600) and 0x341EC8 (2,460, part 1,400) its listener, 0x341AE0 (952) the same after a move, 0x33F73C (292, part 100) keeps a contact, 0x33C208 (440) finds the ground, 0x341E98 (40) how far below |
| falls, lands | 0x33D55C (80) and 0x340478 (496) two sounds, 0x340FD0 (32), 0x343150 (48), 0x34006C (148) |
| put elsewhere | 0x33D1DC (72) its collider, 0x338AA0 (52), 0x3380CC (32), 0x33894C (340) and 0x33C0CC (144) a place on the ground |
| which way it moves | 0x3431A4 (104), 0x33B1D0 (1,968, part 700), 0x33C3C0 (76) may be the Spider Ball |
| Samus again | 0x33EF2C (944, part 350): pushed up, by 0x1A52D8 |
| is heard | 0x33F990 (1,032, part 400) rolling louder and higher, with 0x1F2EC4 (1,068) for less |
| a hit | 0x34093C (672, part 250) |

| not for rolling | functions |
|---|---|
| jumps, with "ITEM_SPRING_BALL" | 0x342FD0 (384) may, 0x342B48 (680) and its end 0x342E78 (344), 0x34320C (12), 0x341EC0 (8) |
| bombs | 0x33C760 (1,288) thrown by one, 0x5B23C0 (224) whether it may be, 0x5B1DF8 (576) which way |
| the Spider Ball, ported ("The Spider Ball" below) | 0x33E830 (1,788) begins and ends to be seen and heard, 0x3380EC (2,144) and 0x338B0C (2,324) along edges and round corners, 0x340668 (704), 0x33F860 (304), 0x33FF40 (172), 0x33FD98 (424), 0x341238 (376) what it holds on to, 0x33D400 (348) and 0x33D3F8 (8) that goes, 0x33D224 (468), 0x33DBF4 (376), 0x342864 (272) and 0x33AE0C (84) from one side to another, 0x33AE60 (628), 0x3432AC (604), 0x33F2DC (260), 0x341568 (284), 0x33D5F4 (464), 0x33DD80 (464), 0x34034C (300) the last six seen and heard, 0x340FF0 (564) on something round |
| the Spider Boost, ported ("The Spider Boost" below) | 0x33FFEC (124) begins, 0x33C69C (196), 0x341684 (1,096), 0x34145C (268), 0x33F458 (740) ends at a wall |
| names | 0x33DD6C, 0x340928, 0x341224, 0x341ACC (20 each) |

### From one to the other

`src/game/world/player_change.h`. The two are entities of their own that are both there all the time; one plays and is on. The change (0x1E12AC) comes at once, or after the player's step when that asks for it.

**To the ball** (0x1E0E34): not when the ball plays already or a faded crossing is under way, unless forced. The ball is put so that its lower side is where hers was, or, while she spins or hangs, just where she is. It has
her speed and look. Ground at most 20 below that isn't steeper than about 72 degrees (its normal's y above 0.3) keeps it on the ground; else it is in the air.

**To Samus** (0x1E09B8), if there is room (0x1EB4AC) or the change is forced:

- Her usual collider's lower left corner goes to the ball's; when the asker wants both sides tried and there is no room, the upper right corner to its upper right one.
- She is dropped from 5 above that, by 5 more than her height at most (0x2C4920). The first ground so met says whether she is near ground, and the search above whether she can stand on it.
- Room is found as in 0x5AF6BC: a copy of her shape, 0.999 as large, must touch nothing. Otherwise the box around it is held against the outlines, and she goes the shortest way out of one of up to 8 things, by at least 1 and 1.01
  times as far. After three such tries there is none. A way out counts only when it is shorter than 42 ("fix_position_default_tolerance"). **Wholly inside something larger the box touches no outline, and that counts as room.**
- She stands in the place found when the asker wants that (`to_place`), and only then begins on the ground; otherwise she is where the ball was, in the air.
- She begins with the action that was asked for, or with "mb2fall" in the air, and on the ground with "mb2crouch", "mb2relax" or none.
- Near ground that she can't stand on she is pushed aside at 150 when the ball rolled at more than 0.1. From the air she keeps the ball's speed and look.
- For 0.27 seconds (+0xBBC) she can't become the ball again.

Both ways, the triggers that one stood in have the other in them, without anyone leaving or coming (0x1F2918).

When she became the ball while she rose off a wall, the ball does so, too (+0x4D0), and nobody steers until the fall has lasted 0.06 seconds. Back to Samus it is handed on.

As she stands up the glow of the ball's change to the Spider Ball ends (0x1F32FC), or the rest of it would be there with the next ball. Whoever goes no longer stands on ground that turns (+0x208).

**Who asks for Samus:**

| | how |
|---|---|
| the stick pushed up as the ball (0x33EF2C), at least 0.65 of the way, freshly | after the step, if there is room; she crouches |
| the ball's last energy is gone (0x342DF0) | at once, room or not, so that she plays her end. If the Queen holds the ball inside, she lets go of it (0x306D4C) |
| the way back to the checkpoint, before the players are taken out of the level (0x27023C), and a level that begins (`start_player_at`) | at once, room or not |
| the scripts' `Game.ForceConvertToSamus` (0x2353F4) | |

**A hit throws the ball** (0x34093C) at the speed that it would give Samus. For 0.45 seconds each (the settings' "m_fImpactIgnoreInputTime" and "m_fImpactIgnoreFrictionTime") the stick does nothing and nothing slows the ball. It stays the ball.

### The ball rolls

`src/game/world/ball_movement.h`, `CMorphBallMovement`: way 1 of the five. In each step (0x33CCE4, 0x33B980), in this order:

1. **The stick** (0x3395C4, 0x33E674). Its length counts in three steps: up to 0.1 nothing, up to 0.7 half, else all; but half is as good as all in what follows. Above 0.3 the ball also looks to that side. In the air it turns round at once and keeps all of its speed. Up and down are taken once
   for each push past 0.75, and for 0.2 seconds they and a push to a side are fresh, by which the ball asks to be Samus again.
2. **Times** (0x33C40C): how long it has been falling, how long nothing slows it after a hit.
3. **Faster** (0x3376E8): by 2000 a second along the floor or, in the air, along x, to 700 at most in the cartridge's files, however far the stick is pushed. Against its way it stops first and begins from 0 on the ground,
   and from 0.75 of its speed the other way in the air.
4. **Gravity** (0x339420): 3700, the same as Samus's. On a floor what pulls along it is taken off, so **the ball doesn't roll down a slope by itself**. Once the button of a jump is let go, 2.5 times as much on the way up.
5. **Slower** (0x33B0D4): without the stick it loses 6 times its speed in a second, on the ground and in the air alike.
6. **The mover** (0x33D7C4) with two rounds, as for Samus, but the ground counts to the end. What the ball touches takes the speed into it (0x337A2C, as for any character: no corners apart, as for her). A block that gives way under weight lets it fall.
7. **A gap** (0x342AA0): as it leaves the ground, Samus's own search (0x2DE6F4) looks for more ground across, as high. If the ball would fit in between, it falls (0x342974): at 0.6 of its speed but at least 70 to the side, at 500 down or more, and for 0.6 seconds nobody steers. Not in a jump of its own, but for the moment when its speed up is 0.
   In that step it goes only half of its way.
8. It **turns** (0x340100) by as much as something as wide as the entity would roll on its way, also when a wall stops it, and in the air.

After each round (0x341EC8) and at the end (0x341AE0) the ground is looked for: 20 below what it touches, or 40 below when it touches nothing and was on the ground, so **it follows a slope or a low step down instead of flying off**. As it lands, the speed that it had
along x goes along the floor.

**The bomb jump** (0x33C760). A bomb's blast ([shots.md](shots.md), "The ball's bombs") throws the ball once, as soon as it reaches it, on the ground or in the air:

- **Up** is away from what the ball lies on, in one of eight directions (0x5B1DF8): straight up, down or to a side only for what is within some 6 degrees of that, else the nearer slant. Without anything under it, it is straight up.
- **When the ball's place is on that side of the bomb,** it gets the speed of the Spring Ball's jump that way, 1510, or 1740 with the High Jump Boots, whatever it had before. So on a floor it goes just as high, 300 in the first level, but letting go of a button doesn't cut it short.
  Half as much when that way isn't upward at all. When less than 0.7 a second of it goes up, the stick and the jump button do nothing for 0.2 seconds.
- **Aside:** when the ball's middle is more than half its size (+0xC0) to one side of the bomb, it also gets 600 to that side, and 600 more on a wall when that is up or down. What it had along there stays.
- **Nothing slows it** without the stick (+0x306) until it is on the ground or the stick turns it round in the air (+0x307, +0x308).

While the player is slowed the speed is 0.72 of that, and less with each throw before the ball is on the ground again (+0x4BC, `CTunableMorphBallMovement`'s five factors). While a Metroid drains her
no bomb throws it ([larva.md](larva.md)). The Spider Ball lets go when the bomb is near enough, and is thrown like any other.

**The Spring Ball.** With the item "ITEM_SPRING_BALL" the jump button (0x342FD0, 0x342B48) sends the ball up at 1510, or at 1740 with the High Jump Boots: some 300 and 400 high while the button is held, and much less when it is let go early. It must be on the ground, and not on
a block that gives way under it. While the player is slowed it jumps at 0.72 of that. The jump has two sounds, of which chance takes one. Where it jumped and how far it came (+0x340 to +0x350) is kept by the original, and nothing in the ball's own code reads it.

A stick that a script forces (+0x214) moves the ball only to the right: to the left it is pressed but never held (0x2DD9CC). Whether a script does that isn't known.

**While the Metroid Queen roars** a wind takes Samus and the ball to the right, after her own way is found and before the air slows her (0x2DD6F0): [queen.md](queen.md), "Near her".

**Inside the Metroid Queen** her throat moves the ball, and no bomb throws it: [queen.md](queen.md), "Her mouth".

**Left out:** that its model is told to look like the ball (0x553F20, 0x1437CC).

### Ground that turns

`CPlayerMovement::see_if_ground_turns` and `turn_with_ground`. A collider of the layer "ROTATING" takes Samus, and the ball without the Spider Ball's button, along with it. **The game's files have one:** the round head of the Diggernaut, while it hangs stunned in its last stage
([diggernaut.md](diggernaut.md)). I searched all of them for the layer's name, and found no code that sets it.

- After each round of the mover (0x2DDD08) it is looked up whether what one stands on is of that layer (+0x208). When that changes, how the ground lies just then is kept (+0x20C).
- In the next step (0x2DD7F4) the place that one touches is turned about the middle as far as the ground has turned since. The way there, over the step's time, is added to the speed for that step (+0x134). Only a circle does that, by its own radius (+0x210); anything else takes nobody along.
- **Gravity isn't taken off along the floor for her there** (in 0x2C4F0C), and her speed isn't turned along it after the first of the mover's two rounds (in 0x2CAD70).
- **The ball turns** (in 0x340100) by what the ground brought it and what it goes by itself, to the side of the stick; without the stick only as much as the ground.
- With the button held the ball holds on, and another function carries it: "The Spider Ball", below.

### The Spider Ball

`src/game/world/spider_ball.cpp`; what it shares with the ball that rolls is in `ball_movement.cpp`. With the item "ITEM_SPIDER_BALL" the ball holds on to what it touches for as long as **L** is held. That is the button for the free aim, which the ball has no use for; [config.md](config.md) has the keys for it. No touch and no button of its own.

- **It takes hold** (0x337A2C, 0x33EF2C) of anything it hits while the button is down, whatever way that lies. As the button is pressed in the air it also takes a floor, or a wall to the right or left, up to 20 away. A ball a little smaller (0.97) must have room there. Not while it can't be hurt, so not in the moments after a hit.
- **It goes along** the surface at up to 350 a second, with no gravity but toward it. The game knows the edge under it and the next one (0x338B0C), puts it right on the edge after each move (0x3380EC), and turns it about the corner between two.
- **The stick** (0x3395C4) counts along the surface: on a wall up is up. Pushed straight at the wall or away from it, it goes on to the next edge round the nearer corner that lies another way, or to a wall within 400 on either side. Turned round within 0.2 seconds, it turns the ball round, however the wall lies by then.
- **It lets go** with the button, by a hit, by a bomb near enough, and when what it is on goes away and nothing else is within 5. By a hit on a wall or a ceiling it only drops, but a hit of the Diggernaut throws it off there too (0x34093C). Off a ceiling the stick goes on to the same side as the ball went.
- **The jump**, with the Spring Ball, goes away from the surface in one of eight directions, half as strong to the side, and half as strong downward. For 0.01 seconds it doesn't take the same surface again, and for 0.2 the stick does nothing.
- **On oil** (an edge of kind 2 or 3) it slides (0x33DBF4): the way 4, pulled down by 15,000, 25,000 or 5,000 by how the stick and the slope lie, for 0.25 seconds after the last oil. On a level piece it holds; on oil overhead it drops.
- **On a circle that turns**, on a collider of the layer "ROTATING", it is carried round (0x340FF0).
- **A quirk on boxes:** when the ball lies just on a box, the search for the surface under it (0x33FF40, 20 deep) may miss by a rounding. Then the original puts it at the box's nearest corner, however far. The walls of levels are polygons, where this doesn't happen; which things have boxes that it may hold on to wasn't looked at.

In Area 1 it climbs the shaft to the last save station: up the left wall, along under the ledge, round its edge ([area1.md](area1.md)).

**What is seen** (`spider_ball_look.cpp`; the effects are the ball's own, kept by name):

- **It changes** (0x33E830) as its button goes down, holding or not: a part of its model that only the Spider Ball has is shown, and a glow starts over. A second glow, on its material, fades out within 0.25 seconds. That one is seen as it changes by the button, not as it lets go by a hit.
- **Dust** (in 0x33AE60) lies where it touches while it goes along a surface at half its rolling speed or more. **Drops of oil** (0x33F2DC, in 0x3432AC) do the same on oil, another kind of them as it slides back.
- **A puff** as it takes hold after the air, half as large, of dust or of oil (in 0x341EC8), and **a splash** in each step in which it lies under oil that it can't hold on to (0x33D224, 0x34034C).

**On the Diggernaut's stunned head** a bomb doesn't throw it off (0x5B23C0). While a Metroid drains her it can't hold on ([larva.md](larva.md)).

### The Spider Boost

`src/game/world/spider_boost.cpp`. A Power Bomb that goes off while the Spider Ball holds on (way 2) shoots it off (way 3, 0x33FFEC). On oil or on something that turns it does nothing, nor inside the Queen.

- **The way** is straight away from the surface, in the nearest of eight directions, at 4,000 a second from the first step to the last. No stick, no gravity and no wind changes it. Of the buttons only the one for the Spider Ball is heard, and letting it go doesn't end the flight.
- **It ends at a wall** (0x33F458, 0x341684): there it takes hold if the button is still held, else it rolls or falls. The camera shakes, dust or oil comes off the wall. If something else is in the way of where it would lie, it lies on that (0x34145C). A block that gives way under weight does so, and the flight goes on.
- **Whom it meets** it hits (in 0x337A2C) with `morph_impulse_default_damage`, and flies on through one that is hurt. Such a hit takes all of a creature's life, unless its AI's settings say otherwise ([life.md](life.md)). Whom it can't hurt stops it like a wall.
- **Who hits it** is hit back (in 0x384C94), and if that hurts them nothing happens to Samus. Spikes, and hits that can't be answered, do throw it: then the flight ends, at a wall if one is within 60.
- **A larva** can take hold of it in its flight, and doesn't heed bombs for a while then ([larva.md](larva.md)). **The Queen** staggers while she breathes an arc ([queen.md](queen.md)).
- **Seen and heard:** an effect of its own goes along with it, turned its way (0x33C69C), and a sound that gets higher from 0.1 to 1.5, by one a second. Both end with it.

**Left out:** the free aim's stick (+0x1FC, +0x200), which it takes in and nothing of the ball's reads. **Not looked for:** a place in the game that can be reached by it alone.

## Samus walks and runs

Nothing in her movement has a speed for the ground: **the animation carries her**, by its own motion of the whole body. In each step, in this order:

1. **The stick** (0x2C50B8, `ask_by_stick`) is asked for by `PlayerStick` (`player_stick.h`). Her input part gives it ([input.md](input.md), "What a button does"): past about 71 percent of the way its length is
   exactly 1, and that is a run; below that she only turns. It becomes a way to the left or right, a side to look to, and "how much", which is 1 or 0: 1 only when the length is 1 and, on the ground, the stick is less than 67.5 degrees off level. Else she only looks to that side.
   An action may keep her looking where she does ("Ignore ViewDir Change", "Analog Aim", "Hang"; 0x2C7A18).
2. **Turning** (0x2C4AD4, `turn_round`). When she stands turned away from the side she is to look to, "relaxturn" starts, or "crouchturn", or what the action's "Tweak Turn Action" names (0x2C571C). While
   one that turns her plays ("Turn") and the stick goes to the other side than it ends on, it is turned back by "Tweak Turn Action", or that is remembered (+0x30C) and done when the action lets go.
3. **"relax" or "run"** (0x2C89AC, `relax_or_run`), by "how much". The action at play may name another one ("To Run", 0x32A308; "To Relax"). It starts at once where "Force Default Action" says so, else when the
   action at play is over.
4. **Off an edge** without another side near (0x2C9DC0), she gets a speed of 550 (as the property is by default) if she was running, else 300.
5. **The animation's motion** (0x344EFC, `go_by_action`): this step's, and what is left of an action that was cut short. The way goes along the floor where "Project Displacement On Floor" says so, for X and Y each
   (0x345A24, 0x345B2C); the turn is the entity's (0x345634). The way isn't a speed: the mover gets it as what the thing is carried.
6. **In the air** "fall" starts, or what "Tweak Fall Action" names, and "jump2fall" once she goes down after a jump (0x36E7F4, her usual state's). On the ground again it is "fallend" or "fallend2run",
   "spinfallend" or "spinfallend2run" (0x2CA3FC).

**After a drag** with the Grapple Beam she keeps the side she looks to for a moment, whatever the stick says (+0x2DC). The event 76 of three actions begins it (0x2C8930): "grappledragwide" and "grappledragwidezeta" for 0.15 seconds, "grappledragwidequeen"
for 0.4. Dragging a block it comes as the action ends. Until the time is up (0x2C5A64 counts it) she doesn't turn round (0x2C4AD4), doesn't run to the other side (0x2C89AC), and with "LockViewDirChange" (+0x2E0), which all three have, the side she is to look to stays too
(0x2C7A18). Without it she would turn at once and run off where she stands, as the stick is still held away from the block. She never walks backwards: during a drag she stands.

**The ball out of a jump.** Besides two full pushes down within 0.4 seconds, one is enough in the air while she aims straight down already, in the animation of her upper half and by her aim (0x2C984C, +0x2D4). In the air the aim stays down after
the stick is let go, so the second push of a jump does it, however late. The first never does, and neither does holding it. It counts when the stick leaves its middle, more than 0.21 down and at most 0.1 to the side in that step (0x2C50B8). On each device:

- **the stick of a gamepad:** as the Circle Pad; a second push 30 degrees to the side doesn't count;
- **S on the keyboard:** always full and straight, so a second press always counts, unless A or D is held;
- **the D-pad** doesn't move or aim her, so it does nothing here.

**The collider that an action asks for** (the end of 0x32BC60, with 0x19DEA4): its tag "Change Character Collider" names one by "Collider", and `collider()` is that one until the action ends. Of all actor files only Samus's has the tag, in the three
actions that bring her into a narrow gap as the ball, "climb1m2mb", "climb2m2mb" and "hangclimb2mb". It is "To Morph Collider", 84 by 84 where her usual one is 84 by 194, for the last six steps. What asks for her collider then, such as a trigger, no longer meets
her legs. A creature's touch still does: that is looked for with the colliders that can be hit ([attacks.md](attacks.md)).

## The mover (0x5432A8)

Ported: `move()` in `src/game/collision/mover.h`, tested by `moves_in_space` and `moves_in_levels`. It is given a collider, the spaces to move in, layers, the direction of the ground, how steep a floor may be
(-0.3 for Samus), and a `Motion`: the place, the seconds, the speed, what is added to it, and how far the animation carries the thing. It goes up to that many rounds (2 for Samus, 1 or 2 for others):

1. **It looks** (0x5440AC, 2,436) with the shape along the whole way in each space (0x5DE638). It starts a margin of 15 units *behind* the thing, against the direction of the way, so that what the thing already
   touches, or is a little inside of, is met too. It keeps what the way leads into (0x6BAEA8), 16 contacts at most, and sorts them by how far along they are, with the library's sort (`src/game/base/sort.h`).
2. **It goes up to the nearest** (0x544010; of those hardly apart, the one that faces it most), exactly, with no gap left. The rest of the time is the next round's.
3. **The ground** is the flattest contact that is flat enough (0x544E8C). Where the options say so, it doesn't count once its spot is beside the thing's box: so one leaves a ledge.
4. **Each contact** (0x5430EC, 444): the listener is asked first. Then, if the thing is *inside* what it met, it gets just the speed that brings it out again by the end of the step.
   All contacts count in the last round, if the options say so; before that only the nearest.

After the rounds the thing goes **the rest of its way whatever is there**, for a 20th of a second at most with one round and a 30th with more. Only if it met two or more things, has no ground and none of them is on the
layer GENERIC, that is held to 5 units.

It stops early when it has no speed left, but there it doesn't look at the z of what carries the thing (0x543718).

**So the mover alone doesn't stop anything.** It never takes speed away: its listeners do, and then nothing of the way is left. A thing whose listener leaves it its speed is pressed into the floor by what is left of
the step, brought out in the next, and goes through once it is deeper than the margin reaches (seen in the original with made-up boxes). The more its way runs along a surface, the less of the
margin lies across it, so the sooner that happens. A thing with weight whose speed is taken away stayed on another box in every case that was tried, from straight down to nearly along it.

### Who listens

A character's constructor (0x32BEC8) puts two functions in the options, +0x14 and +0x1C, that call its own table's +0xF4 for each contact and +0xF8 after each round.

| | each contact, +0xF4 | after a round, +0xF8 |
|---|---|---|
| Samus | 0x2C42C4, 0x2C9384 | 0x2CAD18, 0x2CAD70 (2,624) |
| the ball | 0x337A2C | 0x341EC8 |
| enemies | 0x2B705C, which calls 0x329DC0 and 0x32B3FC | 0x2BC08C (960); Gamma's are 0x2BD204 and 0x2BD564 |

- **Speed into what was met** is taken away for each contact. 0x32AEBC does it for everyone, on the two speeds that the mover goes on with (+0x0C and +0x18 of the state); in the last round it takes all of them
  if option +0x0C is 1, or is 2 and an earlier contact of this move faces the other way. So nothing is left of the way. The speed the thing keeps (+0x24) is 0x32B3FC's for enemies and 0x2C9384's, with
  exceptions, for Samus.
- **Standing on the ground (+0x1B0)** is set after a round, by 0x2CAD70 for Samus and by 0x2BC08C for enemies (0x341EC8 for the ball, which writes it but wasn't read closely). They don't go by the mover's ground
  alone: they look for the ground under the thing with a line of their own (0x1F2B28, `find_ground`), and if it is there, set +0x1B0, call +0x104 and turn the speed along the floor. If not, +0x1B0 is cleared and the
  thing is in the air (+0x81). Samus only lands if she isn't on her way up. 0x32A180, 0x2C7110 and 0x2C5660 change +0x1B0 elsewhere.
- Samus has a third, +0x24, at the end of a move (0x2CA924): it goes through the contacts of all rounds for blocks that break under her (0x2CA028; [blocks.md](blocks.md), "Under Samus").

A state (`MoveState`) can be kept from one move for the next: enemies move once against Samus and then once more against the walls (0x2B80C4). It has room for 32 contacts and the original doesn't look whether they
fit ([fixes.md](fixes.md)). 0x32B924 (828) looks for two contacts against each other: something that crushes her (?).

| part | functions | KB |
|---|---|---|
| the mover itself | 0x5432A8, 0x5440AC, 0x5430EC, 0x544010, 0x544E8C, 0x544A30 | 7.4 |
| its sorting and copying, a library's | 0x6C0D2C to 0x6C4224, 0x541F44, 0x6B7B08 | 4.4 |
| the sweep through a space, and the choice by pair | 0x5DE638, 0x5DE3EC, 0x5DCFEC | 3.8 |
| a box against polygons, a box, a line | 0x5DCDD0, 0x5DC124, 0x5DC688 and what they call | 5.2 |
| a circle against the same and a circle | 0x5DCCD0, 0x5DC3B8, 0x5DC7E4, 0x5DC8FC and what is left | 7.2 |
| a capsule against a box, a circle, polygons: Samus | 0x5DCA40, 0x5DCB88, 0x5DCEE8 and what is left | 4.1 |
| a turned box against a line and a circle | 0x5DC4FC, 0x5DC250 and what they call | 1.7 |

There is no function for a capsule against a capsule or a line, polygons against polygons or two lines, nor for a turned box against a box, capsule, turned box or polygons.

## What it asks of others

| what | where | ours |
|---|---|---|
| buttons and the stick | the messages at +0x2B4, and her input part | ported (`input_component.h`): her movement hears the jump button there, and has the stick as `PlayerStick` |
| the action: tags, their values, start one by name | 0x1ED38C (247 callers), 0x1ED304, 0x5B33F8, 0x1D988C, 0x1BECA4, 0x1E1FF8, 0x353AF8 | ported (`animation_component.h`, `action_tags.h`; [animation-trees.md](animation-trees.md)) |
| the animation's motion of the whole body | 0x163DE0, 0x5B3938, 0x5B4078 | ported: `forget_motion`, `motion`, `motion_ahead` of the same |
| her colliders by name | entity +0x1A0: 0x19DEA4, 0x203FCC | ported (`collision_component.h`) |
| the space | scenario +0x4D8 | ported, with the sweep for boxes, circles and capsules |
| tunables | `CTunablePlayerMovement` (0x799E98): how much time and speed she keeps while slowed. Her speeds are fields of the component, not tunables | ported |
| what she has: Morph Ball, High Jump Boots, Space Jump, Screw Attack | entity +0x18C: 0x186F58, 0x1C895C | ported ([entities.md](entities.md), "What Samus has"): High Jump Boots and Space Jump count here, the Screw Attack in her gun part ([attacks.md](attacks.md), "What Samus does in a spin"). The blocks that it breaks: [blocks.md](blocks.md), "The Screw Attack" |
| her weapon and aim | entity +0x1A4, +0x1A8 | ported for the usual state, the free aim and the power beam ("Where she aims", [shots.md](shots.md)) |
| her place | 0x1D9E7C, 0x1D7200, entity +0x64 | see [entities.md](entities.md) |

**A contact outlives the frame here:** she keeps what she stands on, by a handle to its collider (`Touch`, `src/game/base/handle.h`).

## Cut into stories

KB are of the functions named, from `docs/port-inventory.tsv`.

| | what the player gets | functions | KB | points | needs |
|---|---|---|---|---|---|
| 1 | a box moved along a way stops at what it meets | 0x5DE638, 0x5DE3EC, 0x5DCFEC, a box's pairs | 9.0 | written | |
| 2 | the mover: it stops at walls, stays on floors, slides along slopes; a contact's handle | the mover itself, without the library's sorting | 7.4 | written | |
| 3 | a character has a speed, is on the ground or in the air, and has the collider its action asks for | the three base classes: 0x346940, 0x32BEC8, 0x2DEF1C, 0x345E24, 0x32BC60, 0x344458, 0x32A0AC, 0x32A6BC, 0x32A204, 0x32B4A0 and small ones; 0x203FCC, 0x19DEA4 | 18.1 | written | |
| 4 | **Samus falls and stands on the floor** | 0x2CCC88, 0x2C6478 with the rest left out, 0x2C718C, 0x2C9384, 0x2CAD70, 0x2C4F0C, 0x5A9F44, 0x329E08, 0x2CA39C, 0x2C9DC0, 0x2DE6F4, 0x2CA810, 0x2C6E24, 0x5AA040 and small ones | 20.8 | written | |
| 5 | an action is started by name, and its tags can be asked for | 0x1E1FF8 and what it calls, 0x1ED38C, 0x5B33F8, 0x1D988C | 7.9 | written, but for who hears of an action's events | |
| 6 | **she walks and runs:** the stick, "relax" and "run", the animation carries her | 0x2C50B8 without the jump, 0x2C7A18, 0x2C89AC, 0x2C571C, 0x32A308, 0x344EFC, 0x345384, 0x345634, 0x345A24, 0x345B2C, 0x2C4AD4, 0x36E7F4, 0x2CA3FC | 8.4 | written | |
| 7 | a circle or a capsule moved along a way stops at what it meets | their pairs | 11.3 | written | |
| 8 | **she jumps:** standing, spinning, and lands | 0x2CB7B0, 0x2C8418, 0x2C5A64 | 5.0 | written | |
| 9 | she jumps off walls | 0x2C5E70, 0x5AA020, 0x6B9EF0, 0x6B9D5C | 1.7 | written | |
| 10 | she crouches and stands up | 0x2C984C, 0x2C6C1C | 1.9 | written | |
| 11 | she turns into the ball, and it rolls | see "What the ball needs" | 6.6, and the ball's own movement | written | 10 |

**A capsule is two circles and a box** (0x53B1DC, 0x53AACC), so a capsule's sums needed every one of a circle's: story 7 came with Samus's own shape.

After these: the grapple, water, being hit, the ball
(40 KB, a map of its own), and the enemies' use of the base classes.

## Tests

- `movements`: characters among drawn boxes, 60 steps each, with ways asked for, stops, turns, an animation's motion and their colliders taken out and in; one between an enemy and a ceiling; turns
  and scales that a step sets right or leaves; the calls by name; colliders that a file's call makes. All that a movement holds, its place and its colliders are compared after each step.
- `movements_real`: the cartridge's characters among the walls of 5 levels, 60 steps each: in each level Samus's two files, with a capsule, and six others, with circles and boxes.
- `player_changes`: Samus and the ball in one drawn level, of which either plays. The change both ways, forced or not, to the place found or not, with every action, while a crossing is faded or a player steps; between the changes both take steps. `find_room` (0x5AF6BC)
  and `drop_from` (0x2C4920) by themselves. After each what both movements hold, their places and what is still asked for are compared. Replaced in the original: 0x1E1470 (compared by `players`), the playing of the action, of which name, seconds and flags are compared, and
  where the player was put being told to creatures (0x15CF18). Not come to: the ball put just where she spins or hangs.
- `ball_rolls`: the ball with its original class on flat floors, on slopes and in the air, with all that its stick can say, a forced stick, its input ending, beginning and deaf, as it rises off a wall, set back, turned off and on, jumping, and thrown by bombs beside it from every side, with what holds it lying any way. Nothing stops it: +0x140 is set. Answered
  with "no": effects and sounds. Skipped: what its model is told (0x343240 to 0x343270).
- `turning_ground`: Samus and the ball on circles that turn, to either side and not always alike, on a box that turns, and on what begins and ends to be of that layer under them; 80 runs of 50 steps.
- `ball_in_level`: the same between walls and steps, on a floor of lines with slopes, under ceilings as low as the ball, on shelves, with creatures, over gaps a little wider or narrower than the ball, and over blocks that give way, at any speed of time.
- `spider_ball`: the ball with the Spider Ball and its button, 238 runs of 90 steps on drawn floors, rocks and caves of polygons, a third of all with oil, on boxes, and on circles, two of which turn; with all that `ball_rolls` does to it, and walls that change their layers. After each step the edges it is on, what it meets and all its waits are compared too, and what is seen: its six effects, whether they are on, where and how they lie, and each puff and splash. Power Bombs shoot it off floors, walls and ceilings, some 330 times, to walls, through creatures that it hurts or doesn't, and onto blocks that give way. Answered with "no": its sounds but the boost's, and the Energy Shield. Skipped: which part of its model is shown. Then the shaft under `LE_GrappleDest_005` of Area 3, a little wider than the ball and closed by a block, 63 times by each way of the stick: held one way it goes up one wall, along under the block and down the other. It goes to and fro there only when the stick turns too, as that of the player that walked through Area 3 did.
- `spider_ball_in_play`: the game itself in Area 1, by the keys that the settings have. Samus takes the item, rolls up a wall, lets go, and climbs the shaft to the last save station. Its glow and its dust are looked for, and with `MSR_PICTURES` pictures are saved. The gulluggs there are off, as their hits make it let go. Ours alone.
- `spider_boost_in_play`: the game itself in Area 1, by a gamepad's buttons: off the floor to the ceiling, back, off a wall to the one across with the button let go, and through a gullugg, which dies of it. Ours alone.
- `samus_falls`: Samus made up, dropped from heights, on slopes, at ledges, along walls and into corners, over gaps, and under ceilings that are too low to stand; with creatures under her.
  After each whole step (+0x54 of her table) all that her movement holds, her place and her colliders are compared. The original's functions that are left out are answered with "no".
- `samus_falls_in_levels`: the same with her own file in 4 levels, 12 places in each, falling or thrown.
- `samus_on_blocks`: the same over blocks that break under her weight, beside others that don't, at any speed of time.
- `samus_starts`: a player put at start points above a floor, in it, far above it and over nothing, by the point's own wishes, and then falling from there.
- `moves_in_water`: the runs of `ball_rolls` and `samus_falls` again, shorter, with the player slowed now and then, by one place or two, with different factors, and somebody else slowed. Stood in for: creatures being told where the player was put (0x15CF18).
- `samus_in_water`: runs of `samus_aims` and `samus_wall_jumps` the same way, with going into water and out of it, so with the actions for water, and with actions that aren't slowed in low water.
- `samus_walks`: she has a drawn model, animation tree and actions, with the tags that say how she stands, walks and turns; on floors, slopes, stairs, at walls and over gaps, with a stick that is held to one side
  for a while and then changes. Her movement and her actions run in two copies of the original that share their memory. After each step the action at play and how far it is are compared too.
  Three colliders hang on bones, one of which her model doesn't have, while the model is moved and its joints step before her, after her or not at all, shown and hidden.
- `samus_jumps`: the same as `samus_walks`, with the jump button too: held short and long, pressed and let go in one step, held from before she lands, pressed soon after an edge; with and without the High Jump Boots and
  the Space Jump.
- `samus_wall_jumps`: spins between two walls, upright, leaning a little or much, far apart or too near, of boxes and polygons, some with oil, the button pressed early, in time and late; and, with the Space Jump,
  again and again in one spin.
- `samus_wall_jumps_in_first_level`: the same with her own files, beside that level's walls. None of those it draws is too near another.
- `ball_in_play`: the game itself in the first level, headless. By the stick and the buttons Samus crouches, shoots the three blocks out of the passage behind the Morph Ball's place, becomes the ball and rolls through; the stick up does nothing in there; it falls down
  a step along a wall, comes to rest, and she is Samus again and stands up. The ball in a jump, its own jump without and with the Spring Ball, through a gap 115 wide, thrown by spikes, and dying. Ours alone: nothing of the original runs. In the poison down there it is put by the test.
- `samus_crouches`: the stick down, up and to the sides, tapped twice, held from before, just inside and outside the angle, with jumps, shots and ways asked for while she crouches; half of the places have ceilings from lower than she
  crouches to a little higher than she stands. With and without the Morph Ball's item; when she asks for the ball, by the action's event or at once, is compared. The change itself is `player_changes`'.
- `samus_crouches_in_first_level`: the same with her own files in that level, where no low ceiling is reached and no shot plays.
- `samus_aims`: she has an aim and a gun. The stick at the borders between the directions, just beside them, all the way out or not; the free aim's stick and button; actions with an animation for most directions, each another file, and the tags
  that the aim asks for; a gun that fires, or is of the second kind; the events of kind 3 (without its "Time") and 179. After each step all that the aim holds and the animation that each half of her took are compared. Jumping, then crouching. The original's own 0x2A2010 asks for the state. Replaced on its side: where an action's animation is kept (0x2184F0), the sounds of a jump and a landing (0x593378) and the chance that chooses one (0x103580), and what the gun and the lock are told (0x2AC8B8, 0x2AB1A0, 0x2AD274, 0x2A1370). Her movement asks the real aim and gun.
- `samus_hangs`: thrown at the corners of drawn pillars, with a top near the ground, under a ceiling, with something on it, or leaning; from above and below, rising and falling, aiming and with her gun charging. Hanging, she aims
  about, lets go, jumps off, and loses what she hangs from. The drawn actions have the tags of her own. Her drawn climb goes about as far as onto the edge, and in a third of the levels something is in the way of its end only. Replaced in the original: what it finds for a joint without an inverse. The ball's climb is never reached, as she doesn't have the item. Not drawn: edges that don't hold.
- `samus_hangs_in_first_level`: the same at the 326 square corners of the surface of SR388, with her own files.
- `samus_low_edges`: thrown at the corners of drawn ground in one collider, as a level has it, her feet about as high as they are, in no boss's fight or one of three. Then 0x2C8EF4 and 0x36E3D4 are called by themselves, with numbers near each border and with
  one that is no number at every compare that one can reach. Replaced in the original: which block is at a touch (0x5B4B04: none).
- `samus_low_edges_in_first_level`: the same at that level's square corners, with her own files.
- `samus_gaps`: beside drawn blocks as high as the two climbs go, or not quite, with a ceiling over them that leaves room for the ball, for her, or for nobody, some ending right behind; she runs or stands there, looks either way, and the button is pressed. With and without the item, held, hanging, in the free aim. How often each reason was come to is counted.
- `samus_gaps_in_area1`: the same at that level's 31 low gaps that have room for her outside, with her own files, so with the two climbs' own motions.
- `gap_in_play`: the game itself in Area 1. She climbs into two gaps, one tile up and two, and is the ball where she should be, with the low collider for the last six steps. A trigger at her legs doesn't meet her then, and a creature there hurts her.
- `pushes_down_in_play`: the game itself in the first level, by keys and a gamepad through the settings. In a jump S or the stick held down only aims; pushed down again it makes her the ball, but not to a side, and the D-pad does nothing.
- `samus_aims_in_first_level`: the same with her own files, without the gun's fields. There "front" and "Default" often name one file; the original keeps an object for each, and passes over from one to the other.
- `samus_aims_freely`: the same with L held for long stretches and drawn free sticks, standing, crouching, hanging and in the air, and leaving each. Also replaced there: her model brought up to date at once (0x1D42CC). Never come to: the lock's part of 0x5A72A8, what is near her aim (`near_aims` has it),
  and the instructions of 0x2A1C5C, 0x5A7B7C and 0x29F244 for them.
- `samus_aims_freely_in_first_level`: the same with her own files; mostly standing and falling.
- `samus_jumps_in_first_level`: jumps with her own files, as in the next one, with 146 of her own animations.
- `samus_walks_in_first_level`: the same with her own files on the surface of SR388, with 69 of her own animations. The others are stood in for by one of those. One of her colliders
  hangs on her head.
