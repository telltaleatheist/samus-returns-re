# Building

The first program, `msr_native`, opens the player's own dump of the game, checks that its code is the release this
project is made from, and says so (docs/game-code.md). Then it runs the game.

You need CMake 3.21 or later, Ninja, a C++20 compiler (clang or GCC; on Windows clang-cl) and SDL3. The setup kit is a submodule:

```sh
git submodule update --init
```

**macOS** (SDL3 from Homebrew)

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew
ninja -C build msr_native
```

**Linux.** Where the distribution has no SDL3 package (Ubuntu 24.04), build SDL3 into a prefix first and name it:

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=$HOME/sdl3
ninja -C build msr_native
```

**Windows**, in the Visual Studio x64 command prompt, with SDL3's VC development package and LLVM's clang-cl (it was built with 23.1.4). Visual Studio's own headers and libraries are used, but not its compiler:
CMake stops if it is asked for ("Arithmetic", below). `SDL3.dll` is copied beside the program.

```bat
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_PREFIX_PATH=C:\path\to\SDL3
ninja -C build msr_native
```

Every build is optimized (`Release`) unless `-DCMAKE_BUILD_TYPE` names another, on Windows too, where CMake by itself takes `Debug`.

## Running

```sh
build/msr_native
```

Without an option it runs the game in a window, until you close it, with the dump that it remembers. Where there is none, or it isn't right, a page in that window asks for it ([config.md](config.md), "The first start").
`--window` is the same, for a start with other options: `--window --dump "/path/to/your dump.3ds"`.

`--check` says whether the dump is right and ends, without a window. So does `--dump <file>` alone, for that file.

`--file <name>` also opens one of the game's files by its name and says how long it is.

`--frames <count>` runs the main loop that many times, at the game's speed, and ends (docs/main-loop.md). Without `--window` it opens none and draws nothing, unless `--picture <file>` asks for the last
picture as a PNG file. After drawing, the program says how many pieces it drew and which it left out, and why.

The dump is remembered, so the next start needs no `--dump`. `--write-dir <folder>` keeps the settings somewhere else than
the user folder; development and test runs always give one (docs/config.md). The exit code is 0 when the dump is right, 1
when it isn't or something failed, 2 when the arguments make no sense.

The tests: docs/testing.md.

## Arithmetic

What to write for each of the original's instructions is in docs/arm-arithmetic.md.

The original's numbers have to come out the same on every machine, so the build fixes how arithmetic is compiled:

- **`shared/game_flags.txt`** holds the flags that decide what is computed: no fused multiply-add, no fast math, integers that
  wrap, square roots by the processor. Every target gets them, the submodules' too, and the differential tests build with the same file. A line for clang alone goes to
  the game's own code. clang-cl gets the same ones, each behind `/clang:`.
- **Microsoft's compiler is refused.** It has no flag for integers that wrap and none for the 3DS's denormals, so the game might play differently with it and nobody would be told.
- **`arithmetic_probe` shows that a build counts right**, without the game: `arithmetic_probe tests/crt/arithmetic.txt` ([arm-arithmetic.md](arm-arithmetic.md), "On every computer").
- **Conversions are errors in our code.** A float turned into an integer, or a double into a float, without a cast doesn't
  compile: the 3DS converts out-of-range numbers and NaN differently from a PC, so each one has to be a decision.
- **Wrap-around is written out.** Where the original's integers wrap, the code says so with unsigned arithmetic.
  `-fwrapv` is in the flags as a safety net, for a place somebody missed. Nothing may count on it.

A pointer cast to an integer too small to hold it doesn't compile either: nothing here depends on the size of a pointer.

## Layout

| Folder | What |
|---|---|
| `src/app` | the program |
| `src/game` | the game's own code and data readers |
| `src/crt` | the original's C library functions that the game's code calls |
| `src/platform` | the PC's side: files, settings, text |
| `shared` | data files the build and the program read |
| `tests`, `tools` | the tests and the ledger that runs them |
| `extern` | `lua-5.1.4`, Lua's source as released (docs/lua.md), and `re-kit`, the setup kit, a submodule: its 3DS dump reader, its page for the controls and its letters are built |

The 3DS parts shared with the author's other 3DS rebuild join `extern` as a submodule of their own; `CMakeLists.txt` marks
the place, after the arithmetic flags and before our own targets.
