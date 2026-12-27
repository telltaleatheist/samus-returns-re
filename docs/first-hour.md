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
| 6 | `LE_AmmoRecharge_002`, a place that fills up missiles | `CAmmoRechargeComponent` (1.4 KB); its platform is there | stops: without that part the platform doesn't go down |
| 7 | `LE_MissileShield_Door_002` on `Door002` | [doors.md](doors.md) | does it |
| 8 | **`LE_PowerUP_Morphball`**, a sphere to shoot open; the way on is a tunnel for the ball | "Taking an item", below | **stops: the sphere doesn't break** (tried) |
| 9 | `LE_SaveStation_001` | [smart-objects.md](smart-objects.md) | does it |
| 10 | the seal, `LE_ChozoUnlockAreaDNA`: seen, but of no use yet | "The seal" | stands there |
| 11 | past `Door004`, which wants a charged shot, by a tunnel for the ball | the ball | does it, once she has the ball |
| 12 | `LE_SpecialEnergy_Statue`, `LE_SpecialAbility_ScanningPulse` and the cloud `TG_SpecialEnergyCloud`, which fills up Aeion | "The Scan Pulse" | half: the cloud is there; the ability can't be taken (tried) |
| 13 | `Door009`, a larva's cutscene, a checkpoint and a message | `GUI.LaunchMessageSequence` 0x236C40 with 0x487470 (1.6 KB) | the cutscene is passed over, nothing is told |
| 14 | `LE_EnergyRecharge` | `CLifeRechargeComponent` (1.4 KB) | stops: as 6 |
| 15 | `LE_SaveStation_002` | as 9 | does it |
| 16 | **the first Metroid**, `SP_Alpha_001`, an `alphanewborn`; `Door013` is shut while it lives | "The first Metroid" | **stops: it is made, but does nothing and has no life; the door isn't kept shut** |
| 17 | `LE_AmmoRecharge` | as 6 | stops: as 6 |
| 18 | `LE_MissileShield_Door_006`, behind it **`LE_PowerUP_ChargeBeam`** | as 7 and 8 | **stops: the sphere doesn't break** (tried) |
| 19 | out again and back up, through `Door007`, `Door005` and `Door004` | the charged shot, [shots.md](shots.md), [doors.md](doors.md) | does it, once she has the item; with the plain shot they stay shut (tried) |
| 20 | **the seal** again, with the Metroid's DNA; it drains `LE_HazarousPool` | "The seal" | **stops: its part isn't there, so its platform does nothing** |
| 21 | `Door011`, the drained pool's way | the pool hurts while it is full | it hurts: from full energy she is dead in seconds (tried) |
| 22 | `LE_Teleporter_00_01`, on the side | `CTeleporterUsableComponent` (5.6 KB), `Game.OnTeleportApproached` 0x237778 | stops |
| 23 | **the elevator**, `LE_Elevator_FromArea01_down` | `CElevatorUsableComponent` (1.9 KB), `GUI.ElevatorSetTarget` 0x22ED00, 0x2450D8, 0x24280C | **stops: she stands on it and nothing happens** (tried) |

Beside the way there are tanks (`item_missiletank`, `item_energytank` and others). They are seen and can't be taken (tried): the same part as 8.

## Taking an item

**The sphere** (`itemsphere_...`) has a life part of its own, `CPowerUpLifeComponent` (record 0x791000, 2.4 KB; its base `CItemLifeComponent` is ported for the most part). Any kind of damage breaks it. The name of the item inside is a parameter.
- As play begins it makes that actor and hides it (0x39BDE4).
- As it breaks (0x39BF60) its script's `OnOpen` is called, the item is shown and put in its place, and an effect plays. The entity is gone soon after.
- If the item inside was already taken, the sphere is hidden (0x39C298 asks 0x3AD8A8).

**The item** has `CPickableItemComponent` (record 0x791984, 5.0 KB, and 2.0 KB of 0x3AC5DC and 0x3AC77C), of `CPickableComponent` (record 0x7918F8, 2.9 KB, and 0x346D18). The tanks and the Scan Pulse have it too, without a sphere.
Its parameters (0x3ADBB0) are what it gives and how much, which other amount goes up with it and how (all of it, by as much, or by a number), a text, a function for scripts, and whether it is an ability.
1. Each step (0x347248) it asks whether her box and its own meet, and whether it may be taken. `fTimeToCanBePicked` makes it wait first (0x3AD968).
2. Then she takes it (0x3AC5DC): the script's `OnPickedUp`, `CurrentScenario.OnPickedUp` (0x346D18), and the message.
3. In its next step it gives what it has (0x3AC77C): to her items (0x1A9FE0, ported), or to a value of one of her parts, such as the most energy (0x276F38). Then its own function is called and `guicallbacks.OnPlayerReinit`, and the count of such items, the level's blackboard ("this one is taken") and most likely the map (0x1F5AEC, not read) are told.
4. **After an ability the game keeps a checkpoint** named "AfterNewAbilityAcquired" (0x1802E0, ported).

