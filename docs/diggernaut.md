# The Diggernaut

The mining machine that Samus fights in Area 7, and that has the Power Bomb behind it. It is the level's `SG_ManicMinerBot` in `s070_area7` ([area7.md](area7.md)); the machine that hunts her in Area 4 is another actor. `src/game/world/diggernaut_ai.h`, over what bosses share ([alpha.md](alpha.md)). Tests: `diggernaut_ai` compares it with the original by drawn requests; `diggernaut_in_play` is the game itself, from its door to the last stage, at three different moments, and with either arm first.

So far it comes, its head can be worn down, it goes down stunned, loses the drills of its two arms and reaches its last stage. **It doesn't attack yet, and can't be killed.**

## How it comes

As Samus comes through `DoorManicMinerBot`, which takes a charged shot, the level's script plays the scene of the fight once ([cutscenes.md](cutscenes.md)). The door shuts in it. The script doesn't lock it, nor does it name it to the machine as the Metroids' doors are; the fight's camera is on as the scene ends. The Power Bomb behind the machine is hidden from then on (0x3DE640).

It stays where it is, in the background. The fight's camera has more room around it than around a Metroid: 500 to the sides and below and 700 above, and while it is stunned 2,000 to the sides, so that both arms can be seen (0x5CAAC0).

## The head

**Its head has a life of its own for each of three stages** (0x3D92B8, 0x5CAA18), and the machine's own life is never touched by a hit (0x3DD86C). Once that is used up the machine is stunned, and the head has less than at first (0x5CAA68), until the next stage begins with a whole one.

**What counts** is a missile, a Super Missile, the Plasma Beam and any beam under the Beam Burst, each by a factor from the balance file. Other beams, the Screw Attack and all that hits its drills do nothing. A bomb counts only where the hit names no collider.

**Shots touch the head only while one of its turning lasers is at work.** That isn't in the code but in its actions, which turn the head's collider on: of all of them only the two laser attacks do. At any other time a shot flies through it. (Tried: her own missiles and her Plasma Beam wear the head while the action of the first laser runs, which the test starts, and her missiles go through it before that. The Power Beam does nothing.)

## Stunned

It falls (0x3D9CF8) by one of several actions: one for each stage, in the second one for each arm that is left, and others when it was drawing her in. In the first two stages it lies with the drills of its arms on the floor for the time of its fall and two rounds of the action after it (0x5C1314), some 25 seconds in the first. Nothing hurts its head meanwhile. If she is too slow it gets up again (0x3D9618), with the same arms and in the same stage.

- **A bomb in a drill** takes that arm's (0x3DD86C). It goes dark, the next stage begins at once, and the head is whole. The bomb's middle has to be in the box of the drill as it goes off, and only while the action says that bombs count (`Manic Miner Bot Allow Bomb Damage`), which begins five or six seconds after it began to fall. Either arm can be first.
- **It waits for a bomb** (0x3DB354): with one in a drill that is still whole it goes over into "stunrelax" and holds it open, so that it doesn't close before the bomb goes off.
- **While nothing can hurt her** her bombs in the drills vanish (0x3DB354).
- **Bombs that lie where the arms come down** go off as they do (0x3DC45C).
- **The drills on the floor hurt her** and are solid. For 0.3 seconds after that they aren't, so that she isn't caught between them (0x3DA0D4, 0x3DCF68).

**In the last stage** it has no arm to lose. Here it is stunned for the time that its settings give for one and a half turns of its head, and gets up again. In the original the ring around its head begins to turn then; see below.

## What is missing

- **Its attacks**, and which comes next (0x3DEBC0, 0x3DBFD4). It counts them already, and draws after how many the one comes in which it can be hurt (0x3D94F4).
- **The ring of the last stage** with its three places for bombs, and the camera for it (in 0x3D9854, 0x3DB64C, 0x3DCF68 and 0x3DD86C; 0x3DAAA8, 0x3DC30C, 0x3DC9E0, 0x3D8F60).
- **Its death** (0x3DCC0C) and the scene of it. What follows that scene is there: the level's script then calls `OnDeadCutsceneEnd` (0x3DAD48), which starts the wreck in the wall (`LE_ManicMinerWall`) on its action "demolish", makes one arm of it solid, tells the wall which machine it was, lets Samus be hurt again and marks the machine as dead. It is only compared with the original (`diggernaut_ai`), not tried in the game.
- **What brings the wall down** (`src/game/world/diggernaut_wall.h`, 0x4438F0). It knows its machine, but takes no steps yet.
- **What it does as a Power Bomb goes off** (0x3DA914).
- **The flash of its head** as it is hurt is switched on, but can't be seen: it is one of the effects by `FXCreateCustomMaterial`, which aren't ported ([effects.md](effects.md)). So is what glows for a moment as it loses an arm (0x26694C).
- **That a bomb which it sets off may hurt her** (in 0x2A4AEC).
- Tried only in the test beside the original, not in the game: the fall while it draws her in; that a drill waits for a bomb, that bombs vanish, and that they go off under the arms.
