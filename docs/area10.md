# From the Queen's elevator to the ending: Area 10 and the surface

What the game asks of Samus from the elevator that brings her down from Area 9 to the title screen after the credits, and which of the original's code does it. The page before this one is [area9.md](area9.md).

It is two levels and a list of names: `s100_area10`, with the Metroids, the Queen and the Baby; `s110_surfaceb`, the surface once more, with Ridley; and `s020_credits`.

- **Tried** (2026-12-30): ours ran without a window, with Samus put at one of a level's own starting points, and the scripts' own functions called where no player could get to yet.
- **Read:** taken from the levels' files, their scripts, the original's code, and a map of which places are joined, and by which doors and blocks. What doesn't say "tried" is only read. **Nobody has walked either level**, so the order below is the scripts' and the map's, not a player's.

## In short

**Nobody can finish the game yet.** The Queen, the Baby and Ridley are missing whole, eleven of the twelve scenes, the storm over the surface and the credits. That is some 250 KB of the original's code.

**The levels themselves are there.** All 28 starting points of the two load without a crash and with less than 0.3 GB, and look right (tried). All the common creatures are ported, and so are the doors, the elevators, the save stations and the recharges.

**Where a game stops today:** before the Queen, who stands there and does nothing. The ten Metroids are as in the original, and the valve breaks with the tenth ([larva.md](larva.md), tried).

## The way

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the elevator from Area 9, at the bottom; up past `ST_SaveStation_002`, `Door001` and `Door002` to the Teleport Station 10_02 | [doors.md](doors.md), [smart-objects.md](smart-objects.md) | loads and is right to look at (tried) |
| 2 | through **blocks for the Screw Attack** into the great cave with spikes, `SaveStation_001` and the recharges, and up through `Door009` to the Teleport Station 10_01 and `SaveStation_003` | [blocks.md](blocks.md) | loads (tried) |
| 3 | through `TG_Intro_Larva`: the scene `intrometroidboss`, in which the count of Metroids goes up by ten. `Door010` shuts behind her | the scene | plays (tried) |
| 4 | **ten Metroids** in six rooms, `SG_Larva_001` to `SG_Larva_010`, one, one, two, two, one and three to a room, with a recharge room after the sixth. Each room's doors stay locked until they are dead | below, "The Metroids" | they fly after her, drain her, freeze and die, and the doors go by them (tried) |
| 5 | `SaveStation_004`. With the tenth Metroid the valve before the Queen breaks, something roars, and creatures move in along the way back | the count in the script | all of it happens (tried) |
| 6 | up through a block for bombs and one for the Screw Attack, or one for her weight: **the Queen** | below, "The Queen" | the scene is passed over, the Queen stands there and does nothing (tried) |
| 7 | on to the left: the scene `metroidhatchlingintro`, and from then on **the Baby** follows her | below, "The Baby" | the scene is passed over, no Baby comes (tried) |
| 8 | the way back up, past `SaveStation_005`. **Only the Baby opens it**: it eats one wall of crystal after another between here and the elevator | [blocks.md](blocks.md) | blocks load, nobody eats them |
| 9 | the elevator up to `s110_surfaceb`; more walls for the Baby, then the open surface with `SaveStation_004` | the same | loads (tried) |
| 10 | up to `TG_Ridley1`. The picture goes dark, she stands beside her ship, and **Ridley** comes | below, "Ridley and the surface" | she stands by the ship; he does nothing (tried) |
| 11 | the scene `ridley4`, the credits, the scene `postcredits`, and the title screen or, the first time, a screen of its own | below, "The ending" | `ridley4` is passed over, then nothing more happens (tried) |

Row 4's rooms lie in a line: the doors `Door011` to `Door017` follow each other.

**What the way asks for, by the map:** the Screw Attack, without which she doesn't get past row 1, and the Baby. No other single thing closes the way: not bombs, Power Bombs, missiles or her weight, each taken away alone. The map has leaks where a room touches its edge, and doesn't know how high she has to jump, so what else she needs is for whoever walks it.

