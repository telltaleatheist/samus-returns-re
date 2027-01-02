# Tests

A function we port is run beside the original: the player's own `code.bin` in Unicorn's ARM emulator, our C++ on this
machine, on the same inputs, with the results and the memory compared bit for bit. Nothing in the game runs under an
emulator; only the tests do. The test ledger runs them all and remembers what passed.

## Setting up

The tests are written for macOS and Linux (on Windows, WSL); so far they have run on macOS. They need clang, Python 3.11 or
later with Unicorn in a virtual environment, and a configured build folder (docs/build.md) for the tests of the program itself:

```sh
python3 -m venv build/venv
build/venv/bin/pip install unicorn==2.1.4
export MSR_TEST_LEDGER=/path/outside/the/repo/test-ledger.jsonl
export MSR_CODE_BIN=/path/to/code.bin          # yours; its SHA-1 is checked
export MSR_DUMP="/path/to/your dump.3ds"       # only for the tests that read the whole game
export MSR_LUA_TESTS=/path/to/lua5.1-tests.tar.gz   # only for lua_suite; from lua.org/tests, its SHA-256 is checked
```

Neither file is ever written, and nothing from them goes into the repo. `MSR_TEST_LEDGER` names one file for the whole
machine: every checkout shares it, so a test that passed in one isn't run again in another. `MSR_BUILD` names another
build folder than `build`.

## Running

```sh
build/venv/bin/python tools/test_ledger.py status                  # what isn't run on this code, and why
build/venv/bin/python tools/test_ledger.py run strlen_002FD694     # by name; 'strlen_*' works too
build/venv/bin/python tools/test_ledger.py run --all --reason "..." # everything that is due
```

- Commit first, then run: each result is recorded with the commit, and marked when the checkout had other changes.
- A test that passed on this code is skipped. `--force` runs it anyway and needs a `--reason`; so does a run whose tests
  took 30 minutes or more last time.
- A test's result is recorded as it ends. A run that is stopped keeps what it finished.
- Every run has a memory cap (`--mem-gb`, default 2) over everything it starts, compilers and programs included, and a
  time limit for each test (`--secs`, default 300). Past either, the whole family of processes is killed and the test at
  hand fails. The reason names what was at work then, with its state, processor time and memory: a compiler, or a program
  that stood still or turned in circles. A test that crashes fails alone; the others go on. On macOS the cap counts a process's footprint, so memory
  on the graphics card and what was swapped out, too, which `ps` doesn't show.
- A program run by hand, a probe that saves pictures above all, goes under the same cap:
  `MSR_PICTURES=<folder> python3 tests/harness/capped.py --mem-gb 2 --secs 200 -- build/samus_in_play_probe`.
- A crash is named by its signal and ends the program at once, so that macOS doesn't hold it for a crash report. The worker does it for
  differential tests; every test program has it built in (`tests/harness/quiet_crash.cpp`, put there by `CMakeLists.txt`; not on Windows).
- On macOS everything that the ledger or `capped.py` starts gets the same from outside, whatever it is and what it starts itself: `tests/harness/crash_ends.py`
  builds a small library and names it in `DYLD_INSERT_LIBRARIES`. It also catches SIGTRAP, which macOS raises when memory is given back
  twice. No program changes by it, so no pass is lost. The system's own programs ignore it, and AddressSanitizer reports as before. If
  its reports take for ever, `ASAN_OPTIONS=symbolize=0` leaves out the system's `atos`, which then hangs. A program started without the
  two has only what is built into it: `msr_native` has nothing.

- **Unicorn told to count instructions stops at each of them.** The tests of how Samus, the ball and creatures move, and of the Grapple Beam in her
  hand, run without that (`tests/harness/uncounted.py`): 2 to 45 seconds each, mostly three times as fast. An original that never returns then ends at
  the time limit. `tests/harness/original.py` still counts, for all the others: the count is taken out test by test, as one falls due. `scenario_list` and `camera`
  didn't end within 300 seconds without it.
- **Every test compiles hundreds of files though nothing changed,** a minute or two each time: the build folder's `.ninja_deps` is damaged, as two
  `ninja` that write there at once, or one that is stopped, can leave it. Tests build there one at a time and the others wait (`build/ninja.lock`), also those of several runs; a `ninja` started by hand asks nobody. `ninja` then says "premature end of file; recovering" at each start. `ninja -C build -t recompact` mends it.

