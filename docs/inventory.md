# Function inventory

Written by `tools/inventory.py` with `docs/port-inventory.tsv`, which has one row for each of the 23,036 functions in
the game's code. Sizes are in KB of the original code; the total is the whole text segment.

| Subsystem | Functions | KB | high | likely | weak | inline data | ported | Share |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| gui | 2,082 | 1009 | 847 | 107 | 54 | 73 | 743 | 17.1% |
| enemies | 4,369 | 834 | 756 | 44 | 34 | 111 | 739 | 14.1% |
| bosses | 3,821 | 731 | 692 | 13 | 25 | 103 | 684 | 12.4% |
| samus | 1,995 | 599 | 532 | 26 | 41 | 77 | 530 | 10.1% |
| graphics-engine | 1,872 | 566 | 312 | 176 | 78 | 33 | 444 | 9.6% |
| world | 1,410 | 462 | 363 | 33 | 66 | 40 | 390 | 7.8% |
| engine | 570 | 313 | 269 | 6 | 38 | 62 | 110 | 5.3% |
| lua | 1,268 | 268 | 220 | 13 | 35 | 18 | 194 | 4.5% |
| collision | 356 | 182 | 78 | 88 | 16 | 5 | 88 | 3.1% |
| sdk | 1,599 | 167 | 132 | 16 | 19 | 12 | 18 | 2.8% |
| game-sound | 181 | 48 | 36 | 5 | 7 | 3 | 36 | 0.8% |
| crt | 29 | 7 | 7 | 0 | 0 | 1 | 0 | 0.1% |
| unknown | 3,484 | 721 | 0 | 0 | 0 | 27 | 501 | 12.2% |
| **total** | 23,036 | 5906 | 4245 | 527 | 414 | 564 | 4478 | 100% |

Unknown means that no evidence below reached the function. 44 KB of it is the initializers of 127 source files that
nothing names. Treat a weak label as a hint: about a third of them are wrong.

Cameras and animation count as graphics-engine, the functions scripts call as lua, and the AI, attacks and damage code
that enemies share as enemies.

## Looking things up

    python3 tools/inventory.py --function 0x40352C     one function; any address inside it will do
    python3 tools/inventory.py --file 35               a source file's functions in order, with sizes
    python3 tools/inventory.py --files collision       the source files of a subsystem, in link order

The last one, and the class names in the other two, need the local tables that the tool writes to
`analysis-output/inventory/` when it is run on `code.bin`. Those names are the game's own, so they stay out of git.
`--file` also takes a class name.

## The columns

- **size**: bytes to the next function, so the sizes add up to the text segment. **inline_data** is the part that is not
  code: constants, text, jump tables and padding.
- **kind**: `initializer` (a source file's static initializer), `create` and `fields` (a class's create function and
  field list), `returns constant` (two instructions).
- **file**: the original source file, as its number in link order (0 to 1203). Known for 14,461 functions, 3757 KB. The
  names of the files are not in the game.
- **confidence**: `high`, `likely`, `weak` or `none`, scored below. **evidence** says what the label rests on.
- **ported_where**, **reaching_tests**: filled in by hand as functions are ported; the tool keeps them. Of a registered
  class, `fields`, `create`, and the getters and setters its `declare` replaces count as ported with that class. A
  source file's `initializer` counts once every class and variable in it is ported.
- **falls_into**: the function runs on into the next one, because the linker dropped a jump to it. Port the two
  together.

## How functions were found

`tools/functions.py` starts from the entry point, the initializers and the functions the class tables name, follows the
code, and adds what is called, jumped to or pointed at. Of the segment, 5,470,068 bytes were read as code and 569,907 as
data; 7,833 were reached by neither and are counted with the function before them.

**The Thumb code is library code.** 814 functions, 51 KB, are Thumb. What they hold is the SDK and the C and C++
runtimes: service names, error and locale text, number formatting. No registered class has a Thumb method.

