# How creatures move

A creature's movement is its part `CEnemyMovement` (`enemy_movement.h`, vtable 0x6CD730), made from what all characters share ([movement.md](movement.md)). Its AI ([ai.md](ai.md)) says each step which way to
go, which way to look and how much of its speed to use; the movement goes there and starts the action that shows it. There are two kinds of creature by the setting `m_bInPathMode`: one that goes along the ground,
and one that moves freely through the air.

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
   one (its AI's settings give the name, vtable +0x38; only the Gamma, the Zeta, the Omega and Ridley have others), and keeps the angles it had. One that is seen from the side keeps its angles in the air, so this isn't for it.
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
path is made anew on a curve it stays on one when there still is an outer corner. Off a curve, and in an action with the tag "Turn", it finds its line once more as that action ends (0x2BAC8C).

**A block that breaks or comes back** opens or closes a part of the creatures' [ways](ways.md). If the creature's path goes by that part, or if it is a Gamma, whose settings have it hear of all (+0xD8), its path is old (0x2BB3F8), and its AI makes it anew in its next step.
At once its movement looks for the ground again (0x2B9820), no farther than 10 away: one that goes along the ground (`its->along_ground`) against the normal of its line, another one the way that its last ground was. Without any it is in the air, and falls.

## A step along the ground (0x2B7530, 0x2B9BAC, 0x2BBB34)

On the ground, with a path:

1. **The action that shows it** (0x3B0AE4), only for one in the walking state: staying, forward or back, by whether it goes to the side that it looks to. As it begins to walk or stops, an action for that comes first, if it has one
   ("walkinit", "backinit", "walkend", "backend"), until it is over. The tag "To Run" names another one for forward. Without an action it doesn't move at all.
2. **It goes along the ground** (0x2B76DC) by as much of what its action and its speed carry it as points along its line. Past a corner it goes on with the rest, and past the next. Forward or back is by the way its body faces, not by its AI's
   look. At the path's end it stops: what it shows is 6, but not in an action with the tag "Turn".
3. **How it stands** (0x5A9138): it leans with the ground, and only its lean changes. One on two legs stays upright, and turns as its action turns it.
4. **It turns round** as one in the air does, and its way on the path with it (0x2B9300), but not when it is only upside down now, as on a ceiling.

Neither walls nor the player stop it there.

Before it has a path (0x2BBE28) it falls as in the air, looking to the right or the left. As it comes down on the ground, its AI makes the path. It may not go past the ends of a path that it has (0x2B9730) by more than the class of its AI
says (+0x58), if that class forbids it (+0x54 off) and its action doesn't have the tag "Ignore Cant Fall".

In a closed room that is narrower than the creature itself 0x2B76DC goes round without an end. Ours ends after 1024 corners.

## Seen from the side (0x371FBC)

The gravitt and a few others walk in the state "side". The names of their actions begin with the side that they are on, by the settings `m_sSideLeftPrefix` and `m_sSideRightPrefix`: "leftwalk", "rightattack". Which one it is stands in the animation part's +0x128.
If such a creature is to go the other way than it went before, it starts "turn180" and is on its other side at once, for the names (0x34E040). Else it shows "walk", or "relax" when it stays or is in the air. Which way it looks along its path (0x5B30E8) goes by that side
as well: along the line that it is on, or by its angles without a path.

## On walls (0x2B71E4)

One that goes along walls looks for one as it comes into play, in this order: below, above, to the right, to the left, each no more than 50 away. It takes the first and stands on it, turned so that the wall is below it. From then on it goes by its path as all others do.
As it thaws it finds its place on its path again (0x3374F0).

## Who hears of a step

After each step those who asked for it hear how it went (0x6ABFB8, the list at +0x308): it stays, 1; forward, 2; back, up or down, 3; or something stopped it, 6, but not in an action with the tag "Ignore Stopped". Who asks again goes
last. The gullugg's [dive](attacks.md) ends by that. The attack part of each creature hears of it too (0x3253D0): the moto's charge ends when it is stopped.

## Pushed and turned from outside

A blow of Samus's ([melee.md](melee.md)) pushes a creature for a time (+0x15C, +0x168, +0x174, in 0x345384): over the way that its action moves it, of which a share is left. It also turns one that follows the ground to her
(vtable +0x124, 0x2BC69C): its path runs her way from then on, the next step goes by the side she is on, and its navigation has it stand.

## The dummy

`CDummyMovement` (`dummy_movement.h`, vtable 0x6CD630) is for what only its action moves, such as the chute leech: nothing stops it, and it has no weight. A step (0x2B6A50) takes it on by the speed that it had in the step before (+0x90), which nothing of its own changes, and by its action.
Or it hangs on another entity, so far from it (0x2B6E00), and goes where that one goes; two classes that aren't ported ask for that. With the setting `m_bCanFall` off it doesn't go below where it began: it stops there if it comes from above, else it stays where it is.

## Not ported yet

- That the ground tells who stands on it that it has changed (0x2B9584, 0x5E3BAC), upon which that one looks for its ground at once (0x2B9820). It does so in each step that it moves too (0x2BC08C), so when a block under it breaks it falls one step sooner at most.
- With +0x3DC it goes on in another direction once at least. Samus's electric blow sets it as it pushes ([melee.md](melee.md)), and it is over with the step.

## Tests

`enemy_contacts`: creatures of drawn boxes fly, fall and land among drawn boxes and circles, with a player about, step by step beside the original; and boxes that fall must lie on the floor at the end. Those that go along walls begin beside some: which one they take. Now and then a part of the ways changes, and they look for their ground again.
`side_steps`: creatures that are seen from the side are asked to go right, left and to stay, on drawn paths: which action they show, on which side they are then, and which way they look.

`ground_walk`: creatures on made-up polygons and on drawn paths: the path made, the nearest line, the corners, past them and turned round, call by call. NaNs are drawn for places, ways and lengths.

`ground_steps`: creatures of drawn boxes on drawn paths, step by step: forward and back around corners, turned round, kept on their path, and falling on to it. A part of the ways changes beside them, and their action ends after they were given a path. NaNs are drawn for the last step, but not on a curve, where the original's sine never ends with one.

`dummy_movement`: the dummy with drawn places, speeds and settings, on another and by itself, all that it keeps bit by bit after each call. How its action carries it is drawn; `chute_leech_in_play` has it as it is.

`enemy_movement`: the three classes with drawn settings, tags, places and orders; whole steps in the air and every call. All that ours keeps is compared after each, bit by bit. What is stood in for is named in the
test's head. NaNs are drawn for a creature's last step only, as the original's sine never ends with one.
