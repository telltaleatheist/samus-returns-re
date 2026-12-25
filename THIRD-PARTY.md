# Third-party code

| What | Where | License |
|---|---|---|
| [SDL3](https://libsdl.org) | linked, not included | zlib |
| [re-kit](https://github.com/telltaleatheist/re-kit), the setup kit | `extern/re-kit`, a submodule | MIT. What it carries is in its own `THIRD-PARTY.md` |
| [Lua 5.1.4](https://www.lua.org) | `extern/lua-5.1.4` as released; `src/game/lua/*.c` are changed copies of four of its files | MIT, Copyright (C) 1994-2008 Lua.org, PUC-Rio (`extern/lua-5.1.4/COPYRIGHT`) |
| The [A Link Between Worlds rebuild](https://github.com/telltaleatheist/link-between-worlds-re)'s gamepad code | adapted in `src/platform/input/pc_input.{h,cpp}` | MIT, by those files' own headers |
| The [A Link Between Worlds rebuild](https://github.com/telltaleatheist/link-between-worlds-re)'s sound mixer, at its commit d5f79675 | adapted in `src/platform/audio/mixer.{h,cpp}` and `src/platform/audio/adpcm.{h,cpp}` | MIT, by those files' own headers |
| The [A Link Between Worlds rebuild](https://github.com/telltaleatheist/link-between-worlds-re)'s renderer | adapted in `src/platform/gfx/graphics_card.{h,cpp}` and `src/platform/gfx/built_shaders.h`; the four commands of `tools/build_shaders.py` | MIT here, given by the same author; that project as a whole is GPL-2.0-or-later |
| [optimized-routines](https://github.com/ARM-software/optimized-routines) at commit 11253b0 | read beside the game's code for `src/crt/float_math.cpp`; nothing of it is included | MIT, Copyright (c) 1999-2018, Arm Limited |
