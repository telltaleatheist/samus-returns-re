#!/usr/bin/env python3
"""Fonts, ours (src/game/text/font.h, fonts.h) against the original's: what is worked out of a font's file, compared bit for bit, and fonts asked for by name
and stage. They are loaded as in tests/resource/graphics_requests.py.

`font_requests.py made_up` draws the files and requests. `font_requests.py real` takes the fonts of the player's own dump (MSR_DUMP), with their
textures and glyph tables, and compares every glyph. Run by the test ledger, which sets MSR_PROGRAM."""
import os
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "resource"))
import graphics_requests as graphics  # noqa: E402
from graphics_requests import files, u16  # noqa: E402
from device_requests import SCRATCH, allocate, call, out, put, uc, word  # noqa: E402
import packs  # noqa: E402
from resource_requests import resource  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402

SCENE = 0x76F360
manager, seen = [0], []
# The font put into the scene's list and its stage: the scene isn't in this test. When there is no file it gets a null.
for called in (0x15B088, 0x19B1B4):
    files.CALLED[called] = lambda: 0
    uc.hook_add(UC_HOOK_CODE, files.at_call, begin=called, end=called)


def measures(font):
    part = font + 0x10
    count = word(part + 0x54)
    texture = word(part + 0x48) if word(part + 0x44) else 0
    out.append(f"measures {count} {graphics.records[texture] if texture else -1} {word(part + 0x4C)} {word(part + 0x50)} {u16(part + 0x5C)} {u16(part + 0x58)} "
               f"{u16(part + 0x5A)}")
    for i in range(count):
        pairs = [word(word(part + array) + 8 * i + at) for array in (0x60, 0x78, 0x90) for at in (0, 4)]
        out.append(" ".join(f"{bits:08x}" for bits in (*pairs, word(word(part + 0xA8) + 4 * i))))
    if word(part + 0x44):
        out.append("characters " + " ".join(f"{call(0x5E08AC, part, c)}:{call(0x5E0358, font, c)}:{call(0x5E0394, font, c)}" for c in graphics.CHARACTERS))


def measure(name):
    font = call(0x57D10C, allocate(0xD0))
    call(0x584598, font + 0x10, resource(name))
    measures(font)


def string(text):
    """A string of the game's."""
    at, chars = allocate(0x14), allocate(len(text) + 1)
    uc.mem_write(chars, text.encode() + b"\0")
    call(0x1912A8, at, chars)
    return at


def fonts():
    """Of the menus' manager only its tables of names and fonts are there."""
    manager[0] = allocate(0x200)
    uc.mem_write(manager[0], bytes(0x200))
    for at in [manager[0] + 0x88 + 44 * stage for stage in range(5)] + [manager[0] + 0x164]:
        put(at + 4, allocate(4 * 13), 13, 13)
        uc.mem_write(word(at + 4), bytes(4 * 13))
    scene = allocate(0x220)
    uc.mem_write(scene, bytes(0x220))
    put(SCENE, scene)
    seen.clear()


def name_font(name, file, other, value, flag):
    call(0x44C3A8, manager[0], string(name), string(file), string(files.shown(other)), value, flag)


def named(name):
    at = call(0x449C40, manager[0], string(name))
    out.append(f"named {files.text_at(word(at))} [{files.text_at(word(at + 0x14)) if word(at + 0x14) else ''}] {word(at + 0x28)} {graphics.u8(at + 0x2C)}" if at else "named -")


def font(stage, name):
    one = call(0x44C79C, manager[0], stage, string(files.shown(name)))
    if one and one not in seen:
        seen.append(one)
    out.append(f"font {seen.index(one) if one else -1}")
    if one:
        measures(one)


files.COMMANDS.update({"measure": measure, "fonts": fonts, "name_font": name_font, "named": named, "font": font})
TEXTURES, FONTS, TABLES = graphics.NAMES[:4], [*graphics.FONTS, "none.bfont"], graphics.TABLES
CALLED = ["title", "text", "small", "f0.bfont"]


def made_up(rng):
    yield ("new",)
    graphics.records.clear()
    for name in TEXTURES + FONTS + TABLES:
        yield "name", name
    for i, name in enumerate(TEXTURES):
        if rng.random() < 0.9:
            yield "file", "rom", name, "whole", graphics.texture_file(rng, i).hex()
    for name in TABLES:
        yield "file", "rom", name, "whole", graphics.glyph_table(rng).hex()
    for name in FONTS[:3]:
        yield "file", "rom", name, "whole", graphics.font_file(rng, rng.choice(TEXTURES), rng.choice(TABLES)).hex()
    yield ("boot",)
    yield ("graphics",)
    for name in FONTS[:3]:
        yield "load", name, 1, 0xC
        yield "measure", name
        if rng.random() < 0.5:
            yield "give", name
    yield ("fonts",)
    for _ in range(rng.randrange(6, 16)):
        what = rng.randrange(10)
        if what < 3:
            yield "name_font", rng.choice(CALLED), rng.choice(FONTS), rng.choice(("-", "other")), rng.randrange(3), rng.getrandbits(1)
        elif what < 5:
            yield "named", rng.choice(CALLED + ["nobody"])
        else:
            yield "font", rng.randrange(5), rng.choice(3 * CALLED + FONTS + ["-"])


def real(_rng):
    rom, found = packs.RomFs(os.environ["MSR_DUMP"]), {}
    for pack in packs.packs_of(rom):
        whole = rom.read(pack)
        found.update({number: bytes(whole[start:end]) for number, start, end in packs.read_pack(whole) if whole[start:start + 4] in (b"MFNT", b"MTXT", b"MUCT")})
    named_in = lambda data, at: data[struct.unpack_from("<I", data, at)[0]:].split(b"\0")[0].decode()   # noqa: E731
    texts = [data for data in found.values() if data[:4] == b"MFNT"]
    if not texts:
        raise SystemExit("no fonts in the dump")
    yield ("new",)
    for i, data in enumerate(texts):
        yield "name", f"font{i}.bfont"
        yield "file", "rom", f"font{i}.bfont", "whole", data.hex()
    for name in dict.fromkeys(named_in(data, at) for data in texts for at in (8, 0x24)):
        yield "name", name
        yield "file", "rom", name, "whole", found[files.name_hash(name)].hex()
    yield ("boot",)
    yield ("graphics",)
    yield ("fonts",)
    for i in range(len(texts)):
        yield "name_font", f"font{i}", f"font{i}.bfont", "-", 0, 1
        yield "font", 1, f"font{i}"
    graphics.CHARACTERS = tuple(range(1, 0x250))
    yield ("every",)
    for i in range(len(texts)):
        yield "font", 1, f"font{i}"


files.COMMANDS["every"] = lambda: None

if __name__ == "__main__":
    if sys.argv[1] == "real":
        graphics.loads.files.main("font_requests real", real, 1, lambda command: [command])
    else:
        graphics.loads.files.main("font_requests", made_up, 120, lambda command: [command])
