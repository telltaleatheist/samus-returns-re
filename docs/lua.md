# The game's Lua

The game runs its scripts on **Lua 5.1.4** with `float` numbers, a changed chunk loader, its own `print` and its own
allocator. The rest matches the stock source. The scripts ship compiled: the USA release has 242 different chunks.

Ours is that same Lua: the official 5.1.4 source with the game's changes put in by hand ("Our Lua" below).

- [lua-map.tsv](lua-map.tsv) lists every Lua function found in `code.bin` (381, about 99 KB with their constants).
- `tools/lua_map.py` checks that map against `code.bin` and the stock source.
- `tools/lua_diff.py` runs scripts in the game's own Lua and in ours, and compares the results.

Addresses are for the USA release, v0.

## Reading the map

| Column | Meaning |
|---|---|
| size | Bytes to the next function, constants included |
| status | `same`; `config`: differs only through the number type and `luaconf.h`; `changed`: the code itself differs |
| compared | `decompile`: Ghidra's output read against the stock function, control flow and constants. `disassembly`: the instructions read as well. `shape`: only its calls, strings and place |
| run | Percentage of its instructions that ran while the game's Lua was compared with stock, or with ours, on scripts |
| note | What differs. `lua_map.py` accepts a difference only if the note names it |

Rows with the file `crt` are the C library functions Lua calls. Their size is not worked out, and nothing else about
them was checked.

**Trust a row by its `compared` and `run` columns together.** 14 rows are `config`, 7 `changed` and 360 `same`. 23 rows
never ran (mostly API functions only the engine calls, errors and file loading): those were read in the disassembly,
against the stock source line by line. Ghidra drops `x != x`, so its output
hides the NaN tests. For anything on numbers, read the disassembly.

Some stock functions have no copy of their own. Nearly all of them are static functions the compiler put inside their
callers. The libraries `io`, `os`, `debug` and `package` are not in the program, and neither are the API functions
nothing calls (`lua_cpcall`, `lua_equal`, `lua_status`, `luaL_gsub`, `luaL_loadstring` and others).

## Which release

Behavior that starts with 5.1.4:

- `unpack` has the "too many results to unpack" check (0x221B38).
- `table.concat` says "invalid value (%s) at index %d in table for 'concat'" (0x246D9C).
- `lua_checkstack` tests `size > 8000` first (0x225CE4).
- The bytecode checker has the 5.1.4 tests for `SETLIST` and `LOADBOOL` (0x20E6F4).
- `string.sub` positions clamp to 0 (0x246CE8).

Behavior that 5.1.5 changed and the game does not have:

- `luaV_settable` does not clear the table's flags or copy the value first (0x1E0070).
- `luaK_goiftrue` still treats a false constant as a jump (0x2199F8).
- `luaD_precall` does not check the stack again after making the `arg` table (0x1EFC2C).
- `luaX_newstring` has no garbage collection check (0x219B40).

## What differs from stock 5.1.4

### Numbers

- `lua_Number` is `float`. Integers are exact only up to 2^24.
- Numbers print with `%.7g` (0x1E0244, 0x1DDDB8). Stock uses `%.14g`.
- Text becomes a number through `(float)strtod`, and hexadecimal through `strtoul` (0x1FF808).
- `a % b` is `a - floorf(a / b) * b`, all in float, and the product is rounded before the subtraction (0x1DEE40,
  0x1F0D68, 0x21D84C). The compiler must not fuse the multiply and the subtraction; the build's flags see to it.
- `^` is `powf`, and the `math` library uses the C library's float functions.
- Float to integer truncates and saturates, as the ARM instruction does. `string.format` uses 32 bits: `%x` of a
  negative number gives 0.
- Comparisons with NaN are the normal ones: `<`, `<=` and `==` are false, and a numeric `for` with a NaN limit does not
  run. NaN as a table key is an error (0x20E660), and constant folding does not make a NaN (0x21D94C).
- A NaN prints as `nan`, never `-nan`.
- `math.random` is stock, but in float `rand() / RAND_MAX` can round up to exactly 1. `math.random(n)` can then return
  `n + 1`, about 3 times in 100 million calls.

### The order of `pairs`

- A float key hashes by its one 32-bit word (0x20CEE0, 0x20D0A4), so the order of a table with number keys in its hash
  part differs from a stock build with `double`.
- String keys hash as in stock. A port with the same `float` numbers gave the same order in the test scripts.
- Tables, functions and userdata used as keys hash by address, so their order depends on the allocator. Whether a
  shipped script walks such a table: not checked.

