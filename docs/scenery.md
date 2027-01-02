# A level's scenery

The ground, the rocks and the background of a level, read from its `.bmssd` into the world's pass (docs/scene.md) when the level is loaded, and turned on and off in groups as sub-areas are entered. In ours: `scenery_file` (the reader), `scenery`
(the models, the lights and the groups), `large_items` (what stands in many places), `light_file` (the lights), and `read_scenery` and `turn_scenery_group` in `level_loading_steps`.

## The file

Eight bytes of head, which nothing looks at, then six lists (0x195EA4). A list is a count and its entries; a text ends with a 0.

| list | an entry | |
|---|---|---|
| models | name, 3 bytes, a number, 7 floats | They stand where they were made. Only the first byte is used: whether it is shown |
| models in many places | name, a count, and for each place 9 floats | the place, the angles in radians, the scale |
| names | text | read and dropped. Empty in every file |
| lights | name, 2 bytes, a number, 2 floats, a number, 4 floats | the strengths and the pulse of the light of that name in the `.bclgt` (0x1B749C) |
| names | text | the same as the other names |
| groups | name, room for how many, and by kind: the kind, a count, that many numbers | kind 0: the hash of a model's name; 1: which of all the places, counted through; 2: the hash of a light's name |

18 of the cartridge's 20 files have scenery. The surface has 187 models and 90 more in 4,758 places, 43 lights and 136 groups; the most in one level is 5,774 places. Every model and every place is in some group.
31 numbers in the groups name nothing.

## What is made of it

- **The models** come from `maps/levels/<level>/<scenario>/models/`, those in many places from `maps/objects/<name>/`, each with its textures in `textures/` beside it. One that isn't there is passed over.
- **All of it is off at first.** Each of the first list takes one step of 0.1 seconds before that, and then no more, unless it has something to move.
- **Without one of the models in many places, no group is read** (0x195EA4), so nothing would ever be turned on. In the player's files all are there.
- **One group is turned on at once**, if there is one with the name `sg_ALWAYS_ENABLED` (0x5F2DA8, 0x7663D0). None of the files has it.

**The purple patches below the first level's acid pool are scenery**: `hazarousmud01` to `04`, 53 lumps of dried acid that the level's file puts on stones and ledges, in the groups of four rooms around the pool. Each is a small solid model in one texture, `mud0701_d`,
dark purple with faint folds. Where no lamp is near only the light that lies on everything falls on it, so it looks flat.

**A material also names a table's texture** (`hazarousmud03_lookup`). No such texture is in any of the cartridge's packs, so nothing is missing for it in ours.

## Turning a group

0x1D6224 and 0x1D4D24 answer 0 without such a group, 1 when it is done and 2 when it is to be asked again. The first call lists the group's members (0x1E8648), and each call turns a third of them, but at least 255
(0x1E8FEC). **While a group is being turned, any other name goes on with that one** and gets its answer. Of several groups with one name the last is found, of several things with one name the first (0x1E8F58).

0x175AF8 and 0x1D4E18 do the same but leave what is also in another group as it is, for a crossing into the next sub-area. It goes through both lists side by side, so both have to be in order; they are in the files. The sub-areas use it.

**Every sub-area's scenery at once** (0x145B90) is turned on at the end of the loading when the sub-areas' +0x1C4 is set. Nothing was found that sets it.

**At once** (0x1D4D24 with its last argument 1): what waits is finished first, then the whole group is turned in the same call. The covers of blocks that break ask for it ([blocks.md](blocks.md)).

## Models that a script moves

A part of an actor, `SCENEANIM` (`CSceneModelAnimationComponent`, 0x791DFC), changes how models of the scenery move, and so in all the places where these stand. Its settings have for each model animations under names (0x449040), and `sModelAnim` plays those of one name from their beginning (0x5E7EEC, 0x5CB0BC, 0x582050), unless that was the last one too. All actors of one file share that memory.

Only the plants that hurt have it, `damageplants`: when Samus comes among them their script asks for `default`, and for `damageblocked` while the Lightning Armor keeps them off. Until she has been there they move by their models' own animations.

`plants_in_play` has it in Area 1; there the second name is asked for by the test, not by a script that sees the Lightning Armor. The settings are compared with the original's by `actor_files`, the rest was only read.

## The lights

They are in the level's `.bclgt` (MLTG, 0x1B749C, 0x54E0D4), a list of lights. Each has a name, a kind (1 from one direction, 2 a spot, 3 a point; others are passed over), the two distances between which it falls off, two angles, a strength, its place,
four colors, a direction, and curves by which it moves: one for each distance, and groups of them for the place, the colors and the direction (`FileLight` in `model_file.h`).

- **`.bmssd` says which of them are in the level**, and with what strengths and pulse. Each is taken once, starts switched off, and is turned with its groups. Those it doesn't name are dropped.
- **When it names none, all of the file's lights are there**, without a name, so no group finds them, and on from the start (0x195EA4).
- **At the corners or for each pixel:** the entry's second byte says that a point falls on corners (+0xC8). It is 1 for all 868, so none of them is among a pixel's lights.
- **A light that moves** (0x1E73C8) goes one step of its file in each step of the game, however long that took. At its end it stays, or goes round. It moves only if something other than the distances does (0x5DF61C).
- When a file has the nearer distance farther than the other one, the two change places, and so do the two angles (0x1E6900). In the player's files 864 of the 868 have their distances that way round.
- **Two lights of one name in the file** (0x1B749C): there is one light, with the shape of the first whose kind isn't passed over. What it shows is looked up by the name, so it is the first one's, of any kind. No file of the cartridge has this.
- Models and lights share one table of names, so a light with a model's name is never found.

The cartridge's 20 files have 868 points, none that moves, and one light of kind 4 in each of 19, which is passed over. 41 have a pulse.

## What a script does to one thing

By its name, and nothing without one of that name:

- **On or off** (`SetScenarioItemEnabledByName`, 0x2434A0, 0x1E8F58): a light, or a model with its steps.
- **Left out of the picture** (`HideScenarioItemByName`, 0x23CBC8, 0x581F94): it goes on, but isn't drawn (+0xCC). A model's materials begin their animations again, unless the third argument says no.
- **A color of a model's material** as it is now (0x582298): the storm reads its lightning there ([area10.md](area10.md)).

## Left out

- 0x145B90 also drops a hold of the look (+0x1E4, +0x1E8), which ours doesn't have: [left-out.md](left-out.md). A hold of the level's music or of its surrounding sounds is dropped there as in the original.
- The size of the console's lists: the original stops for ever at a list that it can't make larger. Ours grows them.

**Tests:** `scenery` (made-up files, models and lights through 0x195EA4, 0x1B749C, 0x57E05C, 0x1D4D24, 0x1D4E18, 0x1B9958, 0x1E8F58, 0x581F94, 0x582298 and 0x173608), `scenery_real` (the player's 20 files read to their last byte, with the 20 files of lights, and two of them gone through as the made-up ones),
`draw_repeated_0058F59C` (the drawing), `world_objects_...` (the layer), and `actors_in_scene`, which draws the surface.
