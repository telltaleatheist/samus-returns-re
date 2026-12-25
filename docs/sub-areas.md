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

## Not ported yet

- Reading `.bmsem` (0x164B60): the reader takes the names it needs as an argument.
- The scenario's camera shapes (0x179BBC, 0x1D2248): they do nothing in ours.
- The blackboard's section for a scenario (0x1ED424, 0x1BB780): `start` is told it.
- Entering a sub-area, its packs, and what leaving a level turns off (0x1619AC, whose last part, emptying the lists, is in `read`). The manager's members for these are left out.
- Nothing calls the reader yet: that comes with the loading of a scenario.

**Tests:** `sub_areas` (made-up files and music, through 0x1A71A8, 0x1465BC and 0x146058; damaged files are refused) and `sub_areas_real` (each of the cartridge's 19 files, with its music as
0x164B60 reads it).