### The chunk loader

It behaves like the loader of 5.1.3 or earlier, with byte swapping added. No stock release from 5.1 to 5.1.5 has the
swapping. Dread's loader does the same.

- `luaU_undump` (0x1DDC44) does not reject a chunk of the other endianness; it sets a flag.
- `LoadBlock` (0x2013AC) then swaps each element. Sizes other than 1, 2, 4 and 8 give "bad size".
- `LoadFunction` (0x1EF59C) has no "code too deep" check.
- `LoadConstants` (0x2005A0) stores a boolean as read.

All 242 shipped chunks have the same header: version 5.1, little-endian, 4-byte `int`, `size_t` and instruction,
4-byte floating-point number. So the swap never runs on them.

### `print`

`luaB_print` (0x220450) writes through a function pointer at 0x75AAC8. The game points it at 0x12E6FC, which formats the
text into two memory buffers and shows nothing. It uses the printed text as the format string, so a `%` in it reads
stray arguments.

### Everything else

The constant tables are the stock ones: opcodes, operator priorities, reserved words, event names and all library
tables. So are the limits and the garbage collector's defaults (pause 200, step multiplier 200). `LUAL_BUFFERSIZE` is
512. Errors use `setjmp` and `longjmp` (0x15BD04, 0x15BD38).

## Our Lua

`extern/lua-5.1.4` holds the official source as released (its SHA-256 is the one lua.org publishes) and is never edited.
Everything of ours is in `src/game/lua`:

| File | What |
|---|---|
| `lua_config.h` | the game's configuration over `luaconf.h`, put before every Lua file by the build |
| `lundump.c`, `ldump.c`, `lstrlib.c`, `lmathlib.c` | the official files with changes, built in their place. Each change says `MSR` and, where the game has it too, its address: `diff` against `extern` shows them all |
| `lua_state.h`, `lua_state.cpp` | making the state, the allocator and print hooks, `print` and the library list |
| `lua_api.h` | what our own code includes, never Lua's headers |

It is built as C++, so an error is a C++ exception and runs the destructors of our functions. The original's `longjmp`
runs none, but the port of a native function may hold objects the original didn't. The engine's own allocator is not in
it; loading scripts, the native functions and the delayed calls are in `src/game/script` ("Our script host").

**Every thread that runs Lua sets the game's float mode first** (docs/arm-arithmetic.md), and the C library's locale stays
"C": Lua's number formats and string compares follow it.

`rand` and `srand` (0x103580, 0x101000) are ported in `src/crt/random.cpp`. The engine and `math.random` share one
sequence. `^` and the `math` library use the game's own functions, `src/crt/float_math.cpp` (docs/arm-arithmetic.md,
"Sines, angles and powers"). Of `math`, the shipped scripts use only `random`, `sqrt`, `min` and `abs`, and they take a
power in one place: `ProcessMetroidRadarDistance` squares two numbers with `^ 2`, which `powf` doesn't always round to the
nearest float.

### What still differs from the original

- **`string.format`'s `%e %f %g`** are the PC's printf. The original's stops at 17 digits and writes zeros after them, so
  `%.2f` of 1e38 differs. macOS's `%.7g` keeps zeros after rounding a tie (10000005 gives `1.000000e+07`). Numbers turned
  to text without a format don't go through printf and are right. Two shipped scripts format a fraction, with `%0.2f` and
  `%.3f`; those are the same up to 17 digits (`tests/lua/fractions.lua`).
- **Memory figures.** Our objects are bigger, so `collectgarbage("count")` is, and collections come at other moments. A
  script could see that only through a finalizer or a weak table, and no shipped script names `__gc` or `__mode`.
- **The order of `pairs`** over a table whose keys are tables, functions or userdata: it follows addresses, as it does in
  the original.
- **Length limits.** "string length overflow" and "block too big" come at 32-bit sizes in the original, at 64-bit ones in
  ours.

## How the game sets Lua up

- **One state.** 0x10C450 makes it at start-up with `luaL_newstate` (0x1142C8) and keeps it at 0x706390. 0x10C3CC closes
  it. No other call to `lua_newstate` was found.
- **Allocator.** `l_alloc` (0x12E638) calls two hooks that 0x10C450 sets:
  - 0x75AAC0, realloc: 0x1273B8. It takes blocks from the engine heap at 0x704A38. A block that is already big enough
    is kept, so shrinking never moves or frees memory. If growing fails, it copies to a null pointer before Lua can
    raise "not enough memory".
  - 0x75AAC4, free: 0x1274BC.
