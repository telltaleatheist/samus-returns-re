# Packs: how the game finds and opens its files

*Metroid: Samus Returns*, USA v0. Addresses are in the decompressed `code.bin`, loaded at 0x100000. Everything here
was read in the code, and counts were taken from a dump with `tools/packs.py`; nothing was watched on a console. Names
are ours unless quoted. The Dread decomp's file classes (`src/base`) guided the reading: the design is the same, the
hash and the layouts are not.

## In short

- Code asks for a file by its path. The path is hashed as it is, and only the hash is looked up.
- **The order: files already open, then `files.toc` as a gate, then the packs in memory in the order they were
  mounted, then the loose file in the RomFS.** The first one that has it wins.
- Packs are read whole into memory. Opening a file inside one copies nothing: it is a pointer into the pack.
- Nothing is compressed at this level.
- A pack set, chosen by scenario or part of one, says which packs to mount.
- Our platform layer plugs in at one class, the RomFS device ("The seam").

## The hash

0x1D0248: CRC-32 with the usual table (0x7090A8), started at 0xFFFFFFFF, **without the final inversion**.

- **No normalizing.** Case, slashes, a leading slash and a prefix all change the hash. Files are named by the path
  inside the RomFS, in lower case, with `/` and no leading slash. Some callers fold case first (0x19120C, 18 call
  sites): that is their choice, not this layer's. Backslashes: no conversion was seen in what was read; not checked
  everywhere.
- **A prefix up to `:` picks the device** (0x16D928): `rom:x` asks the RomFS device alone. Without one the "binaries"
  device below is asked.
- **Collisions are never noticed.** Names are interned by hash alone (0x1B2D94, lookup 0x1524E8 compares no text), so
  a second name with the same hash *becomes* the first. In the shipped game each hash always has the same bytes in
  every pack that carries it (all 9,934 compared by SHA-1).
- **Only plain ASCII works.** The code indexes its table with a signed character (0x1D0264), so a byte from 0x80 up
  reads outside the table. No path in the RomFS has one. Ours masks the index (FIX (A)).
- **Languages** are not this layer's business: code picks one of a fixed list of text files by region and language
  (0x11F844, 0x2F3B0C).
- `.lua` names are changed to `.lc`, in lower case, by the script loader (0x1425A4).

## The files

All words are little-endian.

**`.pkg`** (0x1906C0): header size, data size, count, then `{hash, start, end}` per entry. The first two are stored
and not checked; they add up to the file size less 4. Offsets are from the start of the file. Tables are mostly
unsorted (18 of 368 are sorted), so they can't be searched by halves. In the shipped packs an entry's start is only
sure to be a multiple of 4; the pack itself is loaded at a multiple of 128 (0x709520).

**`files.toc`** (0x13B154): a count, then `{hash, size}` pairs to the end of the file. The count only sets how much
room is made.

**`.bpsi`** (0x13B9EC): magic and version (skipped, not checked), a count, then per set a key and a list of pack
paths. A string is a length that counts its closing zero, then the text.

In all three, new items go to the front of their hash chain, so **the last of two equal hashes is the one found**. The
shipped packs, table and sets have no such pair.

**What the original does with a bad file.** A cut-off pack or `files.toc` counts as empty. The rest is unguarded, and
ours refuses the file (FIX (A)): an entry that ends before it starts, more pairs in `files.toc` than its count (it
writes through null), and a pack-set name over 263 bytes (it overruns a 264-byte stack buffer). An entry past the end
of its pack is refused by the original when it is opened (0x52141C); ours refuses the pack. A cut-off `.bpsi` keeps
the sets up to the cut, in the original and in ours. All its names pass through one buffer, so the name at the cut
comes out as the start of the name before it. When that name is a pack's or a key's, the original
takes the text after the cut for a count and asks for room for that many packs, which can be more memory than the
console has; ours makes no room ahead. Each departure has its row in [fixes.md](fixes.md).

## The devices

