# Left out, as nobody can notice it

What the original has in its code and the game never shows. All of it was looked for on 2027-01-01: in the code by who calls it, in the cartridge's files and scripts by its name. Each is kept here for who wants to port it for preservation. What is
missing and could be noticed isn't here, but under "Left out" in the page of its subject.

Left out on purpose, and seen: the loading screen at an elevator ([menus.md](menus.md)), and the one that can stand there while a cutscene's files are read (0x19C5C8), which in ours takes no time to speak of. With it goes its drawer's half second of changing color as a level starts ("ACTIVATE_FADE_IN", 0x5914A0 and 0x590E24).

## The rumble

**The original never rumbles.** Scripts, blows, the camera's shakes and cutscenes all ask for it, by a name and a strength (0x523120 ends it; the scripts' functions are 0x2348D0, 0x23051C, 0x232B80, 0x236088, 0x23D194 and 0x244580, and no script calls one). In the
end they ask the pad's object, and there the four functions that should do it only return (0x5233A0, 0x523398, 0x523390, 0x523394, of the table 0x6E6B88 +0x38 to +0x44). The 3DS has no motor. So ours doesn't rumble either, on any gamepad.

## Pictures

| Where | What | Why it isn't seen |
|---|---|---|
| 0x51B384, 0x51B79C | strips that trail behind shots | nothing fills their list. What trails behind the High Jump and the waves is another thing, and ours has it |
| 0x365BCC, its first switch (+0x1E4, +0x1E8) | the look of the surroundings is held | every script passes false for it |
| 0x1D58C0 | a table of the materials' animations with a name | only the free camera for developers (0x19A0A0) writes into it |
| 0x23E74C, 0x23E6F0, 0x23E728 | scripts ask where a cutscene's camera is, which way it looks and how wide it sees | no script does |

## Sound

`OverrideSoundListener` (0x23ACBC) and `ResetOverrideSoundListener` (0x240184) put the ear elsewhere. Only scripts for developers call them.

**The reverb** has four presets, and nothing on the cartridge asks for one but a menu for developers: [audio.md](audio.md), "Not here yet". The sound's start doesn't turn one on either.

**A voice with its text:** an object of its own (`*0x76F290`, 0x38 bytes, 0x12132C) plays a long file, shows its text and makes the music softer meanwhile. It is stepped (0x1211E8), ended (0x37FEE8) and asked for by scripts (`PlayCaptionSound` 0x22FD18,
`PlayCaptionSoundPositional` 0x24003C, `HideSubtitles` 0x22BBB0) and by an action's event of the kind 175. No script of the cartridge calls one of them, and no action has the event.

## Classes that no file asks for

The game can make these by their names. No actor file, behavior tree or script of the cartridge has one of the names. The three attacks marked * aren't named in files at all; for them only their own code was found to refer to them.

- **Attacks:** `CRandAttack`* (made at 0x254D1C, its settings 0x380364), `CFinishInPathAttack`* (0x36604C, 0x4116B8), `CAnimSelectByPlayerStateAttack`* (0x42C0D8).
- **What behavior trees do:** `CSetStickySideWalkAnim` (0x28D400), `CCopyBlcValueAction` (0x283A34), `CSetClockwiseDirBlcValueAction` (0x299D88), `CStoreFloatInBlcAction` (0x28D6D0), `CStoreSamusDirectionAction` (0x296A10), `CSetEnemyMovementStateAction`
  (0x2980AC), `CStopWatchAction` (0x27E8A0), `CInverter` (0x29D534).
- **What behavior trees ask:** `CPositionEqualsCondition` (0x2912D0), `CHasLanded` (0x279844), `CHasTarget` (0x27990C), `CIsTargetDead` (0x27B83C), `CIsTargetInSamePoly` (0x28755C), `CIsTargetInsideLimitsCondition` (0x29947C), `CIsTargetOnRelativeLeftCondition`
  (0x29AE1C).
- **Nodes of animation trees:** `CAnimationPlayerNode` (0x37CE38), `CBlendNode` (0x248DE8), `CBoneFilterNode` (0x2D28A4), `CLookAtEntityControl` (0x3828A8), `CPoseNode` (0x59D1C4), `CSwitchNode` (0x254F30).
- **Cameras:** `CFreeCameraCtrl` (0x2D4EA0), for developers, and `CPureFollowCameraCtrl` (0x39C45C).
- **Parts of actors:** 13, in [actor-files.md](actor-files.md).
- **The making of the navigation meshes:** `CNavMeshGenerator` (0x53C26C), with its functions for scripts. The cartridge has the meshes ready.

## In the middle of what is ported

Looked for on 2027-01-01, as every note of ours was gone through that says what is left out. The page of each subject has its own, too.

| Where | What | Why it isn't noticed |
|---|---|---|
| "Buffer Input Action Forbidden" | a creature she is locked on forbids that a press of fire is kept | no actor file has it |
| "Look At Target", "Invert Model Rotation", in 0x3A9714 | an action turns the model to its target, or the other way around | no actor file has them |
| 0x23E20C, 0x24093C, 0x2457A4 | scripts hand out the turns to attack, make a sound at a place, and let the music go on at Samus's end | no script calls one |
| 0x1E4958, the music's keeper +0x3C | a piece that begins while the music is held waits as well | music is held only as a level loads, which takes no time here, and by 0x235DEC, which no script calls |
| 0x1BCE0C | the level's listener is told of each block that stands again | the three lessons that can listen do nothing then |
| 0x271AC4 | once the save is read, a menu written as a script is told (`msemenu_start`) | the title's menu is in the code, and reads the three files by itself. That no one sees the script's menu is taken from that, not traced |
| `CMovementComponent`, table +0x74 | it hears of the events 5, 9, 10, 40, 118, 137 and 154 | none of them is in an actor file |
| `CCameraComponent`, table +0x6C | scripts call it by names | one script has such a call, `ChangeCameraMode`, for a camera that got no controller, and it always gets one |
| `CBombMovement`, table +0x58, +0x5C | the bombs in play are kept in a list (0x7931C4) | only its own destructors use it |
| `CGrabComponent`, table +0x44, +0x6C | a list of such parts (0x79AD0C), and its settings' class `GrabbedCharClass` | only the part itself reads the one, and no file asks for the other |
| `CFactionComponent`, table +0x58, +0x5C | lists of actors by whose side they are on | only the shock wave reads them (0x36FBBC) |
| 0x2A6C70, 0x120140, 0x14A788, 0x149C54 | the mode CUTSCENE, in which a scene plays alone, and the director that puts several in a row | of the scripts only the makers' menu (`msemenu`) asks for them |
| 0x3DF318 | with the Diggernaut's settings goes one use of its laser's effect that is kept ready | only memory |

The debug menu and its functions for scripts are left out as well. In `src/game/script/natives_game.cpp` and its like every function that scripts could call stands with its address; one without a function of ours isn't ported.
