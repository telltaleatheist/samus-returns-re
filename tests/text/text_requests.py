#!/usr/bin/env python3
"""The game's texts, ours (src/game/text/texts.h) against the original's: choosing a language file, reading it, the credits' lines,
a key's text, and a label's keys replaced. Both load from the devices of tests/file/device_requests.py.

`text_requests.py made_up` draws files and requests; every key and text is made up. `text_requests.py real` reads the eight
language files that the game's code names from the player's own dump (MSR_DUMP), asks for every key, and puts every text through the replacing.
There a text shows only as a hash and a length, on both sides. Run by the test ledger, which sets MSR_PROGRAM."""
import os
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "file"))
import device_requests as files  # noqa: E402
from device_requests import SCRATCH, allocate, call, out, put, uc, word  # noqa: E402
import packs  # noqa: E402
from harness.original import RETURN  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402

TABLE, SET_TEXT = 0x76F250, RETURN + 0x304
hidden, console = [], [0]
# What the console's language is; a label told that its text changed.
for called, answer in {0x1007D6: lambda: console[0], SET_TEXT: lambda: 0}.items():
    files.CALLED[called] = answer
    uc.hook_add(UC_HOOK_CODE, files.at_call, begin=called, end=called)


def u8(at):
    return uc.mem_read(at, 1)[0]


def text_shown(at):
    """A wide string of the game's."""
    text, length = word(at + 4), word(at + 8)
    data = bytes(uc.mem_read(text, 2 * length)) if text and length else b""
    return f"{name_hash_of(data):08x}:{length}" if hidden else data.hex()


def name_hash_of(data):
    return packs.zlib.crc32(data) ^ 0xFFFFFFFF


def texts():
    table = call(0x149334, allocate(0x1044))
    uc.mem_write(table + 0x3C, b"\0")   # not set before the first file is loaded
    put(TABLE, table)


def start(number):
    console[0] = number
    call(0x11F844, word(TABLE))


def load(path, credits_only):
    at = SCRATCH + 0x600
    uc.mem_write(at, path.encode() + b"\0")
    call(0x1345DC, word(TABLE), at, credits_only)


def find(key):
    uc.mem_write(SCRATCH + 0x600, bytes.fromhex(key) + b"\0")
    call(0x1B2D94, SCRATCH + 0x5F0, SCRATCH + 0x600)
    call(0x183F70, SCRATCH + 0x5D0, word(TABLE), SCRATCH + 0x5F0)
    out.append("text " + text_shown(SCRATCH + 0x5D0))