- **Error output.** 0x75AACC is the hook for script load errors (0x114258). It also only fills buffers. The panic
  function is replaced with 0x114534; the program still exits afterward.
- **Libraries.** 0x1142F4 opens base (with `coroutine`), `table`, `string` and `math`, from the list at 0x6C8274.

### Loading scripts

The script host at 0x76F280 keeps a list of the scripts that are loaded, each with a count (0x134F7C).

- **A new script** goes on the list first, then its file is run (0x1423B0): the global table with the script's name is
  made if there is none, the chunk runs, and then the table's `main` is called without arguments, if there is one and the
  caller asked for it. An error in the chunk takes the script off the list again. An error in `main` is dropped, and the
  script counts as loaded.
- **A known script** is only counted. Reading it again is meant to be possible, but the check at 0x135178 never lets it
  happen, so `Game.ReloadLuaScripts` (0x22FED4) reads nothing and raises every count by one.
- **The file's name** is the script's with everything from the last dot replaced by `.lc`, in small letters (0x12DF30). A
  name without a dot is no file.
- **Unloading** (0x14AD28) counts down. At 0 the script leaves the list, a global is set to nil, and one collection step
  is done. The list has names in small letters (0x19120C), and that is the name of the global it clears. So a script with
  a capital in its name (`Scenario`, `Init`) keeps its table, and loading it again adds to what is there.
- `Game.ImportLibrary` names the script after its file (0x336078); `Game.DoFile` runs a file without a table or a place
  on the list (0x2216A4).

### Garbage collection

The collector is never stopped or retuned by the engine: the only engine calls to `lua_gc` (0x15C1E4) are these two.

- 0x15C2D4 does one step of size 1. The main loop calls it once per frame that reaches 0x109B74, and script unloading
  and some other code call it too.
- 0x17F204 does a full collection, from 0x1619AC, together with other clean-up.

Normal steps on allocation also run, as in stock.

## Native functions

They are registered with `luaI_openlib` from tables of name and address:

| Global | Table | Functions |
|---|---|---|
| `Game` | 0x6C6BE8 | 581 |
| `GUI` | 0x6C7E18 | 81 |
| `Blackboard` | 0x6C6B3C | 12 |
| `ProfileBlackboard` | 0x6C80A8 | 8 |
| `VolatileBlackboard` | 0x6C80F0 | 6 |

Each is an ordinary `int f(lua_State *)`.

51 of them do nothing (46 of `Game`'s, 3 blackboard ones and 2 of `GUI`'s), and `Log`, `LogWarn` and `LogError` only read
their arguments. 14 of `Game`'s give a fixed answer, among them `IsDebug` (0x2229EC, no) and `IsInFINAL` (0x224DE0, yes).

**Reading arguments.** 0x2251B8 reads them all by a format string, and 0x2253A4 is the version that starts at any
argument. It returns 0 if there are more arguments than the format has.

| Letter | Reads |
|---|---|
| `f`, `d` | number, stored as float or double |
| `i` | integer |
| `b` | boolean, one byte |
| `s` | string pointer |
| `v` | vector, three floats |
| `o` | typed object, or null |
| `t` | table of named properties: texts, booleans and numbers, others left out. A number is a float if it is written with a point or its name starts with `f`, else an integer |
| `S`, `B`, `F`, `I` | table read into a list of strings, booleans, floats or integers |
| `_` | skips the argument |
| `\|` | the arguments after it are optional |

**Pushing results.** 0x1F09C0 pushes values by the letters `i b f d s t v`, and anything else is an error. 0x227890 is
the version most natives call.

**Calling scripts.** 0x18406C takes a name such as `Scenario.OnEvent`, a format and the values. 0x1DE238 splits the name
at the first dot and finds the function, and 0x1C3BAC calls it with `lua_pcall`. A missing function does nothing. An
error's text goes to a local buffer that 0x18406C ignores, so **script errors are silent**.

### Object types

- **Vector.** The global `V3D(x, y, z)` (0x12DECC) makes a userdata of three floats with the metatable
  `base::math::CVector3D` (methods at 0x6C829C). It has `+ - * /`, unary minus, `==`, `tostring`, the fields `x y z` or
  0 to 2, and `dot`, `cross`, `mod`, `modSqr` and `norm`. A number left out of `V3D` is the one before it: `V3D(2)` is
  2, 2, 2. `==` allows 0.001 in each part. `*` and `/` work part by part with another vector. By a number they always fail:
  the test for a second vector (0x1A3794) takes the number off the stack before it is read.
