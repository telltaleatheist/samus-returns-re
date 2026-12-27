# Cutscenes

A cutscene is one take or more, each a file (`.bmscu`) that names the next. The game has 120 takes in 50 cutscenes. Nothing in ours plays one yet: each is passed over at once, as the original does with one that the
player skips. So its scripts are called, and the player can go on.

Ours: `src/game/world/cutscene.h`. The reading of the file is in `src/game/world/level_loading_steps.cpp`, `read_take`.

## The file

"MSCU" and four bytes, then eight texts, each up to a 0. Then come numbers, and what the scene is made of, which ours doesn't read (0x1761BC, 8.1 KB).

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

Then a byte, three floats, a byte, three floats and two bytes, and **its actors**: a count, and for each of them who plays it, a byte, **whom of the game it stands for** (none for most), whether that one is made for the take, the
action that one has afterwards, the joint of the actor where it is then, and a number.

**Its pack** is `packs/cutscenes/<name>.pkg`: the file's name, or without its last two letters, or without its last three (0x19C5C8). A sub-area brings the packs of its cutscenes along ([sub-areas.md](sub-areas.md)), locked; ours opens one
only to read the take. The original has the takes of a sub-area loaded before, and nothing plays for one that isn't.

## How one begins

A script's `Game.LaunchCutscene` (0x22C964) asks the manager at `*0x76F320` (0x162A1C). While the player's life is at 0 nothing happens. Otherwise, at once (0x182740):

1. the take's start script (in 0x1BA3F4). Then its actors (0x1EB080): one that stands for "Samus" has her play from here on, room or not, and one for "morphball" the ball (`change_player_for`). **She may count on it:** the script of the
   Scan Pulse takes all Aeion from her, and its room with it; only as she comes back from being the ball does she have room for 1000 again (0x3BC130), which the message then fills;
2. for the first take only, each part of the player is told that input ends (table +0x60, 0x1B9C24);
3. `guicallbacks.OnCutsceneStarted`, with the take's file.

The manager steps (0x2EDC8C) in INGAME before the entities, which stand still while one plays, and in MAINMENU, CUTSCENE and LOADING.

## How one is skipped

**When it may be** (0x2ED658): the take's byte says so, and the player has seen it before, by the blackboard's section `PlayedCutscenes`; a mark in the profile (0x26E080) lifts the second. 20 of the 120 takes say no.

**What happens** (0x2ECAD4): the picture goes dark. Then in one step, for each take in turn as long as they can be skipped:

1. the take's skip script, and the take runs to its end (0x59CAC0);
2. **its mark**: a yes under the file's name in `PlayedCutscenes`, in the blackboard of the game and in that of the checkpoint (0x2ECE90, 0x6A4F40). A lock on the blackboard doesn't keep it out;
3. the take is taken down: the camera has its own values again and the actors are let go (0x13FFB4);
4. its end script;
5. the next take begins, as above. Without one (0x2ED96C) the player's parts are told that input goes on (table +0x64, 0x592EBC), and `guicallbacks.OnCutsceneFinished` is called;
6. without a next one, its last script.

While all this goes on no fade can begin (+0xC44), a script's neither. In the end the picture comes back in half a second (0x15C8F8). `Game.IsCutscenePlaying` (0x232AF8) says no while an end script is called, though another take is to follow.

**Ours does 1, 2, 4, 5 and 6 in this order**, for all takes and without the dark, in the first step after the launch in INGAME, MAINMENU or CUTSCENE. It is all in `Cutscenes::step`. In LOADING it waits, as a player can't skip there. The scripts of a take that can be skipped begin no fade here either. If the picture is dark then, it comes back as there; also when a fade in only waits, after a take that can't be skipped. The original's would have come while the take plays; a message that the last script opens would stop it here, and be read in the dark, as the one after the larva's cutscene. The log names each take once.

**What a take's actors call** by their animations goes missing with them. Two of those calls find a thing that nothing else finds then, so ours makes them itself, between the skip script and the mark (`kActorCalls` in `cutscene.cpp`): `Usable.Discover` for the Teleport Station of Area 1 (in the first of three
takes, `introteleporterarea0101`) and for the first level's seal (`introdnastatue01`).

## What stays different

- **Other calls by actors aren't made:** `Teleporter.DiscoverFX` for the two stations, which being found does too; the first level's slow blinking of the Metroid radar; the egg of `introalpha`; and two of the digger's last cutscene, `SetAfterChaseSubAreaSetup` and `UpdateMinimapItemsphereIcon`, which its level will need.
- **Takes that can't be skipped are passed over too.** The original would play them. Their skip script isn't called; none of them has one.
- **Where someone stands at the end.** A take's actor may stand for one of the game's. As the take ends that one is put where a joint of the actor is, turned, and given an action (0x1FA324). The original's skip does this too, as the take runs to its end. Ours doesn't: after
  the arrival Samus stays at the level's start point, and after the statue's gift she stands where the ball was. Whether that is the same place: not checked.
- **The camera** needs nothing: its values are put back in the original too. Not seen or heard: the fade to black before, the effects and the sounds, and that a named sound ends (0x37FEE8).
- **The player's parts** that are told: ours tells the input part (0x2D7FC8, 0x2D8144), the aim (0x2A0B80) and the abilities (0x3054FC, 0x305BB0). Left out are the guns (0x2AA260, 0x34C198), Samus's movement (0x2C753C) and her life (0x3832F8), and that shots or what flies in the level end (0x1A5664, 0x1BB220,
  0x1BB5A0).

## Tests

- `level_start`: 200 made-up cutscenes of one to four takes, launched by a script and passed over, with and without a player, dead or alive, with scripts that are missing or fail. Compared are the order of all scripts, what each finds in the blackboard and whether a cutscene plays then, and both sections. Every call
  of the original's functions that isn't about scripts, marks or the next take is stood in for.
- `teleporter_in_play`: the seal is found by its cutscene, which is passed over. `plants_in_play`: so is the Teleport Station of Area 1, as Samus comes into its room.
- `new_game_in_play`: the arrival's four takes are passed over in the first step of the first level, no script fails, and Samus walks after it.
