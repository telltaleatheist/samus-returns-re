# What of the original isn't ported, and why

Of the 5,906 KB of the game's code 1,428 KB aren't counted as ported. On 2027-01-01 each of these 9,338 functions was given one of four kinds, by who asks for it in the end: a function that is ported, a table of a class that ours has, a script of the
cartridge, or nobody. The list of all of them comes from the game's files and isn't in the repo.

| Kind | What | Functions | KB |
|---|---|---:|---:|
| **1. Replaced** | The declarations of the game's classes, fields and functions: our reflection | 624 | 292.0 |
| | The menus on two screens, the map at the stations, the gift bags: our menus and HUD in one view | 170 | 158.8 |
| | Nintendo's SDK: SDL and our platform layer | 1,533 | 149.0 |
| | Drawing: our renderer | 75 | 37.2 |
| | The main loop, memory, threads and files: our platform layer | 36 | 29.6 |
| | Collision, in other functions | 22 | 12.5 |
| | Lua: its own source | 56 | 9.2 |
| | The C library | 29 | 7.4 |
| | Sound: our mixer | 12 | 6.4 |
| **2. Folded into who calls it** | Small ones, up to 200 bytes: getters, creators, copies of one function for another type | 5,153 | 170.2 |
| | Larger ones | 419 | 201.0 |
| **3. Never reached** | Only for scripts that the cartridge never calls | 506 | 238.2 |
| | No class that is made and nothing that plays asks for it | 664 | 106.6 |
| | By name in [left-out.md](left-out.md) | 28 | 4.0 |
| | Two modes that nothing starts: the start-up logos (`INTROLOGOS`, 0x2DA5E0) and `RECOVERY` (0x2B1B48) | 7 | 3.0 |
| | The way along the ground's edges (0x259DC0): no creature asks for it | 1 | 1.4 |
| **4. Missing** | Below | 3 | 1.2 |

Certain is who asks for a function. Between 1 and 2 a rule decides: one of more than 200 bytes in the menus, drawing, collision, sound or the engine is of the first kind, as ours does that work in its own way. The larger functions were read one by one when
the list was made, the small ones weren't all.

## Missing, and reached in the game

Whole functions, and parts of ported ones, the most noticeable first.

| Where | Bytes | What | Who would notice |
|---|---:|---|---|
| 0x30B7FC | 24 | an Alpha orders its attacks by a rule of its own: none a third time in a row, first one that isn't among the last four | in every fight with an Alpha |
| 0x311020 | 72 | a Gamma's own answer whether it may attack | as it comes out of the ice |
| 0x37D49C, 0x5A0A34 | 144 | Arachnus on his feet asks for the spawn point of his ball, as he has none: whether someone is inside his room, and his path along the ground | at the edge of his room |
| 0x14CC6C, 0x14CD70 | 756 | the loading screen | left out on purpose: ours loads too fast for one |
| 0x33C0CC | 144 | the ball counts as landed at once where a scene puts it; ours lands a step later | hardly anyone |
| 0x2B9584 | 428 | the ground tells who stands on it that it changed; ours falls a step later at most | hardly anyone |
| in 0x2E9274 | | a boss that dies gives back its turn to attack | nobody, unless another creature fights beside it |

## How misses are found by machine

Each of these compares the original's code with ours without running either. None proves that a function is right. They name what to read.

1. **Tables:** each function in a class's table that differs from its base's, against what our class overrides. 4,877 pairs, 355 to look at. It found the first three above.
2. **Deeds:** each call that is seen, heard or told to a script, against what our function reaches in three steps. 1,016 pairs, 57 to look at.
3. **Addresses:** ported functions whose address stands at none of our definitions. 1,780, 95 of which do something that is seen or heard.
4. **Names:** the texts that a function asks by, against those of ours.
5. **Lengths:** ported functions of which ours is empty or far shorter. 219 to look at; ten were counted as ported and are empty.
6. **Calls:** each call, against the calls of ours. 25,641; too many that differ only in how ours is cut, so this is for reading one function.

The tables of classes that have no name in the game aren't in the first, nor what a function does with a number: there only a comparison with the original's code helps, or reading.
