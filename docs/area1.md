# From the elevator to the second one: Area 1

What `s010_area1` asks of Samus from the elevator that brings her to the one that takes her further down, in order, and which of the original's code does it. The page before this one is [first-hour.md](first-hour.md), the one after it [area2.md](area2.md).

- **Played:** by buttons alone, in one go from a new game (`first_level_probe`, [testing.md](testing.md)). That went from the elevator to the Bomb, and with two bombs out of its room (rows 1 to 8, but for the side ways). It ended in the shaft to `LE_SaveStation`, where the made-up player didn't find the way up; nothing of the game was seen to be missing there.
- **Tried:** ours ran without a window with Samus put there and given what she would have.
- **Not tried:** said so.

Sizes are of the original's code, in KB; one of a class is that of its whole file. "Left" is what isn't ported of it.

## In short

**Nothing was found that stops the way for good.** What ours lacks makes it poorer, mostly in sounds. **The way out doesn't seem to need the Spider Ball:** from the seal it goes down through the drained pool, and by the map the highest climb on it is some 350, out of the pit below weight blocks. It wasn't gone on foot. **The shaft up to `LE_SaveStation`** (row 9) can be climbed with it. Without it Samus came to 7380 by jumps off its walls in a long search by a program, some 240 below the ledge's top, so it isn't known whether she can do without.

## The way

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the elevator, `LE_Elevator_FromArea00_up`; a shaft down with gravitts and gulluggs | [smart-objects.md](smart-objects.md), [ai.md](ai.md) | played |
| 2 | `LE_SaveStation003` | [smart-objects.md](smart-objects.md) | stands there; not used |
| 3 | `HazardousPuddle_001`; the first **chute leeches**, 001 to 004; a hornoad | [triggers.md](triggers.md); "The chute leech" | the puddle hurts; the leech was tried farther on: it waits, jumps and floats down |
| 4 | the seal, `LE_ChozoUnlockAreaDNA`, and its pool, `LE_HazarousPool` | [seal.md](seal.md) | played past; it wants the DNA of four Metroids |
| 5 | `Door002`, for a charged shot; a shaft with moheeks and a gravitt | [doors.md](doors.md), [ai.md](ai.md) | played |
| 6 | beside the way: `Door009` and `Door010`, a hot room with lava, `LE_Item_001`, `HiddenPowerup002` and the three **tsumuri** | the Varia Suit; "The tsumuri" | the tsumuri go along their walls and leave their trail. The way leads over this room |
| 7 | `LE_SaveStation001`, a tunnel for the ball under water, blocks for the Power Beam | [blocks.md](blocks.md), [movement.md](movement.md) | played |
| 8 | **the Bomb**: `Door004` behind `LE_DoorShieldMissile`, the **drivels** 001 and 002, `LE_PowerUp_Bomb`, its cloud; out by blocks for bombs | [items.md](items.md), [shots.md](shots.md); "The drivel" | played: a missile and a shot open the door, the sphere breaks, she takes the item, the message comes, two bombs open the way. The first drivel flies along its path, comes over her and drops acid on her |
| 9 | up a shaft with gulluggs and weight blocks to `LE_SaveStation`; `TG_Event_01` with `LE_Event_01a` to `c`; the cloud `TG_SpecialEnergyCloud_001` | [blocks.md](blocks.md), "The event and the cloud" below | half played, see above. The event does it; the cloud stays dark, as no ability of Aeion is there yet |
| 10 | **Metroid**, `Alpha_003`, behind `Door015`. It asks for no item, so it can come before row 8 | [alpha.md](alpha.md) | tried: it fights |
| 11 | `LE_EnergyCharge001`; **Metroid**, `Alpha_002`, behind `Door014`, past blocks for bombs | as 10 | tried: it fights |
| 12 | **Metroid**, `Alpha_001`, which comes out by `TG_Alpha_001_Intro`; blocks for missiles, bombs and weight | as 10 | tried: the trigger brings it, it fights |
| 13 | `LE_AmmoRecharge` and `LE_EnergyCharge`; `LE_SaveStation004` | [smart-objects.md](smart-objects.md) | stand there; not used |
| 14 | **Metroid**, `Alpha_004`, behind `Door016`, by `TG_Alpha_004_Intro`; out by a block for bombs past `LE_Item_008`, an energy tank | as 10 | tried: the trigger brings it, it fights |
| 15 | `Door006`, a block for bombs, the teleporter's room, `LE_Teleporter_01_01`, with a cutscene in three parts | [smart-objects.md](smart-objects.md), "Teleport Stations" | does it: the cutscene plays, but for its sounds, finds the station and leaves her where it ends |
| 16 | **the Ice Beam**, `LE_PowerUp_IceBeam`, behind `Door003` with `LE_DoorShieldMissile001`; its cloud | [items.md](items.md), [shots.md](shots.md), [freezing.md](freezing.md) | its gun and the ice work; this item wasn't taken in the try, and has the same parts as the Bomb's |
| 17 | **the Spider Ball**, `LE_PowerUp_SpiderBall`, past `Door005` and a block for bombs, or from above through `Door017`, which opens from one side | [movement.md](movement.md), "The Spider Ball" | played: she takes it and climbs with it, and it is seen. It isn't heard yet |
| 18 | **the seal** again, with the DNA of all four; the pool drains | [seal.md](seal.md) | tried: it takes all of it, the pool drains, a checkpoint is kept |
| 19 | the drained pool's way: blocks for weight, missiles or bombs, the Power Beam; `LE_Fan_001`, which swallows bombs. A shorter one has blocks for the Screw Attack | [blocks.md](blocks.md); [shots.md](shots.md), "The fans" | not tried on foot. While the pool is full it kills her down here |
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

