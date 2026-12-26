# How creatures move

A creature's movement is its part `CEnemyMovement` (`enemy_movement.h`, vtable 0x6CD730), made from what all characters share ([movement.md](movement.md)). Its AI ([ai.md](ai.md)) says each step which way to
go, which way to look and how much of its speed to use; the movement goes there and starts the action that shows it. There are two kinds of creature by the setting `m_bInPathMode`: one that goes along the ground,
and one that moves freely through the air. **Ported is the free one.** One that goes along the ground stays where it is.

| Class | Vtable | What it adds |
|---|---|---|
| `CEnemyMovement` | 0x6CD730 | all of the below; it keeps the angles that its action gives it |
| `CSideEnemyMovement` | 0x6D2968 | it is seen from the side: it looks to the right or the left, whichever way it goes, and leans with its speed |
| `CGulluggMovement` | 0x6CF450 | it can be turned the very way that it is told to look (+0x3F4) |

Their settings are `CCharClassEnemyMovement` (`enemy_movement_settings.h`), 48 fields. Six are angles, in degrees in the files and in radians in memory.

## Its states

Idle, walking, flying and side. The settings name the first; without one it is flying for a creature whose action has the tag "Flying", else side or walking by its class (0x2BC998). Scripts and actor files
set another with `SetState` (0x2BC8A0). The gulluggs, drivels, halzyns, gawrons and gunzoos begin flying.

## A step in the air (0x2B7530, 0x2BACF0)

1. What its AI asked for since the last step holds now: the way, the look, and how much (+0x1F8, +0x204, +0x210).
2. Its action carries it, and **its speed does too**: the way, times how much, times the speed of the settings, which the tag "Tweak Motion Speed" and the AI multiply (0x5A9208, in 0x345384). Samus has
   nothing of this kind; it is for the creatures whose AI says so (its vtable's +0x84), as the gullugg's does.
3. **The action that shows it** (0x3A12D8): the one for staying when it hardly moves; else the one for up or down when the way is steep enough against the look, and the one for back or front by whether it goes
   where it looks. A name that the settings don't have is that of staying. When it changes, it blends for `m_fFlyingStateChangeBlendTime` seconds.
4. Gravity, unless the action has the tag "Flying" or "Ignore Gravity"; then the place where it would be if nothing were there.
5. **It turns round** (0x2BC504) when its action turned it from one side to the other in this step, by the setting `m_eTurn180`: about x, about y, or by the way it faces. Then it starts "turn180", if it has
   one, and keeps the angles it had. One that is seen from the side keeps its angles in the air, so this isn't for it.
6. **What stops it**, below; then where it may not go; then the place.
7. **Its angles** (0x34E1E8), for one seen from the side that turns as it moves: from a least to a full speed it turns and leans more and more to the side it goes to.

8. Where it was stopped it goes over to the action for staying (0x2B8050), once whatever ends a fall has started.

In the air without "Flying" it falls: the action "fall", or the one that the tag "Tweak Fall Action" names (0x2B7C24).

## What stops it (0x2B80C4)

[The mover](movement.md) moves it twice in a step:

1. **Against the player**, with its collider of the kind "CharacterPlayerCollision", unless nothing can hurt her or its action has the tag "Ignore Character Player Collision". What comes down on her
   steeply (more than 0.6 of its direction) isn't stopped (0x2B705C).
2. **Against the level**, with its usual collider and the speeds that the first left it. The settings say how often it may go on in another direction (`m_iCollisionRounds`) and whether the level's walls count at
   all. What stops it are the layers GENERIC and AI, so there are walls for creatures alone. A spawn point can have a shape too, which stops what it made and nobody else (0x38AC48).

After each round (0x2BC08C) it is on the ground if the mover says so and there is ground no farther below than `m_fGroundTolerance`. On the ground it loses its speed, but for what lifts it off. Touched at its side
it is stopped: what it shows (+0x21C) becomes 6.

**Where it may not go** (0x2BA748): into the box around the player. It ends as far before that as its class is long, or stays where it is if that would be behind it. Without `is_limited` (+0x21D) it goes there.
Its [navigation](ai.md) has the last word, and in the original that takes the place of the end before the player: so only one without a navigation keeps off her. No mode of a navigation says no.

## On a path along the ground (0x2BB460, 0x2BB8B0)

A creature whose AI's settings say that it walks along the ground (+0x99 is 1; 2 for walls) has [a path](ways.md) of its own, a row of lines. The AI makes it anew (0x2590FC) after the creature came to stand on the ground, and
after it began to walk. Then its movement finds where on it it is, and keeps this from +0x25C on:

- **The line nearest to it**, how much of that is left ahead and gone behind, and whether it looks the way that the path goes.
- **Its radius** (+0x268): the greater half side of its collider, less how high the collider's own place is. It keeps its place so far away from the ground.
- **The corner at each end of the line** (0x2B8C50): straight on; an *inner* one, where the next line rises toward it: it leaves the line earlier, by the radius times the tangent of half the turn; an *outer* one, where the
  ground falls away; or the path's end.

Past an outer corner (0x2B88A0, 0x2B99E8) it is on a **curve**: its place turns around the corner, from one line's normal to the next one's. One that stays upright (`bBipedMode`) has no curve, and is on the next line at once. If the
path is made anew on a curve it stays on one when there still is an outer corner.

## Who hears of a step

After each step those who asked for it hear how it went (0x6ABFB8, the list at +0x308): it stays, 1; forward, 2; back, up or down, 3; or something stopped it, 6, but not in an action with the tag "Ignore Stopped". Who asks again goes
last. The gullugg's [dive](attacks.md) ends by that. In the original the attack part of each creature hears of it too (0x3253D0), for two attacks of others.

## Not ported yet

- **That one seen from the side is on its other side after a turn** (0x34E040), for the names of its actions; and how an interpolation part goes to new angles.
- **More of where it may not go:** not past the ends of its AI's path (0x2B9730), which only those that walk have. Nothing else says no: that it is stopped there (+0x21C is 6) comes with that.
- That the ground knows of who stands on it (0x2B9584).
- With +0x3DC it goes on in another direction once at least; nothing found sets it.
- **Steps along the ground:** 0x2B9BAC, 0x2BBE28 and what they ask, 0x2B76DC and 0x2BBB34; and the creatures that walk on walls (0x2B71E4). While the action has the tag "Turn", a new path is looked at once more at the action's end (0x2BAC8C).
- What walking and being seen from the side show (0x3B0AE4, 0x371FBC), and which action the side state shows first (in 0x3721E0).
- A push for a time (+0x15C, in 0x345384).

## Tests

`enemy_contacts`: creatures of drawn boxes fly, fall and land among drawn boxes and circles, with a player about, step by step beside the original; and boxes that fall must lie on the floor at the end.

`ground_walk`: creatures on made-up polygons and on drawn paths: the path made, the nearest line, the corners, past them and turned round, call by call. NaNs are drawn for places, ways and lengths.

`enemy_movement`: the three classes with drawn settings, tags, places and orders; whole steps in the air and every call. All that ours keeps is compared after each, bit by bit. What is stood in for is named in the
test's head. NaNs are drawn for a creature's last step only, as the original's sine never ends with one.
