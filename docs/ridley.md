# Ridley

The last boss, on the surface in `s110_surfaceb` ([area10.md](area10.md), "Ridley and the surface"). He is a boss with a behavior tree ([ai.md](ai.md)), over what bosses share ([alpha.md](alpha.md)).

**In the game** he comes with his scene `ridley1`, the Baby in his hand, flies after Samus in his room and can be hurt. He never attacks; only his touch hurts her. As his life falls he comes to his next stage, but without its scene and without landing. If he dies, his last scene is missing and the way to the end stays shut. The log says both once.

**Ported and compared with the original:** "How he moves" in the air, "What hurts him" without the Baby's draining, his colors, his flash, his cries, and what his body does to Samus. **Only read** in the original's code and files: his attacks, landing and taking off, the draining, the grab, and what his stages do beyond the colors.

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
- **In the grab** a second set of numbers counts.

He flashes white (0x348220, 0x347FB8) and cries now and then, after three to four and a half seconds at the earliest.

**His touch** (0x3AE0DC, 0x3AE150) throws her back and hurts her, but not while an attack has hold of her or is about to.

**When he is hurt** in the third stage and few enough of his life is left, the Baby may drain him (0x34A65C): an action begins, on foot or in the air, and its event 94 launches one of the four takes of `ridleydrained`, for the first or the second time and for the side that Samus is on. "Ridley Ignore Drained" puts it off.

## His attacks

Each belongs to the air or the ground, by a number in its settings, and to some of the stages.

| | where | stages |
|---|---|---|
| tail pricks | air | 1 |
| tail pricks, advanced: one with a shock wave | air | 2, 3 |
| circular tail | air | 1, 2, 3 |
| tail sweep | air | 2, 3 |
| three balls of fire | air | 1, 2, 3 |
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
3. In the second stage, near its end (`m_fStage2ForceTailSweepLife` of life more than the third needs), a tail sweep, if she is to his left and the last attack wasn't one. It is forced once (+0xB24).

**Two are forced from his step** once he has turned round three times since his last attack (+0x810) and she is within 300 to a side of him: a take-off when he is on foot, a stomp when he flies and she is 200 or more below him.

**One follows another** by an action's events: event 11 has a condition list (0x5A2448: how near she is and to which side, how high, whether she can be hurt, a chance, the stage), event 83 begins balls of fire, of the air or the ground, event 8 a stomp in the sweep of fire if he has come to the room's end.

## What the level's script asks

- As he is made: `AI.bPlaceholder` off and `AI:AddBossCamera("CAM_Ridley")`. As the fight's room begins: `AI:SetBossCamera(true)`, the group of his spawn point on, the Baby linked to his hand.
- **The Baby in his hand** hangs on his model by `LinkTo` ([entities.md](entities.md), "The model"). Its size is set to 1 while he is there, and given back as he goes (0x34A990, 0x348348). The angles that the script gives for it are lost: the call is registered for three words that are true or false (0x3A86E8), and reads them as numbers (0x3AAD6C). So the Baby isn't turned in his hand, in the original as in ours.
- `ridley1` is launched by the trigger before the ship; its `OnStartRidleyIntro` and `OnEndRidleyIntro` hide and show the ship and the clouds, and switch the light of the storm.
- After the stages: `LaunchRidleyStage2Cutscene`, `LaunchRidleyStage3Cutscene`; at his death `OnRidleyDead` and `OnRidleyDeathCamera`.
- A checkpoint of its own (`SetBossCheckPointNames`), and a starting point beside him, `ST_SG_Ridley`, that skips the scene.

## What the other pieces need of him

The rows are those of [area10.md](area10.md), "What is missing".

- **16, on foot, landing, take-off, swipes, stomp:** `CRidleyAttack` with its listener for action events; the turns between air and ground (0x349ABC, 0x5B2A30); the order of attacks with its rules; the combo events 11 and 83; 0x348544, which puts him on the ground for his second stage.
- **16b, the tail:** what 16 makes, and the tail's sweep that is forced (rule 3).
- **17, the fire:** what 16 makes, his mouth's place, and the Zeta's ball of fire for the two movements.
- **18, the grab and the draining:** rule 2; events 6, 94 and 181; `CRidleyAttackComponent`'s first half, which holds Samus instead of hurting her; the Baby.
- **19, from stage to stage:** the scenes, 0x349C74's action, events 2 and 23, his camera, his death.

## Tests

- `ridley_ai` compares with the original's code, over some 20,000 drawn requests: what a hit does, his cries, colors and flash, his touch, how far from her he is to be, the box for the camera, and the flying chase.
- `hung_model` does so for a model that hangs on another, over some 6,000 requests.
- `ridley_in_play`, `_2`, `_3`: the game itself, with random numbers of its own each: his scene, what it hides and shows, his flight, high up, each weapon, his touch, her beam by the buttons, his colors down to the next stage; then Samus dies, and scene and flight come again.