**Not on the way:** 16 open tanks and two hidden ones in Area 10, four open and one hidden on the surface, a door with a shield for the Spazer Beam there, and the points for the Grapple Beam.

## The Metroids

Ported: [larva.md](larva.md). `CMetroidAIComponent` (made at 0x369304) and its action to follow (0x285B9C). By the code:

- One **flies after her**, takes hold and **drains her**. While it does she has a panic of her own, `larvapanic`, whose event 235 (0x3593F4) gives her buttons back.
- **What frees her is a bomb.** While it drains, its life part (0x3F36DC) takes no hit but that of a bomb or a Power Bomb. The hit is noted at +0xF4, and the action lets go.
- **It is frozen by the Ice Beam** ([freezing.md](freezing.md)). The parts for that are ported.
- **Its death** (0x369788, 2,992 bytes, with 0x369BBC in it) changes the count of Metroids, sets the radar, tells the level's script and opens the doors. Its step (0x36A338) keeps the doors shut (0x3A4164). The script gives each its doors by `AddDoorToLock` and `AddSpawnPointToUnlock`.

**Its shell** has a material of its own by `FXCreateCustomMaterial` ([effects.md](effects.md)).

## The Queen

Her AI is `CQueenAIComponent`, her tunable numbers 0x789D08. Her settings, and how her attacks follow each other, are ported: [queen.md](queen.md).

- **Three stages**, by how much of her life is left. Which attacks follow each other in a stage is written in **a script of her own**, `Queen.CreateComboTree`, called at 0x319CC0. 0x31BE2C (3,748 bytes) picks the next one. It also asks how many Power Bombs Samus has left.
- **Her attacks:** she walks forward and back, crushes, lunges, stamps so that the ground shakes, roars so that Samus is blown away, throws balls of plasma, and sends arcs of plasma along the floor, the ceiling and the walls. "Abuse" kinds answer someone who stays where she shouldn't, by their name.
- **What hurts her:** her head, and missiles into the open mouth (0x31E0C8). Beams and missiles have their own factors while she is staggered and while she is stunned (0x31BA20).
- **The Grapple Beam pulls at her mouth**, seen by a camera of its own (0x791B28). Then the ball can roll in (0x31AABC, 0x306D4C).
- **Inside her** (0x31AD1C) it is hurt again and again and has only so much time; the camera shakes 2.3 seconds before the end. Then she spits it out, by the scene `metroidqueenspit`. A ball that gets far enough is let go at the other end. A Power Bomb in there ends in a scene of its own, `metroidqueenspitpowerbomb` (0x31D3F8). Bombs, Power Bombs and the Energy Wave each move in their own way inside her.
- **Near the end she staggers**, once, when little life is left (0x31B3C8). **A Power Bomb that hits her from then on kills her at once:** the hit is made as big as the life that she has (0x31E0C8).
- **The Spider Boost** has an answer of its own (`staggerspiderimpulse`). The boost isn't ported ([movement.md](movement.md)), and whether the fight can be won without it: not tried.
- **Her death** (0x31D924, with 0x31DF14 in it) takes one from the count of Metroids, notes in the save's section "Boss" whether a bomb did it (`QueenDeadByBomb`), and tells the script. The scene `metroidqueendeath` reads that note in an action's event 64 (0x35A604) and takes the ball out of the picture if none did.

**Samus and the Queen get simpler bodies for the fight**, as in Area 7 with the Diggernaut. That works by the script and is ported. The scripts turn it on in `LaunchQueenIntro`.

**What ported code leaves out for her:** the aim that locks (0x1203A0, 0x2A8A58), the ball held inside (+0x4A8 and +0x4E4 of the ball; `is_inside_queen()` always says no), and what bombs do in there.

## The Baby

Its actor comes with the player, not with the level. `BABYHATCHLINGCREATION:SpawnBaby()` (0x42F454) makes it in the scene's last step. After that it is made with every level that she enters while she has it (0x14DF74).

