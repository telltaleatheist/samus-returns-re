# From the Queen's elevator to the ending: Area 10 and the surface

What the game asks of Samus from the elevator that brings her down from Area 9 to the title screen after the credits, and which of the original's code does it. The page before this one is [area9.md](area9.md).

It is two levels and a list of names: `s100_area10`, with the Metroids, the Queen and the Baby; `s110_surfaceb`, the surface once more, with Ridley; and `s020_credits`.

- **Tried** (2026-12-30): ours ran without a window, with Samus put at one of a level's own starting points, and the scripts' own functions called where no player could get to yet.
- **Read:** taken from the levels' files, their scripts, the original's code, and a map of which places are joined, and by which doors and blocks. What doesn't say "tried" is only read.
- **Walked** (2026-12-30): from the elevator up to the Queen's door with a gamepad's buttons and nothing else, below. From behind the Queen to the title too, below and in [ridley.md](ridley.md), "Played with the buttons alone". From the checkpoint that her death makes, the way to the title is one test (`queen_to_title`); the fight before it is another (`queen_beaten_in_play`, which goes on past that checkpoint). All of it in one game, from "New game" on: [whole-game.md](whole-game.md).

## In short

**The game can be finished,** as far as tests show: Ridley can be beaten, and from there it goes through the credits to the title (`ridley_beaten_in_play`). It is done with a gamepad's buttons alone from the Queen's death on (`queen_to_title`).

**The levels themselves are there.** All 28 starting points of the two load without a crash and with less than 0.3 GB, and look right (tried). All the common creatures are ported, and so are the doors, the elevators, the save stations and the recharges.

**No place is known where a game stops.** Ridley: [ridley.md](ridley.md). The Queen can be beaten ([queen.md](queen.md), "Played with the buttons alone"). The ten Metroids are as in the original, and the valve breaks with the tenth ([larva.md](larva.md), tried).

## The way

| | what she meets | what it hangs on | ours |
|---|---|---|---|
| 1 | the elevator from Area 9, at the bottom; up past `ST_SaveStation_002`, `Door001` and `Door002` to the Teleport Station 10_02 | [doors.md](doors.md), [smart-objects.md](smart-objects.md) | all of it works (tried, walked); how to get from the one Teleport Station to the great cave is below |
| 2 | through **blocks for the Screw Attack** into the great cave with spikes, `SaveStation_001` and the recharges, through a puzzle for the ball in its middle, and up through `Door009` to the Teleport Station 10_01 and `SaveStation_003` | [blocks.md](blocks.md) | all of it works (tried, walked) |
| 3 | through `TG_Intro_Larva`: the scene `intrometroidboss`, in which the count of Metroids goes up by ten. `Door010` shuts behind her | the scene | plays (tried, walked) |
| 4 | **ten Metroids** in six rooms, `SG_Larva_001` to `SG_Larva_010`, one, one, two, two, one and three to a room, with a recharge room after the sixth. Each room's doors stay locked until they are dead | below, "The Metroids" | they fly after her, drain her, freeze and die, and the doors go by them (tried, walked) |
| 5 | `SaveStation_004`. With the tenth Metroid the valve before the Queen breaks, something roars, and creatures move in along the way back | the count in the script | all of it happens (tried, walked) |
| 6 | up through a block for bombs and one for the Screw Attack, or one for her weight: **the Queen** | below, "The Queen" | the scene plays, she comes, plays her combos and is hurt; she crushes, lunges, stamps, roars, sends her arcs of plasma and throws her balls, takes the ball into her mouth, and dies (tried, the whole fight by the buttons) |
| 7 | on to the left: the scene `metroidhatchlingintro`, and from then on **the Baby** follows her | below, "The Baby" | the scene plays, and it follows her from then on (tried, walked) |
| 8 | the way back up, past `SaveStation_005`. **Only the Baby opens it**: it eats one wall of crystal after another between here and the elevator | [baby.md](baby.md), "It eats walls of crystal" | it eats them (tried, walked) |
| 9 | the elevator up to `s110_surfaceb`; more walls for the Baby, then the open surface with `SaveStation_004` | the same | all of it works (tried, walked) |
| 10 | up to `TG_Ridley1`. The picture goes dark, she stands beside her ship, and **Ridley** comes | below, "Ridley and the surface" | his scene plays, and he flies after her with the Baby in his hand, stomps, comes down and swipes (tried; the way there is walked, and the fight won by the buttons alone) |
| 11 | the scene `ridley4`, the credits, the scene `postcredits`, and the title screen or, the first time, a screen of its own | below, "The ending" | all of it (`ending_in_play`, `ridley_beaten_in_play`) |

