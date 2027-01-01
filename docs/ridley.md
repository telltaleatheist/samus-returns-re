# Ridley

The last boss, on the surface in `s110_surfaceb` ([area10.md](area10.md), "Ridley and the surface"). He is a boss with a behavior tree ([ai.md](ai.md)), over what bosses share ([alpha.md](alpha.md)).

**In the game** he comes with his scene `ridley1`, the Baby in his hand, flies after Samus in his room and can be hurt. He stomps on her, and from his second stage on he comes down, swipes at her on foot, once or twice, and flies up again; in the third his big swipe comes too. He shoots balls of fire out of the air and on the ground, and in the third stage sweeps the ground with fire and grabs her; twice in it the Baby drains him, and Samus can strike back. He strikes with his tail in four ways. From stage to stage he cries out and comes down, the camera shows what flies out of him, and `ridley2` or `ridley3` plays. His last blow leads through his death and `ridley4` to the credits, the scene after them and the title. **Not tried:** the whole fight with the buttons alone.

**Ported and compared with the original:** "How he moves" in the air, "What hurts him", the Baby's draining, his colors, his flash, his cries, what his body does to Samus, his turns between air and ground, his stages and their camera, what his attacks share and which comes next, landing, take-off, stomp, swipes, fire, the tail and the grab.

## His classes

Sizes are what the inventory has for each source file, in bytes, the class's registration with it.

| | what | where | size |
|---|---|---|---|
| `CCharClassRidleyAIComponent` | his settings: 33 numbers, 13 attacks, three stages | constructor 0x401860, fields 0x3FFF2C, attacks 0x3FF740, stages 0x3FF890 | 11,644 |
| `CRidleyAIComponent` | his AI | constructor 0x34AF84, step 0x34A15C, action events 0x3486AC, order of attacks 0x349618 | 14,396 |
| `CRidleyChaseTargetAction` | the chase on foot | 0x2914F4, 0x5A5A7C: the usual one, with no code of its own | 772 |
| `CRidleyFlyingChaseTargetAction` | the chase in the air | 0x299734, 0x299D38 | 2,464 |
| `CRidleyAttackComponent` | what his body does to Samus | 0x3AE0DC, 0x3AE150 | 1,440 |
| `CRidleyAttack` | what his attacks share | 0x2B208C, 0x5A8850, 0x5A89B8 | 2,160 |
| the twelve kinds of attack | "His attacks" | files 562 to 573 | 24,448 |
| their settings, and that of `CRidleyAttack` | | files 548 to 560 | 10,028 |
| `CRidleyFireBallMovement`, `CRidleyFireSweepBallMovement` | his fire, over the Zeta's ([zeta.md](zeta.md)) | files 802, 804; settings 801, 803 | 4,652 |
| `CRidleyPresetChangeCameraCtrl` | the camera from stage to stage | file 737 | 4,320 |

## The stages

Three, by the share of his life that is left: `m_fStage2LifePct` and `m_fStage3LifePct`. Within the third two more shares, of the life that he began it with, say when the Baby may drain him.

**In the first he only flies.** In the second and third he goes by turns: so many seconds in the air, then on foot, each drawn between two numbers of that stage (0x5B2A30). When the time is up he means to change, and the next attack that is chosen is his landing or his take-off.

**A new stage** (0x349C74): his color changes, an action begins, on foot or in the air, and Samus can't be hurt or do anything. As the action's tag "Ridley Stage Cutscene Raw" comes, or if it is there already, 0x348544 puts him on the ground (from the second stage on) and calls the script's `OnRidleyPresetChange` with the number of the stage. That launches `ridley2` or `ridley3`.

**What brings the tag's part about without the tag** is his camera, `RIDLEYPRESETCHANGE` (`src/game/camera/ridley_camera.h`), which event 2 at frame 16 of the action begins. It tells him so (+0xB25) once 1.85 seconds are over (0x421C44) or at its end (0x421DCC), and his next step takes that for 0x348544.

