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
runs none, but the port of a native function may hold objects the original didn't. The engine's own allocator, the
delayed calls and the native functions are not in it.

**Every thread that runs Lua sets the game's float mode first** (docs/arm-arithmetic.md), and the C library's locale stays
"C": Lua's number formats and string compares follow it.

`rand` and `srand` (0x103580, 0x101000) are ported in `src/crt/random.cpp`. The engine and `math.random` share one
sequence.

### What still differs from the original

- **The last digit of the C library's functions:** `sin cos tan asin acos atan atan2 exp log log10 sinh cosh tanh` and
  `^`. Ours are the PC's, so they can also differ between two PCs. See below.
- **`string.format`'s `%e %f %g`** are the PC's printf. The original's stops at 17 digits and writes zeros after them, so
  `%.2f` of 1e38 differs. macOS's `%.7g` keeps zeros after rounding a tie (10000005 gives `1.000000e+07`). Numbers turned
  to text without a format don't go through printf and are right.
- **Memory figures.** Our objects are bigger, so `collectgarbage("count")` is, and collections come at other moments. A
  script could see that only through a finalizer or a weak table, and no shipped script names `__gc` or `__mode`.
- **The order of `pairs`** over a table whose keys are tables, functions or userdata: it follows addresses, as it does in
  the original.
- **Length limits.** "string length overflow" and "block too big" come at 32-bit sizes in the original, at 64-bit ones in
  ours.

### What matching the math functions would take

Of `math`, the shipped scripts use only `random`, `sqrt`, `min` and `abs`, which are exact here. They take a power in one
place: `ProcessMetroidRadarDistance` squares two numbers with `^ 2`. **There the last bit can differ**, because neither
`powf` always gives the exactly rounded square. In 3,000 random squares the original gave something
other than `x * x` 31 times and macOS's `powf` 25 times, and the two differed 38 times.

So for scripts alone, `powf` (0x20B850) is the only one to port: about 670 bytes and the helpers it calls (0x20BB1C and
three pieces after 0x20BC5C). The engine calls the rest itself, so they are worth porting on its account:

| Function | Address | Bytes | Calls to it |
|---|---|---|---|
| `atan2f` | 0x1FE2CC | 628 | 101 |
| `sinf` | 0x1ED860 | 428 | 60 |
| `cosf` | 0x1FE540 | 348 | 31 |
| `tanf` | 0x1DA0D4 | 416 | 19 |
| `acosf` | 0x5E8BB4 | 300 | 15 |
| `powf` | 0x20B850 | 672 | 7 |
| `asinf` | 0x1FE194 | 312 | 6 |
| `expf` | 0x5E8DD8 | 544 | 6 |
| `atanf` | 0x1D9F64 | 368 | 3 |
| `logf` | 0x17AE00 | 452 | 3 |
| `log10f`, `coshf`, `sinhf`, `tanhf` | 0x5E9140, 0x5E8D28, 0x5E9420, 0x5E9574 | 472, 176, 340, 264 | 1 each |

Together that is about 6 KB, constants included, plus small shared helpers (0x1EDA38, 324 bytes, is called by `sinf`,
`cosf` and `tanf`). Sizes run to the next known function, and calls are counted over ARM `bl` and `blx` only. All take and return one or two
floats, so each can be tested against the original on its own. Which C
library and version they come from is not checked. `floorf`, `ceilf`, `fmodf`, `frexpf`, `ldexpf`, `modf` and `sqrt` are
exact by definition and gave no difference.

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
- **Loading.** 0x1423B0 reads a chunk, makes sure the global table named after the script exists, runs the chunk, and
  can then call that table's `main` function. `.lua` names become `.lc` (0x1425A4). Unloading sets the global to nil
  and does a collection step (0x14AD28).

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
| `t` | table of named properties |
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
  0 to 2, and `dot`, `cross`, `mod`, `modSqr` and `norm`.
- **Typed object** (`__TypedObjectType`, methods at 0x6C6B0C). It points at an engine object that may be gone. Reading a
  field (0x234B7C) looks for a reflected property and then a reflected function, by name.
- **Display object** (`__DisplayObjectType`, methods at 0x6C6BA4). The same for the menus and HUD (0x238EBC, 0x239544).

These methods were read only far enough to say this. Lua itself has no built-in vector type.

## Work across frames

**Coroutines are not used.** The library is there and works, but no shipped chunk contains the word `coroutine`, and
only the library itself calls `lua_newthread` and `lua_resume`. Nothing in the engine schedules them.

Scripts delay work with a list of calls instead:

- `Game.AddSF(delay, function, format, ...)`, `AddPSF` and `AddGUISF` take the same arguments (0x22BEE4). The function is
  a name or a Lua function. The format's letters are `b f i s`. They return an id for `DelSFByID`; `DelSF` removes by
  name.
- Each entry keeps the time left as a float at +8. `AddPSF` and `AddGUISF` set the byte at +4: 0x14E320, which clears
  the list, keeps those entries. 0x116774 and 0x25194C call it. `AddGUISF` also sets the byte at +5.
- 0x3E0F28 is the update. It subtracts the time step from every entry and calls those at 0 or below, in the order they
  were added. If its last argument is set, only `AddGUISF` entries count down; what sets it was not followed.
- A call added during an update waits for the next one. Each call runs once.

The delay has the unit of the time step the game modes pass in (0x2513FC, 0x262E98, 0x2729B4 and three more). What
that unit is was not followed here.

## How this was checked

`lua_map.py tables` compares 13 constant tables with the stock source: all the same.

`lua_map.py check` compares each function's calls and strings with the stock function of its name: no difference that
a note does not explain.

**Ours against the original,** in the test ledger (docs/testing.md). The original's machine code runs in Unicorn, both in
the game's float mode:

| Test | What | Result |
|---|---|---|
| `lua_scripts` | the scripts in `tests/lua`: bytecode, then output | the bytecode is the same byte for byte, the output but for the differences above |
| `lua_suite` | 19 scripts of the official 5.1 test suite the same way, with failed asserts printed instead of stopping | the same, but for asserts on the last digits of math functions |
| `lua_shipped` | every script in the player's dump, loose and in packs, through our loader and back out through our writer | all 242 load, and come back byte for byte |
| `random_00103580` | 20,000 numbers of `rand`, from the start and from 49 seeds | the same |

`compare.py` lists the lines that may differ and by how much; anything else fails. Of the suite, `all.lua`, `main.lua` and
`files.lua` test what the game lacks, `big.lua` is too long for the emulator, and `nextvar.lua` never ends with `float`
numbers, in stock either.

Before that, the original was compared with a stock build of the same configuration, without the game's float mode. About
82% of the mapped code ran in those runs; the 23 functions that never ran were read in the disassembly.

Not covered: the engine's allocator, loading through the engine, and builds other than macOS on ARM64.
