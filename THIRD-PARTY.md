# Third-party code

| What | Where | License |
|---|---|---|
| [SDL3](https://libsdl.org) | linked, not included | zlib |
| [re-kit](https://github.com/telltaleatheist/re-kit), the setup kit | `extern/re-kit`, a submodule | MIT. What it carries is in its own `THIRD-PARTY.md` |
| [Lua 5.1.4](https://www.lua.org) | `extern/lua-5.1.4` as released; `src/game/lua/*.c` are changed copies of four of its files | MIT, Copyright (C) 1994-2008 Lua.org, PUC-Rio (`extern/lua-5.1.4/COPYRIGHT`) |
| The [A Link Between Worlds rebuild](https://github.com/telltaleatheist/link-between-worlds-re)'s gamepad code | adapted in `src/platform/input/pc_input.{h,cpp}` | MIT, by those files' own headers |
| The [A Link Between Worlds rebuild](https://github.com/telltaleatheist/link-between-worlds-re)'s sound mixer, at its commit d5f79675 | adapted in `src/platform/audio/mixer.{h,cpp}` and `src/platform/audio/adpcm.{h,cpp}` | MIT, by those files' own headers |
| [albw-native](https://github.com/spacestate1/albw-native) at commit d6a82b31, the last before it changed to the GPL | by way of the A Link Between Worlds rebuild: the interface, the order of the steps and some rules of `src/platform/audio/mixer.{h,cpp}`, from its `native/audio/mixer.c` and `audio.h` and `native/sdk/snd.c`; the sticks' scaling in `src/platform/input/pc_input.{h,cpp}`, from its `native/platform/input.c` | MIT, Copyright (c) 2026 albw-native contributors ([the notice](licenses/albw-native-MIT.txt)) |
| The [A Link Between Worlds rebuild](https://github.com/telltaleatheist/link-between-worlds-re)'s renderer | adapted in `src/platform/gfx/graphics_card.{h,cpp}` and `src/platform/gfx/built_shaders.h`; the four commands of `tools/build_shaders.py` | MIT here, given by the same author; that project as a whole is GPL-2.0-or-later |
| [Jura](https://github.com/alexeiva/jura) at commit fde9a3a1 | `shared/letters/Jura-Medium.ttf`, a smaller file without its Kayah Li letters, which is built into the program ([how it was made](docs/texts.md#letters-that-the-game-never-had)) | SIL Open Font License 1.1, Copyright 2019 The Jura Project Authors ([the license](licenses/Jura-OFL.txt)) |
| [optimized-routines](https://github.com/ARM-software/optimized-routines) at commit 11253b0 | read beside the game's code for `src/crt/float_math.cpp`; nothing of it is included | MIT, Copyright (c) 1999-2018, Arm Limited |
