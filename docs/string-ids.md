# String ids

The game compares names by number. A name's text is kept once, in a pool (0x7049EC, made by 0x152550), and code holds a
counted handle to it. Ours is `StringId` in `src/game/base/string_id.h`.

- **The hash** is in [packs.md](packs.md), "The hash". The lookup (0x1524E8) compares only the hash, so a second text
  with the same hash becomes the first.
- **Two ways to make one.** 0x1B2D94 takes text and works out the hash. 0x1B2EBC takes a string object and uses the hash
  kept at its +0x10. The 11 functions that set a string's text through 0x16E6A4 work out that hash or copy it in the same
  step. Whether anything writes into a string's text some other way, which would leave the hash stale: not checked.
- **The string object** is `String` in `src/game/base/string.h`, 0x14 bytes: the text (+0x00), its length (+0x04), the
  allocator (+0x08, 0 for the default), whether a copy takes that allocator along (+0x0C, read by 0x1913C0) and the hash
  (+0x10). It copies its text, unless 0x1510B4 says the text lies between the addresses kept at 0x704A44 and 0x704A48;
  then it only points at it. Both are 0 in `code.bin`, and no code that sets them was found, so as far as we know the
  original always copies too. Ours always copies; `tests/base/test_string.py` compares both ways.
- **Empty** (0x1B2FE0) is an entry of the pool itself (pool+4). Null and text of no length give it, and it is never
  counted.
- **A second "".** The pool also starts with a copy of the empty entry among the names, under the hash 0xFFFFFFFF. A real
  text with that hash would find it: its text reads as "", but it isn't the empty id. Ours does the same.
- **Counts.** Making, copying and assigning (0x1D0DD4) count up. Releasing (0x1B3180) counts down, and the last one
  removes the name (0x16EC14); making it again starts afresh, with the new text.
- **Released.** The original leaves 0 in a released handle, and releasing or assigning to it again goes through null.
  In ours a released id reads as "", equals only another released id, and may be released or assigned to again.
- **Threads.** The original takes no lock in these functions, though its loader thread uses them too. Ours are for one
  thread; a lock, when that thread is ported, will be our addition.

`tests/base/test_string_ids.py` runs the same random makes, copies, assigns and releases through the original's functions
and ours, and compares text, hash, count, which ids are the same, and how many names the pool holds.
