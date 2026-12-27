# Values by name

A small table that keeps values of several kinds under names. The menus' widgets are set up from one and give their properties
back in one, and each section of a blackboard is one, so what the game remembers between rooms and in a save lies in these
tables. Ours is `NamedValues` in `src/game/base/named_values.h`. The names of the classes are ours.

## The object

0x54 bytes, made by 0x57CA80 and destroyed by 0x194DDC:

- **+0x00, the entries:** a list ([lists.md](lists.md)) of 12 bytes each: the name's hash, where its value is, and a letter for the
  kind. They stay in the order they were added, and looking for one goes through them from the first.
- **+0x18, the names** themselves, a list too. Only setting by a name adds to it; setting by a hash alone doesn't. So a table can hold a
  value whose name it doesn't know.
- **+0x30, the values:** one after another in a stream of bytes (`src/game/base/memory_stream.h`).

## The kinds

| letter | value | bytes |
|---|---|---|
| `b` | yes or no | 1 |
| `i` | whole number | 4 |
| `f` | float | 4 |
| `s` | text | always 256, the rest filled with 0 |
| `u` | a number without a sign, as a name's hash (0x1C5428) | 4 |
| `c` | bytes, after their count (0x1BF7F0) | 4 and up |
| `v` | three floats | 12 |

I saw `u` and `c` only where blackboards and saves use them, and `v` only in the reader below and among the values of a creature's AI (0x29CBA0, 0x5A5E88). Nothing hands them to a widget.

## Read from a file (0x211D4C)

A count, then for each value the name's hash, the letter and the value; a text ends with a 0. The caller says what happens to a name that is there already: its value is replaced, as
a blackboard wants it, or stays and the file's is passed over, as an actor file wants it. In the second way a text takes only its own length, not 256.

**Written** (in 0x24BA84) it is the same: only a text's own length, and of `c` its count and its bytes.

## Quirks, kept

- **A value that is there keeps its kind and its place, whatever is written.** Setting a number where there was a yes or no writes 4
  bytes over 1, so over the next three values' bytes too, and the letter stays `b`.
- **Text is cut at 256 characters,** and then has no 0 at its end.
- **The stream grows by all that is written** when not all of it fits, not only by what is missing (0x538470).
- **A text that runs into the stream's end** repeats its last character up to 256 (0x1D1318).
- **Asking for a value of the wrong kind** gives nothing, and what the caller had stays. Only 0x1D988C takes an `i` for an `f`.

Reading a text of 256 characters goes on into what lies behind it in the original; ours ends it ([fixes.md](fixes.md)).

## Who uses it

- **Widgets:** 0x18CE4C and 0x4A6D68 go through a table and hand each value to the widget's own function for its kind (0x13A868): vtable +0x44 for
  `b`, +0x48 for `i`, +0x4C for `f`, +0x50 for `s`. `u` and `c` are passed over. When any of them answers yes, +0x58 is called at the end.
  0x4A567C puts a widget's property into one, by its hash.
- **Blackboards:** each of a blackboard's sections is one, with a mark that says it changed ([blackboards.md](blackboards.md)).

## Tests

`tests/base/test_named_values.py` runs the stream's and the table's functions beside the original's, on tables of 0 to 11 values, with names that are
there under each kind and names that aren't. `read_00211D4C` reads drawn files into such tables, both ways.