- **Typed object** (`__TypedObjectType`, methods at 0x6C6B0C). It points at an engine object that may be gone. Reading a
  field (0x234B7C) looks for a reflected property and then a reflected function, by name; a name that is neither is an
  error. Setting one (0x234EE0, 0x276A54) takes the value's type from the first letter of the field's name (`i b f v s e`),
  and does nothing when that isn't the field's type. `==` on an object that is gone is an error.
  Calling a function (0x234FD0) writes the values one after another, as an actor file has them, and the function reads what it needs. A part's functions that an actor file calls too get just that in ours.
- **Display object** (`__DisplayObjectType`, methods at 0x6C6BA4). The same for a widget of the menus and HUD (`src/game/script/widget_type.cpp`).
  Reading a field (0x238EBC) asks the widget for a property of that name and then for a function, and a name that is neither is an
  error. The function (0x239C68) is called with what the script gives: yes or no, numbers, texts, widgets, and a vector as three
  numbers. With 16 values or more it isn't called at all, and the script gets nothing. A widget that is gone reads as nothing and
  its functions do nothing, but `==` with it is an error, and so is
  setting a field. Setting one (0x239544) takes a yes or no, a number or a text; a vector is taken, but no property is one, and
  anything else is an error. No script on the cartridge sets one this way when the menus start.

Lua itself has no built-in vector type.

## Work across frames

**Coroutines are not used.** The library is there and works, but no shipped chunk contains the word `coroutine`, and
only the library itself calls `lua_newthread` and `lua_resume`. Nothing in the engine schedules them.

Scripts delay work with a list of calls instead:

- `Game.AddSF(delay, function, format, ...)`, `AddPSF` and `AddGUISF` take the same arguments (0x22BEE4). The function is
  a name or a Lua function. The format's letters are `b f i s`. They return an id for `DelSFByID`; `DelSF` removes by
  name.
- Each entry keeps the time left as a float at +8. `AddPSF` and `AddGUISF` set the byte at +4: 0x14E320, which clears
  the list, keeps those entries. Loading a level calls it (0x116AE0), and 0x251B70. `AddGUISF` also sets the byte at +5.
- 0x3E0F28 is the update. It subtracts the time step from every entry and calls those at 0 or below, in the order they
  were added. If its last argument is set, only `AddGUISF` entries count down.
- A call added during an update waits for the next one. Each call runs once.