A tank can lie behind a block and be hidden until that breaks (0x3ACE04, 0x3AD2F8, 0x3AD4AC). `powerup_scanningpulse` has `CPersistenceComponent` as well (record 0x79186C, 2.8 KB; what for: not checked).

**What the controls then allow** asks her items alone: the ball "ITEM_MORPH_BALL", the charge "ITEM_WEAPON_CHARGE_BEAM". Both are ported, so once the item is hers the ability works.

**The message** is the window that ours has for questions, in two more forms: 0x495264 (0.9 KB) for a tank, with a text for its name and one with `_DESCRIPTION` behind it, and 0x49A388 (0.9 KB) for an ability, with a button that leads to the
page for items of the pause menu (`guicallbacks.GoToStateItemStatus`). 0x487470 is for messages in a row. With them come 0x4887A8 (0.6), 0x48EA78 (0.2), and the scripts' `LaunchMessageItemAdquired` 0x23DF28, `LaunchMessagePowerUpAdquired` 0x240798 and
`LaunchMessageAbilityAdquired` 0x240690. Each plays a short piece of music. Play stands still until it is answered.

## The Scan Pulse

- **Taking it:** the item's script begins a cutscene and lets the cloud fill up Aeion. `Game.ScanningPulseTutorialSE_A` (0x23F5B0) and `ScanningPulseTutorialSE_XY` (0x2401B4) act on the bar of Aeion in the meantime (0x4984B4, 0x49883C, 0x4988DC, 0x48ACC0; 0.7 KB in all). A message in a row (0x487470) follows.
- **The statue** only glows: `CReturnAreaSmartObjectComponent` (record 0x791F94, 1.8 KB).
- **Using it:** `CAbilityScanningPulse` (record 0x77B198, 11.4 KB left), `CAbility` (record 0x77A5CC, 3.7), and of `CAbilityComponent` the choice of an ability and what it costs (24.8 KB left in all, for every ability). It shows hidden blocks (0x1AACA0) and draws on the map, which isn't ported.

Nothing on this way needs it.

## The first Metroid

It appears by a trigger, `TG_Intro_Alpha`: the cutscene that this begins turns on the group `SG_Alpha_001`. Ours passes the cutscene over and turns the group on; then the level's script fails, as the AI has no `AddBossDoor`.

| what | KB |
|---|---|
| `CAlphaAIComponent`, `CBaseAlphaAIComponent`, `CBossAIComponent` (0x781A60, 0x78101C) | 16.9, 4.0, 12.6 |
| `CBossLifeComponent` 0x79091C | 0.7 |
| its rams: `CAerialRammingAttack`, `CAlphaAerialRammingAttack`, `CAlphaTripleAerialRammingAttack` | 10.2, 1.1, 1.5 |
| its mines: `CBaseAlphaElectricMinesAttack`, `CAlphaElectricMinesAttack`, `CBaseAlphaGiantElectricMineAttack`, `CAlphaGiantElectricMineAttack`; `CAlphaElectricMineMovement`, `CAlphaGiantElectricMineMovement` | 2.6, 2.3, 2.1, 3.3; 2.0, 3.7 |
| a condition and an action of its behavior, 0x781938, 0x7818AC | 0.8, 0.9 |
| the DNA that it leaves: `CADNMovementComponent` 0x77B47C | 3.5 |

68 KB in all. Beside these: `CGrabComponent` (14.0 KB), for the grip after a counter, and `CADNScannerUserComponent` (19.9 KB). By its scripts the second is what shows how near a Metroid is and takes in the DNA; its code wasn't read. Which of the attacks a newborn uses: not checked.

## The seal

`CMetroidDNAUsableComponent` (11.5 KB) is used from a platform, as a save station is. With enough DNA it plays her giving it and has the pool drained. `CHazarousPoolComponent` (4.7 KB) lowers the pool, and
`Game.SetSubAreaCurrentSetup` (0x23D268) changes the rooms around it.

The pool already hurts, by its trigger. Its script fails as she goes in, as `Game.GetPlayerInfo` (0x22BAC8, 32 bytes) isn't ported.
