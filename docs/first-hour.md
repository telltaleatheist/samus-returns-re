# From the landing to the first Metroid

What the first level, `s000_surface`, asks of Samus on the way from her ship to the elevator down, in order, and which of the original's code does it. The order is read from the level's walls, doors and blocks; it wasn't
played through. "Tried" means that ours was run without a window with Samus put there. Sizes are of the original's code; one of a class is that of its whole file.

## The way

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the arrival; a new game's cutscene | cutscenes | passed over, [cutscenes.md](cutscenes.md) |
| 2 | the three tutorials: `LE_TutorialMissile`, `LE_TutorialAiming`, `LE_TutorialMissileAiming`; blocks for the Power Beam and for missiles | [tutorials.md](tutorials.md), [blocks.md](blocks.md) | does it |
| 3 | hornoads, gulluggs | [ai.md](ai.md) | does it |
| 4 | moheeks (`moheekwall`), and further on gravitts | `CMoheekAIComponent` 0x787FE8 (1.4 KB), `CMoheekAttackComponent` 0x788100 (0.8), `CGravittAIComponent` (1.3), `CBehaviorTreeAIComponent` 0x77C6D0 (0.7) | half: they are there and stand still |
| 5 | `Door001`; behind it the lesson of the counter, a cutscene with a button to press | `GUI.StartMeleeTutorial` 0x2311D0, `EndMeleeTutorial` 0x22D478, `Game.OnMeleeTutorial` 0x22DB04, `ChangeCutscene` 0x22C400, the reminder 0x23F2D4, 0x23D8B0, 0x242830 | the door opens; the lesson is passed over |
| 6 | `LE_AmmoRecharge_002`, a place that fills up missiles | [smart-objects.md](smart-objects.md) | does it |
| 7 | `LE_MissileShield_Door_002` on `Door002` | [doors.md](doors.md) | does it |
| 8 | **`LE_PowerUP_Morphball`**, a sphere to shoot open; the way on is a tunnel for the ball | [items.md](items.md) | does it |
| 9 | `LE_SaveStation_001` | [smart-objects.md](smart-objects.md) | does it |
| 10 | the seal, `LE_ChozoUnlockAreaDNA`: seen, but of no use yet | "The seal" | stands there |
| 11 | past `Door004`, which wants a charged shot, by a tunnel for the ball | the ball | does it, once she has the ball |
| 12 | `LE_SpecialEnergy_Statue`, `LE_SpecialAbility_ScanningPulse` and the cloud `TG_SpecialEnergyCloud`, which fills up Aeion | "The Scan Pulse" | half: the cloud is there; its item has the part that is taken now (not tried), but gives nothing to use yet |
| 13 | `Door009`, a larva's cutscene, a checkpoint and a message | `GUI.LaunchMessageSequence` 0x236C40 with 0x487470 (1.6 KB) | the cutscene is passed over; the message can come, but whether it does there wasn't tried |
| 14 | `LE_EnergyRecharge` | as 6 | does it |
| 15 | `LE_SaveStation_002` | as 9 | does it |
| 16 | **the first Metroid**, `SP_Alpha_001`, an `alphanewborn`; `Door013` is shut while it lives | "The first Metroid" | **in part: it is there, flies about and hurts by its touch, but no fight begins; the door stays open** ([alpha.md](alpha.md)) |
| 17 | `LE_AmmoRecharge` | as 6 | does it |
| 18 | `LE_MissileShield_Door_006`, behind it **`LE_PowerUP_ChargeBeam`** | as 7 and 8 | does it |
| 19 | out again and back up, through `Door007`, `Door005` and `Door004` | the charged shot, [shots.md](shots.md), [doors.md](doors.md) | does it (tried: `Door004`); with the plain shot they stay shut |
| 20 | **the seal** again, with the Metroid's DNA; it drains `LE_HazarousPool` | "The seal" | **stops: its part isn't there, so its platform does nothing** |
| 21 | `Door011`, the drained pool's way | the pool hurts while it is full | it hurts: from full energy she is dead in seconds (tried) |
| 22 | `LE_Teleporter_00_01`, on the side | `CTeleporterUsableComponent` (5.6 KB), `Game.OnTeleportApproached` 0x237778 | stops |
| 23 | **the elevator**, `LE_Elevator_FromArea01_down` | `CElevatorUsableComponent` (1.9 KB), `GUI.ElevatorSetTarget` 0x22ED00, 0x2450D8, 0x24280C | **stops: she stands on it and nothing happens** (tried) |

Beside the way there are tanks (`item_missiletank`, `item_energytank` and others): [items.md](items.md).

## Taking an item

The sphere, the item and what is kept of it are ported: [items.md](items.md).

**What the controls then allow** asks her items alone: the ball "ITEM_MORPH_BALL", the charge "ITEM_WEAPON_CHARGE_BEAM". Both are ported, so once the item is hers the ability works.

**The message** is the window that ours has for questions: [menus.md](menus.md), "The window that asks". The page of the pause menu that an ability's leads to isn't there.

## The Scan Pulse

