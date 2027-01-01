# Smoothing

Most creatures, their shots, and the blocks that the Grapple Beam moves have a part "INTERPOLATION", `CInterpolationComponent` (`interpolation_component.h`, class 0x79B344). It has a place and angles of its own: where the thing is *seen*. The model takes those in place of the entity's (0x3AAE4C). The part steps after the movement and before the model.

What touches, hits or stands on the thing goes by where it is, not by where it is seen.

## What it does for whom

| Who | Its place | Its turn |
|---|---|---|
| a block of the Grapple Beam | glides for 0.8 seconds, a share of 15 a second of what is left: half of it in each step | as it is |
| a creature with a creature's movement | as it is | eased by a share of 6 a second on the ground and of 3 in the air, or of what its settings say; at once while its action turns it |
| Arachnus and the Queen | some of their actions ease it | the same |
| Alphas, Gammas, glowflies | as it is | some of their actions say how |
| anything else with the part, such as a shot | as it is | as it was a step before |

So for nearly all creatures **it does something only when they turn**, and only for those that turn without an action for it. A moto has one ("turn180"), which turns it itself: it is seen just as it is. It would show a thing between two places if its movement stepped less often than the picture, but by the files the movement of all but one of those who have the part steps each time. The one is an icicle, "ice_casquery".

## A step (0x3B78D4)

- **The place** goes by one of three ways, +0x50. *Eased*: it goes nearer by a share, its speed (+0x58) times the time. *Between steps*: from the place before the movement's last step to that after it, by the time since (0x3B7750). *At once.*
- **The turn** has its own way and speed (+0x5C, +0x64), and goes the shorter way round.
- **For a time:** +0x48 and +0x4C count down, then the way is what it was before.
  - **A slip:** the end of the time for the turn sets the way of the *place* back, not that of the turn. Kept.
- **The action at play goes before all that**, by its tags:
  - "Interpolate Position" and "Interpolate Rotation" say the way ("Type") and the speed ("Interpolation Speed").
  - For the turn there is a fourth way: from the first to the last frame of the tag, slowly at both ends.
  - "Direction" says to which side it goes round if the way there is far: 0, the angle grows; 1, it shrinks.
  - "Interpolate Rotation in Action" goes there by a share of 25 a second.
- **The shorter way round has a slip** (0x243810): where the third angle should have a whole turn more, the second gets it. A whole turn changes nothing by itself, but the way there is one round longer. Kept. The third angle is 0 for nearly all.

## Who tells it

- To be put somewhere (0x1D73E0) or turned (0x1D7200) moves what is seen at once.
- A creature's steps say how its turn is seen (0x2BACF0, 0x2B9BAC, 0x2BBE28).
- The Grapple Beam's block (0x3A66B0), and Samus's movement as it is stopped (0x2DCD54), though she has no such part.
- An action's events 21, for the place, and 22, for the turn (0x3B77E0).
- Who is held in a grab has it off.

## Who looks where a thing is seen

- **0x19B350, the place, also while the part is off:** the cameras, the taking of turns to attack, what falls out of a creature, and effects that go along with it.
- **0x5E2FA0 and 0x5E2F40, its place and its turn while the part is on:** whether a creature sees its target, on which side of it someone is as it has hurt them, where a moto keeps hits off, and which way one looks that turns back at a wall.
- **Some attacks wait for the turn to be seen:** an Alpha's ram and mines until it is within 0.1 of the real one (0x5B7974, 0x5BFDEC, 0x5C8348), a Gamma's landing within 0.2 (0x5B5E5C). An attack that wants a creature to look away counts either of the two (0x5B9784).

## Not ported

- Who asks for a place in classes that aren't ported: a model's control that looks at an entity (`CLookAtEntityControl`, 0x3828F4), and two cameras, `CPureFollowCameraCtrl` (0x39C3E4, 0x39C4B4) and the developers' `CFreeCameraCtrl` (0x2D4EE0).

**A part of the player's own** is there, `CPlayerInterpolation` (class 0x79B3D0), and adds nothing to this one: only its destructor and its class differ in its table (0x6D4F0C). No actor file names it, so none is ever made. Samus has neither; the Morph Ball has the usual one. What brings her to a thing that she uses is another part: [smart-objects.md](smart-objects.md), "Held by a thing".

## Tests

`interpolation` compares the part step by step with the original, and who asks where a thing is seen. `enemy_movement` has what a creature's steps tell it, `grapple_moves` what a block's pull does. `attack`, `attack_choice`, `alpha_ram`, `alpha_mines`, `motos` and `patrol` have creatures that are seen elsewhere than they are. In play: `grapple_moves_in_play` looks at the model of the block, `drivel_in_play` at that of a creature that turns. Not compared: the parts of a Gamma's landing and of the cameras that ask, and the two values read by name (0x3B8264).
