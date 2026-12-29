# The Grapple Beam

What of it is in the program: the points that it can take hold of, that her aim finds them, that its gun comes into her hand by itself, the beam, which flies, holds on, and comes back, that she is drawn to a point and hangs there or swings from it, that she pulls a block off the wall with it, that she pulls one along, and that a creature hears of it as she pulls at it.

## What it takes hold of

An actor with the part "GRAPPLEPOINT" (`CGrapplePointComponent`, 0x78F710; `src/game/world/grapple_point.cpp`). Its settings (`CCharClassGrapplePointComponent`, 0x78F594) name one of five kinds:

| kind | what it is for | where a line from her takes hold (0x3982C0) |
|---|---|---|
| Swing | she swings from it | from below: the normal there points down by more than 0.5 |
| Hang | she is drawn to it and hangs at it | nearly level: at least 0.96 of the line's direction is to the side |
| Movable | a block that she pulls along | as level, and only at the collider of the side that she stands on, "CollisionHitLeft" or "CollisionHitRight" |
| PullOff | a block that she pulls off | more level still, 0.98, and only at its collider "Hit" |
| AI | a part of a creature | only at its collider "GrapplePoint" |

- **It must be near enough:** from her muzzle ("DC_FXMuzzle") no farther than the tunable "m_fMaxLength" of `CTunableGrappleBeamComponent` (0x398430).
- **The light at a point is there from the start,** with or without the beam: the effect "glow" of its actor file, unless `m_bAutoEnableGlow` says no.
- **The model of one to hang from stays upright,** however its actor is turned in the level (0x3A6AC8). How it is turned says where she can take hold.

While the beam holds one, the point knows it (+0x30, 0x3A5ECC, 0x3A615C), and its script is told ("OnGrappleBeamAttached", "OnGrappleBeamDetached"), which makes the sound. **What the save keeps:** 1 for a block that was pulled off, under "entity_(its name)_used" in the level's own section (0x3A58DC, 0x3A61D0). As play begins, or the player is reset, such a one is gone (0x3A5D7C). For a block that she moves it is -1, 0 or 1: to which side of its place in the level it is, and it is put 100 to that side then.

## The aim finds one

In each step of the aim's line (0x29F608, [movement.md](movement.md), "The laser"), once she has the beam and the line ends at a point that the beam takes hold of and reaches:

- The gun "grapplebeam" is chosen by itself, and as the line leaves the point it is chosen no more.
- **The line takes that gun's colors,** which are in the tunables `CTunableAim`: one pair while it ends at such a point, one for when that gun is in her hand and it doesn't. "lockon" is lit at her muzzle, but the sound of a creature that was found isn't played.
- When she locks on to someone, or no longer aims freely, that is over (+0x251 of the aim).

This is all that the original shows of it, and ours adds nothing.

## The beam

An actor of its own, "grapplebeam", which her gun makes as Samus begins to play (0x2D5F84). Its movement (`CGrappleBeamComponent`, 0x78F620; `src/game/world/grapple_beam.cpp`) has four states, and the actor is only on, and in the scenario, while the beam is out.

| state | what happens | what ends it |
|---|---|---|
| 1, it rests | nothing is seen | the fire button (0x2D6764) |
| 2, it flies out (0x398758) | its length grows by 3500 a second (the tunable "m_fAdvanceSpeed"), up to "m_fMaxLength" | it takes hold of a point: 3. It meets anything else or is as long as it can be: 4, a step later. The button is let go: 4. Her action has the tag "Cant Fire": 1 |
| 3, it holds (0x398514) | its end stays at the point, however she moves | the button is let go, a wall comes between her and the point (only looked for beyond 150), or she falls while she pulls a block off: 4. But not while her action has "Ignore Grapple Abort", or something of the level is where she stands |
| 4, it comes back (0x399938) | its length shrinks by "m_fRetractSpeed" a second | it is gone: 1 |

