# Fixes: every place this port departs from the original game

Each change is marked `FIX (A)` (cannot run on a modern system), `FIX (B)` (breaks on modern systems without helpers) or
`FIX (bug)` (a clear bug) at the code. The bug fixes sit behind one player option, off by default.

| Marker | Where (file, function) | Original address | What and why |
|---|---|---|---|
| FIX (A) | `src/game/data/pack_files.cpp`, `name_hash` | 0x1D0248, table index at 0x1D0264 | **What the original does:** it indexes its CRC table with a signed byte, so a byte of 0x80 or more reads outside the table. **What ours does:** masks the index to 0-255, the usual CRC-32. **Why:** what the original reads there is its own memory, which ours doesn't have. No path in the RomFS has such a byte. |
| FIX (A) | `src/game/data/pack_files.cpp`, `Reader::name` (the pack sets) | 0x13B9EC, the copy 0x150FB8 | **What the original does:** it copies a name of any length into a 264-byte stack buffer. **What ours does:** refuses a name over 263 bytes. **Why:** a longer one overwrites the stack. No shipped name is that long. |
| FIX (A) | `src/game/data/pack_files.cpp`, `PackFile::open` | 0x1906C0; the open 0x52141C | **What the original does:** it takes any start and end for an entry, and hands out a negative size when the end is before the start; the open refuses only an entry past the end of the pack. **What ours does:** refuses the whole pack when an entry ends before it starts or past the file. **Why:** following such an entry reads outside the pack. Every shipped pack is sound. |
| FIX (A) | `src/game/data/pack_files.cpp`, `FileTable::open` | 0x13B154 | **What the original does:** it makes room for the count in the file, then reads pairs to the end of the file, and writes through null when there are more than the count. **What ours does:** refuses the file. **Why:** the original can only crash there. The shipped table is sound. |

Without a marker: `PackSets::open` keeps none of a cut-off `.bpsi`'s sets, where the original (0x13B9EC) keeps the ones
read so far. No shipped file is cut off.