- It **follows her** (8.4 KB, the largest part), and, by the name of an action, jumps to a new place out of the picture.
- It **looks for walls of crystal** near her (0x3CDD7C), flies there and eats them (0x29AD9C).
- It has an action of its own for **when she uses** something, and one at her ship. Neither was read further.
- **Ridley's fight needs it**: it drains him.

## Ridley and the surface

**The storm** (`CRidleyStormComponent`) comes first. Without it the level's own `OnLoaded` and `LaunchRidleyIntro` fail in ours (tried), because they give it lights and ask it for quiet.

- **The clouds** at the top hurt her.
- **Three parts of the fight.** After the first comes the scene `ridley2`, after the second `ridley3`, each by a camera of its own (0x5BF6C8 and the class of file 737).
- **His attacks:** claws, a stamp, the tail in four ways, a landing and a take-off, balls of fire, a sweep of fire, and a grab. 0x5A2448 picks the next one by conditions.
- **The Baby drains him**, seen in `ridleydrained`, in four takes for the sides and the hands.
- **Action events that ours doesn't know**: 152 (0x3591B4), 165 (0x35A684), 187 and 188 (0x359CA4, 0x359CE8).

## The ending

After `ridley4` the script asks for the credits (`ShowEndGameCredits`, 0x234A08). They are a mode of the game of their own ([game-object.md](game-object.md), "CREDITS"), with the level `s020_credits` behind the names, whose script puts up 13 small scenes (`AddCreditsDiorama`, 0x231264). When they are over, `s110_surfaceb` comes back, saves the game as complete, plays `postcredits` and goes to the title screen; the first time to screen 28.

**Not ported of it:** the mode itself, and `SaveGameComplete`, `IsGameCompleted`, `IsCreditsDisabled`, `SetGameCompletedOnRidleyDead`, `GoToMainMenu` and `MainMenuGoToState`.

## The creatures

**All ported** ([ai.md](ai.md), [attacks.md](attacks.md)): autoad and the black one, autrack, bee swarm, glowfly, gravitt, gullugg with its stronger and electric kinds, gunzoo, hornoad, moheek and the one on walls, stronger moto, stronger ramulken. Most move in only after the Metroids.

## Small things

- **The scenes** missing from `kPlayed` in `src/game/world/cutscene.cpp`: `introqueen`, `metroidqueenspit`, `metroidqueenspitpowerbomb`, `metroidqueendeath`, `metroidhatchlingintro`, `ridley1` to `ridley4`, `ridleydrained`, `postcredits`. One more, `metroidqueendeathpowerbomb`, is on the cartridge, but no script asks for it.
- **Two things in the background** of Area 10, `LE_Event_1001` and `LE_Event_1002`, pass once each. Not looked at.
- **Functions for scripts** that aren't ported and that only matter here: `SetSafeFarPlaneFactor`, `GetSceneGroupEnabledByName`, `HideScenarioItemByName`, `SetScenarioItemEnabledByName`. Each is under 140 bytes.

## What is missing, in the order for making it

Each row is one hand-in that can be shown to work by itself. The sizes are what the inventory has left in the files of each piece, with what only it reaches outside. They count each class's own registration, some 0.6 KB, which isn't work, so they are a little too high. The points are guesses, by the sizes and by what the Diggernaut took.