## How labels were decided

Strongest first. The first rule that applies decides.

| Rule | Functions | KB | Why |
|---|---:|---:|---:|
| class | 7,742 | 1261 | it is a registered class's own method, constructor, accessor or field list (`docs/reflection.md`) |
| library match | 359 | 65 | its code is the same as a library function in A Link Between Worlds (`tools/sdkmatch.py`) |
| system call | 60 | 12 | it makes a system call |
| thumb | 791 | 44 | it is Thumb code (see below) |
| C library | 29 | 7 | a C library function known by reading, or called only by those |
| script table | 703 | 124 | it is in a table of functions the game gives to its scripts |
| lua library | 365 | 97 | it is in one of Lua's own library tables, in the interpreter, or called by those |
| initializer | 746 | 501 | it is the static initializer of a source file whose class is known |
| variable | 1,684 | 645 | it reads a variable that only one source file's initializer sets, and that file's class is known |
| between | 2,879 | 906 | it lies between two functions of the same source file |
| file by hand | 725 | 318 | its source file registers no class and was labeled by reading (`FILES_BY_HAND` in the tool) |
| by hand | 64 | 266 | it was labeled by reading (`FUNCTIONS_BY_HAND` in the tool) |
| file order | 42 | 16 | its source file lies between two files of that subsystem in link order |
| private helper | 209 | 207 | only one single-purpose function, labeled by reading, leads to it |
| related code | 1,002 | 252 | its callers, callees, neighbors, shared data and vtable agree |
| gui block | 66 | 25 | it lies in the block of GUI code, 0x456000 to 0x509000 |
| related code, weak | 2,086 | 442 | the same evidence, with less agreement or less of it |

## How far to trust them

**Source files.** 1,220 of the 1,225 class methods that read one file's variables read those of their own class's file.
10 files, whose variables are read from everywhere, are left out of that rule. For "between", known functions were
hidden and asked for again: 4,993 of 5,167 right (96.6%; 97.6% by KB). For "file order", 575 of 598 named files were
right (96.2%).

**Private helpers.** Over every labeled function, what only it leads to has its label in 5,332 of 6,356 cases (83.9%).
The rule is used only for 9 functions that do a single job.

**Related code.** Whole source files were hidden, an eighth of them at a time, and labeled from the rest. Class code is
0x240000 to 0x450000, where each file's functions sit together; elsewhere files are mixed.

| Label | Right | Share | Share of KB |
|---|---:|---:|---:|
| likely, the rest | 2,966 of 3,066 | 96.7% | 99.5% |
| likely, class code | 1,084 of 1,153 | 94.0% | 90.8% |
| weak, the rest | 1,186 of 1,672 | 70.9% | 60.5% |
| weak, class code | 1,877 of 2,600 | 72.2% | 70.9% |

By subsystem, the "likely" ones:

| Said | Right | Share |
|---|---:|---:|
| lua | 747 of 749 | 99.7% |
| graphics-engine | 89 of 96 | 92.7% |
| collision | 13 of 15 | 86.7% |
| samus | 117 of 133 | 88.0% |
| enemies | 449 of 505 | 88.9% |
| bosses | 512 of 576 | 88.9% |
| world | 64 of 71 | 90.1% |
| gui | 1,298 of 1,300 | 99.8% |
| sdk | 754 of 767 | 98.3% |
| crt | 7 of 7 | 100.0% |

Engine votes are always marked weak: too few engine functions could be tested.

**Labels by reading** have no independent score. Each row says what was seen. The first survey of this code also labeled
115 functions, 364 KB, by reading: one is not a function, and 113 of the other 114 have the same label here. That is
agreement between two readings, the second made with the first at hand, so it is not proof.

**Rules that were dropped** for scoring badly: "called by one subsystem only" (43% right) and "used by six subsystems or
more, so engine" (21 of 42).
