# Sounds that stand in a level

A level's `.bmsnd` has the sounds that belong to its places: water that falls, a machine that hums, and areas with a sound or music of their own. `src/game/world/level_sounds.h` reads it,
`placed_sound.h` is the part of a sound that stands somewhere, and the areas are triggers ([triggers.md](triggers.md), "Areas with music or a sound"). What they ask for is kept in
`sound_there.h`. Nothing plays it yet.

## The file

Read by 0x157940 and 0x168444, between a level's sub-areas and its list of actors ([level-loading.md](level-loading.md)). After "MSND" and a version, which isn't looked at, come four lists, each with its count before it.
Texts end with a 0, numbers are floats, flags a byte.

| List | Of each |
|---|---|
| sounds to have at hand | the file's name. The scenario keeps it (+0x328, 0x19D460), and the original loads it (0x1B1A7C) |
| placed sounds (0x189EEC) | its name; x, y, z; whether it repeats; seconds from one to the next; how near it is whole and how far off it is gone; four files; volume; pitch; whether it is on; how much of the far distance counts sideways, and up and down |
| areas with a sound (0x189A4C) | its name; x, y, z; seconds to fade in and out; volume; pitch; the sound that repeats, the one on the way in, the one on the way out; a shape |
| areas with music (0x189654) | its name; the preset; x, y, z; the change on the way in and out, below 0: a cross-fade; a shape |

**A shape** (0x1ABF58) is again three lists: boxes by half their width and height, circles by their radius, and polygons by their corners, which are around the area's place. All are read, and only the
first box counts, else the first circle, else a polygon with the corners of the first.

Each becomes an entity of the scenario's without an actor file, which waits for its group. The level's list of actors, read after it, may name it in a group; the others are turned on with all that no sub-area has. A placed sound has the parts `POSITIONALSOUND`, which steps
every 0.05 seconds, and `SCRIPT`; an area has `TRIGGER`, every 0.1 seconds. Two of one name keep it, as only the entities in the game's lists are asked whether a name is free (0x1E10B8), and these aren't in them yet.

## A placed sound

`CPositionalSoundComponent`: record 0x79AE1C, table 0x6DAA5C, 0xC8 bytes. In each step (0x3E00F8) it looks where the ear is:

- **Out of its reach** (0x5C1468: further than the far distance, or than the share of it that counts sideways or up and down) the one that repeats ends, and no time passes.
- **One that repeats** begins when it isn't heard yet and the ear is nearer than the far distance, and from then on is where the entity is.
- **One that doesn't** is heard once each time its seconds have passed; with 0 seconds never.
- **When the far distance is below the near one** it is the same everywhere (0x16C948), though its reach still counts.

Which of its files is heard is drawn each time (0x3DFB24). The number drawn starts at 0 and the files are counted from 1, so the first has two chances and the last none: of two always the first. Of the 203 on the cartridge seven name more than one: one in `s028_area2c`, of two, and the six thunders of the last level. These are off, and it is the storm (`CRidleyStormComponent`, 0x39EAB8, not ported) that asks
for a drawn one of theirs.

Turned off it ends what it has begun (0x3DFA54). Scripts may set its numbers (`InitSoundParams`, `SetLoop`, `SetLaunchEvery`, `SetCandidates`; 0x3E0558).

**The ear** (`g_ear`, 0x1B2090) is placed in everyone's step, after the camera's and unless a cutscene plays: from the camera toward the player, 0.64 of the way (+0x183C of the game object, in 0x26DBD4).

## Not ported

- **The sounds themselves**, and loading them (0x1B1A7C). In ours every one that is asked for begins; the original refuses one whose file isn't loaded, with no volume, or asked for again too soon (0x1B1CA8).
- **Which way the ear looks** (+0x1D04 to +0x1D30 of the original's sound object).
- **A file's camera that has the ear** where it stands or where it looks (0x2EA6D8). A cutscene's ear is placed ([cutscenes.md](cutscenes.md)), but not that the original (0x1BAB74) then steps the placed sounds by a list of the scenario's (+0x2D0; 0x3DFF5C, 0x3E0068, 0x1D8048).
- **A bone that a placed sound follows** (+0xAC, +0xC0, in 0x3E00F8): no level's file gives one.
- **A script that makes one** (0x24093C, 0x592A38).

## Tests

- `level_sounds`, `level_sounds_real`: drawn files, and all 20 of the player's dump, are read by the original's code and by ours. Compared are every entity with its parts, their numbers and its shape. Then placed sounds take
  steps while the ear is drawn near and far, and are moved, turned on and off and called by name: compared are what each asks for, what it keeps, and which file is drawn. The areas' own steps are in `areas`.
  Where the ear is is compared apart, for 200 cameras and players. Damaged files are given to ours only. Stood in for: the sounds, which all begin and last, and loading them.
- `sounds_in_play`: the game in a level with an area of music. Samus is held in it and out of it, and at the farthest placed sound.