| | what | how it shows | KB | points | after |
|---|---|---|---|---|---|
| 1 | the Metroids, first part: AI, flight, life, death with the count, the doors; the scene `intrometroidboss` | all ten can be frozen and killed, and the valve breaks | **done**, 20 with the steering | 8 | |
| 2 | the Metroids, second part: they take hold and drain her (0x285B9C, 0x284D30, 0x285124, 0x253EA8, 0x253C50), and her panic | one holds her, and a bomb frees her | **done** | 5 | 1 |
| 3 | the Queen, first part: her settings, her script's combos and the choice between them ([queen.md](queen.md)) | nothing shows yet; compared with the original | **done**, 25.4 | 5 | |
| 3b | the Queen, second part: her states (0x31D070) and how she begins (0x31E2A8); what hurts her and how much (0x31E0C8, 0x31BA20), the hit that staggers her and the last stagger (0x31B3C8, 0x31B904), what her actions tell her (0x31B5D8), that she hit Samus (0x31A56C, 0x31D518), the change of stage and its share (0x31D754), the time after which an attack fails (0x3198BC), her touch (0x39C810), the blocks that her script puts back (0x31A518); the scene `introqueen`. Then the gate in `make_component` goes | she comes, walks, plays her combos with attacks that do nothing, is hurt and staggers | 6 | 5 | 3 |
| 4 | the Queen: crush, lunge and stamp | each one hits her | 0.8 | 2 | 3b |
| 5 | the Queen: the roar | it blows her away | 4.6 | 3 | 3b |
| 6 | the Queen: the arcs of plasma, with the list that her AI keeps of them (0x319904, 0x31A7D4) | floor, ceiling and walls | 12.5 | 5 | 3b |
| 7 | the Queen: the balls of plasma | they fly and burst | 2.4 | 3 | 3b |
| 8 | the Queen: grapple, camera, mouth and inside, with bombs, Power Bomb and Energy Wave there; both scenes of the spitting | in by the mouth, and out in each of the ways | 17.6, and 3.7 of her AI | 8 | 3b |
| 9 | the Queen: the end, with the Power Bomb that kills at once, the scene of her death and event 64; the whole fight played | she is beaten, and it is so after a save | 1.6 | 3 | 4 to 8 |
| 10 | the Spider Boost (0x33FFEC, 0x33C69C, 0x341684, 0x34145C, 0x33F458) | the ball shoots off and stops at a wall | 2.4 | 3 | |
| 11 | the Baby, first part: its scene, how it is made, AI and following | it follows her, through a door and after a Continue | 25.8 | 8 | |
| 12 | the Baby, second part: the walls of crystal | the way back is open up to the elevator | 5.3 | 3 | 11 |
| 13 | the Baby, third part: what it does as she uses something, and at the ship | it does so at an elevator and a station | 6.3 | 3 | 11 |
| 14 | the storm, with its lights and clouds | the surface's script runs through | 6.9 | 3 | |
| 15 | Ridley, first part: `ridley1`, settings, AI, the two chases, the choice of attacks | he comes, flies and is hurt | 33.1 | 8 | 14 |
| 16 | Ridley: claws, stamp, tail, landing and take-off | each one hits her | 20.0 | 5 | 15 |
| 17 | Ridley: the balls and the sweep of fire | each one hits her | 12.9 | 5 | 15 |
| 18 | Ridley: the grab, and the Baby that drains him; `ridleydrained` | all four takes | 4.5 | 5 | 11, 15 |
| 19 | Ridley: the change from part to part, with the cameras, `ridley2`, `ridley3` and `ridley4`; the whole fight played | he is beaten | 4.7 | 3 | 16 to 18 |
| 20 | the credits: the mode, the names, the small scenes | they run through and can end | 28.6 | 8 | |
| 21 | the end: saved as complete, `postcredits`, the way to the title screen | a finished game is one in the menu | 1.4 | 3 | 19, 20 |
| 22 | on foot, Area 10 up to the Queen | with a gamepad's buttons alone | | 5 | 1, 2 |
| 23 | on foot, from the Queen to Ridley | the same | | 5 | 9, 12 |

**Rows 3 to 7 and 9 were measured anew** (2026-12-30) without each class's registration, which was more than half of rows 3 and 4. Of row 3's 48.8 KB there are some 6 left to do for 3b, and 7.4 belong to rows 6, 8 and 9. Row 8 still has its first size.

Some 114 points in all, row 1 with it: 13 for the Metroids, 34 for the Queen, 14 for the Baby, 26 for Ridley, 11 for the ending, 16 for the rest.

**What can go side by side:** the Metroids, the Queen, the Baby, the storm with Ridley, the Spider Boost and the credits don't wait for each other. The levels' own starting points lead to each of them.
