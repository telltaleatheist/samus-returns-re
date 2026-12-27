# From the elevator to the second one: Area 1

What `s010_area1` asks of Samus from the elevator that brings her to the one that takes her further down, in order, and which of the original's code does it. The page before this one is [first-hour.md](first-hour.md).

- **Played:** by buttons alone, in one go from a new game (`first_level_probe`, [testing.md](testing.md)). That went from the elevator to the Bomb, and with two bombs out of its room (rows 1 to 8, but for the side ways). It ended in the shaft to `LE_SaveStation`, where the made-up player didn't find the way up; nothing of the game was seen to be missing there.
- **Tried:** ours ran without a window with Samus put there and given what she would have.
- **Not tried:** said so.

Sizes are of the original's code, in KB; one of a class is that of its whole file. "Left" is what isn't ported of it.

## In short

**Nothing was found that stops the way for good.** What ours lacks makes it easier or poorer: three kinds of creatures stay where they are and do nothing, five fans don't blow, and the Spider Ball gives nothing. Whether the way out needs the Spider Ball wasn't checked: by the doors and blocks alone it doesn't, but how high she can jump wasn't counted.

## The way

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the elevator, `LE_Elevator_FromArea00_up`; a shaft down with gravitts and gulluggs | [smart-objects.md](smart-objects.md), [ai.md](ai.md) | played |
| 2 | `LE_SaveStation003` | [smart-objects.md](smart-objects.md) | stands there; not used |
| 3 | `HazardousPuddle_001`; the first **chute leeches**, 001 to 004; a hornoad | [triggers.md](triggers.md); "The chute leech" | the puddle hurts; the leeches appear and do nothing |
| 4 | the seal, `LE_ChozoUnlockAreaDNA`, and its pool, `LE_HazarousPool` | [seal.md](seal.md) | played past; it wants the DNA of four Metroids |
| 5 | `Door002`, for a charged shot; a shaft with moheeks and a gravitt | [doors.md](doors.md), [ai.md](ai.md) | played |
| 6 | beside the way: `Door009` and `Door010`, a hot room with lava, `LE_Item_001`, `HiddenPowerup002` and the three **tsumuri** | the Varia Suit; "The tsumuri" | the tsumuri stand still. The way leads over this room |
| 7 | `LE_SaveStation001`, a tunnel for the ball under water, blocks for the Power Beam | [blocks.md](blocks.md), [movement.md](movement.md) | played |
| 8 | **the Bomb**: `Door004` behind `LE_DoorShieldMissile`, the **drivels** 001 and 002, `LE_PowerUp_Bomb`, its cloud; out by blocks for bombs | [items.md](items.md), [shots.md](shots.md); "The drivel" | played: a missile and a shot open the door, the sphere breaks, she takes the item, the message comes, two bombs open the way. The drivels do nothing |
| 9 | up a shaft with gulluggs and weight blocks to `LE_SaveStation`; `TG_Event_01` with `LE_Event_01a` to `c`; the cloud `TG_SpecialEnergyCloud_001` | [blocks.md](blocks.md) | half played, see above; the event and the cloud: things there, not looked at |
| 10 | **Metroid**, `Alpha_003`, behind `Door015`. It asks for no item, so it can come before row 8 | [alpha.md](alpha.md) | tried: it fights |
| 11 | `LE_EnergyCharge001`; **Metroid**, `Alpha_002`, behind `Door014`, past blocks for bombs | as 10 | tried: it fights |
| 12 | **Metroid**, `Alpha_001`, which comes out by `TG_Alpha_001_Intro`; blocks for missiles, bombs and weight | as 10 | tried: the trigger brings it, it fights |
| 13 | `LE_AmmoRecharge` and `LE_EnergyCharge`; `LE_SaveStation004` | [smart-objects.md](smart-objects.md) | stand there; not used |
| 14 | **Metroid**, `Alpha_004`, behind `Door016`, by `TG_Alpha_004_Intro`; out by a block for bombs past `LE_Item_008`, an energy tank | as 10 | tried: the trigger brings it, it fights |
| 15 | `Door006`, a block for bombs, the teleporter's room, `LE_Teleporter_01_01`, with a cutscene in three parts | `CTeleporterUsableComponent` | the cutscene is passed over; the teleporter does nothing. The way goes on through the room |
| 16 | **the Ice Beam**, `LE_PowerUp_IceBeam`, behind `Door003` with `LE_DoorShieldMissile001`; its cloud | [items.md](items.md), [shots.md](shots.md), [freezing.md](freezing.md) | its gun and the ice work; this item wasn't taken in the try, and has the same parts as the Bomb's |
| 17 | **the Spider Ball**, `LE_PowerUp_SpiderBall`, past `Door005` and a block for bombs, or from above through `Door017`, which opens from one side | "The Spider Ball" | the item, as 16; the ability isn't ported |
| 18 | **the seal** again, with the DNA of all four; the pool drains | [seal.md](seal.md) | tried: it takes all of it, the pool drains, a checkpoint is kept |
| 19 | the drained pool's way: blocks for weight, missiles or bombs, the Power Beam; `LE_Fan_001`. A shorter one has blocks for the Screw Attack | [blocks.md](blocks.md); "The fans" | not tried on foot. While the pool is full it kills her down here |
| 20 | **the elevator down**, `LE_Elevator_FromArea02_down` | [smart-objects.md](smart-objects.md) | tried: she rides, and stands in `s028_area2c` |

