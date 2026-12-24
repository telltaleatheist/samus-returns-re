# Building

The first program, `msr_native`, opens the player's own dump of the game, checks that its code is the release this
project is made from, and says so (docs/game-code.md). It opens no window yet.

You need CMake 3.21 or later, Ninja, a C++20 compiler and SDL3. The setup kit is a submodule:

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

**Windows**, in the Visual Studio x64 command prompt, with SDL3's VC development package. `SDL3.dll` is copied beside the
program.

```bat
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:\path\to\SDL3
ninja -C build msr_native
```

## Running

```sh
build/msr_native --dump "/path/to/your dump.3ds"
```

The dump is remembered, so the next start needs no `--dump`. `--write-dir <folder>` keeps the settings somewhere else than
the user folder; development and test runs always give one (docs/config.md). The exit code is 0 when the dump is right, 1
when it isn't or something failed, 2 when the arguments make no sense.

The test runs the program on made-up dumps, and on a real one when `MSR_DUMP` names it:

```sh
MSR_PROGRAM=build/msr_native MSR_DUMP="/path/to/your dump.3ds" python3 tests/app/test_open_dump.py
```

`sha1_test` checks the hash by itself: `ninja -C build sha1_test && build/sha1_test`.

## Arithmetic

The original's numbers have to come out the same on every machine, so the build fixes how arithmetic is compiled:

- **`shared/game_flags.txt`** holds the flags that decide what is computed: no fused multiply-add, no fast math. Every
  target gets them, the submodules' too, and a test that compiles a source by itself reads the same file. MSVC gets
  `/fp:precise`.
- **Conversions are errors in our code.** A float turned into an integer, or a double into a float, without a cast doesn't
  compile: the 3DS converts out-of-range numbers and NaN differently from a PC, so each one has to be a decision.
- **Wrap-around is not left to a flag.** Where the original's integers wrap, the code says so with unsigned arithmetic.
  `-fwrapv` is left out, so that nothing comes to depend on it.

A pointer cast to an integer too small to hold it doesn't compile either: nothing here depends on the size of a pointer.

## Layout

| Folder | What |
|---|---|
| `src/app` | the program |
| `src/game` | the game's own code and data readers |
| `src/platform` | the PC's side: files, settings, text |
| `shared` | data files the build and the program read |
| `extern` | submodules: `re-kit`, the setup kit, whose 3DS dump reader is the only part built |

The 3DS parts shared with the author's other 3DS rebuild join `extern` as a submodule of their own; `CMakeLists.txt` marks
the place, after the arithmetic flags and before our own targets.