- **It starts at her muzzle and goes the way that she aims,** looked up anew in every step. So a beam that flies turns with her.
- **It is looked for on the whole line at once** (0x3988D0), and what it isn't long enough for yet counts later. First comes what is between her and her muzzle (0x399BB8), as for shots.
- **A point to swing from is met with help** (0x5BB468): around it is a second, larger collider of the kind "swingpointhelper". A line that passes through that from below, while she moves toward the point or pushes the stick to it, isn't stopped by a wall behind it, nor by its own end. And a point behind what is met first is taken instead of that, if it is no farther than twice as far and 40 more (0x398A18, 0x398C8C; a guess: only the 40 were meant).
- **What it does to others:** creatures get its damage once for each flight, and blocks are hit as by a shot. Where it ends a flash is seen ("grappleimpact"), but not at a point that it takes hold of.
- **It ends at once, or lets go,** as she turns while it flies, spins, dies, strikes a blow, leaves the level or plays a cutscene; and it comes back as she uses something (0x34C9F8, 0x2C8638).
- **While it is out** the line of her aim stays away, she aims ahead if the stick names no way (0x5A7724), and the gun isn't changed. One that she swings by stays in her hand until she lands (+0x15BC of the gun).

**How it looks** (0x39A8C8): one piece of lightning behind the other, each 20 long, from the joint "DC_FXMuzzle" to its end. In each step every piece is turned about the beam and made 0.8 to 1.2 times as large by chance. They are places in the pool of large items, all of the one model. An effect glows at her cannon ("inigrapplebeam", of Samus's file), one at the end ("end", of its own).

**How it sounds:** her script plays the shot ("OnGrappleBeamFire"), the point's the hold.

**A quirk that is kept:** the help for a swing works only while her muzzle is above the level's zero (0x5BB4B8 on compares the place itself with 0, not a distance).

## She hangs

`src/game/world/samus_grapple.cpp`. Once the beam holds a point, her way to move is the second of the four ([movement.md](movement.md), "Samus hangs from an edge"; 0x36E160). What she does then is again one of four, by the kind of the point (0x3F8520): nothing (1), swing (2), hang (3), pull (4). With one to hang from (0x435DB0):

- **Where she hangs** (0x4361AC): in front of the point, by half the width of its collider "HangPoint" and 50 more. How its actor is turned says where the front is.
- **From near** she is there at once: within the tunable "init_hang_distance" of `CTunableSamusGrappleMovementState`. She plays "grapplehanginitshort".
- **From farther away she is drawn** (0x4362BC, 0x3F72A8), and plays "grappleinit". Her speed toward the point is what would bring her there in one step, but no more than a most and, near the end, what the last of the way allows in its time. She gets faster by so much a second at the most, and what of her speed is across the way is slowed or taken from her. All these numbers are in the tunable. 10 before the end she plays "grapplehanginit" and is there.
- **As she is drawn** nothing stops her that is level or upright (0x435A48), nothing can hit her (0x2CA9B4), and no gun changes (+0xDB of the gun part).
- **She turns bit by bit** (0x3F6EC4, 0x3F6DBC): along the way as she is drawn, and to the point as she hangs. For as long as the action takes, or 0.2 seconds at the end. What the action itself turns her by is taken off before.
- **There** (0x435AC4) she has no speed and is put to that place in each step.
- **No place that harms finds her** as she is drawn, nor before she plays "grapplehang" (0x5AA458, [triggers.md](triggers.md)).
- **It ends** (0x34B690) as the button is let go or a wall comes between: she falls, or stands. The jump button lets go too (0x399214). It is no jump, as her action there has the tag "Ignore Jump".

While her action has the tag "Grapple" her gravity is the usual one times "gravity_multiplier" (0x5A9F44).

## She swings

`src/game/world/samus_swing.cpp`, for a point of the kind Swing (0x43EED0). First she is on her way, and then below the point.

- **On her way** (0x43E4C4, 0x43E250) she is drawn as to a point to hang from, with numbers of their own in the same tunable, and plays "grappleinit", or "grappleupinit" if the point is steeply above her. Unlike there, whatever is in her way stops her.
- **She swings at one of two lengths,** `swing_short_distance` or `swing_long_distance`. The short one is chosen if she begins less than 100 beside the point and nearer to it than the long one. Up and down on the stick, held for `swing_input_desired_distance_time` and not pushed to the side, ask for the short and the long one, and to ask again the stick has to be level in between (0x43CC58). Only at the long one can she swing.
- **There, she hangs or swings** (0x43CE10). At the long one she goes on in a swing, if she comes there from more than 50 beside it, or faster than that the way she looks. It dies down by itself: below the point and slower than 350 she only hangs (0x43D9BC).
- **There has to be room below** (0x43E8C0): with anything of the level on a circle around the point, 50 wider than the long way, where that circle faces down by more than 0.6, the stick doesn't swing her, nor does she come there in a swing. She only turns round ("grappleturn"). What is beside or above her doesn't count.
- **The stick to the side gives one push** (0x43DF0C, 0x43EA54), for `swing_progressive_max_time` at the most and weaker from step to step. It makes her no faster than what brings her up to the angle of `swing_max_angle_cos`. Pushed toward the point, or as she hangs, it counts. Pushed away from the point it brakes her if she looks the other way, and else does nothing at all until the stick has been let go. While it lasts the friction across the beam is 0.
- **Down brakes** as well, for as long as it is held.
- **She plays** what goes with it: forward and back as the point is before or behind her, "grapplebrake", and what her action's tag "Grapple" names for the push ("SwingAccelImpulseAnim") and for the end ("SwingEndAnim").
- **She leans along the beam** (the end of 0x3F72A8), and turns to the side of the push, by no more than `swing_yaw_speed` a second (0x43EC88), unless the action turns her itself.
- **It ends in a jump** (0x43D0E8), whether by the fire button let go, the jump button, a wall between or a wall that she hits (0x43CC0C, only an upright one). To the side of the stick, or the one she looks to, she is at least `swing_exit_impulse_min_speed_x` and at most `swing_exit_impulse_max_speed_x` fast, and at least `swing_exit_impulse_min_velocity_y` up, and spins. For half a second her rise has a factor of its own (+0x268 of her movement). If she only hangs, is on her way, or may not spin, she falls instead ("grapple2fall" or "fall").

Nothing asks for the wait before a push (+0x148 of the swing), and `swing_impulse_preparation_time` isn't read there.

## She pulls

With a point of the kinds Movable, PullOff or AI she pulls. If her feet are on the ground then, she pulls (0x436FE8); if not, it is over in the next step, as her action isn't one of the grapple.

- **She takes her stand:** the aim is off, and she turns to the point. She holds her arm level, up at an angle, or straight up, by where the point is from her: the borders are 63 and 18 degrees from straight up. Once she stands they give way a little, so that she doesn't waver: 67.5 and 49.5 for the first, 18 and 13.5 for the second (0x436D00).
- **The stick decides** (0x4366C8 and 0x437334): pushed away from the point, by however little, she drags. With the stick at rest or toward it she only stands. Her script's name for the drag may come from the point ("m_sGrappleDragWide").
- **How far she is** the action itself says: its tag "Grapple" has a number, "PullStage". 1, she begins, and dust is seen under a block that can be moved; 2, the stick no longer counts, and none of the three blocks tried in play came to that; 3, it is off. So the time it takes is that of the action, about two thirds of a second in Area 1, and who lets go of the stick begins anew.
- **It is off** (0x3A5964): its script is told ("OnGrapplePullFinished", with whether it was finished), which makes the sound; the block is turned off, "grapplebreak" is seen where it was, and the save keeps it. The beam is made no longer than 350 and is gone at once.
- **A block that can be moved goes one tile toward her** (0x3A66B0) at that moment, 100 to her side, and never up or down.
  - **There must be room** (0x5BBF58): the box of the side that she pulls at, made smaller by a hundredth, is moved over that way from 5 behind its place, and nothing solid but the block itself may be met. Else it stays, with no other sign than that.
  - **How often** isn't counted, only the room is asked for. But the save knows no more than the side, so a block that was moved by two tiles would come back one tile from its first place.
  - **It is seen** by the dust "grappleblockgrab", which goes along with the block at the foot of that side (the lowest of all its colliders, looked for as play begins, 0x5B5468), and is turned round if it goes to the left.
  - **It is seen to glide there** in 0.8 seconds ([smoothing.md](smoothing.md)). What Samus touches is there at once.
- **It ends before that** (0x34B740) as the button is let go, or her action is another: then she plays "relaxshot", or falls, no faster to the side than twice what she runs in the air. So it does as she dies (0x2CC310) or leaves the level.
- An action's event 42 names one to play as she stands so, unless L is held (0x436B24).

A point with the tag "Ignore Grapple Pull" in its action isn't dragged. A creature with a point of its own, of the kind for that, is told as she begins, as her action comes to another stage, and as it ends (0x3A57E8, 0x3A5B8C, 0x3A5964); what comes of it is the creature's own: [zeta.md](zeta.md), "When the Grapple Beam holds it".

**Only two creatures react to that,** the Zeta and the queen, which isn't ported:

- **Who has such a point:** of all the actor files of the cartridge only `zeta`, `zetaevolved` and `queen` have one of the kind "AI". The Zetas are in the levels `s050_area5`, `s065_area6b`, `s067_area6c` (the evolved one) and `s070_area7`, the queen in `s100_area10`.
- **Who is told:** only the AI of a boss (`CBossAIComponent`, asked for in 0x3A57E8). Of the eleven classes of that family nine keep its empty functions (0x2E8D18, 0x2E86D0, 0x2E8E30, and 0x5ABB00, which says that nothing holds it). `CZetaAIComponent` has its own, for both Zetas, and `CQueenAIComponent` (0x31D210, 0x31B2E8, 0x31D648, 0x5AED3C; 1.0 KB, to be ported with her).
- For all other creatures the beam is a shot like any other: they get its damage.

## A gun that comes by itself

`CGunComponent::choose` (0x2A8A58), for the aim (1) and for a lock (2, only the queen's fight asks for it; not ported).

- **It comes at once** if she isn't charging (less than 0.01 seconds) and the gun in her hand fired more than 0.2 seconds ago (0x5CC14C). Else it waits (+0xBC), and is looked at again in each step (0x34CE40).
- The gun of before is kept (+0xB8). **It comes back** (0x2A8DC8) from the Grapple Beam's own step (0x2D68B4), once nobody is locked on, the aim is at no point, the beam is back, and no shot of that gun waits to leave. As she lands (0x2D6974) the same is looked at.
- **As the other player takes over** (0x2AA8C8, Samus's own 0x34CA88) it comes back in any case, and none waits any more: so she stands up from the ball with it, also if she became the ball in the air after a swing. Her charge and the Screw Attack end then too.
- A gun that she chooses by a button, and a reset of the player, forget both.
- **Her script hears of each change** ("OnBeamWeaponChanged", "OnMissileWeaponChanged"), and makes the sound of it. It is told when a beam came by itself, or while a level is read: then there is no sound.

With the button `grapple_beam` ([config.md](config.md)) she takes the beam in her hand herself, and it stays.

## Tests

- `aim_laser` compares the line with points of every kind drawn before her: what is chosen, by whom, the colors and the effect.
- `guns` compares how guns are chosen, wait, and go back, among all that it did before, and what her script is told.
- `grapple_beam` compares the beam and its gun over drawn places with walls, blocks, creatures and points of all kinds, step by step, and the places of its pieces.
- `samus_pulls` compares how she pulls at drawn points of three kinds, step by step, with drawn sticks, stages and tags: what she plays, how she looks, stands and moves, the beam, the point and its dust, and how it ends.
- `samus_hangs_at_points` compares how she is drawn to drawn points and hangs there, step by step: her speed, turn and place, the numbers of the tunable, what she plays, the gun's lock, and how it ends; and which touches stop her, the jump button, and where she can be hit. Not in it: that a wall is in between as it begins.
- `samus_swings` compares how she swings at drawn points, step by step, with drawn places, speeds, sticks, walls, actions and numbers of the tunable: all that the swing keeps, what she plays, her speed, turn and place, and how it ends; and that the ground doesn't count once she is near the point.
- `grapple_moves` compares how drawn blocks move, turned to both sides, with drawn walls: whether there is room, where they go, the dust, what the save keeps, and where they are after a reset.
- `grapple_moves_in_play` moves a block in the first level of Area 3 by one tile, tries it again where there is no room, and finds it there after another level.
- `grapple_swing_in_play` swings from two points in the third level of Area 3: there in a swing that dies down, by the stick to both sides, nearer and farther, off with the jump button, on to the next point in the air, over the pool with the fire button let go, and into the ball before she lands, after which her beam of before is back.
- `grapple_hang_in_play` does it at both points of the first three areas, in Areas 2 and 2b: she is drawn, hangs, and is off by the jump button and with the fire button let go.
- `grapple_in_play` aims at the block in Area 1: without the beam, with it, with R held, off the block, and with L let go. The beam flies to the block, holds and comes back, is heard and seen; it goes as she turns, and comes back by itself from the ceiling. She pulls: let go early the block stays, else it comes off and is heard, and the save has it. She pulls off the other one, on the way to the next area, and back in Area 1 the first is still gone.
