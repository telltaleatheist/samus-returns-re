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

## Graphics resources

The renderer's start sets a maker for group 1 (0x13E978): 0x153918, ours `make_graphics_resource`. What it makes is the plain resource with
one thing more, made of the file at its first use (0x54D9F8) and destroyed with its last (0x54D8FC), before the file goes. The file's
first four letters say what (0x171F58), not its name or kind:

| type | letters | what (from the files' names) | made by | destroyed by |
|---|---|---|---|---|
| 0 | MMDL | model | 0x54F7A4, 0x54F248 | 0x54F7B8 |
| 1 | MSHD | shader programs | 0x5503E8, 0x54FBB4 | 0x550558 |
| 2 | MANM | a model's animation | 0x550B58, 0x550B20 | 0x550B68 |
| 3 | MTXT | texture | 0x550764, 0x55067C | 0x55079C |
| 4 | MCAN | the camera's animation | 0x551AA0, 0x551A44 | 0x551AB4 |
| 5 | MFNT | font: it names a texture and a glyph table | 0x54DE4C, 0x54DD5C | 0x54DE64 |
| 6 | MPSY | particles | 0x55142C, 0x551344 | 0x551450 |
| 7 | MLTG | lights | 0x54E568, 0x54E0D4 | 0x54E57C |
| 8 | MUCT | a font's glyph table | 0x550DC8, 0x550BA0 | nothing: 0x54D8FC has no case for it |
| 9 | any other | nothing | | |

**Ours makes textures, fonts and glyph tables** (fonts: [texts.md](texts.md)), **models and their animations** ([models.md](models.md)), a camera's animation and lights ([scenery.md](scenery.md)). A shader gets
the resource with its bytes. The other three are refused, named on stderr and counted
(`graphics_refused()`), so that nothing takes them for loaded. Code that gets a null here has to do without, as when the file is missing.
With no maker set, the resource manager itself refuses all but shaders.

### Textures

An MTXT is a header of 0x20 bytes (letters, version, format, width, height, sizes, where the name is, where the pictures are) and a CTPK,
Nintendo's own container, of which the game takes the first picture. All 1,194 in the game have one picture, flat, 1 to 7 sizes, in ETC1, ETC1A4,
RGB8, L8, LA8 or RGBA8.

- **The texels are drawn from where they lie in the file.** The original neither copies nor changes them, and neither do we. It does write
  the header's two offsets back as addresses, and undoes that at the end; ours leaves the file alone (FIX (A)).
- **512 records** (0x7AD48C, 0x1715D8; ours `texture_pool.h`) hold what the units need. The record freed last is handed out next
  (0x171318). When all are taken a texture's resource is loaded all the same, with no texture in it.
- **A file that says more than it has** gives no texture (FIX (A)). Every one in the game passes that check.
- Pictures that the game draws in and then reads take records from the same pool (0x171648). Not ported.

**How long the texels live.** The original's commands are drawn by the chip while the game works out the next frame: when it shows a picture
(0x171DF8) it waits for the commands before (0x192E20), then starts the new ones (0x192DCC). Giving a texture back waits for nothing: there is no wait in
0x54D8FC, 0x55079C or 0x171318. So a texture given back early in a frame could still be being drawn. Whether the game ever does that: not checked.

In ours a draw is done with the texels when `Renderer::draw` returns, so no told draw outlives a file. When a texture goes, the renderer is told
(`Renderer::texture_changed`), because it may have kept its own picture of texels at that address, and another file may come to lie there. The three
units and what was told let go of the address (`TexturePool::destroy`, FIX (A)): a draw that still wants it has no texture, and the next texture set is
set even if it has the same record, which the original would skip. A material's kept state isn't covered: its model holds the textures it names.

## Tests

`tests/resource/resource_requests.py` puts drawn requests to the original's manager, on its own devices, and to ours: loading, holding, giving
back, folders, makers that fail, one that gives something back and then fails, and two names with one hash. After each it compares the
answer, the files opened, what was made and destroyed, all in order, and every resource with its uses. It never gives back more than it
loaded: then the original reads freed memory. `tests/resource/resource_test.cpp` checks what differs without the renderer's maker, and
the order of the folders by itself.

`graphics_requests` does the same with the original's own maker: textures loaded, held, given back and set to the units, and the pool filled to its end. Types are compared for all nine
letters and for near misses. `graphics_resources` checks what only ours has: refusals, damaged files, and what lets go of a texture that is gone.