def with_keys(text):
    text = files.shown(text)
    """Told to a label that replaces keys: of the label only what the function uses is there."""
    label, given, empty = allocate(0x200), SCRATCH + 0x5D0, SCRATCH + 0x5F0
    uc.mem_write(label, bytes(0x200))
    put(empty, 0)
    at = allocate(len(text) // 2 + 2)
    uc.mem_write(at, bytes.fromhex(text) + b"\0\0")
    call(0x1522DC, given, at)
    call(0x1522DC, label + 0xF4, empty)
    call(0x1522DC, label + 0x108, empty)
    uc.mem_write(label + 0x181, b"\1")
    vtable = allocate(0x60)
    put(vtable + 0x5C, SET_TEXT)
    put(label, vtable)
    call(0x503A9C, label, given)
    out.append("text " + text_shown(label + 0xF4))


files.COMMANDS.update({"texts": texts, "start": start, "use": lambda n: call(0x2F3B0C, word(TABLE), n), "load": load, "find": find, "with_keys": with_keys,
                       "hide": lambda: hidden.append(1)})


def show():
    table = word(TABLE)
    if not table:
        return
    out.append(f"texts {word(table + 0xC)} language {word(table + 0x1040)} end {u8(table + 0x3C)}")
    for i in range(word(table + 0x38)):
        line = word(table + 0x40 + 4 * i)
        out.append(f"credits {text_shown(line)} {u8(line + 0x14)}{u8(line + 0x15)}{u8(line + 0x16)}")


files.SHOW_TOO.append(show)

NAMES = [f"system/localization/{name}.txt" for name in
         ("mse_english", "us_english", "eu_german", "eu_italian", "us_french", "japanese", "us_spanish", "eu_dutch")]
KEYS = [f"GUI_{i}" for i in range(12)] + ["CREDIT_END", "CREDIT_TITLE_1", "CREDIT_SUBTITLE_1", "A_CREDIT_SUBTITLE", "CREDIT_1", "CREDIT_2", "credit_1",
                                          "CREDIT_TITLE_CREDIT_SUBTITLE", "", "x" * 200, "k\1ey", "\1", "m\1\1n", "last\1"]


# 0x1B2C20 adds to a text of 266 to 511 characters by way of the stack, where it has room for 265 and the zero: no text is added to past that.
LONGEST = 265


def wide(rng):
    if rng.random() < 0.12:
        return "_END_"
    length = rng.choice((0, 1, 2, 5, 30, 300))
    return "".join(chr(rng.choice((rng.randrange(1, 0x80), rng.randrange(1, 0x100), rng.randrange(1, 0xD800)))) for _ in range(length))


def made_up(rng):
    yield ("new",)
    for name in NAMES:
        if rng.random() < 0.85:
            pairs = [(rng.choice(KEYS), wide(rng)) for _ in range(rng.randrange(0, 40))]
            data = b"head" + rng.randbytes(4) + b"".join(k.encode("latin-1") + b"\0" + t.encode("utf-16-le") + b"\0\0" for k, t in pairs)
            yield "file", "rom", name, "whole", (data[:rng.randrange(9)] if rng.random() < 0.1 else data).hex() or "-"
    yield ("boot",)
    yield ("texts",)
    for _ in range(rng.randrange(8, 25)):
        what = rng.randrange(100)
        if what < 12:
            yield "start", rng.choice((*range(12), 200))
        elif what < 25:
            yield "use", rng.choice((*range(10), -1))
        elif what < 38:
            yield "load", rng.choice(NAMES + ["nowhere.txt"]), rng.getrandbits(1)
        elif what < 65:
            # Not longer: a key of 256 fills the original's array, and what lies behind it is read as text too.
            key = rng.choice(KEYS + ["nothing", "y" * 255, "z" * 253 + "\1a", "z" * 254 + "\1"])
            yield "find", key.encode("latin-1").hex()
        else:
            parts = [rng.choice(("#", "#", rng.choice(KEYS), "nothing", " ", wide(rng))) for _ in range(rng.randrange(1, 8))]
            yield "WITH KEYS", "".join(parts)


def short_enough(command):
    """A key's own text may be long, but nothing may follow it then."""
    if command[0] != "WITH KEYS":
        return [command]
    text, length = command[1], 0
    for i, part in enumerate(text.split("#")):
        if (length > LONGEST and part) or (i % 2 and len(part) > LONGEST):
            return []
        if i % 2:
            before = list(out)
            find("".join(chr(ord(c) & 0xFF) for c in part).split("\0")[0].encode("latin-1").hex())
            length += len(out[-1].split(" ")[-1]) // 4 if out[-1] != "text " else 0
            out[:] = before
        else:
            length += len(part)
            if length > LONGEST:
                return []
    return [("with_keys", text.encode("utf-16-le").hex() or "-")]


LANGUAGES = iter(enumerate(NAMES[:7] + NAMES[1:2] + NAMES[7:]))


def real(_rng):
    """One language to a run."""
    number, name = next(LANGUAGES)
    data = packs.RomFs(os.environ["MSR_DUMP"]).read(name)
    yield ("new",)
    yield "file", "rom", name, "whole", data.hex()
    yield ("boot",)
    yield ("hide",)
    yield ("texts",)
    yield "start", CONSOLE[number]
    yield "use", number
    at = 8
    while at < len(data):
        end = data.index(0, at)
        key, at = data[at:end], end + 1
        first = at
        while data[at:at + 2] != b"\0\0":
            at += 2
        text, at = data[first:at], at + 2
        yield "find", key.hex()
        if 0 < len(text) // 2 <= LONGEST:
            yield "with_keys", text.hex()
        label = "#" + key.decode("latin-1") + ("#." if len(text) // 2 < LONGEST else "#")
        yield "with_keys", label.encode("utf-16-le").hex()
    yield "load", name, 1


CONSOLE = (1, 1, 3, 4, 2, 0, 5, 9, 8)   # the console's language for each of the game's numbers; none gives the studio's


if __name__ == "__main__":
    if sys.argv[1] == "real":
        files.main("text_requests real", real, 9, lambda command: [command])
    else:
        files.main("text_requests", made_up, 300, short_enough)
