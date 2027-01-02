# What of the original isn't ported, and why

Of the 5,906 KB of the game's code 1,429 KB aren't counted as ported. On 2027-01-01 each of these 9,342 functions was given one of four kinds, by who asks for it in the end: a function that is ported, a table of a class that ours has, a script of the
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
| | Sound: our mixer and its streams | 18 | 8.4 |
| **2. Folded into who calls it** | Small ones, up to 200 bytes: getters, creators, copies of one function for another type | 5,151 | 170.0 |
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
| 0x14CC6C, 0x14CD70 | 756 | the loading screen | left out on purpose: ours loads too fast for one |
| 0x2B9584 | 428 | the ground tells who stands on it that it changed; ours falls a step later at most | hardly anyone |

## How misses are found by machine

    MSR_CODE_BIN=path/to/code.bin python3 tools/find_misses.py

Some eight seconds, after any change to the code. Six nets hold the original's code against ours without running either, and only rows that weren't judged before are named. None proves that a function is right. They name what to read.

1. **Tables:** each function in a class's table that differs from its base's, against what our class overrides. 4,877 pairs, 191 to look at. It found the order of an Alpha's attacks, a Gamma's own answer and the beam that is in her hand as she gets it, which are ported now.
2. **Deeds:** each call that is seen, heard or told to a script, against what our function reaches in three steps. 1,017 pairs, 39 to look at.
3. **Addresses:** ported functions whose address stands at none of our definitions. 1,743, 84 of which call something that is seen or heard.
4. **Names:** the texts that a function asks by, against those in the files of ours that stand for it. 7,117, and 1,278 aren't there: many are put together in ours, or are in another file. The 174 that are in none of our files at all were read and looked up on the cartridge (2027-01-01). Nothing that a player could miss is among them. Most are in none of its files: what asks a file by them gets no answer there, and others are only names within the code, for which ours has numbers or nothing. Of the rest ours puts some together from pieces, such as a climb's name, and some the original keeps and never uses. Three belong to the loading screen, which ours leaves out.
   On 2027-01-02 those were sorted by how many calls of ours lead from the function to its text. About 40 functions from which none does were read in both codes. One was a miss: the HUD's answer to a new Wave Beam, Spazer or Plasma Beam (0x4FA29C), ported now. Among what is left out are values of actions' events that no actor file has, looked for by their hashes.
5. **Lengths:** ported functions of which ours is empty or far shorter. 228 to look at; ten were counted as ported and are empty.
6. **Stored:** functions that the game keeps, to call them later: one that hears of a hit or of a new item, a step of a state, an answer to a touch. 1,371, of which the 516 that aren't counted as ported are to look at. Most are helpers: what makes, copies or ends a thing.
   It names both misses that were found by hand before: the HUD's answer to a hit (0x4F7804), on the sources before it was ported, and that a new beam is put in use as Samus gets it (0x2ABDF0). Both are ported now.
   Of the menus' it names the touches and the pages that ours does in its own way or leaves out. Two sorts hear of something and do nothing: what guides a creature's way (0x3A1840, 0x3A1BC0), as all four of its ways answer with an empty function, and a DNA's hanging on a joint of the one that left it (0x546BB4, 0x38C364), as nothing found gives it the joint's name.

**The rows already judged** are in `tools/judged_misses.tsv`, each with a word:

| Word | What it means |
|---|---|
| `missing` | it is missing. None now: what is in the list above are whole functions, which aren't among these rows |
| `read` | both codes were read, and nothing is missing: all of the deeds, tables, addresses and lengths that aren't left out (2027-01-02). Of the long functions of the lengths' net the calls, constants and written fields were held against ours, not each instruction; three of them (0x45648C, 0x4B2FA0, 0x509054) a comparison runs whole. Of the stored ones the original's was read, and what it leads to looked up in ours. Of the 171 texts that are nowhere in our files the place that asks was read, not all of its function, and nothing is missing there |
| `left-out` | left out on purpose, with its reason in [left-out.md](left-out.md), classes that no file asks for among them |
| `helper` | of the stored ones: its code only makes, copies, ends or compares something, or goes on to another function at once. Some were told by their shape: they set a class's table, or end a class's names |
| `first` | it stood there when the list was made (2027-01-01). **Nobody vouches for it:** some were looked at by their names alone, others not at all. Only texts that are in another file of ours, or put together there, still have it. Most of what is left is of three sorts: the names of the two menus' widgets, which ours puts together from pieces (289), the group "DEFAULT" of a sound, which a function of ours hands on for all (about 130), and the texts of the Lua library |

`--all` shows them, too. `--judge read KEY` gives a row its word, a judged one too, and drops those that don't turn up any more, so that they are named if they come back. `--root DIR` takes the sources of another version: on the one before the Alpha's order and the Gamma's answer were ported it names both.

Each call against the calls of ours was tried as well: 25,641, too many that differ only in how ours is cut, so that is for reading one function.

The tables of classes that have no name in the game aren't in the first, nor what a function does with a number: there only a comparison with the original's code helps, or reading.
