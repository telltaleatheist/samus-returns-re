"""The game's string object against the original's. Every function twice: with the program's own text copied, as code.bin has
it, and pointed at, as 0x1510B4 allows (docs/string-ids.md)."""
import zlib

from harness.differential import Block, Case, Object, ProgramText, differential
from harness.heap import Heap

SOURCES = ["src/game/base/string.cpp", "src/game/base/string_id.cpp"]
INCLUDE = '#include <new>\n#include "game/base/string.h"\nusing msr::String;\n'
BOTH = {"": Heap(), "_kept": Heap(keeps_text=True)}
TEXTS = [b"", b"a", b"abc", b"abcd", b"CTunableEnemyShield", b"Pok\xc3\xa9", b"\xff\x80", b"x" * 300]
PROGRAM_TEXT = 0x006E92A4


def both(address, takes, returns, glue):
    """A test for each way, named after the function that makes the cases."""
    def add(cases):
        for name, heap in BOTH.items():
            def one(rng, cases=cases):
                yield from cases(rng)
            one.__name__ = f"{cases.__name__}{name}_{address:08X}"
            differential(address, takes=takes, returns=returns, sources=SOURCES, additions=[heap], glue=INCLUDE + glue)(one)
        return cases
    return add


def name_hash(text):
    return zlib.crc32(text) ^ 0xFFFFFFFF


def texts(rng):
    yield from TEXTS
    for size in range(2, 20):
        yield bytes(rng.randrange(1, 128) for _ in range(size))
        yield bytes(rng.randrange(1, 256) for _ in range(size))


def string(text, hash=None):
    """A string that holds text, or nothing for None. A hash that isn't its text's shows whether a copy works it out."""
    if text is None:
        return Object("String", text_=None, length_=0, hash_=0xFFFFFFFF)
    return Object("String", text_=Block(text + b"\0"), length_=len(text), hash_=name_hash(text) if hash is None else hash)


def arguments(rng):
    """ASCII only: with other text the original's hash reads outside its table, FIX (A) in docs/fixes.md."""
    for text in filter(bytes.isascii, texts(rng)):
        for at in (0, 1, 3):
            yield Block(text + b"\0", at=at)
    yield None
    yield ProgramText(PROGRAM_TEXT)


@both(0x00191414, ["pointer"], "pointer", 'extern "C" void* ours(void* at) { return new (at) String; }')
def string_new_empty(rng):
    yield Case(Object("String"))


@both(0x001912A8, ["pointer", "pointer"], "pointer",
      'extern "C" void* ours(void* at, const char* text) { return new (at) String(text); }')
def string_new(rng):
    for text in arguments(rng):
        yield Case(Object("String"), text)


@both(0x001913C0, ["pointer", "pointer"], "pointer",
      'extern "C" void* ours(void* at, const String* other) { return new (at) String(*other); }')
def string_copy(rng):
    for text in [None, *texts(rng)]:
        yield Case(Object("String"), string(text))
    yield Case(Object("String"), string(b"abc", hash=7))


@both(0x001D0180, ["pointer", "pointer"], "void", 'extern "C" void ours(String* it, const String* other) { *it = *other; }')
def string_assign_string(rng):
    for old in (None, b"", b"before"):
        for text in [None, *texts(rng)]:
            yield Case(string(old), string(text))
        yield Case(string(old), string(b"abc", hash=7))
        same = string(old)
        yield Case(same, same)


@both(0x0016E660, ["pointer", "pointer"], "void", 'extern "C" void ours(String* it, const char* text) { it->set(text); }')
def string_set(rng):
    for old in (None, b"", b"before"):
        for text in arguments(rng):
            yield Case(string(old), text)
    own = Block(b"its own\0")
    yield Case(Object("String", text_=own, length_=7, hash_=name_hash(b"its own")), own)


# 26 callers. They give a text with its length and hash (0x1524D0, 0x191408), or null with the length that the text to come
# will have (0x191350, 0x1B2864). None gives a length shorter than its text.
@both(0x0016E6A4, ["pointer", "pointer", "u32", "u32"], "void",
      'extern "C" void ours(String* it, const char* text, int length, unsigned hash) { it->assign(text, length, hash); }')
def string_assign(rng):
    for old in (None, b"before"):
        for text in texts(rng):
            yield Case(string(old), Block(text + b"\0"), len(text), rng.getrandbits(32))
        yield Case(string(old), Block(b"short\0"), 9, 1)
        for length in (0, 1, 12):
            yield Case(string(old), None, length, 0)
        yield Case(string(old), None, 0, 5)


@both(0x001D019C, ["pointer"], "void", 'extern "C" void ours(String* it) { it->clear(); }')
def string_clear(rng):
    for text in (None, b"", b"before"):
        yield Case(string(text))


@both(0x001B28E8, ["pointer"], "void", 'extern "C" void ours(String* it) { it->~String(); }')
def string_delete(rng):
    for text in (None, b"", b"before"):
        yield Case(string(text))


# 675 callers. A string without text against "" or null is left out: FIX (A) in docs/fixes.md.
@both(0x0016EDA8, ["pointer", "pointer"], "bool",
      'extern "C" bool ours(const String* it, const char* text) { return *it == text; }')
def string_equals(rng):
    for text in texts(rng):
        for other in (text, text + b"x", text[:-1], text[:-1] + b"\x01", b"abd"):
            yield Case(string(text), Block(other + b"\0"))
        yield Case(string(text), None)
    yield Case(string(None), Block(b"abc\0"))