Row 4's rooms lie in a line: the doors `Door011` to `Door017` follow each other.

**What the way asks for, by the map:** the Screw Attack, without which she doesn't get past row 1, and the Baby. No other single thing closes the way: not bombs, Power Bombs, missiles or her weight, each taken away alone. The map has leaks where a room touches its edge, and doesn't know how high she has to jump, so what else she needs is for whoever walks it.

**Not on the way:** 16 open tanks and two hidden ones in Area 10, four open and one hidden on the surface, a door with a shield for the Spazer Beam there, and the points for the Grapple Beam.

## On foot, up to the Queen's door

Walked on 2026-12-30, rows 1 to 5 of the way, in 10 minutes of the game's time on the build of commit d5f57c0e. She began at the elevator with what Area 9's walk ends with: 332 energy, 84 of 87 missiles, five Super Missiles, five Power Bombs, 1300 Aeion and 26 Metroids counted. Played back in one go the buttons end at the same step, in the same place, with the same energy and missiles.

**She stands before the Queen** with 362 of 399 energy, 67 missiles, all five Super Missiles and Power Bombs, 1300 Aeion and 36 Metroids counted. That is on the floor above the blocks that give way under her weight. The walk ends there: she didn't step on them.

The buttons were found by a program, stage by stage, with many tries from save states, in the fights too. So the walk shows that the level can be played through, not how hard it is for a player at the first try.

1. From the elevator to the right and up two shafts, through blocks for the Screw Attack, to `SaveStation_002`. To the left through `Door001` and `Door002` to the first Teleport Station.
2. Up on the left through more of those blocks, then all the way to the right through `Door003` and `Door004`, up, and back to the left through `Door005`. The short way up on the left is closed by a block for the Grapple Beam that can only be pulled from its other side.
3. Up through the shafts there, `Door007`, `SaveStation_001`, and up into the great cave with both recharges.
4. Through **the ball's puzzle** (below) into the upper cave, over its spikes to the left, `Door009`, the second Teleport Station and `SaveStation_003`.
5. Over the top to the right and down through blocks for the Screw Attack, over an edge and through one that gives way under her to `TG_Intro_Larva`, and from room to room to `Door017` and `SaveStation_004`.

**The ball's puzzle** in the middle of the great cave:

- Up the shaft on the left, with spikes on its walls. At its top a low passage leads to a block for bombs in the floor, and through that she falls into a closed chamber.
- The way out is another block for bombs, high in the chamber's wall with no floor before it. She climbs up to it with the Spider Ball, lays a bomb beside it, rolls out of the bomb's way along the wall, and is back and through before it is whole again.
- Behind it a long low passage to the right. A glowfly flies in it and bursts as she comes near, for 100 energy. She lured it and rolled back in time.
- Two blocks here can be pulled away with the Grapple Beam, but only from the far side: ways back, not ways in.

**The ten Metroids** fell to the Ice Beam and plain missiles.

- **Missiles:** five for each, fifty in all. They leave none behind. She went to the first with 87 and had 57 when she came to the recharge after the sixth, which filled them up. The Super Missiles weren't needed.
- **Energy:** each left some 75 energy behind, more than most of them took. She had 276 before the first one and 399 after the last, with one stop at the recharge, where she was full already.
- **Three took hold of her.** The first was let, to see it: she panicked, and was free again by a bomb that she laid as the ball, 60 energy poorer. So it went with the two others, without the panic.

