# How creatures move

A creature's movement is its part `CEnemyMovement` (`enemy_movement.h`, vtable 0x6CD730), made from what all characters share ([movement.md](movement.md)). Its AI ([ai.md](ai.md)) says each step which way to
go, which way to look and how much of its speed to use; the movement goes there and starts the action that shows it. There are two kinds of creature by the setting `m_bInPathMode`: one that goes along the ground,
and one that moves freely through the air. **Ported is the free one**, but for what stops it. One that goes along the ground stays where it is.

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
4. Gravity, unless the action has the tag "Flying" or "Ignore Gravity"; then the place.
5. **Its angles** (0x34E1E8), for one seen from the side that turns as it moves: from a least to a full speed it turns and leans more and more to the side it goes to.

In the air without "Flying" it falls: the action "fall", or the one that the tag "Tweak Fall Action" names (0x2B7C24).

## Not ported yet

- **What stops it:** the mover with its own answers to what it touches (0x2B80C4, 0x2BC08C, 0x2B705C), so a creature goes through walls, and one that falls goes through the floor.
- **Where it may not go** (0x2BA748) and that it is shown as stopped there (0x2B8050).
- **That it turns round** (0x2BC504, 0x34E040), and how an interpolation part goes to new angles.
- **Along the ground:** 0x2B9BAC, 0x2BBE28, and the creatures that walk on walls (0x2B71E4).
- What walking and being seen from the side show (0x3B0AE4, 0x371FBC), and what the states do to the AI's path as they begin and end (0x371F74, 0x3B0F10, 0x3721E0).
- Who hears how a step ended (+0x304), and a push for a time (+0x15C, in 0x345384).

## Tests

`enemy_movement`: the three classes with drawn settings, tags, places and orders; whole steps in the air and every call. All that ours keeps is compared after each, bit by bit. What is stood in for is named in the
test's head. NaNs are drawn for a creature's last step only, as the original's sine never ends with one.
