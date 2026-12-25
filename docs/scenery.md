# A level's scenery

The ground, the rocks and the background of a level, read from its `.bmssd` into the world's pass (docs/scene.md) when the level is loaded, and turned on and off in groups as sub-areas are entered. In ours: `scenery_file` (the reader), `scenery`
(the models and the groups), `large_items` (what stands in many places), and `read_scenery` and `turn_scenery_group` in `level_loading_steps`.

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

## Turning a group

0x1D6224 and 0x1D4D24 answer 0 without such a group, 1 when it is done and 2 when it is to be asked again. The first call lists the group's members (0x1E8648), and each call turns a third of them, but at least 255
(0x1E8FEC). **While a group is being turned, any other name goes on with that one** and gets its answer. Of several groups with one name the last is found, of several things with one name the first (0x1E8F58).

0x175AF8 and 0x1D4E18 do the same but leave what is also in another group as it is, for a crossing into the next sub-area. It goes through both lists side by side, so both have to be in order; they are in the files. Ours has it, but nothing calls it yet.

**Every sub-area's scenery at once** (0x145B90) is turned on at the end of the loading when the sub-areas' +0x1C4 is set. Nothing was found that sets it.

## Left out

- **The lights** (`.bclgt`, 0x1B749C). What `.bmssd` says of them is read, and their groups are turned, but nothing in them is found. The log names it.
- 0x145B90 also clears seven numbers of the surroundings (+0x1E4 to +0x1F0), which ours doesn't have.
- The size of the console's lists: the original stops for ever at a list that it can't make larger. Ours grows them.

**Tests:** `scenery` (made-up files and models through 0x195EA4, 0x1D4D24, 0x1D4E18, 0x1B9958 and 0x173608), `scenery_real` (the player's 20 files read to their last byte, and two of them gone through as the made-up ones),
`draw_repeated_0058F59C` (the drawing), `world_objects_...` (the layer), and `actors_in_scene`, which draws the surface.