1. **For 0.85 seconds it shows the drops that fly out of him,** all of them, as near as they let it (0x421240, 0x5BF6C8), and time goes at a fifth. The corners of what it shows go at most 50 a step. The drops themselves are slow only from 0.17 to 0.425 seconds; before and after that they go as fast as ever (the drops' +0x3310).
2. **For one second it goes back** to where the camera behind it wants to be.
3. **The first Aeion that she takes meanwhile fills all of hers,** and the menu's bar grows five times as fast (0x49DFA0). His scene waits for that, unless hers was full: his drops of Aeion fly to her by themselves. For a Samus without any Aeion ability the drops fade instead and the scene never comes, which can't happen in a game (seen in a test).

In play Samus can do nothing for 71 steps, and time goes slowly for 26 (seen). A change from the second to the third stage leaves his time on foot as it was.

**After `ridley3`** the script gives her 200 energy, 0.3 seconds after the scene, also if it is skipped, and the Baby is free beside her.

**He gets redder** with the life that he loses in a stage (0x349DE4), on two materials, in steps of a set size. Green and blue go up from what he has unhurt toward 1, by 0.8 of the share that he has lost, half of that on the second material; in the picture his purple turns to red (seen). Not while his action has "Ignore Color Change". Each stage begins with his own colors again: they come back within 0.75 seconds, by event 44 of its action.

## How he moves

**The fight's room** is the shape of the area of his spawn point, taken as he comes out (0x34A990): 6,700 wide and 5,000 high, with the ship in it. He keeps its four numbers, +0xA90 to +0xA9C, and the Baby's path behind the ship asks for them ([baby.md](baby.md)).

**In the air** he keeps beside Samus, between the least and the most distance of his settings; there is a second pair for a Samus who is high up (0x5C3CD4). He flies `m_fMinFlyngDistToFloor` above the floor while she is no higher than `m_fTargetOnGroundDist` above it, and otherwise at her height.

- He turns to her, and doesn't fly backward, unless his action has the tag "Ridley Allow Flying Chase Back".
- In the air his animation doesn't move him, only his own speed (0x5B2944).
- His tail and body lean the way that he goes, but not in an attack or a turn.
- He goes faster the farther he is from where he wants to be, up to a limit; the limit is another one when she is high up.
- "Ridley Lock To Ground" keeps him at the low height wherever she is.

**On foot** he follows the path along the ground as others do.

**Forced up:** when he is on foot and she has been above `m_fTargetOnGroundDist` for `m_fTimeOverTargetOnGroundDistToForceFlying` seconds, he means to take off. As soon as she is down again he means to land, and then stays on foot for `m_fMinTimeWalkingAfterForcedFlying` at least (0x34A15C).

## What hurts him

0x34A8D8 and 0x3493E4. Tried in play as well.

- **Beams, Super Missiles and boosted shots** count on his head and his chest, and on his head during the sweep of fire. Elsewhere they do no harm. The harm is times a tunable number of the weapon: 1 for the Ice Beam, 0.6 for a Super Missile, 0.12 for the Plasma Beam.
- **Ordinary missiles, the Grapple Beam and the Beam Burst** do no harm anywhere.
- **Bombs, Power Bombs and the Screw Attack** can't hurt him.
- **While Samus holds him** ("The Baby drains him") a second set of numbers counts.

He flashes white (0x348220, 0x347FB8). He was to cry now and then too, after three to four and a half seconds at the earliest, but his settings leave the names of both sounds empty. So the original asks for a sound without a name (0x34A65C), and none is heard. Ours does the same.

**His touch** (0x3AE0DC, 0x3AE150) throws her back and hurts her, but not while an attack has hold of her or is about to.

**When he is hurt** in the third stage and few enough of his life is left, the Baby drains him, below.

## His attacks

Each belongs to the air or the ground, by a number in its settings, and to some of the stages.

| | where | stages |
|---|---|---|
| tail pricks | air | 1 |
| tail pricks, advanced: one with a shock wave | air | 2, 3 |
| circular tail | air | 1, 2, 3 |
| tail sweep | air | 2, 3 |
| five balls of fire | air | 1, 2, 3 |
| stomp | air | 1, 2, 3 |
| landing | air | 2, 3 |
| grab | air | 3 |
| sweep of fire | air | 3 |
| take-off | ground | 2, 3 |
| ball of fire | ground | 2, 3 |
| swipe, up to two | ground | 2, 3 |
| big swipe | ground | 3 |

**Which comes next** (0x349618), before the usual drawing among those that may:

1. In the second and third stage, a landing or a take-off if it may come.
2. In the second stage the grab, if it may come and he hasn't made one (+0xAD0); in the third the sweep of fire, the same way (+0xAD1). The grab's settings turn it off in the second stage, so there this rule finds nothing.
3. In the second stage, near its end (`m_fStage2ForceTailSweepLife` of life more than the third needs), a tail sweep, if she is to his left and the last attack wasn't one. It is meant to be forced once (+0xB24), and never is: the original takes the third stage's share (0.543) of the life that he has now, not of the most that he can have, so only some 2,200 or less would do, and the third stage begins at some 10,000 of his 18,400.

**When he waits too long** for the one that he chose, one second for the tail pricks and the stomp and two for all others, he chooses anew ([attacks.md](attacks.md#when-it-waits-too-long-for-its-attack-0x256930-0x259b00)). So a swipe that she is too far off for becomes a ball of fire (seen).

**Two are forced from his step** once he has turned round three times since his last attack (+0x810) and she is within 300 to a side of him: a take-off when he is on foot, a stomp when he flies and she is 200 or more below him.

**The stomp** has a rule of its own (0x5B2BE0). In the second and third stage it doesn't come when she is more than 600 from both ends of his room: there it only comes forced, after his three turns. Nor does it come while she runs, until she has stood for a tenth of a second, or in a Space Jump.

**The swipes** don't come for a ball on a steep floor high above the ground (200, 250 for the big one), nor for a Space Jump more than 100 above him (0x5B2DEC, 0x5BCA74).

**Landing and stomp** come down on the place where she is, if she isn't behind him (0x5B9198, 0x5B2D24), and only where he could come down (0x5B2888). As he lands he turns to her once (event 148).

**The second swipe** is `attackswipe2`, or `attackswipe2fast` if she can be hurt at that moment, by event 11 at frame 47 of the first, when she is within 1,000. Otherwise the first one ends.

**One follows another** by an action's events: event 11 has a condition list (0x5A2448: how near she is and to which side, how high, whether she can be hurt, a chance, the stage), event 83 begins balls of fire, of the air or the ground, event 8 a stomp in the sweep of fire if he has come to the room's end.

## His fire

`src/game/world/ridley_fire.h`. The balls are over the Zeta's ([zeta.md](zeta.md)): each is an entity of its own, made at the joint of his head, and flies straight on.

**The balls of the air** are five at once, 22.5 degrees apart, at 1,250 a second. **On the ground** it is one big one, that he only chooses when she is 700 or more away and, as a ball, less than 250 below him.

- **Three times event 148** makes the shot (0x3AE730): at the first he turns his head to her and keeps the place where she is, at the second he shoots at that place (0x3AE378), at the third his head is free again. So whoever leaves the place meanwhile isn't hit.
- He never shoots behind him or straight down, and the big ball never goes down. On the ground it goes level when she is less than 100 above him, so she can jump over it.
- **In the air he goes farther off** when both are near the end of the room that he looks to and she is nearer to it (0x5BC594).
- **After a swipe** (event 83) one ball comes at the end of the first and after the big one. The event says how likely that is, how far she and the end of the room must be, and he must look at her. Near the end of the room it doesn't come (seen).

**What a ball does:** it bursts at her or a wall, with a sound of the Arachnus's, and she is turned to face him. **Her shots do nothing to it:** its life opens to no weapon, as its script names none, so they fly on through it. The big one and the sweep's have no life at all.

**The sweep** is three passes by his settings, of 91 steps each (seen).

- He spits straight down at event 148, at 2,500 a second (0x3AEEBC). Where the ball meets the ground **a wave runs to both sides**, 1,000 wide in 0.3 seconds, which hurts her as well (0x41AC3C). The ball itself flies on through her.
- **How far from her he keeps** (0x5BC87C) is 380, more when she comes toward him (780) or is in a spin jump (580) or near the end of the room; it changes by 500 a second. So she gets away by running under him and jumping over the wave.
- He gives it up between two passes, and doesn't begin it, when she hangs as a ball on a wall, or is high up in a Space Jump.
- At the end of his room he stomps instead (event 8, 0x3486AC).
- The camera sees 600 higher than him meanwhile (0x5C3D84).

There is no sweep, and none goes on, while the Baby is about to drain him (0x5B2990).

## His grab

`src/game/world/ridley_grab.h`. Only in the third stage, and only when she is 600 or more away. He comes down to the height that he flies at (0x3207EC), draws back, and flies at her with his claws open.

- **When he doesn't choose it** (0x5AF008): when he couldn't come down, for a Space Jump, or for a ball that lies on a floor.
- **His claws take hold of her and don't hurt her** (0x3AE150, 0x3200F8): one of three colliders of his action does it, as long as it is one that hurts. It happens in his next step. The ball is made Samus for it.
- **He carries her to the end of his room,** and from 800 before it he beats her against the wall (0x320374): three times, by event 6 of the action, 100 each with her suits (seen). That nothing can hurt her at a moment doesn't keep these off. The Lightning Armor has a price for them, twice the usual; not tried. Then he throws her down, and she stands there free.
  **There is no way out of it:** nothing in his code or in the hold's asks for her buttons, and no weapon ends it.
- **If he misses her** he turns once he is so far past her, or at the end of the room: there he brakes, or goes into the wall when she is behind him or a ball on a floor (0x32016C).
- A ball on the ground gets away under his claws. One in the air doesn't (both seen).

While he holds her, the level's low scenery is hidden (0x347ED8), as the camera comes near. After it he stands where he is (0x34AE68).

## The Baby drains him

Twice in the third stage, once he has less than a share of the life that the stage began with: 0.54 and 0.08 of it in his file (0x5B2990). It is looked at as he is hurt (0x34A65C). "Ridley Ignore Drained" puts it off: he is landing, stomping, or held.

1. **He staggers,** in the air or on foot, and from then on nothing hurts Samus. Event 94 has him walk, and calls the script for one of the four takes of `ridleydrained`: the first or the second time, she to his left or to his right.
2. **The scene,** some 127 steps. It takes no life from him.
3. **The Baby gives Samus 200 energy,** in 25 steps after the scene (seen).
4. **He rushes at her,** which costs 200, half of it with her suits. In frames 6 to 29 of the rush she can strike him back with a melee counter.
5. **If she does,** a shot of hers in the next 17 frames takes hold of him: she climbs him and fires into his mouth (`grabsamusridley`, 203 frames). There a second set of numbers says what her weapons do (0x3493E4), so ordinary missiles hurt him as well. By event 95 his movement goes over to flying (0x2B93FC), and he flies on after it.

**In play** his head cost her 50 more, in the second step after her counter, as the counter protects her for only 0.03 seconds. Whether it does so in the original wasn't compared in the emulator.

**The model of the Baby in that scene** isn't in the scene's own pack, but in that of `ridley1` and `ridley2`, and so are three of its sounds. The original has all the cutscenes of a sub-area loaded ([cutscenes.md](cutscenes.md)).

## His tail

`src/game/world/ridley_tail.h`, files 549 and 557 to 559 for the settings, 562 and 570 to 572 for the attacks. All four are for the air. Where the tail itself hurts, and how much, the actions say (the tag "Modify Damage"); any other part of him does the harm of his touch meanwhile.

- **The pricks** (0x5BD3A4) don't come for a Space Jump, for a ball on a steep floor 150 above the ground, nor where he couldn't come down. The tail goes into the ground at step 47 (seen). Running alone doesn't help, as he follows; a jump begun up to 20 steps before it does.
- **The advanced ones** (0x431540) end with a wave, by event 148, at the tip of the tail. It grows 400 long in a quarter of a second and then runs on at 1,600 a second to the end of the room, so she has to jump over it. It goes only ahead of him. He comes to 400 for them, but 550 to 750 for one who comes toward him; the original asks the speed of her ball for that even while she is on foot (0x5C88D0), and whether that one is an old one then wasn't checked. A new stage takes the wave away (0x348544).
- **The circular tail** (0x5C1510) is for a Samus who is high up: he couldn't have come down for 2 seconds, she isn't more than 300 above him, and not low since. Or for a ball that hangs on a wall. At event 148 he gives it up if she is less than 200 above the ground by then (0x3E08A0). Before the tail comes round, an area of the action, 1,400 wide and ahead of him, hurts her as his touch does (seen: 50, with her suits).
- **The sweep** (0x3AF4E8): he goes back a little, and at step 80 he rushes over the ground at some 7,700 a second (seen). He ends it 1,200 past her, by turning, or 1,000 before the end of the room, and there he turns to her if she is behind him (0x3AF3B4). The tail does more harm than his body. Running didn't help, nor did one jump; she got away in a Space Jump that began with him, over him and out of reach of the tail (tried).
- **The settings' names promise more than is read:** nothing found reads the wave's radius (+0x1F0) or how much room a sweep needs ahead (+0x1E4).

## His death

`src/game/world/ridley_end.cpp`, tried in play from the last blow to the title.

1. **He falls:** `deathgroundinit`, 21 steps, with a camera of its own.
2. **He lies there:** event 23 (0x34878C) puts him at `LM_RidleyDeadLeft` or `LM_RidleyDeadRight`, by the side that he looks to, hides Samus and the Baby, shows the scenery group `sg_circus`, and calls the script's `OnRidleyDeathCamera`, which takes the HUD away. That action, `deathground`, takes some 270 steps.
3. **The script's `OnRidleyDead`** keeps whether the file had been finished before ([saves.md](saves.md)), takes him and his group out of the level, and sets the room `collision_camera_021` up as "AfterRidley". That launches `ridley4`, seven takes in some 1,500 steps.
4. **Its end** asks for the credits ([area10.md](area10.md), "The ending").

By another event 2 near the end of `deathground` his camera begins once more and slows time. The scene ends that: whatever is launched sets the game's speed back to 1 at once (0x162A84).

A blow that would kill him from above the shares for the draining has the Baby drain him first.

## Played with the buttons alone

Tried on 2026-12-31 with a made-up gamepad, from the last save station to the title. `tests/world/ridley.buttons` says what is pressed on the way, and `tests/world/ridley_player.h` plays the flight up to the ship and the fight: it looks at where he and his fire are and at what he does, and presses buttons, nothing else. Set by the test is only what she has as she stands at the station: what area 10's walk ends with, 399 energy ([area10.md](area10.md)). She saves, goes to the title and on with the file, so the gun in her hand and the counts are the game's.

**She won each of 112 fights with other luck:** 72 from the station, 20 after the way up from the Queen's room with 332 energy to begin with, and 20 after a death in his first stage: "Continue" has her before his room with full energy, the scene plays again, he begins unhurt. Other luck is a different number of steps waited before the way up to him. The tests keep one beginning of each.

- **It takes some six minutes** with the scenes, from the moment she can act to the last shot, four and a half at the least and seven at the most. His first stage was over in about 20 seconds.
- **What hurt him** was the Plasma Beam alone, at his head from where she stood, one shot after another. Missiles, Super Missiles and the Ice Beam weren't needed.
- **The Lightning Armor is on** as long as there is Aeion for it. A new stage fills her Aeion, so she came to the third stage with full energy in each of the 72. Without it 3 of 40 fights were lost.
- **What was left to her at the end** was 223 energy at the least, and mostly 349. He hit her two or three times in a fight; the two that nearly always come are his head's after the draining, below. The 200 that the Baby gives each time and the 200 after `ridley3` help her. Of what he drops she took none on purpose.
- **Over him in a Space Jump** only a spin jumps again. From standing she jumps upright, and the next press only begins the spin; the 0.4 seconds until she can jump again count from there. So she presses again at once while she still rises. Else she comes down before him and his big swipe has her.
- **He never stands still for long:** outside his scenes about a second at most, in the air as on foot. In three runs looked at step by step he made all his attacks but the circular tail, which is for one who stays high up. That he did nothing for 1,000 steps in `ridley_fire_in_play` comes of the test, which allowed him only the swipe.
- **Both rushes after the draining** were struck back and led to her holding him. His head cost her 50 each time, as above.

**How she got away:** the pricks by a jump at step 36; the stomp and the landing by running, under him where the room ends; the five balls by standing between two of them; the big ball by a jump; the swipes by running, or in a Space Jump over him, begun as he begins; the big swipe always so; the sweep of the tail the same way; the sweep of fire under him and over the wave; the grab as a ball.

**The credits can't be skipped** the first time: A did nothing until the two messages after them, and closed those.

## What the level's script asks

- As he is made: `AI.bPlaceholder` off and `AI:AddBossCamera("CAM_Ridley")`. As the fight's room begins: `AI:SetBossCamera(true)`, the group of his spawn point on, the Baby linked to his hand.
- **The Baby in his hand** hangs on his model by `LinkTo` ([entities.md](entities.md), "The model"). Its size is set to 1 while he is there, and given back as he goes (0x34A990, 0x348348). The angles that the script gives for it are lost: the call is registered for three words that are true or false (0x3A86E8), and reads them as numbers (0x3AAD6C). So the Baby isn't turned in his hand, in the original as in ours.
- `ridley1` is launched by the trigger before the ship; its `OnStartRidleyIntro` and `OnEndRidleyIntro` hide and show the ship and the clouds, and switch the light of the storm.
- **Samus and Ridley get simpler bodies** as she comes into the fight's room: `SetLowModelsVisibility` hides her `C01_Body_Ch` and his `C01_Body_Ch` and `C01_Wings_Ch`, and shows `C01_Combat_Ch` of both. The script turns it back as she dies and as the scene of his death begins. It doesn't ask which suit she wears, as against the Diggernaut ([diggernaut.md](diggernaut.md)). The Gravity Suit's model and Fusion Mode's three have that part; the Power Suit's and the Varia Suit's don't, so in those only her arm cannon is seen from there on. Seen in ours in each of the three suits; that the original does the same follows from its script and its models, and wasn't looked at in the emulator. Who plays the game has the Gravity Suit by then.
- After the stages: `LaunchRidleyStage2Cutscene`, `LaunchRidleyStage3Cutscene`; at his death `OnRidleyDead` and `OnRidleyDeathCamera`.
- A checkpoint of its own (`SetBossCheckPointNames`), and a starting point beside him, `ST_SG_Ridley`, that skips the scene.

## What the other pieces need of him

The rows are those of [area10.md](area10.md), "What is missing".

- **16, 16b, 17 and 18** are done, `src/game/world/ridley_attacks.h`, `ridley_tail.h`, `ridley_fire.h` and `ridley_grab.h`.
- **19, from stage to stage,** is done, `src/game/camera/ridley_camera.h` and `src/game/world/ridley_end.cpp`.

## Beside the original

In the emulator, 2026-12-30, by the same numbers read from both, the attacks chosen by hand.

- **The same:** the scene `ridley1` (the camera's place, direction and field, Samus and the Baby, the cuts), his flight, his distance to Samus and his speed, the stomp, take-off, landing and walk to a unit or two, the flash,
  the colors by the life he has lost, the Baby in his hand, how far each thing throws Samus, and the 1.85 seconds at a new stage.
- **The first swipe carries him farther in ours,** 662 units and not 525. Its action has him move times as much on single frames ("Tweak Displacement"), and the original's steps alternate between 0.0324 and 0.0334 seconds, ours are all 1/30.
  With such steps ours came to 548, and with those of the original's heavier frames about as far as now. So it is the step's length and no fault ([timing.md](timing.md), "Would 0.033 s be nearer?").
- **A new stage and its scene,** for the second and the third: slow time from 0.53 seconds on, the camera to the drops and back, how long the scenes take, where Samus stands and which way the fight's camera then sees, and the energy that she gets after `ridley3`. The first third of both scenes looks the same in pictures.
- **Behind the sky, in `grabsamusridley`:** where the camera sees past the end of the storm's sky, one flat dark green shows, as in the original. It is the color of the fog, which the screen is cleared to ([graphics.md](graphics.md), "The world's pass"): the look `RidleyCinematics` has 19, 34, 7, and the glow makes it 29, 59, 9 in the original and 29, 60, 11 in ours. It can be seen in `ridley3` and `ridley4` too.
- **Not compared:** his tail, his death and `ridley4` ([emulator.md](emulator.md) says why), and what chance chooses.

## Tests

- `ridley_ai` compares with the original's code, over some 20,000 drawn requests: what a hit does, his cries, colors and flash, his touch, how far from her he is to be, the box for the camera, and the flying chase.
- `ridley_grab` does so for the grab from step to step, the draining, and the events that belong to them, over 12,000 places with one to three requests each.
- `ridley_strikes` does so for his attacks, over 40,000 places with one request each: the settings, whether each attack may come, what it does as it begins and ends, which goes first, his turns, his stages, and what follows an action.
- `ridley_fire` does so for his fire, over some 53,000 requests: where and how fast the balls go, his head, the sweep's distance and passes, and what each ball does at a wall or at somebody.
- `ridley_tail` does so for his tail, over some 24,000 requests: the settings, whether each may come and from how far, when the circle is given up, how the sweep goes on and ends, the wave, and the sweep that is due.
- `ridley_camera` does so for the camera of a new stage, over 8,100 steps: with up to 40 drops that fly and are taken, her Aeion, and one or two cameras behind it.
- `hung_model` does so for a model that hangs on another, over some 6,000 requests.
- `ridley_in_play`, `_2`, `_3`: the game itself, with random numbers of its own each: his scene, what it hides and shows, his flight, high up, each weapon, his touch, her beam by the buttons, his colors down to the next stage; then Samus dies, and scene and flight come again. His attacks are held off there.
- `ridley_strikes_in_play`, `_2`, `_3`: his attacks in the game itself. The stomp, the landing and both swipes each hit Samus as she stands and miss her as she runs, by the buttons; the take-off never hurt her. Both changes of stage, his time in the air and on foot, a Samus high above him, and the stomp after three turns. Her place and which attack may come are set by the test.
- `ridley_fire_in_play`, `_2`, `_3`: his fire in the game itself. The balls of the air, the big one, the one after each swipe and the sweep each hit Samus as she stands, and miss her as she runs, jumps, or runs under him; her shots do nothing to the small balls; and at the end of his room he stomps.
- `ridley_tail_in_play`, `_2`, `_3`: his tail in the game itself. The pricks, the advanced ones with their wave, the circle and the sweep each hit Samus as she stays, and miss her as she jumps, falls down in time, or gets over him in a Space Jump. For the circle the test holds her high up.
- `ridley_beaten_in_play`, `_2`, `_3`: from his coming to the title. Each stage with its camera, its scene and what she has after it, his death, `ridley4`, the credits, `postcredits`. In the second Samus dies in the second stage, in the third in the third; "Continue" has her before his room, and the scenes that were seen are skipped with START. The test sets his life before each hit, keeps his attacks and the draining off, and lets the credits be skipped.
- `ridley_grab_in_play`, `_2`, `_3`: the grab in the game itself, to either side, over a ball on the ground and of one in the air; and all four takes of the draining, each with its Baby and the 200 energy. In one of them Samus stands and is hit, in two she strikes him back by the buttons and hurts him as she holds him, and in the last she gets away.
- `ridley_by_buttons`: from the last save station to the title by a gamepad's buttons alone, and `ridley_after_death`: the same with a death in his first stage and "Continue" ("Played with the buttons alone"). `build/first_level_probe tests/world/ridley.buttons 8` waits eight steps in place of one before she sets out, and chance has it otherwise from there on.
