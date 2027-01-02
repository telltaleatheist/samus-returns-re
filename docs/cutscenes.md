# Cutscenes

A cutscene is one take or more, each a file (`.bmscu`) that names the next. The game has 120 takes in 50 cutscenes. Ours plays those listed in `kPlayed` (below), which are all that a script asks for. Three are on the cartridge and nothing names them: `metroidqueendeathpowerbomb`, `intromanicminerbotchaseph` and `tunel`. One that isn't listed would be passed over at once, as the original
does with one that the player skips: they run to their end in one step and nothing is seen of them. So their scripts are called, what their actors do is done, and Samus and the creatures stand where the scene leaves them.

One switch, `g_plays_takes`, says whether any has a cast; it is on, and a test can turn it off: then only the scripts are called. The cutscenes listed in `kPlayed` (`cutscene.cpp`) play, each with all of its takes: ours has all that is in them.

Ours: `src/game/world/cutscene.h`; the scene itself is `take_scene.cpp`. The reading of the file is in `src/game/world/level_loading_steps.cpp`, `read_take`.

## The file

"MSCU" and four bytes, then eight texts, each up to a 0. Then come numbers, and what the scene is made of (0x1761BC, 8.1 KB).

| text | kept at | what it is | takes with one |
|---:|---|---|---:|
| 1 | +0x30 | its category | 120 |
| 2 | +0x68 | the next take | 70 |
| 3, 4 | +0x7C, +0x90 | not known; the start tells the renderer of them | 1, 1 |
| 5 | +0xA4 | a script's function, called as it starts | 35 |
| 6 | +0xB8 | the same, as it ends | 37 |
| 7 | +0xCC | the same, as it is skipped | 7 |
| 8 | +0xE0 | the same, once no other take follows | 1 |

After the texts come a byte (+0x108), and **a byte that says whether the take can be skipped** (+0x109, 0x59C40C).