A registry (0x12D328) holds named devices. Boot (0x11262C) makes them in this order:

| name | what | vtable |
|---|---|---|
| `rom` | loose files of the RomFS, prefix `rom:/` | 0x6E6AEC |
| `savedata` | the same class with prefix `data:/` | 0x6E6AEC |
| `packs` | the mounted packs; reads them through `rom` | 0x6E6A44 |
| `binaries_queue` | asks `packs`, then `rom` | 0x6E6938 |
| `binaries` | the open files and `files.toc`, over the queue; the default device | 0x6E69C8 |

Then it reads, in order: `system/files.toc` (through the queue), the system pack and its `_discardables` twin, and
`system/pkg/pack_sets.bpsi` (straight from `rom`). These two packs are the only ones boot itself mounts. The
`pack_sets_auto.bpsi` beside it is not named in the code's strings.

### Opening a file (0x51F5E8)

1. If the hash is already open, the same file is shared and its count goes up ("Closing a file").
2. If `files.toc` doesn't list the hash, the answer is "not found" at once. **No device is asked, so a file missing
   from the table can't be opened, even when it is there.** A mod that adds a file has to add it to the table too.
3. The queue asks each device until one answers anything but "not found" (0x51E954). An error ends the search as well.
   - Packs: the first in mount order that has the hash and isn't locked or unreferenced (0x51F91C).
   - RomFS: the whole file is read into memory.

Statuses: 0 found, 1 not found, 4 size not readable, 0x7FFFFFFF any other error. "Not found" is a plain false to the
caller; above 1 the registry's error function is called first, and it does nothing in this build (0x12E3C0).

### Closing a file

**Closing one of two holds on a file closes it for both.** A caller gets an object that points at the shared file. When that object
closes, in its destructor (0x51FECC) or by its own function (0x51FE10), it always asks for a forced close, and 0x51E010 then
frees the shared file whatever its count says. The pack it came from counts one open file less, and the next open asks the
devices anew. A second hold is left pointing at freed memory. Whether the game ever holds one file twice: not checked.

Ours does the same, except that a second hold keeps its bytes (FIX (A)).