Ported: [ai.md](ai.md), "The chute leech". Fifteen spawn points; the level's script tells seven of them how wide and high the box is in which they notice her.

### The drivel

Ported: [ai.md](ai.md), "The drivel", and [attacks.md](attacks.md), "The drivel's acid". Four spawn points; the level's script gives each its path. The classes `CDrivelStrong...` aren't used here, but from Area 6 on.

### The tsumuri

Ported: [ai.md](ai.md), "The tsumuri", and [attacks.md](attacks.md), "The tsumuri's trail".

## The Spider Ball

Ported but for its sounds: [movement.md](movement.md), "The Spider Ball". Climbing into a gap as a ball (0x2C7B54, 1.7 KB) is apart from it.

## Things

| what | record | KB left | ours |
|---|---|---|---|
| `fan`, five of them: it does nothing to her, but draws her bombs in and swallows them | 0x78E23C, 0x78E2E8 | | ported, [shots.md](shots.md), "The fans"; not heard |
| `teleporter`: `CTeleporterUsableComponent` | 0x792CC8 | 5.5 | ported |
| `damageplants`, five: `CSceneModelAnimationComponent`, its settings | 0x791DFC, 0x791D70 | | ported, [scenery.md](scenery.md), "Models that a script moves" |
| `grapplepulloff1x2`: `CGrapplePointComponent`, its settings; `CGrappleBeamComponent`, its settings; `CGrappleBeamGun` | 0x78F710, 0x78F594; 0x78F620, 0x78F514; 0x78F9B8 | 5.8, 1.4; 9.4, 0.5; 3.5 | lights up, is found by her aim, the beam holds it, and she pulls it off ([grapple-beam.md](grapple-beam.md)); the beam comes in a later area. Her own state for it isn't counted here |
| the floor of a Metroid's arena for the camera, `AddBossCameraFloorLandmark`, for `Alpha_002` and `Alpha_003`, in `CBossCameraCtrl` | 0x78E368 | | ported, [scene.md](scene.md), "How it follows a fight" |
| `CInterpolationComponent`, on most creatures and shots | 0x79B344 | 4.3 | ported since: [smoothing.md](smoothing.md) |

The cutscenes' music and sounds: [cutscenes.md](cutscenes.md#what-is-heard).

### The event and the cloud

- **The event is a bug that flies by.** `TG_Event_01`, in the shaft, calls `LaunchSpecialEvent01`, which gives `LE_Event_01a`, `b` and `c` the actions `eventa`, `eventb` and `eventc`. All three are the same bug (`eventprop01`), whose file has only `eventc`. So one flies off, and the other two stay where they are. Seen in ours with Samus put there.
- **The cloud** (`specialenergyorb`) fills up Aeion as those of the first level do, by the same script. Its script turns it off while Samus has no ability of Aeion (`IsAnyAbilityUnlocked`, 0x306860), and none is ported.

## What the level's scripts call

44 scripts call 51 functions of the tables `Game` and `GUI`. Seven aren't ported:

| functions | hang on |
|---|---|
| `AddEntityToUpdateInCutscene` 0x2408B0, `RemoveEntityToUpdateInCutscene` 0x2446DC | the cutscene of the Teleport Station; the calls are there ([cutscenes.md](cutscenes.md)) |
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

Each is one story. None was found that stops the way, so the order is hers alone; the Spider Ball, which may have been one, is ported.

| | what | KB | after |
|---|---|---|---|
| 4 | the sounds of the Spider Ball | 3 | sound |

3 KB in all. The Grapple Beam belongs to the area that gives it.