Then a byte (the picture is drawn from where the camera is, +0x208), three floats (where the scene is, +0x10C), a byte that the reader sets to 0, three floats (where it is heard from, +0x148) and two bytes (+0x12C: its actors' effects
begin off; +0x12D: their materials begin with their files' colors, or, of a model whose materials move, those movements at their first frame, 0x1D7958), and **its actors**: a count, and for each of them who plays it, a byte, **whom of the game it stands for** (none for most), whether that one is made for the take, the
action that one has afterwards, the joint of the actor where it is then, and a number: the frame of that action in which it begins. When the actor is seen isn't in this file: its own action says it, by the tag "Cutscene Actor" (0x176928), with the first frame, the last, and whether the one that it stands for is seen afterwards. The byte says who is the main one, by whose action the take goes; without it the first is.

After the actors come the camera's file; a count, and what of the level is there only while the take plays; a count, and two texts for each, which no take has. The file may end after that. Else three floats follow: how the camera comes (+0x138, +0x134) and for how long before the end it goes
back (+0x130), -1 for each that isn't said; and five bytes: three about the music and the sounds as it is skipped (+0x1A4; [below](#what-is-heard)), whether the picture comes back by itself after a skip (+0x1A7), and one that keeps the drawer's slanted view (+0x158), a yes when it isn't said.

**In all 120 takes:** 298 actors. 98 stand for someone. For 20 that someone is made for the take; 83 have a number that isn't below 0, 3 of them above it. 5 takes have something of the level, a light each, turned on while they play, 7 are elsewhere than at 0, and 25 name no main actor.

**The cast** is in the pack's twin. A file (`.bcut`) says for each of the cast which take has it do which action, by a number. Each has an actor file of its own beside the takes; its class is named `<who>_CUTSCENE_<cutscene>`. They get the common animation tree
(`system/animtrees/base.bmsat`), are in none of the entities' lists, and stay as long as the sub-area has the cutscene. In ours they stay from take to take until the cutscene is over: a sound that one began goes on in the next take, where the same one ends it. The camera's file, the animations and the sounds are in the main pack.

**Its pack** is `packs/cutscenes/<name>.pkg`: the file's name, or without its last two letters, or without its last three (0x19C5C8). A sub-area brings the packs of its cutscenes along ([sub-areas.md](sub-areas.md)), locked; ours opens one
to read the take. It is open again, and its twin if it is still there, from a take's beginning to its end (0x19CBA0; +0x168 and +0x17C of the take): some of what an action shows once, by event 114, is only read then. The original has the takes of a sub-area loaded before (0x163048), and nothing plays for one that isn't; it deletes them as the sub-area's files go (0x184680).
A file of one cutscene is so there for the others too, and some count on it: the Baby that drains Ridley has its model and three sounds in the packs of his other scenes alone. So ours opens all of the sub-area's cutscene packs while a cast is made.
In ours a take, its cast and their files are there from its beginning to its end. A pack with an open file can't go: it would be told to again at every edge, and each crossing would be a faded one.

## How one begins

A script's `Game.LaunchCutscene` (0x22C964) asks the manager at `*0x76F320` (0x162A1C). While the player's life is at 0 nothing happens. Otherwise, at once (0x182740):

1. the take's start script (in 0x1BA3F4). Then its actors (0x1EB080): one that stands for "Samus" has her play from here on, room or not, and one for "morphball" the ball (`change_player_for`). **She may count on it:** the script of the
   Scan Pulse takes all Aeion from her, and its room with it; only as she comes back from being the ball does she have room for 1000 again (0x3BC130), which the message then fills;
2. for the first take only, each part of the player is told that input ends (table +0x60, 0x1B9C24);
3. `guicallbacks.OnCutsceneStarted`, with the take's file.

## How a take plays

**It begins** (0x1BA3F4). The camera sees from 10 to 50,000, and the controller `ANIMATED` ([scene.md](scene.md)) gets the file, which it follows only as the take says. The world's own light is off, and what of the level the take names is turned on (0x1B7A8C). Whom an actor stands for isn't seen from here on, is put at once where the take ends
(below), and its AI and its movement stop, but for Samus's. Each actor plays its action from the start. If the picture is dark it comes back.

**Each step** (0x1BAB74) the time goes on, by the main actor's action and its tag "Anim Speed". The main actor takes a step, then the others, set to the same time; then the camera. When the action has no frame left the take is over.

**Who else takes steps** is up to the scripts: the entities stand still, but for those given to `Game.AddEntityToUpdateInCutscene` (0x183958), until `RemoveEntityToUpdateInCutscene` (0x162928). One that is given while a take plays joins from the take's next step on.

**Bombs and missiles** that are in the level as the first take begins (0x182740) are given to it in the same way (0x1BB5A0), so they go on in the scene: the flash of a Power Bomb (0x347718) rises for about a second, passes again in half a second once the wave is as far as it goes (0x347AF4), and the bomb is gone. Only if the
camera is there at once (+0x138 below 0) and the picture is dark, or the fade (+0x75C of the game object) still runs, are they deleted (0x1BB220), and her shots with them (0x1A5664). The scenario has the chain of them (+0x544): each enters it as it comes into the level (0x2A5410, 0x2F45FC) and leaves it with it (0x2E3028).

**The ear** is between the camera and what it looks at: at first as far before that as the take says, then always at the same share of the way, but no nearer and no farther than two more numbers say (below 0: they don't count). As a take ends whose name has "cutscenes/cs" in it, the ear goes to 0, 0, 0 (0x1761BC, 0x13FFB4). The cartridge has none: the one name in the program is `cs00_intromse`, of an opening (0x2DA0E4) whose file isn't there.

**Where someone stands at the end** (0x1FA324). A joint of the actor at the end of the take's last frame says where, and which way: the one that it stands for is put so that its own joint, in the action it has afterwards, is there. It is only turned about its height: when the actor leans to a side, the joint is a little off,
as with the Gullugg of the lesson about the melee counter. So the first Alpha fight begins with Samus 11 blocks farther on than where she walked into it, and with the creature 6 blocks from her.

**When an actor is there** its own action says, by the tag "Cutscene Actor": from the tag's first frame, until the frame *after* its last (0x1EAFA0, at 0x1EB060). Then the one that it stands for is seen again and goes on by itself. Five of the actors have the tag, all of them Samus's, and in each its last frame is the action's: so she is herself again only as the take is over.
That matters for a skip, which goes to the frame before the last in one long step: she is still her actor in it, and takes no step of her own.

**It ends** (0x13FFB4): what of the level it had turned on is off again, whatever it was before, and the camera has its own values again and goes back in the time that the take says, or at once. The actors are gone, and those they stood for are seen again and can be moved.

**The seal's:** 510 frames, with Samus alone. The camera is there at once, looks at her, goes to the seal and is with her again; it goes back to the level's in 2 seconds. In frame 308 her actor calls `Usable.Discover` for the seal (kind 234 of what an action sets off, [animation-trees.md](animation-trees.md)).
She ends at 9917 by her body's joint, 332 to the left of the middle of the trigger that began it.

**Six more are played** ([animation-trees.md](animation-trees.md) has the kinds of events they need: 57, 80 and 81). In all of them Samus is the only actor, nothing of the level is turned on for them, and she can be moved after them:

| scene | begins by | frames | the camera | may be skipped |
|---|---|---|---|---|
| `firstchozostatue` | the first level's script, `LaunchFirstTimeChozoStatuePresentation` | 395 | there at once, from the dark; back in 2 seconds | yes |
| `introspenergystatue` | the same script, `LaunchFirstTimeBestowalStatuePresentation` | 360 | there at once; back in 2 | yes |
| `introteleporter` | the same script, `LaunchIntroTeleporterCutscene` | 400 | comes in 1.5 seconds; back in 1.5 | yes |
| `brokenchozostatue`, two takes | `s050_area5`, `LaunchFirstTimeBrokenChozoStatuePresentation` | 75 and 350 | there at once; back in 2 | yes |
| `area2cam` | `s028_area2c`, `LaunchAreaPresentation` | 270 | there at once; back in 1 | no |
| `area3cam` | `s030_area3`, `LaunchAreaPresentation` | 280 | there at once; back in 2 | no |

In the second Samus herself stands there until her actor comes in frame 30, and in the third in frame 130: her actor's action says so with its tag "Cutscene Actor". She is herself again once the take is over. The second also hides and shows its actor by the events 81 and 80, in the same frames.

**The arrival** (`planetarrival`), which the first level's script begins as a new game's level is there (`LaunchPlanetArrival`), and which may be skipped once it was seen. The camera is there at once in each take, and goes back in 2 seconds after the last:

| take | frames | who acts | what else |
|---|---|---|---|
| 10 | 730 | the planet, the small ship | the look `CSPlanetArrivalTake01`, four lights of space, drawn from where the camera is; dark at its end |
| 20 | 200 | the ship, clouds | the look `space`, from frame 30 on the sub-area's again; dark at its end |
| 30 | 295 | the ship, for the level's own | the landing |
| 31 | 235 | Samus | she comes up on the ship and stands there, at -9344.6; the ship is the level's own |

A look is one of the level's surroundings by name ([graphics.md](graphics.md)). Kind 239 of what an action sets off goes to one, and 238 back to the sub-area's (0x35A3D8, 0x35A304), both in the time that the look says; a skip goes back to it at once (0x59CAC0).
**What is heard:** the landing has music of its own, and the level's surroundings are silent until Samus stands on the ship. The engine is heard from the second take on, until the ship is down (55). Samus herself is shown once more by the level's start (0x12FEEC) while the first take plays; the camera is far from her.

**The Scan Pulse** (`scaningpulse`), 117 frames, begun by the first level's script (`LaunchSpecialEnergyCutscene`) as she takes the ability; it can't be skipped. The camera comes in 0.7 seconds and goes back in 1.5. The statue's actor stands for the level's own. The ball, which stands for nobody, is seen in the statue's mouth until frame 29, and
Samus's actor from then on: event 85 shows or hides the model of whose animation it is (0x3A8B74, in "Visible"). In frame 70 a glow over her and a burst are shown once, out of the scene's own pack. Then the level's camera has her again, and the ability's message comes.
**What is heard:** 68 and 82 end the music (0x172CA4), and 244 the surroundings. The level's music comes back after the ability's page, by `guicallbacks`. The surroundings don't, until she comes to a place with others: the scene has no 237, and no script on the cartridge names `PlayCurrentEnvironmentSound`. Not heard on a 3DS.

**The Lightning Armor and the Beam Burst** (`energyshield` in `s028_area2c`, `energywave` in `s030_area3`) are the same scene as the Scan Pulse's at two more statues: 117 frames, begun by the level's function of the same name, the ball until frame 29 and then she, the camera in 0.7 seconds and back in 1.5, no skip, and the surroundings end. Only the light has the color of the ability, and in the Lightning Armor's
the ball stands for the game's own. That changes nothing, as the main actor, Samus, is bound last (`Take::cast_comes`): she is no ball after it, however she came.
**The Phase Drift** (`phasedisplacement` in `s060_area6`) is once more the same, with the numbers of the Beam Burst's and the cast of the Lightning Armor's.

**The first larva** (`intrometroidlarvasurface`), 775 frames, begun by the script as Samus comes through `Door009` (`LaunchIntroMetroidLarvaSurfacePresentation`); it can't be skipped. The camera is there at once and goes back in 1.5 seconds. Samus stands for the player; the larva and the Hornoad stand for nobody.
She looks at what her suit shows her, the camera goes down through the rock, and the larva, hidden from frame 1 on (event 81) and seen from frame 310 (80), takes its prey, whose colors go. From frame 660 the picture goes dark, and in 681 it comes back to her (56, 57).
Meanwhile the script has the sign for a Metroid nearby blink slowly on the lower screen (`MetroidRadarForceStateOnBegin` 0x243CF8, `MetroidRadarForceStateOnEnd` 0x240D48; [radar.md](radar.md)).

**The first Alpha** (`introalpha`), begun by its trigger `TG_Intro_Alpha` as Samus rolls into the room, and skippable once it was seen. The camera comes in 0.7 seconds, and goes back in one:

| take | frames | who acts |
|---|---|---|
| 01 | 175 | Samus, for the ball: she stands up from it. The larva, for nobody, stops and turns to stone |
| 02 | 97 | Samus |
| 03 | 225 | Samus; the shell of the larva, for nobody, until frame 165; and the Alpha that comes out of it, for the one that `SP_Alpha_001` makes |

From the trigger on the picture is never dark. The last take leaves Samus and the Alpha where the fight begins.
What is heard (45, 55, 67, 68, 82, 232): [below](#what-is-heard).

**The lesson about the melee counter** (`meleetuto`), begun by the script as Samus comes through `Door001` (`LaunchMeleeTutoCutscene`); it can't be skipped. The camera is there at once. Samus and the Gullugg, for the one that `Gullugg_002` made, are seen in all three takes:

| take | frames | what |
|---|---|---|
| 01 | 174, in 178 steps as its last part is slower | the Gullugg comes, and dives at her |
| 02 | 108, again and again | the time stands almost still, and message 5 of the tutorials names the button ([tutorials.md](tutorials.md)) |
| 03 | 5 | the blow |

**It waits for the player's blow.** Kind 47 of what an action sets off (0x357E5C) names one of the player's actions and a function of the scripts, in the last frame of the first take and again in the second (0x2ED5F0). From then on the manager listens for A, B, X and Y itself, as Samus hears nothing meanwhile. As soon as the button is pressed that the layout has for the action (0x59FF40), it calls the function and listens no more (0x2ECE90).
The function asks for the third take (`Game.ChangeCutscene`, 0x22C400, 0x2ECE3C): the one that plays is over at once, and that one is next. In ours it is whatever the player has on that button, keyboard or gamepad.
**After it** (`Game.OnMeleeTutorial`, 0x22DB04) she aims at the Gullugg with a full charge, which stays 0.8 seconds in place of 0.4, the game is slow for a third of a second and the camera shakes, as after another blow in time.
The level's music is held meanwhile (233, 0x365BCC, of whose three switches only that one is on here).

**The Teleport Station of Area 1** (`introteleporterarea01`), begun by its trigger `TG_Intro_TeleporterArea01` as Samus comes into the room, and skippable once it was seen. The camera comes in 0.7 seconds and goes back in 2:

| take | frames | what |
|---|---|---|
| 01 | 265 | Samus walks up to the station, and the picture goes dark |
| 02 | 135 | another station, in a room of its own that nobody can get to, with other surroundings (239): the station and its platform are actors, for nobody |
| 03 | 70 | her surroundings again, and Samus beside her station |

In frame 160 of the first take her actor calls `Usable.Discover` for the station (234): from then on she knows it. In the second take Samus's own actor stays at her station, 23,000 away, so it isn't in the picture, by the files.
What is heard (45, 55): [below](#what-is-heard).

**The first Gamma** (`introgamma`), 544 frames, begun by the script as Samus comes through `Door010` (`LaunchFirstTimeGammaPresentation`), and skippable once it was seen. The camera is there at once and goes back in half a second. Samus stands for the player, and the Gamma for the one that `SP_Gamma_001` makes. The shell of the Alpha and a light stand for nobody.
Samus looks at the shell, which burns away and is gone from frame 400 on (85); then the Gamma comes to her. From frame 373 to 440 a light of the level, off otherwise, is on (246) and flickers: it is as strong as the first color of the light actor's material is opaque, and that color moves (247). In frame 406 a line of script names the boss to the camera (242, `Game.SetCameraEnemy`).
It has a piece of music of its own, which the fight's follows. That call tells the music which kind of boss is fought (0x22CF94, 0x26DAE0): [audio.md](audio.md), "What goes on".

**The Varia Suit** (`variasuit`), five takes of 136, 43, 36, 36 and 147 frames, begun by the script as she takes the suit ([items.md](items.md), "A suit"), and skippable once it was seen. The camera is there at once in each, and goes back at once. Samus is the only one in it who stands for somebody: in the first take in her first suit, out of which the light breaks, and from the second on in the new one.
The picture comes from white, goes to white at the end of the first take and comes back in the second: that is no fade of the screen but an actor, `planefade`, a sheet before the camera whose color goes (163). At the end of the last take the picture is dark (56), and she stands at -2300, looking to the left.
Its long file (67) lies over the level's music and surroundings, which go on.

**The Gravity Suit** (`gravitysuit` in `s067_area6c`) is the same scene in another place, take by take as long; in the first take she wears the Varia Suit. It ends at -6900.

**The Diggernaut** (`intromanicminerbotarea3`), 530 frames, begun by the script of `s033_area3b` as the plate comes off that Samus pulls with the Grapple Beam (`LaunchMinerBotDemolishCutscene`), and skippable once it was seen. The camera comes in a second and goes back in one. Samus stands for the player, the machine and the rock for nobody:
the level's own two are turned off by the script before, for good. She is herself until frame 75. The machine comes through the rock, looks at her with its red eye and goes. Then the way to the right is open.
The script also holds the level's music: the room's goes on, though it has another from then on, until she leaves the room.
**It is a black shape on purpose.** The scene has a model of its own for the machine, not the one of the boss, and the picture on that model's body is black all over; the one on its drills is very dark. No action in the scene lights it: only its eye gets a color, red, from frame 173 on (162, 163). No light of the level reaches it or Samus there, whose suit has its usual colors, and the scene names none.

**The Diggernaut's chase** ([area4.md](area4.md)) has two, both begun by the script of `s050_area5`. In `intromanicminerbotchase` (`LaunchManicMinerBotChase`) Samus hears it, turns and sees its eye in the dark, and the chase begins as it ends.
In `manicminerbotchaseend` the machine comes after her once more, gets stuck, bursts and is gone, and a sphere is left on the floor; she is a ball on her ledge as it ends. The machine of the chase is no longer there then.

**The first Zeta** (`introzeta`), two takes, 506 steps in all, begun by the script of `s050_area5` as Samus comes into its room. She finds what is left of a Gamma, and in the second take the Zeta stands over her. It is the level's own that is seen, from then on, and both stay where the scene leaves them. What isn't there is the sign for a Metroid nearby, which the scene's script holds for as long.

**The Omega** (`introomega`), 348 steps, begun by the script of `s070_area7` as Samus comes into its room. She walks in and finds it standing there. It is the level's own that is seen, and the fight begins as the scene ends.

**The sphere in the upper west of Area 7** (`manicminerbotstealorb`), 439 steps, begun by the level's script the first time that Samus comes through `Door012`, and skippable once it was seen. The camera is there at once and goes back in a second. Samus stands for the player; the machine, the sphere and the sand stand for nobody.
A statue holds a sphere. The Diggernaut, behind the windows, draws it in with its vortex and drives on to the left. As with the machine's other scenes nothing of the level itself is in it: the statue stays, and no sphere of the level's is taken away. The script notes that it was seen, before it begins, and has the map take back the sphere's sign as it ends.
The sign's item is `ITEM_FAKE_POWER_BOMB`, which no script or actor of the game names: the real one lies where the machine is beaten. The take names a function of the scripts for its beginning that the level doesn't have.

**The Diggernaut's fight** (`manicminerbotfinalbattle`), five takes, 971 steps in all, begun by the script of `s070_area7` as Samus comes through `DoorManicMinerBot`, and skippable. She comes in and the door shuts behind her, the lights of the machine come on in the dark, and it steps forward. An actor stands for it until the last take; as that begins, after 752 steps, the script turns on the level's own, which is seen from then on, and the fight begins as the scene ends.

**The Diggernaut's death** (`manicminerbotdeath`), one take, 879 steps, begun by the machine's own script as it dies. It bursts, sparks and falls with its arm through the wall; a sphere rolls out of it, and Samus shoots at what still glows. She stands beside the sphere as it ends. What comes then is in [diggernaut.md](diggernaut.md), "Its end".

**The first Metroid of Area 10** (`intrometroidboss`), 267 steps, begun by the script of `s100_area10` as Samus comes through `TG_Intro_Larva`. She walks in, and the Metroid hangs there in the dark. As it ends the first of the level's ten is there ([larva.md](larva.md)).

**The Queen** (`introqueen`), three takes, 568 steps in all, begun by the script of `s100_area10` as Samus comes into her room once all ten Metroids are dead. Meanwhile the script has the real Queen made, unseen; as it ends she is there and the fight's camera is on ([queen.md](queen.md)).

**Spat out by the Queen** (`metroidqueenspit`), begun by the same script when the ball was inside her for too long or its bombs did enough, and `metroidqueenspitpowerbomb` for a Power Bomb. As either ends Samus stands before her and the fight goes on.

**The Queen's death** (`metroidqueendeath`), 528 steps, begun by the same script as she dies. She rears up, bursts and dissolves, and Samus stands before what is left. If a bomb or a Power Bomb killed her the ball flies out of her mouth first; an action's event 64 (0x35A604) hides it if none did.

**Ridley comes** (`ridley1`), 621 steps, begun by the script of `s110_surfaceb` through `TG_Ridley1`. Samus and the Baby reach her ship, he drops out of the storm, and he has the Baby. As it ends he is there with it in his hand, and the fight's camera is on ([ridley.md](ridley.md)). By event 152 it hides two things of the scenery for a while, and shows the storm's two models.

**From stage to stage of Ridley's fight** (`ridley2`, `ridley3`): sixteen takes in some 1,170 steps and thirteen in some 810, begun by the script of `s110_surfaceb` once his camera has shown the new stage. **His end** (`ridley4`): seven takes in some 1,500 steps, on the ground, in the ship and in space; its end asks for the credits. All in [ridley.md](ridley.md), "The stages" and "His death".

**A scene that is launched ends slow motion** at once (0x162A1C), whatever had begun it.

**The Baby drains Ridley** (`ridleydrained`), four takes of some 127 steps, of which one plays: the first or the second time, she to his left or his right. Begun by the script of `s110_surfaceb` as his action's event 94 asks for it ([ridley.md](ridley.md), "The Baby drains him"). By event 165 his model in it has the colors for the life that he has lost.

**After the credits** (`postcredits`), one take of some 930 steps. A creature of the surface finds what is left of Ridley, and something comes of it. It is the only scene with no player in the level: the script begins it as the camera enters the room ([area10.md](area10.md), "The ending"), in the middle of the camera's own step. So the controller that had just been given the camera has lost it to the scene's as it goes on; the original looks for that (0x24CF88), and ours does. The take can be skipped as any other.

**An action's event 140** gives a boss's model in the scene the colors for its life (0x35A700; [alpha.md](alpha.md#its-colors-by-its-life)). Only the two scenes in which the Queen spits the ball out have it.
166 is a list of frames at which the time stands. A cutscene that needs it can't play before it is ported.

**In a wider picture** nobody was found standing beside the original's edges, waiting to come in. Mostly someone is seen 1 to 10 frames sooner or later (the seal's: 3). The longest: a part of the last Ridley's planet 84 frames and of its rays 50, the wall in the digger's death 23. Counted by joints, not by what is
drawn. Whether what is behind the scene reaches to the new edges: not checked.

The manager steps (0x2EDC8C) in INGAME before the entities, which stand still while one plays, and in MAINMENU, CUTSCENE and LOADING.

## How one is skipped

**When it may be** (0x2ED658): the take's byte says so, and the player has seen it before, by the blackboard's section `PlayedCutscenes`; a mark in the profile (0x26E080, `GAME_COMPLETED` in the section `SETTINGS`) lifts the second. 20 of the 120 takes say no.
Of the scenes up to the end of Area 1 and the Varia Suit: the arrival, the first seal, the first Alpha, the first Gamma, the Teleport Stations and the Varia Suit may be skipped; the first larva, the lesson about the melee counter and the Scan Pulse may not.

**It takes START twice.** The pause menu asks as START is pressed in its state 1, while the HUD is to follow (+0x24C1; 0x488C30), and the mode CUTSCENE by itself (0x2A6570). The first press shows "press START to skip" for 2 seconds (+0xC40 of the manager, +0x2594 of the menu); when the next take begins within them, the seconds are over at once but the text stays, and the next press asks anew (0x162AA0);
a second one in that time begins the skip (+0xC38). While the picture goes dark, for 0.6 seconds (+0xC3C), a third does nothing, and the scene stands still.

**Only a take can be skipped so.** What the game shows without the manager isn't one, and START does nothing about it: a Metroid's death and its DNA, an item that is taken, the short scenes in which the camera goes around a thing.

**In ours it is the same** for one that is played. A take that isn't played is passed over in the step after its launch, before a button could be pressed. What it leaves behind is what a skip leaves, but for "What stays different" below.

**What happens** (0x2ECAD4): the picture goes dark. Then in one step, for each take in turn as long as they can be skipped:

1. the take's skip script, and the take runs to its end (0x59CAC0) in two steps: to the frame before its last, and past it. Of what its actors set off on the way comes only what isn't said to be sure or an action's end;
2. **its mark**: a yes under the file's name in `PlayedCutscenes`, in the blackboard of the game and in that of the checkpoint (0x2ECE90, 0x6A4F40). A lock on the blackboard doesn't keep it out;
3. the take is taken down: the camera has its own values again and the actors are let go (0x13FFB4);
4. its end script;
5. the next take begins, as above. Without one (0x2ED96C) the player's parts are told that input goes on (table +0x64, 0x592EBC), and `guicallbacks.OnCutsceneFinished` is called;
6. without a next one, its last script.

While all this goes on no fade can begin (+0xC44), a script's neither. In the end the picture comes back in half a second (0x15C8F8), if each of the takes says so (+0x1A7). `Game.IsCutscenePlaying` (0x232AF8) says no while an end script is called, though another take is to follow.

**Of one that isn't played ours does the same**, for all takes and without the dark, in the first step after the launch in INGAME, MAINMENU or CUTSCENE: `Cutscenes::pass_over`, and `Take::pass` for its cast. One that can't be skipped runs to its end too, and there everything that its actors set off comes. In LOADING it waits, as a player can't skip there. The scripts of a take that can be skipped begin no fade here either. If the picture is dark then, it comes back as there; also when a fade in only waits, after a take that can't be skipped. The original's would have come while the take plays; a message that the last script opens would stop it here, and be read in the dark, as the one after the larva's cutscene. The log names each take once.

**What a take's actors call** by their animations comes on the way: so the Teleport Station of Area 1 is found (`Usable.Discover`, in the first of the three takes, `introteleporterarea0101`), and the first level's seal.

## A room for a cutscene

`collision_camera_056` of `s010_area1` is a set. The nearest other room ends 3,800 below it, no actor of the level is in it, and of all packed files only the level's own name it. Its surroundings are the preset `default`, whose fog, and with it what the picture is cleared to, is a bright cyan.
The one thing that shows it is the second take of `introteleporterarea01`: its camera stands at -17292, 10096 and comes nearer, from 1441 to 912. **The room's right end and its upper edge have no scenery, so the cyan is seen there, but not from that camera**, in the 3DS's view or in the wider one. It was looked at with that cutscene switched on for a try.

## What stays different

Of one that is played:

- **The rumble** that its file names is missing. The original has none either ([left-out.md](left-out.md)).
- **Its cast is made as it begins**, not as the sub-area comes.
- What no take of ours needs is left out, and named at the code: that nothing of the level is seen, layers and lights of the scene, the frames at which time stands, and how whoever an actor stands for is let go before the end (+0x1C). So is that in the mode CUTSCENE the camera never eases.
- **Around a skip** these are left out: that a script can let the player skip what wasn't seen (+0xC45 of the manager, `SetForceSkipCutscenes` 0x23AF00), what START does while a test of the intro runs (+0x1379 of the game object), the rumble that ends with it (0x523120), and a voice with its text (0x37FEE8), as nothing in the files begins one (175).
- **Where the scene's camera is**, which way it looks and how wide it sees isn't kept (+0x60 to +0x78 of the manager). In the original only three functions of the scripts ask for it, and no script calls them.

Of one that is passed over:

- **Takes that can't be skipped are passed over too.** The original would play them. Their skip script isn't called; none of them has one.
- **A take without its cast**, as its files can't be had, moves nobody: only its scripts are called.
- **The camera** needs nothing: its values are put back in the original too. Not seen or heard: the fade to black before, the effects, the sounds, and music and long files that end by themselves. Music that repeats is begun, as it is meant for what comes after.
- **The player's parts** that are told: ours tells the input part (0x2D7FC8, 0x2D8144), the aim (0x2A0B80) and the abilities (0x3054FC, 0x305BB0). Her gun part ends the charge (0x2AA260) and the Screw Attack (0x34C198), and the Grapple Beam is gone at once (0x2C753C). Her life (0x3832F8) ends the flashing after a hit, and with it the time in which nothing hurts her.

## What is heard

Besides the sounds of its actors (0, 45), what an action sets off (0x357854):

| kind | what |
|---|---|
| 55 | a sound of the actor's ends, by its file: over "Fade Out Time", and only after "Stop In Time" |
| 67 | music: a piece by its name in the game's list, or a file if the text has `.wav` in it, as important as an event. What plays waits, and goes on after it. All 16 on the cartridge name a piece |
| 68, 82 | the music ends, at once or in so many seconds, and what waits comes |
| 244 | whatever is heard among the surroundings ends in so many seconds, also at once |
| 245 | a file begins among the surroundings |
| 233, 237 | the level's music and surroundings are held; the surroundings begin again |

245 is only in the scene after the credits and in one more with the ship.

**Each step** of a take the level's placed sounds are stepped after the ear is placed (0x1D8048), as nothing else steps them meanwhile.

**As the last take ends** whatever was asked for and isn't heard yet is dropped (0x1511E0). The actors' sounds end with them.

**A skip** ends the sounds, but music only if the take says so (+0x1A5, in half a second); none of the 120 does. So the long file of the Varia Suit goes on after a skip until it is over, also in the original. Of the other two switches one (+0x1A6, a yes in all) is asked for and does nothing; nobody was found who asks for the first.

## Tests

- `cutscenes_in_play`: Samus walks to the first seal, its cutscene begins by the level's script and plays to its end. Checked: who is seen, the frame in which the seal is found, that only the seal takes steps, that the camera never jumps, where she stands, and that she can walk after it. Then that the scene's pack goes with the seal's room, and that a crossing where no files change is a smooth one after it.
- `cutscene_skips_in_play`: the same scene once more: unseen, when START does nothing; seen, with START pressed once; and skipped early, in the middle and in its last frame. After each her place, the camera, who steers it, the seal, both marks, the fade, the drawer, the menu and whether she hears the player are as after
  the whole scene, and START opens the pause menu after a skip. Also where the text lies in our view.
- `ingame_menu_of_the_dump`: that text, as it is made, comes and goes, against the original.
- `cutscene_takes`: made-up files, whole and cut short, are read by the original and by ours, and the ear is compared at drawn places. Of the actors only that they are passed by. `callbacks`: kind 234.
- `take_scene`: a take begins, steps, puts whom an actor stands for where that one ends, hands over, is skipped and ends, with one to three actors that stand for someone, for nobody or for Samus. What is left behind, who is seen,
  turned on or held, and all that is told to the parts, the camera and the scripts on the way, in its order, runs beside the original's. The parts themselves are stood in for.
- `cutscene_play`: takes that follow one another are launched, end, are changed for another, asked about and skipped, with scripts at their ends that may launch one more, a player who is dead or not there and weapons in flight. All
  that is called, in its order, and what the manager keeps run beside the original's; the takes' scenes, the fades, the sounds and the player's parts are stood in for.
- `cutscene_waits`: who takes steps while a cutscene plays, who joins or leaves meanwhile or goes for good, also in another's step, and the wait for the player's blow: which button ends it, and what it calls, run beside the original's.
- `level_start`: 200 made-up cutscenes of one to four takes, launched by a script and passed over, with and without a player, dead or alive, with scripts that are missing or fail. Compared are the order of all scripts, what each finds in the blackboard and whether a cutscene plays then, and both sections. Every call
  of the original's functions that isn't about scripts, marks or the next take is stood in for.
- `teleporter_in_play`: the seal is found by its cutscene. `plants_in_play`: so is the Teleport Station of Area 1, as Samus comes into its room.
- `simple_scenes_in_play`: the six of the table above, each in its own level, begun by the level's script's function: how long each takes, who is seen in every step, where she ends, that the level's camera has her again, her energy and missiles, and that she can walk. The Scan Pulse too: when the ball is seen and when she, and that the two effects of frame 70 are there. In the first also the kinds 56, 79, 80 and 81, asked of the actor. `callbacks`: the same kinds against the original, but for the actor by name (0x59C930).
- `creature_scenes_in_play`: those with creatures, begun by the level's script: how long each take is, in which steps each actor is seen, that nobody is seen beside the actor who stands for them, the dark, where she stands, and that she can walk after it. The lesson is played twice: by the gamepad, late and after another button that does nothing, and by the keyboard. Its message names the button.
- `area_scenes_in_play`: that of the Teleport Station: how long each take is, in which steps each actor is seen, the surroundings of each take, that she knows the station after it and not before, and where she stands. That of the first Gamma: who is seen when, when the light of the level is on and that it flickers, and where she stands; then once more, skipped with the light on, which goes by nobody afterwards. `varia_suit_in_play` sees that of the Varia Suit, and `gravity_suit_in_play` that of the Gravity Suit, whole and then skipped.
- `ability_statues_in_play`: those of the Lightning Armor, the Beam Burst and the Phase Drift, begun by taking the ability: who is seen when, where she stands by the files, and the message after it.
- `digger_seen_in_play`: the Diggernaut's: Samus pulls the plate off, the scene is seen whole, she stands where the files say, the room's music goes on until she walks out to the right, and the rock is gone when the level is loaded again. Then it is skipped, once her actor is there: she must stay on the floor.
- `orb_scene_in_play`: that of the sphere in Area 7. She breaks the door's shield and walks through, and the scene is seen whole: how long it is, who is seen, its three long sounds, where she stands by the last key of her actor's animation, and that the sign is gone from the map. Then through the door again, and once more after a save and Continue: nothing comes. Then it is skipped in the middle.
- `diggernaut_chase_in_play`: both scenes of the Diggernaut's chase, seen whole, with the chase between them.
- `diggernaut_in_play`: the scene before the Diggernaut's fight, seen whole, and the fight that begins with its end ([diggernaut.md](diggernaut.md)).
- `ending_in_play`: the one after the credits, twice: that it plays whole, on the surface, without a player and a HUD.
- `scene_ends_in_play`: six cutscenes of the first level, all of them played: after each Samus, and the creature that an actor stands for, are where the files say. That was worked out apart, by the last frame of the actor's animation and the joints of its model.
- `arrival_in_play`: the arrival is seen whole: how long each take is, who is seen, the looks, the lights of space and the dark between; Samus stands on the ship after it and can walk. Then it is seen again and skipped with START.
- `callbacks`: kind 55 on both, made up and all of the cartridge's. `level_music`: 67, 68, 82, 233, 237, 244 and 245 on both, with the music and the surroundings of a level. `cutscene_takes`: the switch for the music.
- `scene_sounds_in_play`: which files are open during the arrival, the first Alpha's and the Varia Suit's, when the ship's engine ends, and that after each only what the level has is heard. `other_scenes_in_play`: eight more, of the first level and of Areas 1 to 3, after each of which only a piece of music and a sound of the surroundings are open; after those of the three statues no surroundings. `scenes_skipped_in_play`: the arrival and the Varia Suit's, skipped. `scenes_passed_over_in_play`: all three passed over, and nothing of them is heard. That the placed sounds are stepped and that what isn't heard yet is dropped was read, not compared.
- `new_game_in_play`: the arrival's four takes are passed over in the first step of the first level, no script fails, and Samus walks after it.
