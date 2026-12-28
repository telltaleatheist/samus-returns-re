# A level's sub-areas

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000. Ours: `src/game/world/sub_areas.h`. Names are ours
unless quoted. Where this stands in the loading of a level: [level-loading.md](level-loading.md), rows 9 and section 3.

A level is divided into **sub-areas**, each about one room (309 in the cartridge's 19 levels that have the file). A sub-area has one or more **setups**, ways it can be:
"Default", and for instance "RidleyCombat". A setup names what is there. The things themselves are in the level's other files; here are only names.

## The file, `.bmssa` (0x1465BC)

8 bytes that nothing looks at (`MSSA` and a version), then a count and that many sub-areas. Counts have 4 bytes, a text ends with a 0 and has at most 255 characters.

- **A sub-area:** its name, a count, and that many setups.
- **A setup**, in this order:

| in the file | member | what it names |
|---|---|---|
| text | +0x00 | the setup |
| text | +0x04 | how it looks: a preset of the surroundings (`.bmsev`) |
| text | +0x08 | its sounds (`.bmses`) |
| text | +0x10 | a group of scenery |
| text | +0x24 | a group of actors |
| text | +0x28 | a group of blocks that break |
| list | +0x4C | shapes that the camera keeps to (`.bmscc`) |
| list | +0x34 | actor files |
| list | +0x64 | cutscenes' files |
| text | +0x2C | the shape for the walls (`.bmscd`) |
| byte | +0x7C | not 0: the camera's shapes aren't put to use when the level starts |

A list is a count and that many texts. That +0x10 is scenery and +0x28 blocks comes from the names the game makes for them ("sg_", "bg_") and from where 0x147FAC looks them up: the
object at +0x13D0 of the game's, which 0x14B6DC fills from `.bmsbk`.

## What the game adds

- **Names made from the names:** in a setup `lg_<sub-area>`, `lg_<sub-area>_<setup>`, `ssg_<sub-area>`, `ssg_<sub-area>_<setup>` (groups of lights and of actors), and the pack's,
  `subarea_<scenario>_<sub-area>_<setup>` in small letters. In a sub-area (0x15DDE0) `eg_SubArea_<name>`, `bg_SubArea_<name>`, `sg_SubArea_<name>`, `lg_<name>`,
  `ssg_<name>`, its pack's, and `<name>_CurrentSetupId`, under which the blackboard keeps its setup.
- **What a setup leaves empty, "Default" gives**, name by name and list by list. With two of that name, the last one. What is empty after that, the sub-area's own names stand in for when a
  part is turned on (0x147FAC).
- **Setups that only the music knows** (0x15F054): `.bmsem` lists music by kind, setup and sub-area. For each setup of the kind "default", other than "Default", a sub-area that doesn't have it
  gets a copy of its "Default" with that name. The copy keeps the pack of "Default". On the cartridge that makes 21 setups more.

## At the level's start (0x146058)

Each sub-area takes the setup that the blackboard has for it, or "Default". One that names a setup the sub-area doesn't have counts as "Default" wherever it is looked up (0x19DBEC). Then the
camera's shapes of each one's setup are put to use, unless its byte says to wait.

## Entering one (0x145920)

From nowhere, as at the title: the surroundings take the setup's look at once (0x15E3BC; a name that isn't in `.bmsev` gives the first look there is), its packs come (0x15FEA4), all
eight parts are turned on in the order of their numbers (0x18260C), and the scripts get `CurrentScenario.OnSubAreaChange` with two empty names, the sub-area, its setup and true.

A part (0x147FAC) is turned by the name of its group, and asked for again until it is done. The state keeps the names of the groups that are on (+0x08 to +0x20), a bit for each part
that is on (+0x28), and a bit for each that stays as it is (+0x24), unless it is told to turn even those. Turning the walls off uses them again: they only change when others are used.

| part | what | setup | sub-area's own, without one |
|---|---|---|---|
| 0 | the walls (0x178FCC) | +0x2C | |
| 1 | lights | +0x14 | +0x28 |
| 2 | lights | +0x18 | +0x2C, never set |
| 3 | actors (0x1789EC, 0x178C28) | +0x1C | +0x30 |
| 4 | actors | +0x20 | +0x34, never set |
| 5 | scenery (0x1D6224, as the lights; [scenery.md](scenery.md)) | +0x10 | +0x24 |
| 6 | actors; then the shapes are sorted (0x179C3C) | +0x24 | +0x1C |
| 7 | blocks (0x188D74; [blocks.md](blocks.md)); then the shapes are sorted (0x179E70) | +0x28 | +0x20 |

**The actors that no sub-area has** (0x15E808): those of the level's list that are in none of the groups of parts 3, 4 and 6 of any setup get the group `eg_SubArea__NO_SUBAREA_RUNTIME`,
in the list's order. 0x1462D4 turns it on once, before any sub-area is entered.

## Crossing