## Do the others still build?

A test runs only when its own code changed, so a change can stop another test from building and nobody sees it. After a change
to a header, a class or a file that others use:

```sh
build/venv/bin/python tools/test_ledger.py builds                  # what changed since the branch left origin/main
build/venv/bin/python tools/test_ledger.py builds --since HEAD~1   # or since a commit
```

It builds the tests that the change reaches, on this machine's processor, and runs none: no emulator, and nothing in the ledger.
Changes that aren't committed count. What doesn't build is listed with its first error, and the exit code is 1.

- **Reached** means that a changed file is the test's Python file or one that it imports, one of its sources, a source or the
  glue of its additions, or a header that any of these include, at any depth. The includes are read as text, so a test that was
  never built here is found too.
- **The nearest first.** It begins no build after `--limit` seconds (300) and names what is left. That is no reason to raise
  the limit until all is built: look at what is left, and say so.
- **What it can miss:**
  - `tests/harness/`, `CMakeLists.txt` and `shared/game_flags.txt` reach every test, so a change to them is named and not followed.
  - A test program is reached by its own files (from `CMakeLists.txt`), its script and the files it lists, not by the
    libraries it links.
  - An include whose name is made by a macro isn't seen. None is made that way now.
  - A test that builds may still fail: only `run` says.
- An `#include` that an `#if` leaves out counts all the same, so now and then a test is built that needn't be.

The tests share the objects of the game's sources (`build/tests-objects`), so a source is compiled once for all of them.
Measured on an Apple Silicon Mac at low priority, with nothing built before: 83 tests in 45 seconds, 155 in 2:16, and 267 for a
change to widely used headers in 3:54. With the objects there it takes less.

## Which tests does a change reach?

`reaching_tests` in the inventory ([inventory.md](inventory.md)) names, for each ported function, the tests in which the original's own runs beside ours. Part of it is entered by hand, part was counted: `tools/branches_taken.py` writes down
into which functions a comparison came ("ran"), and that was added for 63 comparisons of fights, shots, blows and Samus's movements. For the others a missing name doesn't say that the test isn't reached. Three kinds go further than the functions they name:

- **Over all registered classes:** `registrations` (each class's fields and what its constructor leaves, and every header with a class), `registration` (that each class is found by its name), and `gun_sounds`, which makes the settings of every kind of
  creature, asks each what it follows and sounds like, and stops at one that it doesn't know. So a new `CCharClass...AIComponent` needs a line in `gun_sounds.py` even if nothing uses it. Those of the Gawron and the Tsumuri it can't make as the original does, so the inventory
  doesn't name it there: run it for a change to these too.
- **The menus by their own scripts:** `menu_scripts_of_the_dump`, `ingame_menu_of_the_dump`, `pause_menu_of_the_dump`, `status_page_of_the_dump` and the others that end that way. A change to what a menu's script calls, or to what the original's side stands in for there, reaches them.
- **The game as it is played:** those that end in `_in_play` run ours alone and have all of the game in their program.

## What makes a test due

Only what can change its outcome. Each pass is kept under a key, and a test is due when its key has no pass.

**A differential test** (`tests/harness/differential.py`) has three parts to its key:

| Part | What it is |
|---|---|
| `original` | the emulator's side: `tests/harness/original.py`, `code.bin`'s SHA-1, Unicorn's version, and the test's additions |
| `inputs` | every case as data: the function's address, its arguments, the memory it starts from |
| `answers` | what our code returns and leaves in memory on those inputs |

What a case names for its additions (`Case(now=5)`) is part of `inputs`, by its content.

If none of the three changed, the comparison can't come out differently. So a function added beside ours, a function
rewritten that still answers the same, a comment, a new case in another test, or a change to the ledger make nothing due.
To know our answers, `status` builds our side and runs it, which is quick; it never starts the emulator.

**An instruction test** (`tests/harness/instructions.py`) has the same three parts, and that file counts with
`original.py`.

**A program test** (`tests/harness/program.py`) counts the built program byte for byte, which comments and unlinked code
don't reach, and the code of its Python script. Files it lists count too: Python by its code, C++ by what the preprocessor
makes of it, headers included. What it reads and doesn't list isn't counted, so list it.

The same code gives the same program in every checkout, so a pass in one counts in all of them, for both processors. For that no program may hold the folder that it was
built in: `CMakeLists.txt` has clang take it out of the files' names (`-ffile-prefix-map`), so they read `src/game/base/list.h`. What else a build brings in, such as SDL and the compiler, has to be the same.

Python counts by its code: comments, docstrings and layout don't.

**Keep it so.** `original.py` reaches every differential test. What only some tests need goes in a file of its own, and
into the key of the tests that use it. Hooks on the emulator are put on at the first use, never when an object is made: a
hook that every test gets makes every test due when it changes.

## Did the cases reach every branch?

`tests/world/branches.py` counts, while the original's function runs under Unicorn, how often each instruction with a condition holds and doesn't: branches, and the moves, compares and loads that only a condition lets happen. At the
end the test fails for each that went one of its ways hardly ever, unless it is named with a reason (`NEVER`). So a comparison that passes has had cases on both sides of each decision. `gamma_state`, `gamma_lands`, `gamma_goes` and `gamma_chase` use it, and `glowfly` and `tsumuri_trail` for some of their functions.

## Which branches are never taken

`tools/branches_taken.py` measures the same over the comparisons as they are, without a change to any of them: which conditions of the original's ported functions no comparison takes both ways. Build the tests' programs first, then:

    tools/branches_taken.py run <folder> shots guns ...      # one file a test in the folder
    tools/branches_taken.py join <folder> > taken.tsv        # one line a function: its conditions, and those that only ever went one way

It runs outside the ledger, so a counted run is never a pass. Counting makes a comparison take up to about twice its time: choose the tests, never all. A condition that an earlier test of the folder took both ways isn't counted again, and one that went the same way 20,000 times in a test is let go; `join` marks it `?`. Before a marked one is called a gap, count its tests again with `--all` into another folder.

What went one way is not yet a gap. Most are checks that something is there, conditions behind another that never holds, or what can't come up in the game. Read each in the original first, and only then write cases for it. Look at every comparison that reaches the function (`reaching_tests` in the inventory), since another may take the other way.

## Both processors

Most players' PCs are x86-64, and some slips can't show on an ARM Mac: a new NaN has a clear sign there and a set one on
x86-64, so a missing `canonical()` (docs/arm-arithmetic.md) passes every ARM64 test. So our side runs twice, as ARM64 on the
Mac and as x86-64 on a real PC under Linux, built there by its own compiler: in every differential and instruction test, and in the
program tests that ask.

```sh
export MSR_PC="ssh pc" MSR_PC_FOLDER=/a/folder/there      # with Windows, "ssh pc wsl.exe --"
tools/pc_tests.py status samus_gaps 'label_*'             # which halves wait
tools/pc_tests.py run samus_gaps 'label_*'                # one batch
```

- **The original runs once, on the Mac.** When the ARM64 half has passed on this code (`tools/test_ledger.py`), its answers are
  the original's. The PC gets our sources and, for a program, the input that the test's script gives it; it builds them and sends its
  answers, which must be the same, memory included. The Mac compares. A failure names the case, what the original gave and
  what ours gave there.
- **What stays here:** `code.bin`, the dump and the original's answers. A program's input can hold something of the game's data, so the folder has to
  be on a machine of your own; the inputs are deleted there after each batch. Our sources and the builds stay, so that the next one builds only
  what has changed.
- **The ledger** keeps the halves apart, `"half": "x86-64"`, with the PC's system and compiler as the machine. A half is due
  again when the ARM64 half's key changes, or our code as ARM64 has it, even if its answers stay the same.
  A change that only an x86-64 build has, in the x86-64 part of `src/crt/arm_float.h`, isn't seen there: then `--force`.
- **What the PC needs:** Python 3.9 or later without other modules, CMake, Ninja, SDL3 (`MSR_PC="ssh pc env CMAKE_PREFIX_PATH=..."` when it stands
  apart), a C++20 compiler (`CXX` names one). Tests on the game's objects read our classes with `clang++` (`MSR_CLANG`), so without it they are `left out`.
- **Its limits:** 4 files compiled at once (`--jobs`), 6 GB for everything together (`--mem-gb`), 300 seconds a program
  (`--secs`), an hour for a batch (`--limit`). It opens no window and makes no sound. On the Mac's side a batch has 2 GB for all of it, as every run.
- **One batch at a time** runs in a folder there: a second one is refused at once, and nothing is recorded. The lock ends with the last program of
  the batch, however that ends.
- **`left out`** is also a test whose ARM64 half hasn't passed on this code, and one that wants a module that Python lacks. That is never counted or recorded as passed.
- **Through Rosetta** the other half runs with the ledger's own `run` when `MSR_X86_64_PYTHON` names a Python 3.9 or later that runs as x86-64
  (macOS's `/usr/bin/python3` will do). `tests/harness/x86_64.py` has that. Without a name the ledger ends with `x86-64 left out`.

**What a pass proves:** that our code, as GCC builds it for a PC under Linux, gives the original's answers there. It isn't Windows: there `arithmetic_probe` compares the
arithmetic, without the game ([arm-arithmetic.md](arm-arithmetic.md), "On every computer").

## Adding a differential test

A test is a function in `tests/<area>/test_*.py` that yields cases. `tests/crt/test_c_string.py` is the example:

```python
@differential(0x002FD694, takes=["pointer"], returns="u32", sources=["src/crt/c_string.cpp"], glue="""
#include "crt/c_string.h"
extern "C" uint32_t ours(const char* text) { return msr::crt::string_length(text); }
""")
def strlen_002FD694(rng):
    yield Case(Block(b"text\0", at=1))
```

- **The address** is the original's, odd for a Thumb function. `takes` lists `"pointer"`, `"u32"` and `"f32"`; `returns` is
  `"void"`, `"bool"`, `"u8"`, `"u16"`, `"u32"`, `"u64"`, `"pointer"`, `"f32"`, or `"f32x2"` to `"f32x4"` for a class of that
  many floats. A signed number goes as `"u32"`; `glue` gives it its real type.
- **`glue`** defines `ours`, which calls our function.
- **A `Block`** is memory the function gets a pointer to, `at` bytes past an aligned address. `(block, 4)` points into
  one, `None` is a null pointer. All of it is compared afterwards, with what lies around it.
- **A float** is a number (`1.5`), or its bits (`bits(0x7FC00000)`, from `harness.floats`). Results are compared by their
  bits, so a function that returns the result of arithmetic needs `canonical()` (docs/arm-arithmetic.md).
- **`rng`** is seeded by the test's name, so the cases are the same every time.
- **Inputs come from the function's real callers.** Find them in `code.bin` first (every call to it, Thumb ones too, and
  every word naming it), give the function what they give it, and write the callers down. Then add the edges on purpose:
  empty, one, each alignment, the largest, the values its own code treats apart.
- **Break it.** Change our function so that it is wrong, see the test fail, put it back.

## Objects and globals

The original's objects have 4-byte pointers at fixed offsets; ours are plain C++ with this machine's. A test makes an object
once, by its members' names, and the harness makes both from it:

```python
parent = Object("CEntity", m70=1.5)
yield Case(Object("CThing", owner=parent, at=[1, 2, 3], flags=[0, 1]), uses=[Global("s_active", value=parent)])
```

- A list sets an array or a small class such as a vector, a dict the members of a class inside. A pointer is an object, a
  block, `(object, "member")` or None. `Array("CThing", [{...}, {...}])` is several in a row.
- `Global("name", ...)` is a variable of the game's own data that the function reads or writes: by its members, or by
  `value`. What isn't set is 0. `uses=` lists what the function reaches without being passed it.
- A member that isn't set holds 0xA5 bytes on both sides, a pointer too, so a function that reads it is caught or gets the
  same nonsense twice.
- **Everything is compared afterwards, by where it is on the 3DS.** If the original writes a member ours doesn't have, or
  a global the case doesn't list, the test fails and names it.
- An object's vtable is the real one on both sides. To stand in for a class that isn't ported, write a small one in
  `glue`, in a namespace inside `msr`, with that class's vtable address (`tests/reflection/test_class.py`).

**Where the mapping comes from.** The offsets are the ones written beside the members in the game's own headers, and
nowhere else. Clang's syntax tree says which members a class has, the compiler that builds the test says where ours are, and
only the comment is read as text. So a test writes no mapping, the game's code knows nothing of tests, and a wrong offset
fails. The other ways: a converter written by hand for each class is slow to write and can be wrong by itself; the game's
own registrations (docs/reflection.md) know only some members of some classes. The price is that these tests need clang, on
Linux too (`MSR_CLANG` names it if it isn't `clang++`).

### How a class is written

```cpp
// The first of the reflected classes.
// vtable 0x006CC7A8
class CThing : public CBase {
 public:
    static constexpr uint32_t k3dsSize = 0x30;   // when the code that makes one says so
    static CThing* s_active;   // @ 0x007994B0

    virtual void update(float dt);

 private:
    float at[3];               // +0x08
    CEntity* owner = nullptr;  // +0x14
};
```

- **Every member has its 3DS offset on its own line**: `// +0x14`, with more words after it if they help. One member to a
  line. As soon as one member has an offset, all need one.
- A global or a static member has its address: `// @ 0x007994B0`. Without it, it isn't the original's, and isn't compared.
- The vtable's address stands above the class, `// vtable 0x006CC7A8`, when the class has one of its own.
- **Several bases** go on a line each, with the offset of each: `public COther,   // +0x10`. A further base with virtual
  functions has a vtable of its own in the object, which is said with the class's: `// vtable 0x006CF450, +0x1F4 0x006CF5A8`.
  A class that inherits such a base has one too, at another address. 19 of the 859 registered classes have a second vtable.
- **A template** is written the same way, and its offsets must hold for whatever it is made with. A test names what is made:
  `Object("List<msr::CThing *>", ...)`, as clang spells it.
- Not laid out, and refused with the file and line: bit-fields, references, members without a name, function pointers,
  virtual bases, special cases of templates, and a member of a class that says nothing of its own offsets (a `std::vector`).
  A pointer to such a class is fine, as long as the test leaves it null or unset.

- **What ours leaves out on purpose** has a line of its own in the class: `// +0x08 not kept, 4 bytes: the allocator`. It
  starts as 0 on the original's side, and what the original does to it isn't compared. Such a line that belongs to no class
  the test reads is an error, unless it is in a template the test doesn't use.
- **What only ours has** says so in the same place: `// ours alone: why`. It is left out of the comparison, and holds 0xA5 bytes in
  an object that a test makes.

### Allocations

`additions=[Heap()]` (from `harness.heap`) answers the game's allocator. The original allocates through the object that
0x18F964 returns, by 0x19E928 (new) and 0x30490C (delete) or the object's own functions. Ours uses `new` and `delete`, which
the harness takes over in the test's library.

- **What is compared is what the call leaves**: the blocks that the case's objects and the returned pointer lead to, by size
  and content; which of the case's own blocks and objects were freed; how many blocks nothing leads to. The addresses, the
  order of the calls and the tag (0x19E928's second argument) aren't: the game's own code is free to copy before it frees.
- A block is an object of the class whose vtable it has, else of the class of the pointer that leads to it. Its size must
  be a whole number of that class's `k3dsSize`. Otherwise it is bytes, and the sizes must be the same.
- A new block holds 0xA5 bytes, a freed one 0xDD. Freeing twice, or writing to a freed block or beside a live one, fails.
- **Text.** `Heap(keeps_text=True)` has 0x1510B4 say yes to the program's read-only data, so that the original keeps a
  pointer where ours copies; a `char*` is then compared by its text. `ProgramText(0x006E92A4)` is such a text as an argument.
- **An array of pointers** is followed when a member points to it as `CThing** data`; in a case it is `Pointers([a, None, b])`,
  or `Pointers([a], of="CThing")` when the function may put a new one among them.
- An object the original allocates through (the engine's lists keep the allocator at +0x14) says so:
  `// +0x14 not kept, 4 bytes, the allocator: ours uses new`.
- Not followed yet: a pointer to pointers to pointers, and a pointer inside a block that is only bytes.

### Names

`additions=[Names()]` (from `harness.names`) answers the functions that make, copy and release a name (docs/string-ids.md):
0x1B2D94, 0x1B2EBC, 0x1B2FE0, 0x1D0DD4, 0x1B3180.

- **A name is given by its text**: `Object("CThing", name="Walk")` for a `StringId name;   // +0x10`, and `Name("Walk")`
  where the function takes a name by itself. `""` is the empty id, which is also what a name holds when the test says
  nothing, and `None` a released one.
- **A list of names** has them as `Array("StringId", [{"": "Walk"}, {"": None}])`.
- **Compared**: each handle by its name's hash, and how the uses of each name changed. A name made and never released shows.
- StringId is stood in for on our side too, so that its pool isn't counted by `Heap()`. Don't list
  `src/game/base/string_id.cpp` in such a test's `sources`; `name_hash` comes with the addition. The real one has its own
  test, `string_ids`, so a test of these functions themselves goes there.
- With both additions: `additions=[Names(), Heap()]`.

### Additions

A function may ask the 3DS's kernel something, or call a part of the game that isn't ported. A test brings its own answer:
an `Addition` (`tests/harness/additions.py`) with a hook on the original's side and a stand-in on ours, given as
`additions=[Clock()]`. What a case says by name (`Case(now=5)`) reaches it as `case.given`, and what it saw on each side is
compared. Put it in a file of its own beside its tests: the whole file counts for the tests that name it, and for no others.

`tests/engine/calls.py` is one for a function that calls much that isn't ported: each such call becomes a note on both sides, and the notes are
compared, so their order is.

What a differential test can't do yet: doubles as arguments, and more than 16 floats.
`tests/data/test_packs.py` is older than the two additions above and answers the allocator and the names for itself.

## Adding an instruction test

For arithmetic, a helper is checked against the original's instruction itself, run where it stands in `code.bin`.
`tests/crt/test_arm_float.py` has them all: `@instructions(address, "the instructions", takes={"s0": "f32"},
gives={"s1": "u32"}, glue=...)`, and cases that are tuples of values. `harness.floats` draws the floats: `SPECIAL` holds
the ones that go wrong (zeros, denormals, limits, NaNs), and `bits(0x7FA00000)` names one by its bits. Results are
compared by their bits.

Our function always runs in the game's float mode, whatever kind the test is.

## Adding a program test

`program("sha1", target="sha1_test")` in a `test_*.py` builds that CMake target and runs it; exit code 0 is a pass. With
`script=`, a Python script is run instead, and finds the program in `MSR_PROGRAM`. `needs=` names the environment
variables it can't run without: without them it is reported as such, not as a failure.

A program that plays the game itself (`src/app/run_game.cpp`) gets a clock that the game's rests move on
(`tests/world/made_up_clock.cpp`, added by CMakeLists.txt), so that each step is due at once and no test waits. How
the game waits for its steps by a clock is what `step_pacer` tests.

A program that does the game's arithmetic also runs as x86-64 when the test says so ("Both processors"). Through Rosetta, the build folder
for that, `build/x86_64`, is made at the first run. One test at a time builds there and the others wait
(`build/x86_64.lock`; for the build folder itself, `build/ninja.lock`), so tests that share a program can start together, also from several runs. While a test waits for
its turn its time limit stands still; the building itself counts.

- `x86_64=True`: when the script gives our program all its input at once, before anything else, and stops if the program
  fails. That input then goes to both programs, and their output must be the same.
- `x86_64="tests/lua/both.py"`: else, or when the two outputs may differ in something, a script of its own for this half, without the original. It gives `MSR_PROGRAM`
  all its input the same way; and called with `MSR_OUTPUTS`, the files with the ARM64 and the x86-64 program's output, separated as in `PATH`, it says whether they are the same.

Where the original is slow in Unicorn, two things help, both in `tests/script/menu_scripts.py`. `emu_start` without `count` ran the menus' scripts about three times as fast, since Unicorn counts by stopping at each instruction; a hook that is added later is then only heard after `ctl_flush_tb()`. And what the
original does the same way again and again, such as the menus' start, it does once: its memory after it is kept and put back.

`harness` is the harness's and the ledger's own test: it makes the changes described above in a scratch copy, and checks
what is due after each.

**A test that plays the game itself** (`src/app/run_game.cpp` is in its program) doesn't see the arrival, 49 seconds at the beginning of each new game: `CMakeLists.txt` puts `tests/world/arrival_is_passed_over.cpp` into each of them, and it is passed over as if skipped. Only `arrival_in_play` sees it. The tests of the first Alpha's fight get `tests/world/alpha_scene_is_passed_over.cpp` too, for the cutscene before it, which `creature_scenes_in_play` and `first_level` see; those of the first Gamma's get `tests/world/gamma_scene_is_passed_over.cpp`, and `area_scenes_in_play` sees it. `water_in_play` begins at the Teleport Station of Area 1 and gets `tests/world/station_scene_is_passed_over.cpp`.

### The first level in one go

`first_level` plays the first level as a player does, from the title and a new game to Area 1: a made-up gamepad presses what `tests/world/first_level.buttons` says, and nothing is given to Samus, moved or switched. Its time is made up too, so the six and a
half minutes take about a second. Everything drawn by chance is the same each time, so the same buttons lead to the same place, until something on the way changes. Then it says at which line it stopped, where she is, and shows a map of the walls around her.

`pulse_in_first_level` goes the same way up to the mark `scan_message` and on by `scanning_pulse.buttons`: the program takes a second file and the mark after which it is read.

`area7_between_seals` begins elsewhere: the line `begin` of `tests/world/first_seal_of_area7.buttons` names a level, a starting point and what she has, in place of the title and a new game. The rest is buttons alone, from the first seal of Area 7 to the second. It waits for places and not for numbers of steps, so it held at each of ten different moments of the beginning. The view's parts aren't looked at in it, as those are the first level's.

`area1_bomb` and `area1_to_area2` are the same for Area 1. The first, with `tests/world/bomb_of_area1.buttons`, takes the Bomb, reads its page, blows her way out, goes up, and jumps into the low tunnel as the ball, to the scene of the Teleport Station. The second, with `tests/world/seal_of_area1.buttons`, gives the seal the DNA, goes down through the drained pool and rides to Area 2. Each held at each of ten moments of the beginning.

`area9_drained_bed` is the same for Area 9, with `tests/world/drained_bed_of_area9.buttons`: from its seal down over the drained bed, a missile fired as she hangs at an edge, the big block pulled over by the Grapple Beam, and up where it was. It held at each of thirteen moments of the beginning.

`ridley_by_buttons` is the end of the game, with `tests/world/ridley.buttons`: the last save station, the title, the way up, Ridley and the credits. As no list of buttons lasts through his fight, two words, `goes_to_ridley` and `fights_ridley`, hand the gamepad to `tests/world/ridley_player.h`, which says in each step what is held by what is to be seen. A number after the file's name takes the place of its `$`, to try another beginning. `ridley_after_death` goes the same way up to the mark `fight`, and on by `ridley_after_death.buttons`.

`queen_to_title` is the longest of them: `tests/world/queen_to_surface.buttons` from the checkpoint after the Queen's death up to the last save station, with the Baby and its walls of crystal, and from its last mark on `ridley.buttons`, which passes over its own `begin` as she is there already.

A line of the file is what is pressed and for how many steps, or until when; its head says how. To mend or lengthen it, give the lines one by one: `build/first_level_probe -` (under `capped.py`, as every program) reads them as they are typed, says after each where she is and which
creature is near, and doesn't stop when a condition isn't reached. More words work there:

| word | what it does |
|---|---|
| `map 2000 900 50` | the walls around her: how far to the side, how far up and down, how wide a sign is |
| `where <name>` | where a thing of the level is |
| `aim y 5` | the controls, with the stick to the nearest creature; it is kept with the angle that it had |
| `state` | where she is |
| `write <file>` | all lines so far |

Where a creature may be in the way, let her shoot it: `l+@near+y* alone<900 300` follows the nearest one until none is there. A number of steps to wait holds only until something draws a random number more.

A changed line shifts everything after it, and with it where the creatures are. One that takes as many steps as before shifts less.

With `MSR_PICTURES=<folder>` a picture is saved at each `mark`. That asks the graphics card.
