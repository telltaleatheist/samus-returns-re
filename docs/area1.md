# From the elevator to the second one: Area 1

What `s010_area1` asks of Samus from the elevator that brings her to the one that takes her further down, in order, and which of the original's code does it. The page before this one is [first-hour.md](first-hour.md), the one after it [area2.md](area2.md).

- **Walked** (2026-12-31): a made-up player went the whole way from the title's "New game" to Area 2 by presses of buttons alone, beat all four Metroids and saw the pool drain ("On foot", below). Samus wasn't put anywhere and was given nothing on the way.
- **Tried:** ours ran without a window with Samus put there and given what she would have.
- **Not tried:** said so.

Sizes are of the original's code, in KB; one of a class is that of its whole file. "Left" is what isn't ported of it.

## In short

**Nothing stops the way:** it was walked from the title to Area 2. The Spider Ball isn't needed to get to `LE_SaveStation004`: with the Ice Beam a chute leech that is frozen in the air is a step up a shaft that jumps don't climb. The walk used it for the rest, from `Alpha_004` to the drained pool; whether that can be done without it wasn't tried.

**The tunnel to the Teleport Station** lies two blocks up: she jumps at it and is the ball inside ([movement.md](movement.md), "She jumps at a low gap"). The walk below was made before that was ported, and used a bomb of her own to get in.

## On foot

Walked on 2026-12-31, in 28 and a half minutes of the game's time with the first level's eight and three quarters, by some 1,900 lines of buttons that a program found by trying. Played back in one go they end at the same step, in the same place, with the same energy and missiles.

1. From the elevator down to `LE_SaveStation003`, past the puddle and the full pool, `Door002`, up its shaft and **over** the hot room to `LE_SaveStation001`.
2. `Door004`, **the Bomb**, out by two bombs, up the shaft to `Door006`, the tunnel and the scene of the Teleport Station.
3. `Door005`, the missile tank `LE_Item_013`, `Door003` and **the Ice Beam**.
4. Out of the pit before `Door003` and up the next shaft over frozen chute leeches to `LE_SaveStation004`; `Door017`, and **the Spider Ball** from above.
5. The missile tank `LE_Item_014`, both places that fill her up, **`Alpha_004`**, the energy tank `LE_Item_008`, `LE_SaveStation004` again.
6. **`Alpha_003`**, **`Alpha_002`**, and into **`Alpha_001`**'s room from above: up over one more frozen leech, a missile straight up at the blocks, and through before they come back.
7. Back past `LE_SaveStation001` and over the hot room to the seal. It took the DNA of all four, filled her up and drained the pool; down through its bed and by the elevator to `s028_area2c`.

**What a player sees for the first time:**

- **All six lessons of the first level come and go away again:** missiles, aiming, aiming with the button held, aiming as she hangs (after some five seconds at the edge; tried apart from the walk), and the two of the melee. The last one comes once more in the first Metroid's fight. With the keyboard they name its keys, and so do the questions of the stations. The lessons write a key as it is, so the melee's says "Press I", which in the game's font looks like an l; the questions write [K].
- **The messages** of the Bomb, the Ice Beam, the Spider Ball, the tanks, the save stations and the Teleport Station come and can be left.
- **No script failed.** The log names nothing that a player would miss: what loading a level leaves out, the scene of the arrival, which the walk passes over, and some sounds that aren't on the cartridge either.

**The four Metroids** fell to missiles, the Charge Beam and the Melee Counter. Then a simple player, who stands where she is, shoots and strikes back, was let into each fight at ten different moments. When she was thrown off her place, a program looked for the way back up.

| | won | her energy | |
|---|---|---|---|
| `Alpha_004` | 10 of 10 | 99, and 99 at the end of each | |
| `Alpha_003` | 8 of 10 | 199, and 159 to 199 at the end | twice she was thrown among the red plants below and died there |
| `Alpha_002` | 10 of 10 | 199, and 114 to 199 | there are such plants too; she fell in four times and got out |
| `Alpha_001` | 10 of 10 | 199, and 199 | only four of the ten fights differed from each other |

She came to them with 6 to 20 missiles, and in most fights had to go on with the beam.

**A save and Continue** at `LE_SaveStation003`, `LE_SaveStation004` before and after the first Metroid, and `LE_SaveStation001` after the fourth, by the pause menu and the title: each time she stands there with the same energy, missiles, DNA and Metroids. A death in the full pool brought her back to the last save.

**What to know:**

- **The hot room drains her** from the moment that she falls into it. The way leads over it, both times.
- **The passage of Power Beam blocks** before `Alpha_003` leads down only, until she has the Spider Ball.
- **From inside, the Bomb's door doesn't open.** She has the bombs then, and the floor before it has a block for them.
- **`Alpha_001`'s room** has oily walls, so neither jumps nor the Spider Ball climb them. The blocks for bombs beside its floor are the way out.
- **At the bottom of the drained bed `LE_Fan_001` swallows the bombs** that she lays at the block there. The way round begins at an edge high up on the left, with a missile across the shaft.

Tests of two pieces, from a starting point and with what she had there: `area1_bomb` and `area1_to_area2` ([testing.md](testing.md)). The whole walk isn't in a test: it is made of numbers of steps, so any change of what is drawn by chance leads it elsewhere.