The Metroids of rows 10 to 14 may come in another order. The rest of the 16 doors: `Door012`, `Door013`, `Door016` and `Door017` open from one side.

**For later, with what she finds in other areas:** `Door007` (Spazer Beam), `Door008` (Wave Beam), `Door011` (a `doorcreature`, for the Plasma Beam), `LE_Grapple_001` (Grapple Beam). [doors.md](doors.md).

**Tanks:** nine for missiles, two for Aeion, one for energy, two for Super Missiles; `item_missiletank`, `item_senergytank`, `item_energytank`, `item_supermissiletank`. All ported, [items.md](items.md). Four husks: which were found isn't kept (below).

## The creatures

| what | record | KB | ours |
|---|---|---|---|
| hornoad, gullugg, moheek, `moheekwall`, gravitt | | | ported, [ai.md](ai.md). The spit belongs to stronger hornoads; none here has it in its tree |
| the normal Alpha, `alpha` | 0x7819C4 | | ported but for what [alpha.md](alpha.md) lists. The giant mine is only an Evolved one's |

### The chute leech

By its tree it waits until Samus is in a box around it, or until it is hit, and then jumps to the side on which she is. Fifteen spawn points; the level's script tells seven of them how wide and high that box is.

| | record | KB |
|---|---|---|
| `CChuteLeechAIComponent`, its settings | 0x7838DC, 0x783850 | 0.7, 0.9 |
| `CDummyMovement`, its settings | 0x799C48, 0x78E840 | 2.3, 0.6 |
| nodes of its tree: `CTargetDistanceBoxCondition`, `CDoNothingAction` | 0x7809F8, 0x77D09C | 1.8, 0.9 |

7.2 KB, nothing ported.

### The drivel

| | record | KB |
|---|---|---|
| `CDrivelAIComponent`, its settings | 0x783D3C, 0x783CB0 | 0.8, 1.5 |
| nodes of its tree: `CFollowInPathAction`, `CGotoFarthestPathSideFromPlayer`, `CIsTargetUnderPathCondition`, `CRotateToPlayer`, `CSpeedModifierAction` | 0x77D358, 0x77D688, 0x7808E0, 0x77DE98, 0x77DA50 | 5.2, 3.3, 2.4, 1.3, 0.8 |
| `CSideEnemyMovement`, 1.2 ported | 0x791754 | 0.9 left |
| `CDrivelAcidBombAttack`, its settings | 0x783C24, 0x783B98 | 1.7, 0.9 |
| what the bomb (`drivelacidbomb`) flies by: `CHornoadSpit`, its settings | 0x7937C4, 0x793744 | 3.3, 0.5 |

22.6 KB: 16.2 for the creature, 6.4 for its bomb. The classes `CDrivelStrong...` aren't used here.

### The tsumuri

| | record | KB |
|---|---|---|
| `CTsumuriAIComponent`, its settings | 0x78BA58, 0x78B8AC | 1.8, 2.3 |
| `CTsumuriAttackComponent`, its settings | 0x78BAE4, 0x78B938 | 2.7, 0.7 |
| `CTsumuriRamAttack`; of `CRamAttack` | 0x78B7A0, 0x77C2FC | 0.9; 0.7 left |
| nodes of its tree: `CCanDoAcidDroolCondition`, `CSetRotationAction`, `CIsAcidDroolInsidePathCondition` | 0x77F5C8, 0x77DF24, 0x77F76C | 1.1, 1.1, 0.8 |
| the trail that it leaves: `CTsumuriAcidDroolAttack`, its settings | 0x78B714, 0x78B688 | 3.8, 0.8 |
| their parents, `CTrailAttack` and its settings | 0x77C5B8, 0x77BF28 | 3.8, 1.2 |
| `CTsumuriAcidDroolCollision` of `CTrailCollision` | 0x794344, 0x7942B8 | 0.9, 3.7 |

26.3 KB: 12.1 without the trail, 14.2 for it.

## The Spider Ball

What [movement.md](movement.md) lists in its row "the Spider Ball": 22 functions, 13.0 KB, the largest 0x338B0C, 0x3380EC and 0x33E830. Beside these, what is left of two that the ball shares: 0x3395C4 (4.6 KB left) and 0x33B1D0 (1.2). 18.8 KB in all. Climbing into a gap as a ball (0x2C7B54, 1.7) is apart from it.

