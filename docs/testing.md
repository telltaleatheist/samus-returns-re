# Tests

A function we port is run beside the original: the player's own `code.bin` in Unicorn's ARM emulator, our C++ on this
machine, on the same inputs, with the results and the memory compared bit for bit. Nothing in the game runs under an
emulator; only the tests do. The test ledger runs them all and remembers what passed.

## Setting up

The tests are written for macOS and Linux (on Windows, WSL); so far they have run on macOS. They need Python 3.11 or later
with Unicorn, in a virtual environment, and a configured build folder (docs/build.md) for the tests of the program itself:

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
  hand fails. A test that crashes fails alone; the others go on.

## What makes a test due

Only what can change its outcome. Each pass is kept under a key, and a test is due when its key has no pass.

**A differential test** (`tests/harness/differential.py`) has three parts to its key:

| Part | What it is |
|---|---|
| `original` | the emulator's side: `tests/harness/original.py`, `code.bin`'s SHA-1, Unicorn's version |
| `inputs` | every case as data: the function's address, its arguments, the memory it starts from |
| `answers` | what our code returns and leaves in memory on those inputs |

If none of the three changed, the comparison can't come out differently. So a function added beside ours, a function
rewritten that still answers the same, a comment, a new case in another test, or a change to the ledger make nothing due.
To know our answers, `status` builds our side and runs it, which is quick; it never starts the emulator.

**An instruction test** (`tests/harness/instructions.py`) has the same three parts, and that file counts with
`original.py`.

**A program test** (`tests/harness/program.py`) counts the built program byte for byte, which comments and unlinked code
don't reach, and the code of its Python script. Files it lists count too: Python by its code, C++ by what the preprocessor
makes of it, headers included. What it reads and doesn't list isn't counted, so list it.

Python counts by its code: comments, docstrings and layout don't.

**Keep it so.** `original.py` reaches every differential test. What only some tests need goes in a file of its own, and
into the key of the tests that use it. Hooks on the emulator are put on at the first use, never when an object is made: a
hook that every test gets makes every test due when it changes.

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

- **The address** is the original's, odd for a Thumb function. `takes` lists `"pointer"` and `"u32"`; `returns` is `"void"`,
  `"u8"`, `"u16"`, `"u32"` or `"pointer"`.
- **`glue`** defines `ours`, which calls our function.
- **A `Block`** is memory the function gets a pointer to, `at` bytes past an aligned address. `(block, 4)` points into
  one, `None` is a null pointer. All of it is compared afterwards, with what lies around it.
- **`rng`** is seeded by the test's name, so the cases are the same every time.
- **Inputs come from the function's real callers.** Find them in `code.bin` first (every call to it, Thumb ones too, and
  every word naming it), give the function what they give it, and write the callers down. Then add the edges on purpose:
  empty, one, each alignment, the largest, the values its own code treats apart.
- **Break it.** Change our function so that it is wrong, see the test fail, put it back.

What a differential test can't do yet: float arguments and results, memory that holds pointers, functions that call the game's
allocator or intern a name, and functions that write the game's own data. A test that runs into one fails and says so.
`tests/data/test_packs.py` answers the allocator and the names for itself.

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

`harness` is the harness's and the ledger's own test: it makes the changes described above in a scratch copy, and checks
what is due after each.