**A death before the tenth is dead** brings her back to before the first room, with all of the ten alive and with what she had there (tried in the seventh one's room). The first one's scene plays again then, and the count of Metroids is still 50, not 60. The script makes a checkpoint only as she meets the first and as the tenth dies. A death after that brings her back to the last room, with all ten dead (tried).

**A save and Continue** at `SaveStation_002`, `SaveStation_001`, `SaveStation_003`, and at `SaveStation_004` after the tenth: each time she stands there with what she had, and the Metroids stay dead.

**What this way needs:**

- **The Ice Beam.** Without it the same buttons end in the first Metroid's room, where she dies.
- **Missiles**, as above, and **bombs and the Spider Ball** for the puzzle. Whether a Power Bomb does for the bombs: not tried.
- **Not** the Grapple, Wave or Spazer Beam, the Super Missiles, nor any of the four abilities for Aeion: with each of these eight alone taken from her the same buttons lead to the same end.

## On foot, from the Queen's room to the ship

Walked on 2026-12-30, rows 7 to 10 of the way, in some seven minutes of the game's time. The Queen couldn't be beaten yet, so she began at the level's own starting point behind the fight, `ST_Queen_001_Checkpoint`, with 37 Metroids counted and what the walk above ends with. Played back in one go the buttons end at the same step, in the same place, with the same energy and missiles. A program found them, as those of the walk above.

**She stands beside her ship** with 389 of 399 energy and 81 of 87 missiles, and Ridley hung in the air and did nothing then. The walk ends there. The fight from there on: [ridley.md](ridley.md), "Played with the buttons alone".

**Walked again as a test** (2026-12-31): `queen_to_title`, with `tests/world/queen_to_surface.buttons`. It begins at that same starting point, the checkpoint that the Queen's death makes, with the same things and with ten Metroids beaten, without which the valve on the way is shut. She is at the last save station after some five minutes, with all her energy, 40 of 87 missiles, and both recharges used. In three narrow places she first shoots the creatures that walk on the walls: where they stand changes from game to game, and one in her way pushes her off her jumps. `ridley.buttons` goes on from there without a new beginning: she saves, goes to the title and on with the file, beats Ridley, and the credits lead to the title. That is some 33,000 steps in one run. Nothing is given to her on the way.

1. To the left out of the Queen's room. The scene `metroidhatchlingintro` plays, and the Baby comes along.
2. Through the first wall of crystal, up to `SaveStation_005`, where she saves, and on up through two more walls.
3. Up and over to the right, through two walls that stand close together and two more, to the recharge. Then through four walls, up and to the right, to the elevator.
4. On the surface up through one wall, down through the next, and to the right along the floor through five more, some of them among thorns. The floor of the pits there hurts at every step, so she waits for the Baby before them.
5. Up through another wall and to the right through the last one to `SaveStation_004`, where she saves again.
6. Up the long shaft into the open, and over the hills to the right to `TG_Ridley1`.

**What to do at a wall:** stand still where all of it that is in the way can be seen, and the way there too. Mostly that is the floor before it. At the last wall before the elevator the Baby didn't set out from either of two places on the floor, but did when she held on under the wall as a Spider Ball. The walk does that at some of the surface's walls too; whether a floor does there wasn't tried. At the wall over the first shaft (`x` -11,465, `y` 16,577) it is enough that she aims up: that moves the picture up, and the Baby sees the blocks. The Baby needn't eat a whole wall. She goes through as soon as there is room.

**What this way needs** besides the Baby wasn't tried. The way used the Space Jump and the Spider Ball.

**Passed over:** all tanks, and the walls of crystal that aren't on the way.

## The Metroids

Ported: [larva.md](larva.md). `CMetroidAIComponent` (made at 0x369304) and its action to follow (0x285B9C). By the code:

- One **flies after her**, takes hold and **drains her**. While it does she has a panic of her own, `larvapanic`, whose event 235 (0x3593F4) gives her buttons back.
- **What frees her is a bomb.** While it drains, its life part (0x3F36DC) takes no hit but that of a bomb or a Power Bomb. The hit is noted at +0xF4, and the action lets go.
- **It is frozen by the Ice Beam** ([freezing.md](freezing.md)). The parts for that are ported.
- **Its death** (0x369788, 2,992 bytes, with 0x369BBC in it) changes the count of Metroids, sets the radar, tells the level's script and opens the doors. Its step (0x36A338) keeps the doors shut (0x3A4164). The script gives each its doors by `AddDoorToLock` and `AddSpawnPointToUnlock`.

**Its shell** has a material of its own by `FXCreateCustomMaterial` ([effects.md](effects.md)).

## The Queen

Her AI is `CQueenAIComponent`, her tunable numbers 0x789D08. Her settings, her states, what hurts her and how her attacks follow each other are ported: [queen.md](queen.md).

- **Three stages**, by how much of her life is left. Which attacks follow each other in a stage is written in **a script of her own**, `Queen.CreateComboTree`, called at 0x319CC0. 0x31BE2C (3,748 bytes) picks the next one. It also asks how many Power Bombs Samus has left.
- **Her attacks:** she walks forward and back, crushes, lunges, stamps so that the ground shakes, roars so that Samus is blown away, throws balls of plasma, and sends arcs of plasma along the floor, the ceiling and the walls. "Abuse" kinds answer someone who stays where she shouldn't, by their name.
- **What hurts her:** her head, and missiles into the open mouth (0x31E0C8). Beams and missiles have their own factors while she is staggered and while she is stunned (0x31BA20).
- **The Grapple Beam pulls at her mouth**, seen by a camera of its own, and stuns her. Then the ball can roll in, where it is hurt again and again until she spits it out by the scene `metroidqueenspit`. Ported: [queen.md](queen.md), "Her mouth".
- **Bombs and Power Bombs in there** hurt her; a Power Bomb ends in a scene of its own, `metroidqueenspitpowerbomb` (0x31D3F8). Ported: [queen.md](queen.md), "Inside her".
- **Near the end she staggers** for a last time, when little life is left (0x31B444). **A Power Bomb inside her kills her at once from then on:** the hit is made as big as the life that she has (0x31E0C8). One beside her does nothing, as before (tried).
- **The Spider Boost** has an answer of its own (`staggerspiderimpulse`). It is ported ([movement.md](movement.md#the-spider-boost)), and works while she breathes an arc ([queen.md](queen.md)). Whether the fight can be won without it: not tried.
- **Her death** (0x31D924, with 0x31DF14 in it) adds one to the count of Metroids, so that one less is left, notes whether a bomb did it (`QueenDeadByBomb`, in the section "Boss" of the board that no save keeps), and tells the script. The scene `metroidqueendeath` reads that note in an action's event 64 (0x35A604) and takes the ball out of the picture if none did.

**Samus and the Queen get simpler bodies for the fight**, as in Area 7 with the Diggernaut ([diggernaut.md](diggernaut.md)), and here too only the Gravity Suit's model and those of Fusion Mode have one: in another suit only her arm cannon is seen. That works by the script and is ported. The scripts turn it on in `LaunchQueenIntro`.

**What ported code leaves out for her:** the aim that locks (0x1203A0, 0x2A8A58).

## The Baby

It is ported, but for what it does to Ridley: [baby.md](baby.md). Its actor comes with the player, not with the level, and `SpawnBaby` turns it on in the scene's last step.

- It **follows her** around walls and through doors, plays while she stands, and jumps to a place out of the picture when Phase Drift leaves it behind.
- It **looks for walls of crystal** in the picture (0x3CDD7C), and while she stands still it flies there and eats them (0x29AD9C).
- **While she uses something** it waits beside her hand, and it rides along in an elevator.
- **In the second part of Ridley's fight** it flies to and fro behind the ship. His AI gives it his room for that.
- **Ridley's fight needs it**: it drains him.

## Ridley and the surface

**The storm** is ported, below. Of Ridley, what he is and what is there of him: [ridley.md](ridley.md).

- **The clouds** at the top (`LE_RidleyClouds`) are drawn (tried). By the level's file whoever goes into them is hurt, without being thrown; that wasn't tried.
- **Three parts of the fight.** After the first comes the scene `ridley2`, after the second `ridley3`, each after a camera of its own ([ridley.md](ridley.md), "The stages").
- **His attacks:** claws, a stamp, the tail in four ways, a landing and a take-off, balls of fire, a sweep of fire, and a grab. 0x5A2448 picks the next one by conditions.
- **The Baby drains him**, twice, seen in `ridleydrained`, in four takes for the two times and the two sides.
- **The action events** of his scenes: 165 (0x35A684), which gives his model in a scene the colors that he has, 152 (0x3591B4), which hides or shows a thing of the scenery, and 187 and 188 (0x359CA4, 0x359CE8), which say how near the camera may come, are ported.

### The storm

There are two, both a `CRidleyStormComponent` (0x6C bytes, `src/game/world/ridley_storm.h`): `LE_PreRain`, far off over the first half of the surface, and `LE_RidleyStorm` over the ship. `OnLoaded` tells each of them what its lightning is (`AddConstant`).

- **The lightning is the clouds' own.** It is a color of a material of the scenery's model `ridleystormpre` or `ridleystorm`, whose fourth number the model's own animation moves. The storm only reads that number in each step (0x39EAB8); the strongest one counts. So the rhythm is always the same: every 200 steps far off, every 600 at the ship. Each strike flashes twice.
- **It thunders** with the flash, when a strength is above 0.95 and that lightning has been quiet for a second. So of the two flashes only the first is heard. The sound is one of the files of an entity that the script names ([placed-sounds.md](placed-sounds.md)): far off at a tenth of the loudness from two places, at the ship in full from three.
- **With lights of its own** (`AddLight`) it makes these as strong as the lightning. The far one has `preray01`, the ship's has `ray03` in Ridley's scenes.
- **Without any it brightens the level:** the depth's color goes from the look's toward white, and the light from the sky toward a pale green, by the strength. That is how it is in the fight.
- **Turned off** (0x39DF48) it turns its lights off, ends its thunder and gives the level its look back. A new or a removed light gives the look back too.
- **`SetSoundEnabled`** makes it quiet: `LaunchRidleyIntro` asks for that, and the fifth take of the scene `ridley1` for the thunder again. `ResetConstants` is never called.
- **The script turns off `ray01` and `ray02`** at each change of the sub-area (`SetScenarioItemEnabledByName`), and hides or shows the storm's two models (`HideScenarioItemByName`; [scenery.md](scenery.md)). With those two lights on, the ground at the ship is burnt out to plain yellow (tried).

**Tests:** `ridley_storm` compares all of it with the original over some 10,000 drawn requests, the drawing of the thunder's file included. Stood in for: the colors, the lights, the look, the finding of an entity and the sounds. `storm_in_play`, `_2`, `_3`: the game itself. She stands at the last save station, walks into the place where Ridley's scene begins and stands by her ship; there the storm is told to be quiet, and is turned off as it flashes. Ridley's scene is still passed over, and he does nothing.

**Beside the original in the emulator** (2026-12-30), by the ship over a full round of 20 seconds: the lightning's strength, the light of the level and the sky's colors were the same to 0.01 in 95 of 100 steps, and by 0.1 off at most in one step on the steep edge of a flash. The same in pictures, between two flashes and in the middle of one. Where a bolt is drawn wasn't compared, nor the sound.

## The ending

After `ridley4` the script asks for the credits (`ShowEndGameCredits`, 0x234A08). They are a mode of the game of their own ([game-object.md](game-object.md), "CREDITS"), with the level `s020_credits` behind the names, whose script puts up 13 small scenes (`AddCreditsDiorama`, 0x231264). The names run through, some four minutes, with the scenes behind them, and at their end Samus runs and is seen as she earned it, with her time. Nothing in play leads to them yet, as Ridley can't be beaten. When they are over, `s110_surfaceb` comes back, saves the file as one whose game was finished ([saves.md](saves.md), "When the game is finished"), plays `postcredits` ([cutscenes.md](cutscenes.md)) and goes to the title screen; the first time by two messages ([menus.md](menus.md), "After the first finished game").

**What the way out needs of the fight:** Samus must be in the room `collision_camera_021` as the credits begin. After them there is no player and no start point, so no room is entered until the camera steps, and the camera still has the place that it followed last. The room that this place lies in is entered, and the script begins `postcredits` from there. With the credits begun anywhere else the surface would stand there and nothing would come. In the game itself they only begin where Ridley dies.

## The creatures

**All ported** ([ai.md](ai.md), [attacks.md](attacks.md)): autoad and the black one, autrack, bee swarm, glowfly, gravitt, gullugg with its stronger and electric kinds, gunzoo, hornoad, moheek and the one on walls, stronger moto, stronger ramulken. Most move in only after the Metroids.

## Small things

- **No scene** that a script asks for is missing from `kPlayed` in `src/game/world/cutscene.cpp`. One, `metroidqueendeathpowerbomb`, is on the cartridge, but no script asks for it.
- **Two things in the background** of Area 10, `LE_Event_1001` and `LE_Event_1002`, pass once each. Not looked at.
- **A function for scripts** that only this level's uses: `SetSafeFarPlaneFactor`. It has a camera that looks aslant see as far as any for a while ([scene.md](scene.md)).

## What is missing, in the order for making it

Each row is one hand-in that can be shown to work by itself. The sizes are what the inventory has left in the files of each piece, with what only it reaches outside. They count each class's own registration, some 0.6 KB, which isn't work, so they are a little too high. The points are guesses, by the sizes and by what the Diggernaut took.

| | what | how it shows | KB | points | after |
|---|---|---|---|---|---|
| 1 | the Metroids, first part: AI, flight, life, death with the count, the doors; the scene `intrometroidboss` | all ten can be frozen and killed, and the valve breaks | **done**, 20 with the steering | 8 | |
| 2 | the Metroids, second part: they take hold and drain her (0x285B9C, 0x284D30, 0x285124, 0x253EA8, 0x253C50), and her panic | one holds her, and a bomb frees her | **done** | 5 | 1 |
| 3 | the Queen, first part: her settings, her script's combos and the choice between them ([queen.md](queen.md)) | compared with the original | **done**, 25.4 | 5 | |
| 3b | the Queen, second part: her states and how she begins; what hurts her and how much, her staggers, what her actions tell her, that she hit Samus, the stages, her touch, the blocks that her script puts back; the scene `introqueen` ([queen.md](queen.md)) | she comes, walks, plays her combos with attacks that do nothing, is hurt and staggers | **done**, 7.0 | 5 | 3 |
| 4 | the Queen: crush, lunge and stamp ([queen.md](queen.md), "Near her") | the first two hit her, the stamp shakes her off | **done**, 0.3 | 2 | 3b |
| 5 | the Queen: the roar ([queen.md](queen.md), "Near her") | it blows her and her missiles away | **done**, 4.4 | 3 | 3b |
| 6 | the Queen: the arcs of plasma, with the list that her AI keeps of them (0x319904, 0x31A7D4) ([queen.md](queen.md), "Her arcs") | floor, ceiling and walls. Her giant bite was tried with it: it is part of 3b and hits by its action alone | **done**, 12.5 | 5 | 3b |
| 7 | the Queen: the balls of plasma ([queen.md](queen.md), "Her balls") | they fly round the room; they don't burst | **done**, 2.4 | 3 | 3b |
| 8 | the Queen: the Grapple Beam at her mouth with its camera, the stun, the ball that rolls in and what happens to it, and the scene `metroidqueenspit` ([queen.md](queen.md), "Her mouth") | in by the mouth, and out as her time is over or by a death | **done**, 10.4 | 5 | 3b |
| 8b | the Queen: what bombs, a Power Bomb and the Beam Burst do inside her (0x31B19C, 0x31D3F8), with their three ways to move there, and the scene `metroidqueenspitpowerbomb` ([queen.md](queen.md), "Inside her"). Nothing fires the Beam Burst's in there | she is hurt from inside, and lets the ball out for a Power Bomb | **done**, 5.4 | 5 | 8 |
| 9 | the Queen: the end, with the Power Bomb that kills at once, the scene of her death and event 64; the whole fight played ([queen.md](queen.md), "Her death") | she is beaten, and it is so after a save | **done**, 1.6 | 3 | 4 to 8b |
| 10 | the Spider Boost (0x33FFEC, by which a Power Bomb begins it, and which does nothing for a ball inside the Queen, so it is of this row alone; 0x33C69C, 0x341684, 0x34145C, 0x33F458) | the ball shoots off and stops at a wall ([movement.md](movement.md#the-spider-boost)): **done** | 2.4 | 3 | |
| 11 | the Baby, first part: its scene, how it is made, AI and following ([baby.md](baby.md)) | it follows her, through a door and after a Continue | **done**, some 15 | 8 | |
| 12 | the Baby, second part: the walls of crystal | the way back is open up to the elevator, and on the surface | **done**, 4.0 | 3 | 11 |
| 13 | the Baby, third part: what it does as she uses something, and behind the ship in Ridley's fight | it does so at a save station, a recharge, a Teleport Station and an elevator, and behind the ship | **done**, 3.2 | 3 | 11 |
| 14 | the storm, with its lights and clouds | the surface's script runs through; lightning, light and thunder, far off and at the ship ("The storm") | **done**, 7.0 | 5 | |
| 15 | Ridley, first part: `ridley1`, settings, AI, the two chases, his touch, what hurts him ([ridley.md](ridley.md)) | he comes, flies and is hurt | **done**, 10.1 | 8 | 14 |
| 16 | Ridley: what his attacks share and which comes next; landing, take-off, the swipes, the stomp ([ridley.md](ridley.md)) | each one hits her, and he comes to the ground | **done**, 14.5 | 5 | 15 |
| 16b | Ridley: the tail, in its four ways ([ridley.md](ridley.md), "His tail") | each one hits her | **done**, 3.5 | 3 | 16 |
| 17 | Ridley: the balls and the sweep of fire ([ridley.md](ridley.md), "His fire") | each one hits her | **done**, 6.6 | 5 | 16 |
| 18 | Ridley: the grab, and the Baby that drains him; `ridleydrained` ([ridley.md](ridley.md), "His grab", "The Baby drains him") | all four takes | **done**, 5.6 | 5 | 11, 16 |
| 19 | Ridley: the change from part to part, with the cameras, `ridley2`, `ridley3` and `ridley4`; the whole fight played | he is beaten | **done**, with the fight by the buttons alone, 3.3 and part of the AI | 3 | 16 to 18 |
| 20 | the credits, first part: the mode, the names, how START ends them ([game-object.md](game-object.md), "CREDITS") | they run through and end, and what comes next is asked for | **done**, 13.1 | 5 | |
| 20b | the credits, second part: the 13 small scenes behind the names, with the suits' packs (0x231264, 0x25D63C, 0x260F18, 0x25DDCC, 0x25F2E8, 0x25FB4C, 0x25FD58, 0x261AE0, 0x262964) | they come and go behind the names | **done**, 13.8 | 5 | 20 |
| 20c | the credits, third part: Samus at the end, with the time she took and the suits that are now to be had (0x25EA80, 0x260AC4, 0x261B14, 0x262C88, 0x5A4018) | the picture that belongs to the time | **done**, 5.8 | 3 | 20b |
| 21 | the end: saved as complete, `postcredits`, the way to the title screen | a finished game is one in the menu | **done**, 3.1 | 3 | 19, 20c |
| 22 | on foot, Area 10 up to the Queen | with a gamepad's buttons alone | **done** | 5 | 1, 2 |
| 23 | on foot, from the Queen to Ridley | the same | **done**, `queen_to_title` | 5 | 9, 12 |

**Rows 3 to 7, 9 and 15 to 19 were measured anew** (2026-12-30) without each class's registration, which was more than half of rows 3 and 4. Of row 3's 48.8 KB there are some 6 left to do for 3b, and 7.4 belong to rows 6, 8 and 9. Row 8 still has its first size.

Some 122 points in all, row 1 with it: 13 for the Metroids, 34 for the Queen, 14 for the Baby, 29 for Ridley, 16 for the ending, 16 for the rest.

**What can go side by side:** the Metroids, the Queen, the Baby, the storm with Ridley and the credits don't wait for each other. The levels' own starting points lead to each of them.
