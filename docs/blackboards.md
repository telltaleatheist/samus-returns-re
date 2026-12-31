# Blackboards

What the game remembers: what Samus carries, which doors are open, how far the story is. A blackboard holds sections by id, and each section
is a table of [values by name](named-values.md). The game object has six (+0x428 and on, [game-object.md](game-object.md)): the profile, the
game now, the checkpoint ([checkpoints.md](checkpoints.md)), the last save, and two more. Ours is `Blackboard` in `src/game/engine/blackboard.h`. The game's own scripts know the name: `Blackboard.GetProp`,
`SetProp` and ten others. `Section` and `SectionPackage` are our words; the script calls the latter a package (`AddPackage`, 0x22EB64).

## The objects

**A blackboard,** 0x80 bytes, made by 0x114D0C and destroyed by 0x114E8C:

| offset | what |
|---|---|
| +0x04 | the sections: a list of pairs, the id (the hash of the section's name) and the section |
| +0x20 | the packages by name, in a hash table that keeps their order |
| +0x50 | the default package, or null |
| +0x54, +0x68 | text: the file it is saved in when it has no packages, and the ending of its files' names (0x24B744) |
| +0x7C | locked: nothing can be set |

**A section,** 0x5C bytes: its package or null, the table of values at +0x04, and at +0x58 whether it changed. Its first value is its own id, of the
kind `u`, under the name `ID`.

**A package,** 0x58 bytes, made by 0x24B060: sections that are saved in a file of their own. It has its blackboard, its name, the ids that belong in it
(+0x08, a hash table), the sections that are there (+0x38, pairs) and whether one changed (+0x54).

**A list of pairs** (`src/game/base/pair_list.h`) keeps keys and values in two arrays, looks through them from the first, and puts the last one in the place of one taken
out. **The hash table** (`src/game/base/ordered_table.h`) has nodes of 20 bytes: key, value, next, previous, next in the bucket. A new one goes
to the front of its bucket, so of two with one key the later is found.

## Quirks, kept

- **Looking makes a section.** Reading a value, or only asking whether it is there (0x1C53C4), makes its section when it is missing (0x1C5428), also
  in a locked blackboard. Only 0x143368 looks without making.
- **A float that is nearly the same isn't set.** 0x22ACE4 leaves the old one when they differ by at most 2^-23, whatever their size (0x22AEB0). So a number
  that is itself smaller can't be put in the place of a 0.
- **Three floats aren't set** when each is within a thousandth of the one that is there, or one of the two is a NaN (0x29CBA0).
- **Setting what is there already** does nothing: the section isn't marked as changed. Bytes (0x1BF7F0) are always set and marked.
- **A copied section forgets its names.** 0x1C5A30 copies the entries and the values, not the list of names, and the copy is in no package until it is added.
- **A section goes to the first package that has its id,** else to the default one, which then has its id too (0x1A4534). Taking a section out (0x1A47F8) doesn't
  mark the package as changed.
- **`AddPackage` always makes a new package,** also when there is one of that name (0x24B060).

## Copying

- 0x24B4C0 empties one and copies all of the other's sections into it, with their marks.
- 0x1A494C takes over sections and marks each as changed. Its two flags say which: all; those that changed or are missing here; or only those that changed.

## The scripts' functions

Scripts know three of the six: `Blackboard` is the game now (+0x4A8), `ProfileBlackboard` the profile (+0x428), and `VolatileBlackboard` the one that is
emptied with the scenario (+0x6A8). `AddPackage` and `SetDefaultPackage` act on the last save (`src/game/script/game_functions.cpp`), the rest is in
`src/game/script/blackboard_functions.cpp`. Sections and values go by name.

| function | what it does |
|---|---|
| `GetProp(section, name)` | gives the value, `b`, `f`, `i` or `s`; for another kind or none it gives nothing at all, not even nil |
| `SetProp(section, name, kind, value)` | sets it, `kind` being the letter; does nothing when a value of another kind is there, or for another letter |
| `ExistsProp(section, name)`, `ExistsProps(section)` | whether the value, or the section, is there |
| `DeleteSection(which, section)` | takes the section out of `savedata`, `checkpoint` or `current` |
| `Reset()`, `ResetWithExceptionList({sections})` | takes out all sections, or all but those |
| `CopyCurrentToCheckPointAndSaveData()` | copies the game now to the checkpoint, and that to the last save |
| `Log()` | does nothing |
| `Load()` | empties the last save (`Blackboard`) or the profile (`ProfileBlackboard`), and reads it from its files |

Given more arguments than these, the questions answer no and the rest do nothing; `SetProp`, `Reset` and `CopyCurrentToCheckPointAndSaveData` don't mind.
Too few, or one of a wrong type, is an error of the script. `SetProp` makes the section before it looks at the value, so a wrong value leaves an empty section.

**The three compared.** The original has each function once for each of the three, at addresses of their own (`natives_blackboards.cpp`). Read side by side,
they differ in the board they take and in nothing that shows: `SetProp` measures the letter before it takes the names' ids or after (0x2385E4, 0x23B674),
and the volatile `GetProp` takes the ids twice (0x23B168). The lists differ: only `Blackboard` has `AddPackage`, `SetDefaultPackage`, `DeleteSection` and
`CopyCurrentToCheckPointAndSaveData`, and `VolatileBlackboard` has neither `Load` nor `ResetWithExceptionList`.

## In a file

A file has the sections of one package, or all of a blackboard without packages (0x24B964, `Blackboard::write`): their count, then each section as its count
of values and the values ([named-values.md](named-values.md)). There is no sum to check it by, no version and no name of what it is.

- **Written,** the sections and the package count as unchanged. The stream it is written to is used from its start again, so a file is as long as the stream's place, not its size.
- **Read** (0x24C0F4, `Blackboard::read`), each section is added under the id that its value `ID` has: a number, `u`, or a text, `s`, whose hash it is then. One without
  such a value is dropped. Nothing is taken out before, and one that is there already stays the one that is found.
- **The names are lost,** as they are when a section is copied: only their hashes are in the file.
- **A damaged file:** the original notices nothing. It takes one that is cut off as if it were whole, with the last bytes read over and over, and asks for as much memory as a count
  says. Ours refuses it and leaves the blackboard as it was. A changed byte that still makes sense, such as another number, neither notices.

**`Load`** (0x225E60, 0x2335C4, by 0x24B744) is a leftover: no script of the game calls it. It looks for the files by their names alone, among the game's own files and not in a profile's folder, where the saves are ([saves.md](saves.md)). So in the game it would
only empty the blackboard, unless a mod put such a file there. Each package's file that is there is read; without packages, or if none is there, the blackboard's own. When something was read, the script gets back a value that wasn't meant: the last argument, or without one
the function itself.

## Tests

`tests/engine/test_blackboard.py` runs each function beside the original's, on blackboards of 0 to 11 sections with 0 to 3 packages, with and without a
default one. The getters for a yes or no and for a whole number are only inline in the original; ours are the table's own, which the table's tests reach.

`tests/engine/test_saved_boards.py` compares the writing and the reading with the original's, with sections of 0 to 40 values of every kind. Both are held against the same made-up files, so what
one side writes the other reads. `saved_boards` is ours alone: long texts, and files that are cut off or damaged.

`script_calls` ([lua.md](lua.md)) calls the scripts' functions from made-up scripts and compares what they give back, and what the blackboards then hold.