- **Taking it:** the item's script begins a cutscene and lets the cloud fill up Aeion. `Game.ScanningPulseTutorialSE_A` (0x23F5B0) and `ScanningPulseTutorialSE_XY` (0x2401B4) act on the bar of Aeion in the meantime (0x4984B4, 0x49883C, 0x4988DC, 0x48ACC0; 0.7 KB in all). Three messages in a row (0x487470) follow, which are ported.
- **The statue** only glows: `CReturnAreaSmartObjectComponent` (record 0x791F94, 1.8 KB).
- **Using it:** `CAbilityScanningPulse` (record 0x77B198, 11.4 KB left), `CAbility` (record 0x77A5CC, 3.7), and of `CAbilityComponent` the choice of an ability and what it costs (24.8 KB left in all, for every ability). It shows hidden blocks (0x1AACA0) and draws on the map, which isn't ported.

Nothing on this way needs it.

## The first Metroid

It appears by a trigger, `TG_Intro_Alpha`: the cutscene that this begins turns on the group `SG_Alpha_001`. Ours passes the cutscene over and turns the group on. What is ported of it and what is missing: [alpha.md](alpha.md).

| what | KB |
|---|---|
| `CAlphaAIComponent`, `CBaseAlphaAIComponent`, `CBossAIComponent` (0x781A60, 0x78101C), in part ported | 16.9, 4.0, 12.6 |
| `CBossLifeComponent` 0x79091C, ported | 0.7 |
| its rams: `CAerialRammingAttack`, `CAlphaAerialRammingAttack`, `CAlphaTripleAerialRammingAttack` | 10.2, 1.1, 1.5 |
| its mines: `CBaseAlphaElectricMinesAttack`, `CAlphaElectricMinesAttack`, `CBaseAlphaGiantElectricMineAttack`, `CAlphaGiantElectricMineAttack`; `CAlphaElectricMineMovement`, `CAlphaGiantElectricMineMovement` | 2.6, 2.3, 2.1, 3.3; 2.0, 3.7 |
| a condition and an action of its behavior, 0x781938, 0x7818AC, for arenas of several layers | 0.8, 0.9 |
| the DNA that it leaves: `CADNMovementComponent` 0x77B47C | 3.5 |

68 KB in all. Beside these: `CGrabComponent` (14.0 KB), for the grip after a counter, and `CADNScannerUserComponent` (19.9 KB). By its scripts the second is what shows how near a Metroid is and takes in the DNA; its code wasn't read. Which of the attacks a newborn uses: [alpha.md](alpha.md), "Its attacks".

## The seal

`CMetroidDNAUsableComponent` (11.5 KB) is used from a platform, as a save station is. With enough DNA it plays her giving it and has the pool drained. `CHazarousPoolComponent` (4.7 KB) lowers the pool, and
`Game.SetSubAreaCurrentSetup` (0x23D268, ported) changes the rooms around it.

The pool already hurts, by its trigger, and its script counts her in and out.

## What the level's scripts call

Its 44 scripts call 86 of the functions in the tables `Game` and `GUI`. All but these 33 are ported. One that isn't gives nothing back and is named in the log once.

| functions | hang on |
|---|---|
| `GUI.ElevatorSetTarget` 0x22ED00, `ElevatorStartUseActionStep1InterArea` 0x2450D8, `ElevatorEndUseActionInterArea` 0x24280C, `HideElevatorStateShowHUDState` 0x242894; `Game.MinimapOnLevelStartUsingElevator` 0x244E84, `SetLoadScreenType` 0x23318C (0x39AEC4) | the elevators and the way into another area |
| `Game.PlayLoadingMusic` 0x22FDDC, `PlayLoadingStream` 0x232CD0, `StopMusic` 0x224FAC, `SetInGameMusicState` 0x23630C, `SetSFXMuted` 0x2283CC (0x1510D8) | the music of a level and of loading, and the sounds' volume |
| `GUI.StartMeleeTutorial` 0x2311D0, `EndMeleeTutorial` 0x22D478, `StartMeleeReminderTutorial` 0x23F2D4, `EndMeleeReminderTutorial` 0x23D8B0, `ForceEndMeleeReminderTutorial` 0x242830; `Game.OnMeleeTutorial` 0x22DB04 | the lesson of the counter, on the HUD |
| `Game.AddEntityToUpdateInCutscene` 0x2408B0, `RemoveEntityToUpdateInCutscene` 0x2446DC, `RemoveSpawnPointEntityToUpdateInCutscene` 0x245874 (0x183958, 0x162928), `ChangeCutscene` 0x22C400 (0x2ECE3C) | cutscenes: ours passes them over |
| `Game.HUDAvailabilityGoOn` 0x235984, `HUDAvailabilityGoOff` 0x237674, `SetIgnoreHUDAvailabilityActivationByAbilityComponent` 0x245B4C (0x480BD8, 0x47BD2C, 0x49DFD0) | the lower screen's parts that come and go |
| `Game.MetroidRadarForceStateOnBegin` 0x243CF8, `MetroidRadarForceStateOnEnd` 0x240D48 (0x1E2FB8) | the sign of a Metroid nearby |
| `Game.ScanningPulseTutorialSE_A` 0x23F5B0, `ScanningPulseTutorialSE_XY` 0x2401B4, `LockAeionReserveTank` 0x237714 | the bar of Aeion, and an ability's use (above) |
| `Game.PlayRelativeCameraAnimation` 0x240E04 | a camera's own animation beside a thing: the statues and the seal. Not read further |
| `Game.SetBossCheckPointNames` 0x23CF5C (0x3A3B4C), `ActivateTotalMissileDrop` 0x23DFB0 (0x2B5F54), `OnTeleportApproached` 0x237778 | checkpoints before a boss, what falls, and the teleporter: each small, and nothing ported reads what they set |