## Things

| what | record | KB left | ours |
|---|---|---|---|
| `fan`, five of them: `CBombFanComponent`, its settings. While on, it pushes her away along its own direction, the more the nearer she is (0x30E434), and shows a wind (0x30DE30) | 0x78E23C, 0x78E2E8 | 4.0, 0.5 | stands there, doesn't blow |
| `teleporter`: `CTeleporterUsableComponent` | 0x792CC8 | 5.5 | does nothing |
| `damageplants`, five: `CSceneModelAnimationComponent`, its settings | 0x791DFC, 0x791D70 | 0.9, 2.3 | don't move |
| `grapplepulloff1x2`: `CGrapplePointComponent`, its settings; `CGrappleBeamComponent`, its settings; `CGrappleBeamGun` | 0x78F710, 0x78F594; 0x78F620, 0x78F514; 0x78F9B8 | 5.8, 1.4; 9.4, 0.5; 3.5 | stands there; the beam comes in a later area. Her own state for it isn't counted here |
| what a save keeps of broken blocks (0x14C6A8), of husks (0x14A93C) and of the one in use (0x179E9C) | | 1.1, 1.0, 0.2 | after Continue every block is whole again and each husk new |
| the floor of a Metroid's arena for the camera, `AddBossCameraFloorLandmark`, for `Alpha_002` and `Alpha_003`, in `CBossCameraCtrl` | 0x78E368 | 1.3 | left out, named in the log |
| `CInterpolationComponent`, on most creatures and shots | 0x79B344 | 4.3 | does nothing |

Sounds and music aren't there anywhere: [audio.md](audio.md).

## What the level's scripts call

44 scripts call 51 functions of the tables `Game` and `GUI`. Nine aren't ported:

| functions | hang on |
|---|---|
| `Game.OnTeleportApproached` 0x237778; `AddEntityToUpdateInCutscene` 0x2408B0, `RemoveEntityToUpdateInCutscene` 0x2446DC | the teleporter and its cutscene |
| `Game.GetGravitySuitOn` 0x22FBD4 (0.1 KB) | the lava, as she goes in and out. Without an answer she counts as having no Gravity Suit, which is right here |
| `Game.LockAeionReserveTank` 0x237714 | the Scan Pulse's script, which comes with every level |
| `Game.PlayLoadingMusic` 0x22FDDC, `PlayLoadingStream` 0x232CD0, `SetSFXMuted` 0x2283CC; `SetLoadScreenType` 0x23318C | sounds, and the picture while a level loads |

Of the functions of parts, only the arena's floor (above) does nothing.

### Those that read what they are given by themselves

24 functions of parts take their values from the call by themselves. Until lately they got none when a script called them. The scripts of these two levels really call five; the other nineteen are called by neither. This counts the calls that stand in the scripts, not how often they run.

| function | the first level | Area 1 |
|---|---|---|
| `AI:AddBlackboardParam` | the crawlers' ways, how a buried gravitt appears | the moheeks' ways, clockwise or not; five kinds of gravitts; the box of seven chute leeches |
| `ANIMATION:SetAction` | Samus waits at her ship | the Alpha's early show, `LaunchSpecialEvent01` |
| `SMARTOBJECT:OnStartUse` | the ship, the elevator, the teleporter, the save station | the same but for the ship |
| `FX:SetEffectActive` | a cloud of special energy, on and off | the same |
| `FX:SetEffectEnabled` | a save station's flicker, the player's effects in a zone | the same |

`SPAWNPOINT:Activate`, which two Metroids of Area 1 need, is another function than the `Activate` of that list.

## What is missing, in the order in which she meets it

Each is one story. None was found that stops the way, so the order is hers alone; the fourth is the one that may, as its need wasn't checked.

| | what | KB | after |
|---|---|---|---|
| 1 | the chute leech | 7.2 | |
| 2 | the drivel: its AI, its movement and the five nodes | 16.2 | |
| 3 | the drivel's bomb, with `CHornoadSpit`, which stronger hornoads need too | 6.4 | 2 |
| 4 | the Spider Ball; may be two: holding on and going along, then what is seen and heard | 18.8 | |
| 5 | the fans | 4.5 | |
| 6 | a save keeps broken blocks and husks | 2.3 | |
| 7 | the teleporter, with `OnTeleportApproached` | 5.7 | another place to go to |
| 8 | the tsumuri without its trail: in the hot room, on the side | 12.1 | |
| 9 | the tsumuri's trail | 14.2 | 8 |
| 10 | small things: the arena's floor, `GetGravitySuitOn`, the damage plants | 4.6 | |

92.0 KB in all. The Grapple Beam belongs to the area that gives it.
