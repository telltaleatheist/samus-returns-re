# The game's code, from the player's dump

The program reads `code.bin` from the dump's ExeFS into memory at start, through the setup kit's 3DS reader
(`extern/re-kit`, `rekit/ds_dump.h`), which undoes its compression. It is never written to disk. `src/platform/fs/game_code.cpp`.

The one release this project is made from:

| | |
|---|---|
| Release | USA, version 0 |
| Product code | CTR-P-A9AE |
| Title | 00040000001BB200 |
| `code.bin`, unpacked | 6,754,304 bytes, SHA-1 `5ec9eb9b2c37b8a0ddfe89d80d0894a5bfdaa890` |

Checked in this order, each with its own message (`dump.*` in `shared/strings.csv`):

1. The file is a 3DS game image (.3ds, .cci, .cxi or .cia), whole and decrypted. The program holds no keys and decrypts
   nothing; an encrypted dump is refused with a sentence that says so.
2. The title is the USA release's. Another region's release is known by its product code, which differs in the last letter; the rest is another game.
3. The code's size and SHA-1 are version 0's. An updated, patched or damaged copy is refused.

Only a dump that passes all three is remembered.
