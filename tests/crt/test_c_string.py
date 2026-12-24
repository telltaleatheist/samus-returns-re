"""The C library's string functions."""
from harness.differential import Block, Case, differential
from harness.original import code_bin

# strlen has 560 callers: 548 bl, 11 Thumb blx, and one b. These pass it a constant string, found by reading back from each
# call: the call's address, then the string's. The others pass a string of an object or an argument of their own.
STRLEN_CONSTANTS = {
    0x0026C4C0: 0x0026C698, 0x0046E89C: 0x0046E91C, 0x0046EA50: 0x0046ED70, 0x0046EB14: 0x0046ED94, 0x0046EBD8: 0x0046EDD0,
    0x0046EC9C: 0x0046EE0C, 0x0046EF10: 0x0046F220, 0x0046EFD4: 0x0046F244, 0x0046F098: 0x0046F268, 0x00494540: 0x0049483C,
    0x004945DC: 0x00494880, 0x00494948: 0x00494CE0, 0x005F2BB0: 0x005F2BF4, 0x00126204: 0x006C84D7,
}


@differential(0x002FD694, takes=["pointer"], returns="u32", sources=["src/crt/c_string.cpp"], glue="""
#include "crt/c_string.h"
extern "C" uint32_t ours(const char* text) { return msr::crt::string_length(text); }
""")
def strlen_002FD694(rng):
    for address in STRLEN_CONSTANTS.values():
        yield Case(Block(code_bin.string(address), at=address % 4))
    # The original steps bytes up to an aligned address, then words, and finds which byte of the last word is 0: every
    # start and end within a word, with a byte after the end that isn't 0 and then with one that is.
    for at in range(4):
        for length in range(13):
            for after in (b"\xFF", b"\0"):
                yield Case(Block(bytes(rng.randrange(1, 256) for _ in range(length)) + b"\0" + after * 4, at=at))
    # Bytes its test for a 0 could mistake: 0x01 (what it subtracts from), 0x80 and 0xFF.
    for byte in (0x01, 0x80, 0xFF):
        for at in range(4):
            yield Case(Block(bytes([byte]) * 9 + b"\0", at=at))
    yield Case(Block(bytes(rng.randrange(1, 256) for _ in range(5000)) + b"\0", at=1))