## The way

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the elevator, `LE_Elevator_FromArea00_up`; a shaft down with gravitts and gulluggs | [smart-objects.md](smart-objects.md), [ai.md](ai.md) | walked |
| 2 | `LE_SaveStation003` | [smart-objects.md](smart-objects.md) | walked: she saves |
| 3 | `HazardousPuddle_001`; the first **chute leeches**, 001 to 004; a hornoad | [triggers.md](triggers.md); "The chute leech" | walked |
| 4 | the seal, `LE_ChozoUnlockAreaDNA`, and its pool, `LE_HazarousPool` | [seal.md](seal.md) | walked past; it wants the DNA of four Metroids |
| 5 | `Door002`, for a charged shot; a shaft with moheeks and a gravitt | [doors.md](doors.md), [ai.md](ai.md) | walked |
| 6 | beside the way: `Door009` and `Door010`, a hot room with lava, `LE_Item_001`, `HiddenPowerup002` and the three **tsumuri** | the Varia Suit; "The tsumuri" | the tsumuri go along their walls and leave their trail. The way leads over this room |
| 7 | `LE_SaveStation001`, a tunnel for the ball under water, blocks for the Power Beam | [blocks.md](blocks.md), [movement.md](movement.md) | walked |
| 8 | **the Bomb**: `Door004` behind `LE_DoorShieldMissile`, the **drivels** 001 and 002, `LE_PowerUp_Bomb`, its cloud; out by blocks for bombs | [items.md](items.md), [shots.md](shots.md); "The drivel" | walked: a missile and a shot open the door, the sphere breaks, she takes the item, the message comes, two bombs open the way. The first drivel flies along its path, comes over her and drops acid on her |
| 9 | up a shaft with gulluggs and weight blocks to `LE_SaveStation`; `TG_Event_01` with `LE_Event_01a` to `c`; the cloud `TG_SpecialEnergyCloud_001` | [blocks.md](blocks.md), "The event and the cloud" below | tried: this shaft can be climbed by the Spider Ball. The walk took another one. The event does it |
| 10 | **Metroid**, `Alpha_003`, behind `Door015`. It asks for no item, so it can come before row 8 | [alpha.md](alpha.md) | walked |
| 11 | `LE_EnergyCharge001`; **Metroid**, `Alpha_002`, behind `Door014`, past blocks for bombs | as 10 | walked |
| 12 | **Metroid**, `Alpha_001`, which comes out by `TG_Alpha_001_Intro`; blocks for missiles, bombs and weight | as 10 | walked |
| 13 | `LE_AmmoRecharge` and `LE_EnergyCharge`; `LE_SaveStation004` | [smart-objects.md](smart-objects.md) | walked: all three are used |
| 14 | **Metroid**, `Alpha_004`, behind `Door016`, by `TG_Alpha_004_Intro`; out by a block for bombs past `LE_Item_008`, an energy tank | as 10 | walked |
| 15 | `Door006`, a block for bombs, the teleporter's room, `LE_Teleporter_01_01`, with a cutscene in three parts | [smart-objects.md](smart-objects.md), "Teleport Stations" | walked: the cutscene plays, finds the station and leaves her where it ends, and the station asks |
| 16 | **the Ice Beam**, `LE_PowerUp_IceBeam`, behind `Door003` with `LE_DoorShieldMissile001`; its cloud | [items.md](items.md), [shots.md](shots.md), [freezing.md](freezing.md) | walked |
| 17 | **the Spider Ball**, `LE_PowerUp_SpiderBall`, past `Door005` and a block for bombs, or from above through `Door017`, which opens from one side | [movement.md](movement.md), "The Spider Ball" | walked |
| 18 | **the seal** again, with the DNA of all four; the pool drains | [seal.md](seal.md) | walked: it takes all of it and fills her up, the pool drains, a checkpoint is kept |
| 19 | the drained pool's way: blocks for weight, missiles or bombs, the Power Beam; `LE_Fan_001`, which swallows bombs. A shorter one has blocks for the Screw Attack | [blocks.md](blocks.md); [shots.md](shots.md), "The fans" | walked. While the pool is full it kills her down here |
| 20 | **the elevator down**, `LE_Elevator_FromArea02_down` | [smart-objects.md](smart-objects.md) | walked: she rides, and stands in `s028_area2c` |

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

Ported but for its sounds: [movement.md](movement.md), "The Spider Ball". Jumping into a gap as a ball (0x2C7B54) is apart from it, and ported too: "She jumps at a low gap" there.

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

- **The event is a bug that flies by.** `TG_Event_01`, in the shaft, calls `LaunchSpecialEvent01`, which gives `LE_Event_01a`, `b` and `c` the actions `eventa`, `eventb` and `eventc`. All three are the same bug (`eventprop01`), whose file has only `eventc`. So one flies off and is turned off after its flight (event 124), and the other two stay where they are. Seen in ours with Samus put there.
- **The cloud** (`specialenergyorb`) fills up Aeion as those of the first level do, by the same script. Its script turns it off while Samus has no ability of Aeion (`IsAnyAbilityUnlocked`, 0x306860).

## What the level's scripts call

44 scripts call 51 functions of the tables `Game` and `GUI`. All are ported but `SetLoadScreenType`, which chooses the picture while a level loads. Seven came last:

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
| 4 | done: the sounds of the Spider Ball ([audio.md](audio.md)) | 3 | sound |

3 KB in all. The Grapple Beam belongs to the area that gives it.