The count matters only for a close by name without force (the registry's, 0x51EAC4): 0x15C608 does that for a list of files
after unmounting their packs. It fits an open that hands out no object and only counts, which 0x51F5E8 allows. Who opens
files that way was not found.

Closing by name in `packs` (0x51F81C) counts down the first pack that has the file, also a locked or unmounted one, and also when nothing in it
is open.

### Asking about a file

Asking whether a file exists, or its size (0x51F4DC), is answered from `files.toc` alone. A listed file that isn't
there "exists" and then fails to open. `rom`, asked itself about a file it can't open, leaves the caller's answer as it was (0x520098).

### The entries with no file

`files.toc` lists 15,246 files: 9,934 in packs, 810 loose, and **4,506 that aren't in the game**. Nothing goes through
the table, it is only asked about one hash at a time, so they do no harm. The code gives no reason for them. 367 could
be named by trying likely paths: test maps with their packs, a script library for network sockets, and the actor files
of single cutscene shots. So the table was most likely made from the developers' full folder, not from what went on
the cartridge. The other 4,139 are not named.

## Mounting packs

A pack has a **reference count** (mounts) and a **file count** (open files inside it).

- **Mount** (0x16D6E4): already mounted, the reference count goes up; it keeps its place in the order. Otherwise the
  file is read whole and added at the end. **A missing pack is silently skipped**: 23 packs the sets name aren't in
  the game.
- **Unmount** (0x16D2B4): the reference count goes down. The memory goes when both counts are 0. With a reference
  count of 0 and files still open, the pack stays but is no longer searched.
- **Sweep** (0x16D428, 15 callers): frees every pack whose counts have both reached 0.
- **Lock** (0x1902C0): a locked pack is mounted but not searched. Cutscene packs wait like this until they play.

**`_discardables`**: a pack `x.pkg` may have a twin `x_discardables.pkg` with data needed only while things are
created. The twin is mounted after the pack and unmounted as soon as loading is done.

### Pack sets and areas

A set's key is a scenario's `.bmssd` path, or `subarea_<scenario>_<camera region>_<setup>`.

- **Scenario load** (0x132EF8): sweep, then mount every pack of the scenario's set and its twin, in the set's order.
  The twins go when the scenario is ready (0x1335C0). Leaving it unmounts the set and sweeps (0x132594).
- **Another part of the area** (0x145920, 0x1615F8): the new part's packs are compared with those loaded. 0x15FEA4
  then unmounts the ones no longer needed, last first, sweeps, mounts the new ones with their twins, creates what is
  in them and drops the twins. Packs with "cutscene" in the name are loaded last and locked. Packs in both lists are
  only left alone when both parts want the same actor files: if one differs, all go and all come again
  ([sub-areas.md](sub-areas.md)).
- A setup without its own set name uses the default setup's (0x181F38, 0x19DBEC).
- **Not from sets:** Samus's suit packs (0x143EB8), single cutscenes by file name (0x19C5C8), the HUD's pack (freed at
  0x250B04), and packs asked for by scripts (0x17F934, not followed to the end).

A slip in the original: going to Fusion Mode's four suit packs (0x70512C), 0x143EB8 asks whether the *usual* first pack
(0x70511C) is still mounted (0x143FA8) before loading Fusion Mode's. If something else still held that pack, the one it
should load would be left out. The usual four were let go just before. Whether something else can hold one: not checked.

### The loader thread

Mounts go through a queue of 128 requests (0x16CC84, no check for a full queue). **The usual caller serves the queue
itself and waits** (0x151670). "PackLoaderThread" (0x13B8CC) sleeps on an event and serves the queue when signalled
(0x1900F4). It is signalled for cutscenes loaded ahead and in 0x17F934, nowhere else found. The manager's list has a
mutex, so a lookup is safe meanwhile.

## The seam

Everything above `rom` and `savedata` is the game's own code, to be ported as it is. The two are one small class whose
functions call the 3DS's file service (nn::fs). Ours replaces the inside of that class:

| what | device function | nn::fs calls |
|---|---|---|
| open and read a whole file | 0x5209DC, 0x520B3C | open 0x422D24, size 0x5C6410, seek 0x423FB8, read 0x423F30, close 0x423100 |
| size, existence | 0x52008C | open, size |
| write (saves) | 0x520E0C | open to write, write 0x424068, commit 0x422220 |
| delete | 0x52040C | not listed |
| list a folder | 0x5207C8, 0x5210B4 | folder open 0x422F2C, read 0x422FB8, close 0x422EE8 |

A file that doesn't open answers 1, a size that can't be read 4, and a short read 0x7FFFFFFF. A failed read answers 1
for nn::fs's "not found" results (module 0x11, descriptions 390 to 399) and 0x7FFFFFFF for the rest.

**Some code goes round the packs**, by naming `rom:` itself. It needs the same seam:

| what | where |
|---|---|
| lists the shader folder at boot | 0x1129E8 |
| streams `sounds/<name>.bcwav`, through the sound code's own stream (not followed) | 0x1CFBE4, 0x1EC650 |
| lists the music folder, for a script function | 0x23E24C |
| reads, and can write, `config.ini` | 0x2E13EC, called from 0x23DB14; the file isn't in the RomFS |

Save code uses `data:` directly in places as well (0x51DCEC, 0x51DDA4, 0x3F9C1C). Not read here.

**Advice for the port.** Keep the devices, their order, the counts and the silent miss. Read packs whole, as the
original does: a PC has the memory, and pointers into a pack stay valid the same way. Serve the queue on the calling
thread everywhere at first; the loader thread changes when a load ends, not what is loaded.

## Who reads each kind

The place that names the kind, by its extension in the code. One row is not a full list of users.

| kind | where |
|---|---|
| `bctex`, `bcmdl`, `bcskla`, `bcptl`, `bcwav` (and `ogg`, never shipped) | 0x16C508, the resource manager's load ([resources.md](resources.md)): the kind comes from the extension |
| `bmssd`, `bmsld`, `bmscd`, `bmscc`, `bmsnd`, `bmsnav`, `bmsbk` | 0x130790, scenario load; each one's reader is in [level-loading.md](level-loading.md) |
| `bmssa` | 0x1465BC ([sub-areas.md](sub-areas.md)) |
| `bmsev` | 0x14B4CC, read by 0x1872EC ([graphics.md](graphics.md), "The surroundings' file") |
| `bmsem`, `bmses` | 0x14B4CC, read by 0x164B60 and 0x1657E0 |
| `bmsad` | 0x1A7B38, 0x1C471C ([actor-files.md](actor-files.md)) |
| `bmsat` | 0x62E388, 0x635844, 0x6388C0 only name it; a tree is loaded by the name an actor file gives, 0x3542C4 through 0x1C69A4, and read at 0x1F15C0 ([animation-trees.md](animation-trees.md)) |
| `bmtun` | 0x133C60 |
| `bccam`, `bclgt` | 0x1224AC |
| `bmscu` | 0x23F308, 0x2DA0E4 |
| `bcut` | 0x19DC34 |
| `bmdefs` | 0x129034 |
| `blsnd` | 0x51D8DC |
| `lc` | 0x1425A4 makes the name |
| `bmtre`, `bfont` | named by other files; reader not checked |

## Our reader and its test

`src/game/data/pack_files.h` reads the three formats from memory, every offset checked. `src/game/file/devices.h` has the
devices and `src/game/file/pack_manager.h` mounting by request and the order boot does it all in. The seam is
`src/game/file/storage.h`: `src/platform/fs/storages.h` puts the player's dump behind `rom` and the `save` folder in their
write folder behind `savedata`. A save is written beside the old one and moved over it.

Not ported: listing a folder and deleting (0x5207C8, 0x52040C; what ours needs for the saves is in [saves.md](saves.md)), and the loader thread and the locks that go with it.

**Three switches are left out, because I found nothing that turns them on.** Each makes its object refuse everything:

| switch | what it would do | written by |
|---|---|---|
| `rom` and `savedata` +0x1D | opening answers "not found" (0x5209DC) | the constructor, 0 (0x12863C) |
| `binaries` +0xC0 | the same (0x51F5E8) | the constructor, 0 (0x1284EC) |
| the pack manager +0x70 | no pack is mounted (0x1B2660, 0x151674) | the constructor, 0 (0x16CD10) |

What I searched: every byte store at the first two offsets in the device code and in each function that names the registry or
looks a device up. The four found outside the device code (0x11799C, 0x1766E4, 0x1916EC, 0x1962A8) write other structures. For the manager:
the same in each function that names it, where the only one (0x1164D4) writes another structure too. A store in a function that is handed
one of these objects wouldn't show in such a search.

`tests/file/device_requests.py` boots the original's own devices (0x11262C) in Unicorn from a made-up cartridge and puts the same
drawn requests to them and to ours: opening, closing, asking, mounting, unmounting, sweeping, locking and the request ring, on
sound, damaged and unreadable files. After each it compares the answer, what was opened on the cartridge, the packs in order with their
counts, and the shared files. It doesn't write, list or delete files, and it reads no file that another hold has closed.
`tests/file/file_devices_test.cpp` has the save folder and what only a PC needs.

`tools/packs.py` looks files up by the same rules from the command line, straight from a dump:

```sh
python3 tools/packs.py "/path/to/your dump.3ds" summary
python3 tools/packs.py "/path/to/your dump.3ds" find system/files.toc
```

It only prints; it writes no file. No name or table from the game is kept in this repository.

`tests/data/test_packs.py` runs the original's hash, parsers and lookups in Unicorn on every pack, table and set file
of the player's dump and on made-up and damaged files, and compares both readers with them. Its heading says how to
run it.