**The delay is in seconds of game time.** The six callers of the update (0x2513FC, 0x262E98, 0x2729B4, 0x2A68DC, 0x2AEFBC,
0x2D70F4) are the game modes' own updates. Each passes on the time step it was given, unchanged, and as the last argument
its own answer to whether the game is paused (the mode's virtual function at +0x28). So a wait is slowed with slow motion,
as docs/timing.md, "Where `dt` goes", says.

- A function given by name is looked up when the wait is over; if it isn't there then, nothing is called. `DelSF` finds
  function values under the name `__[ANONYMOUS CLOSURE]__`.
- A NaN delay never ends.
- A letter other than `b f i s` in the format takes no argument, and the call then fails when it is due.

## Our script host

`src/game/script`:

| File | What |
|---|---|
| `script_host.h`, `.cpp` | loading, unloading and calling scripts, and the native functions that do so |
| `arguments.h`, `.cpp` | reading a native function's arguments and pushing values. The format is checked against the variables when the program is built |
| `natives.h`, `.cpp`, `natives_*.cpp` | the five tables of native functions, kept by hand: name, address and, once it is ported, ours |
| `delayed_calls.h`, `.cpp` | `AddSF` and its relatives. Six modes' steps call the update (`src/game/engine/mode_steps.cpp`) |
| `game_functions.cpp` | native functions that hand what a script gives to another part of the game |
| `gui_functions.cpp` | native functions that hand what a script gives to the menus: the picture sheets (docs/menus.md, "Picture sheets") |
| `slow_motion_end.h`, `.cpp` | the function a script wants called when slow motion ends, `CallbackOnEndSlomo` and `CallbackOnEndSlomoWithParams` |
| `vector_type.cpp`, `object_type.cpp` | `V3D` and the typed object. The display object has its metatable, with methods that aren't ported |
| `../world/script_component.h`, `.cpp` | the script that an actor brings along |
| `report.h` | what goes wrong with a script, for our log |

**A native function that isn't ported** is there under its name. Calling it says so in the log, once, with its name and
address, and returns nothing: the script reads nil where the original gives a value. Script errors are as silent for the
game as in the original, but the log has each one once. One that comes back is told again at its 10th time, its 100th and
so on, with the count (`src/app/script_log.h`).

**The scripts of things.** An actor of a level can bring a script along (`src/game/world/script_component.h`, `CScriptComponent`, record 0x79AC60, table 0x6CFA74, 0x70 bytes). Its file or the level's gives a path and a name (0x2F7F34);
the script is loaded under that name and its main is called. As the actor goes, it is unloaded (0x2F80B4), or only counted down while another has it too.

- **Its own functions** (0x20F0F0) are "Name.Function" and get the entity before anything else: `PreBeginPlay` (0x2F7C6C) and `BeginPlay` (0x2F7E14), what the game's code calls by name, and what an action of its animation names: events
  of the kinds 1, 12 and 13, with none, one or two texts (0x2F7C90).
- **Any script's function** (0x203D84) is called the same way without the entity. Spaces in its name are dropped.
- **One that isn't there** is remembered (+0x30) and never looked for again by that part, even if a script adds it later. One that stops with an error is called again the next time.

**A typed object's functions** read their arguments from a stream in the original (0x228618), each as it likes. Ours take
the ones they were registered with; other types are reported and the function isn't called. Of the 3 registered functions
with the letter `o`, an object, one is ported (0x3C1884, as a creature with DNA dies).

### The player's info

`Game.GetPlayerInfo()` (0x22BAC8) gives the `CPlayerInfo` in the game object at +0x100 (0x2532A0; `src/game/world/player_info.h`): which button layout is in use, how many places of hazard and of heat Samus is in, which only the levels' scripts count,
whether an enemy that is hit may freeze before its AI is asked (`m_bIgnoreShellWithIceBeam`), and three functions that fill her Reserve Tanks, which the HUD shows.

### The start-up scripts

The game loads seven scripts before its first mode (0x10D6B8): init, scenario, camerafxpresets, cutscenes, husks, enemies
and sound. From the player's own dump all seven load, with what they import, run to the end, and find every native function
they call.

## How this was checked

`lua_map.py tables` compares 13 constant tables with the stock source: all the same.

`lua_map.py check` compares each function's calls and strings with the stock function of its name: no difference that
a note does not explain.

**Ours against the original,** in the test ledger (docs/testing.md). The original's machine code runs in Unicorn, both in
the game's float mode:

| Test | What | Result |
|---|---|---|
| `lua_scripts` | the scripts in `tests/lua`: bytecode, then output | the bytecode is the same byte for byte, the output but for the differences above |
| `lua_suite` | 19 scripts of the official 5.1 test suite the same way, with failed asserts printed instead of stopping | the same |
| `lua_shipped` | every script in the player's dump, loose and in packs, through our loader and back out through our writer | all 242 load, and come back byte for byte |
| `level_functions` | who plays and the player's info, a level's entities, triggers and who is in them, spawn groups, their sounds, and the blackboard, by the scripts' functions: 120 runs of drawn scripts, some with a wrong argument | what they print, what the parts and sounds are told, and which values the blackboard has |
| `script_items` | what an entity has, by its own functions and the scripts' ([entities.md](entities.md)): 50 runs of drawn commands | the same |
| `thing_scripts` | the script that an actor brings along: 60 runs of drawn commands, with files that aren't there or are no Lua, functions that are missing, come later or fail, and an action's events | what the scripts print, the path, the name and the missing functions, Lua's stack and the loaded scripts |
| `entity_scripts` | what scripts ask of an entity and tell it: 100 runs of made-up scripts, on an entity with three parts | what the scripts print, what the parts and the sounds are told, and where it stands ([entities.md](entities.md)) |
| `script_calls` | loading, calling and unloading made-up scripts, native functions' arguments, `V3D`, typed objects, the delayed calls, the call at slow motion's end, the camera's presets, what else the start-up scripts hand to the game, the blackboards and how they are read from files, and the menus' picture sheets: 150 runs of drawn commands | the same |
| `open_dump_real` | the seven start-up scripts from the player's dump, in our program | all load, and no function they call is missing |
| `random_00103580` | 20,000 numbers of `rand`, from the start and from 49 seeds | the same |

`compare.py` lists the lines that may differ and by how much; anything else fails. Of the suite, `all.lua`, `main.lua` and
`files.lua` test what the game lacks, `big.lua` is too long for the emulator, and `nextvar.lua` never ends with `float`
numbers, in stock either.

Before that, the original was compared with a stock build of the same configuration, without the game's float mode. About
82% of the mapped code ran in those runs; the 23 functions that never ran were read in the disassembly.

Not covered: the engine's allocator, and builds other than macOS on ARM64.