From one sub-area into another 0x145920 goes one of two ways: smoothly when no file has to come or go for it (the plan below is empty), else faded.

**Smoothly** (0x15E4C0). Samus keeps the controls.

1. The look and the sounds of the new one come on, passing over from the old ones, and the state at +0x08 is 1. The scripts get `CurrentScenario.OnSubAreaChange` with the old
   sub-area, its setup, the new one, its setup and false.
2. The new one's parts are turned on in the order of their numbers, now and in each step after it (0x146300, 0x146318), as far as they get. What the old one has too isn't touched (0x147FAC's last argument; for actors
   0x1795A4). If that takes more than one step, the camera is slowed for 0.75 seconds: 1.75 and 0.75 times its +0xF0.
3. The old one stays on. When the camera no longer sees its region (0x2DFB98; [scene.md](scene.md)), its parts are turned off the same way, but for what the new one has too (0x2DF800, 0x1798B4). The state is 0 again.

When the camera's region changes once more on the way (0x2DFA04), the crossing ends first: what was being turned is done at once, then the sub-area before is turned off, unless it is the one that she goes back into: that is still
all on. Then the next one is entered. Walls are only changed when others are used, so on the way back those of the other one stay in use, as the part counts as on.

For part 6 the two groups are the wrong way round when a sub-area is entered again (+0x138 and +0x13C the same). Groups of actors are compared from their ends, by the hashes of the names: the original takes them to be in that order.

**The lights** (0x162364). When a smooth crossing begins, two lists are made from the groups of parts 1 and 2: the lights that only the one before has, and those that only the new one has. In each step (0x145D28) the strength of the
first goes from 1 to 0, and of the others from 0 to 1, each evenly over its time (`CTunableSubAreaManager`, +0x3C and +0x38). A light that both have stays as it is. When the crossing is over (0x2DF800) they are at 0 and 1. In a faded one
the new lights are at 1 at once, while it is black.

**Faded** (0x15E008). The state is 2. In ours it is in `src/game/world/faded_crossing.cpp`.

1. The camera's part is switched off, and the picture fades to black in 0.3 seconds. Unless the two have one name, all of the player's controls are taken away (0x145164), and the stick is as if held to one side: to the right when she
   is right of the camera, else to the left. So she walks on out of the picture. Her place and the way she looks are kept.
2. In each step (0x145D28) she is put back to the farthest place she got to when she would go back from it, and also when she is more than 80 units from where she began.
3. When the picture is black, five more steps pass. Then all happens in one step (0x15F8F4): Samus, though not the ball, gets the stick back, faces the way that the player now holds it, or without that the way she looked, is put to the
   farthest place if that is the way she went and she got farther than 80 units, and relaxes unless she goes up or down. The old one's parts are turned off, the files change, the new one's parts are turned on, and the camera's part goes on
   and is at once where it should be. The picture comes back after 0.1 seconds, in 0.3. The scripts get the same function with true at the end, and she can be steered again.

Where the camera then finds itself in another sub-area's region, that one is entered within the last step. If the picture is black already, or on its way there, everything is done at once.

A faded crossing can be cut short: the camera (0x2DFA04) gives her the controls back first. A script or a start point doesn't: when it then goes on smoothly, the original leaves the picture black and her without controls. In ours both
come back ([fixes.md](fixes.md)). Of three in a row, what the first had on stays on, as in the original.

By the shapes that lie side by side, about six in ten of the crossings on the cartridge are smooth, and in the first level half: from the ship to the right, for example.

## Packs and actor files (0x1615F8, 0x15FEA4)

Before anything else 0x145920 works out what must come and what may go, by name, against what the sub-area before left loaded (+0xF0 actor files, +0x108 cutscenes, +0x120 packs). It
doesn't when the camera plays a file (its first controller is the animated one), unless the sub-area is entered again: then nothing comes and nothing goes.

- **Actor files that are wanted** (0x1A6E80): the setup's, then what each spawn point makes (its part "SPAWNPOINT", +0x30) that is in the setup's group of actors, part 6. A spawn point
  is told that by the level's list; without a name it makes `skeleton_light` (0x38A608).
- **If one actor file differs, everything is changed** (0x182450): all actor files, cutscenes and packs that are loaded go, and all of the new sub-area's come, also those that both have. If
  they are the same, only the cutscenes and packs that differ.
- **Packs** (0x181F38) are those of the setup's set, or the sub-area's own if the setup has no name for one. A sub-area whose set isn't there or is empty leaves the packs as they are.
- A cutscene named `[empty]` is passed over, though not when everything is changed.

The change, in its order (0x15FEA4), all at once when a sub-area is entered from nowhere:

1. The effects let go, the cutscenes and the actor files that go are dropped, with the entities made of them ahead, the level's sounds stop, a filmed camera is ended, and the scenario settles.
2. The packs that go are unmounted, the last first. One that a file is still open in stays mounted, and stays in the list, so it is asked again the next time.
3. Packs that nobody uses are swept away. Each new pack comes with its twin, but those with "cutscene" in their name wait. After each pair the search starts at the list's beginning.
4. The actor files come, in their order, and entities are made of them ahead. A file that isn't there counts as loaded all the same.
5. The twins go (0x15E694), except those still in use, and what nobody uses is swept away.
6. The cutscenes' packs come with their twins and are locked, the cutscenes whose name has the pack's in it are loaded, and the twin goes at once. Then step 5 again.

The entities made ahead keep the file until the sub-area's files go ([entities.md](entities.md#the-store)). In ours the sounds are named in the log at their place; the cutscenes need nothing there, as a take is read as it begins ([cutscenes.md](cutscenes.md)).

At the end of a level (0x1619AC) all of it goes in nearly the same order.

**When the files change while a file moves the camera** (a cutscene's, for one), step 1 stops that camera, and as it stops it lets go of the sub-area that it kept as it was (0x1A6D74). Is that
one the sub-area that is left, or the one that is entered, it is turned on there and then: after the old files went and before the new ones came. Its spawn points ask for their creatures' actor
files and get none, and one that is left stays on. Later the original gives those files back all the same, and by then others may use them: an actor file is deleted too early, and freed memory is
read. Ours gives back only what was had ([fixes.md](fixes.md)). Seen in ours, when a test entered another room in the middle of the first seal's scene; the original was only read.

Whether a script of the cartridge leads there:

- **Not by holding the camera.** All 46 places where the levels' scripts begin to hold it are functions of triggers beside a room's second shape for the camera. 45 of those shapes belong to no
  sub-area, so nothing is entered; the last (Area 10's `collision_camera_024_B`) belongs to the room that it is in.
- **Not by the one script that enters a sub-area again just before a cutscene** (Area 10, the first larva): the two setups name the same actor files.
- **Not ruled out:** a cutscene that begins in the half second in which the picture goes dark at a room's edge.

**From the camera:** when it goes into another of the level's shapes, the sub-area whose setup names that shape is entered (0x2DFA04), and at once when a script holds the camera in it
(0x2DF108; [scene.md](scene.md)). The one that is entered already is left alone.

## What scripts change

- **Another setup** (`Game.SetSubAreaCurrentSetup` 0x23D268, 0x2DF470): the sub-area has it from now on, also on the blackboard if the script says so. Is she in it, then only what the two setups don't share goes and comes, kind by kind (0x2DFBB8):
  of the lights the old go first, of all else the new come first. Or she enters it again, which may be a faded crossing. The camera's shape changes too when the camera is in the old setup's.
- **On or off** (`Game.SetSubAreaEnabled` 0x2331FC, 0x2DF08C): all of its parts. **Locked** (`Game.SetSubAreaLocked` 0x2303D8): they stay as they are.
- **How crossings go** (`Game.SetSubAreasPreferredTransitionType` 0x245014): after "Fade" every one is faded. "Camera" sets another number that nothing found reads.

## Not ported yet

- Reading `.bmsem` (0x164B60): the reader takes the names it needs as an argument.
- The blackboard's section for a scenario (0x1ED424, 0x1BB780): `start` is told it.
- A sub-area's sounds and music (0x16477C, 0x1646B0). The log names them. A group of lights is turned like one of scenery.
- Of a faded crossing: the sounds of the old one that end (0x186A04, 0x172CA4), a volume at `*0x76F340` that goes to 0 and back within 0.25 seconds, her life part's +0x50, which is set for as long, and what the
  lower screen's menu is told at its end (0x14FE50).
- What leaving a level turns off (the start of 0x1619AC; its packs and actor files are ported, and emptying the lists is in `read`). The manager's members for these are left out.

**Tests:** `sub_areas` (made-up files and music, through 0x1A71A8, 0x1465BC and 0x146058, and the sub-area of each camera's shape, 0x14648C; damaged files are refused) and `sub_areas_real` (each of the cartridge's 19 files, with its music as
0x164B60 reads it), `sub_area_parts` (entering, crossing smoothly and faded, also back and into a third on the way, and parts turned on and off, through 0x145920, 0x15E4C0, 0x15E008, 0x15F8F4, 0x146300, 0x18260C, 0x147FAC, 0x2DFA04, 0x2DFB98 and 0x2DF108, and what scripts change, through 0x2DF470 and 0x2DF08C), `entity_steps` (0x1795A4 and 0x1798B4), `samus_in_play` (from the ship into the next one, and on into one with other files), `sub_area_files` and
`sub_area_files_real` (what comes and goes and its loading, with the original's own devices and packs: drawn, with files held open from outside and packs that aren't there, and every sub-area of the cartridge), `scenario_list` and `scenario_list_real` (0x15E808 on drawn
sub-areas), `title_in_play` and `level_in_play` (the game itself, without a window).
