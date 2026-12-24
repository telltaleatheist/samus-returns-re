# Resources: what the game loads, loaded once

Textures, models, skeleton animations, particles, sounds and shaders are asked for by name from one object, the resource manager
(`*0x76F2D8`, made at first use by 0x113E94). Ours is `src/game/resource/resource_manager.h`. The files themselves come through
the devices of [packs.md](packs.md). The names of classes and functions here are ours: I found none in the game's strings or in
the Dread decompilation.

## Loading (0x1B17B8, 0x16C508)

A caller gives a name, a group, a kind, and at most a list of folders for this one load.

1. **The kind comes from the name.** `_lookup.bctex` is 0x43, `.bctex` 0x14, `.bcmdl` 0x1E, `.bcskla` 0x0A, `.bcptl` 0x1A, `.bcwav` and `.ogg`
   0x0B, looked for in that order and **anywhere in the name**, not only at its end (0x1D9394). Without one of these it is the
   kind asked for. A caller that asks for 0x0C gets 0x0C whatever the name.
2. **Is it there already?** Then the same object is given again, with one use more.
3. **Else the file is opened** and an object made around it: by the group's maker if it has one, else the plain one, which only
   holds the file. A maker that answers nothing makes the load fail, and nothing is kept.
4. **A name with `.bctex` in it that failed is tried again in each folder**, folder and name put together, until one works. The folder
   pushed last is tried first. Folders given with the load count as pushed in their order, so the last of them is tried first; they
   are gone after it. Boot leaves one folder, `maps/textures/` (0x10977C).

**Two names with one hash are the same resource.** The table compares the hash alone (0x16C608), and so do the names themselves
([string-ids.md](string-ids.md)): the second name reads as the text that came first, and its own file is never opened. Ours does the same.

The original also passes the devices an alignment that goes by kind (0x80 bytes for textures, models and shaders, 0x20 for
sounds, else 4). Ours doesn't.

## Giving back (0x18FA6C)

Whoever loads gives back once for each load. At 0 uses the resource leaves the table and is destroyed, which closes its file.
Something given back that isn't in the table, or has no uses, changes nothing.

A resource can hold others (0x51C1CC): it loads them itself, and gives each back as often as it loaded it when its own uses reach
0 (0x51C2F8), in the order they were first held. So **what is held goes first, then the one that held it**. Two that hold
each other never go.

A resource that is destroyed in another way doesn't give back what it holds (0x51C4B4). Forgetting everything (0x112ED4) empties
the table and the folders and destroys nothing; boot calls it once, before the first load.

## Threads

Loading happens where it is asked for, and the caller waits. The manager takes no lock. Its load and its giving back are not reached by
direct calls from the threads for packs, the loading screen, saves, NFC, sound and the GPU. Calls through vtables weren't
followed, so that is not proof that one thread alone uses it. Ours checks it in debug builds.

"PackLoaderThread" is something else: it mounts packs ([packs.md](packs.md)).

## Who loads

50 places call the load. One is the sound player's, with group 0 and kind 0x0B (0x1B1A7C). One is the holding above, which passes on the group and
kind it is given. The other 48 use group 1, graphics. Kinds they ask for by number: 9 (8 places), 3 (2), 0x1B, 0x3B; the rest pass a variable.

## What graphics resources need

**The renderer's maker isn't ported, so ours loads none of group 1 but shaders** (kind 9), which get the plain resource with the file's
bytes. Any other is refused, named on stderr and counted (`refused()`), so that nothing takes a texture for loaded. Code that gets a
null here has to do without, as when the file is missing.

What that maker takes, for its own story:

| address | bytes | what |
|---|---|---|
| 0x13E978 | | where the renderer's start sets it |
| 0x153918, 0x171F58 | 52, 292 | the maker, and its object: 0x38 bytes, vtable 0x6E77C4, the made thing at +0x30 and its type at +0x34 |
| 0x54D9F8 | 840 | on the first use, makes the thing by type, 0 to 8 |
| 0x54D8FC | 252 | at 0 uses, destroys it |
| 0x54FBB4 | 1,604 | called by 0x54D9F8 |
| 0x54F248 | 1,200 | the same; pushes a folder and pops it |
| 0x55067C, 0x551A44, 0x54DD5C, 0x550BA0, 0x551344, 0x54E0D4 | 232, 92, 240, 552, 232, 92 | the same, each after making a small object |
| 0x54DE4C, 0x54E568, 0x54F7A4, 0x5503E8, 0x550764, 0x550B20, 0x550B58, 0x550DC8, 0x55142C, 0x551AA0 | 24, 20, 20, 368, 56, 56, 16, 68, 36, 20 | the rest that it calls |

With what those call, two calls deep, it is about 17 KB, some of it small helpers used elsewhere too.

## Tests

`tests/resource/resource_requests.py` puts drawn requests to the original's manager, on its own devices, and to ours: loading, holding, giving
back, folders, makers that fail, one that gives something back and then fails, and two names with one hash. After each it compares the
answer, the files opened, what was made and destroyed, all in order, and every resource with its uses. It never gives back more than it
loaded: then the original reads freed memory. `tests/resource/resource_test.cpp` checks what differs without the renderer's maker, and
the order of the folders by itself.
