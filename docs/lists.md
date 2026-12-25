# Lists

Most of the engine's classes hold their things in one kind of growing array: entities, fields, sounds, names. It is
`List` in `src/game/base/list.h`. The engine's own name for it isn't in `code.bin`: nothing names it.

## The object

0x18 bytes: the elements (+0x00), how many (+0x04), how many there is room for (+0x08), the growth step (+0x0C), whether an
access past the end makes the list longer (+0x10, one byte), the tag its memory is counted under (+0x11), and the
allocator (+0x14). Ours keeps neither of the last two.

Most lists are made with a step of 10 and may grow on access (0x1287E4). Some are made with room for a known number.

## The rules

- **Growing.** A full list that is added to grows to the next whole number of steps above its count:
  `(count / step + 1) * step`. `reserve` and `resize` give exactly the room asked for. Room is never given back.
- **Access past the end** (0x1EDF40, 279 callers). When the list allows it, the room grows in whole steps, empty elements
  fill it up to the one asked for, and the list is that long from then on. **So reading an element can change a list.** When it
  doesn't allow it, the answer is a place in the room past the end, with whatever is there.
- **`list[-1]` empties a list that may grow on access.** The place is taken for one past the end, and the new count, place + 1, wraps
  to 0 (0x1EE028): every element is destroyed, and the original answers with a place just before the block (ours with an empty
  element that isn't in the list). A caller that looks for something and
  uses "not found" (-1) as a place does this. A list that may not grow is left as it is.
- **Copies, not moves.** When a list gets new room, each element is copied and its old one destroyed before the next is
  copied; then the old block is freed. A name's count goes up and down again, and a string's text is copied.
- **Removing** destroys the element, then copies each later one down and destroys where it came from. The order is
  kept. Looking for a value finds the first that is equal, and only that one is removed.
- **Emptying** destroys the first element first, and keeps the room.
- **Assigning** empties the list, makes room for exactly what the other has, and copies. The step and the +0x10 byte stay the
  list's own; a new list made as a copy takes the other's.
- **A list with a step of 0 that is full** can't be added to: the original loops forever (0x6B2EC4, and after every other
  append). Ours ends the program and names the function that added (docs/fixes.md). Access and `resize` do still work on such a
  list. No way into the loop was found in the original, by a limited search: of the lists whose making sets the step to a plain 0,
  I followed the three of 0x1F905C, which are filled through `resize` alone (0x1F8800). For 98 more places that
  look like a list being made, the search couldn't read the step.

## Sorting

`src/game/base/sort.h`. The original sorts with its C++ library's sort: parts are divided around the middle one of three (0x15B46C), a part that has been
divided too often is sorted as a heap, and runs of 16 or fewer are put in place one by one at the end (0x15B37C). Things that count as equal don't keep the
order they came in, and don't always end up the same way either, so ours takes the same steps. Two widgets with one order number show it: which is drawn on top
follows from this sort alone. The compiled code is one copy per type; ported from the one for widgets, the only one looked at.

## Where it is in the original

The compiler made each function anew for each type of element, and in many more places put the code inline.
`tools/list_copies.py` shows which functions are copies. It runs each candidate on made-up lists and holds what it does
against the rules above: the blocks it asks for and frees, the list's fields after, what is returned, and that it does the same to
each element, in the same order. The size of an element, and how one is copied, destroyed and made, are whatever the
function does. Every instruction must have run, but for those after a comparison with 0 that can never hold.

[list-copies.tsv](list-copies.tsv) has the ones shown, with the operation, the element's size and the functions its
elements call. In the inventory, `src/game/base/list.h` stands beside the 139 whose elements need nothing that isn't ported.
The other 28 are shown to be the list too, but call an element's function that isn't ported or is virtual.

What that leaves out: code that is inline in a larger function; lists of elements that hold lists; and anything the
tool couldn't show, which says nothing about it either way.

## Its relatives

Seen on the way, each a type of its own that holds a list:

- **A list with more after it,** 0x30 bytes in all, its elements three floats each (copied by 0x1F6E94). An append like the
  list's that also sets a byte at +0x1D (0x6B7B68) may be its own; what the class is for: not checked.
- **Hash tables** whose buckets are a list of pointers. Only two were found, and each is ported where it is used: every class by its name (0x1E15D8,
  [reflection.md](reflection.md)) and the file devices' open files (0x51E424, `src/game/file/devices.cpp`).

A list with fixed room inside the object, and one that sorts itself, weren't found; nothing more than the functions above was
searched for them.

## Tests

`tests/base/test_lists.py` runs the list's functions beside 18 of the original's, with numbers, pointers, names,
strings and small classes. `tests/base/list_test.cpp` checks what ours does where the original can't be followed.
