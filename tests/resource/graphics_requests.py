#!/usr/bin/env python3
"""What the renderer makes of loaded files, ours (src/game/resource/graphics_resource.h) against the original's, with the original's
own maker (0x153918). It draws textures, given to the three texture units, loaded, held and given back, and records of the
texture pool taken and freed besides.

After each request it compares what tests/resource/resource_requests.py does, and: the file's bytes but for the two offsets that the
original keeps there as addresses, each resource's type, the texture made of it, its record and where its texels lie, and what
the units are set to. Every name and byte is made up. Run by the test ledger, which sets MSR_PROGRAM."""
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import resource_requests as loads  # noqa: E402
from resource_requests import files, resource  # noqa: E402
from device_requests import call, out, put, slot, uc, word  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402

POOL, USED, CURRENT, UNITS = 0x7AD48C, 0x7646E8, 0x7AD480, (0x7ADCE0, 0x7ADD1C, 0x7ADD40)
SET = (0x54A51C, 0x54A5DC, 0x54A69C)
TEXTURE, FONT, GLYPHS = 3, 5, 8
uc.mem_write(0x54DE84, struct.pack("<I", 0xE320F000))   # FIX (bug), done to the original: a font leaves its texture to that one's own resource
records, spare = {}, []
QUIET = files.RETURN + 0x304   # an allocator's function around the pool's start, which answers nothing
for called, answer in {QUIET: lambda: 0, 0x5E8B18: lambda: files.allocate(files.arg(0)),
                       0x1C999C: lambda: files.arg(0)}.items():   # its allocator; the chip's address for a texel: as it is
    files.CALLED[called] = answer
    uc.hook_add(UC_HOOK_CODE, files.at_call, begin=called, end=called)


def u8(at):
    return uc.mem_read(at, 1)[0]


def u16(at):
    return struct.unpack("<H", uc.mem_read(at, 2))[0]


def file_of(one):
    """The address of its file's bytes, and how many."""
    return slot(word(one + 0xC), 0x14), slot(word(one + 0xC), 0x18)


def made_texture(one):
    """The texture's object, when there is one with a picture."""
    thing = word(one + 0x30) if one and word(one) == 0x6E77C4 and u8(one + 0x34) == TEXTURE else 0
    return thing if thing and u8(thing) else 0


def made(one, kind):
    """Any other object."""
    thing = word(one + 0x30) if one and word(one) == 0x6E77C4 and u8(one + 0x34) == kind else 0
    return thing if thing and u8(thing) else 0


OFFSETS = {TEXTURE: (0x18, 0x1C), FONT: (8, 0x20, 0x24), GLYPHS: (0xC,)}   # in the file, where the original keeps addresses


def loaded(one):
    if not one:
        out.append("loaded 00000000 ")
        return
    at, size = file_of(one)
    data = bytearray(uc.mem_read(at, size))
    kind = u8(one + 0x34) if word(one) == 0x6E77C4 else 0
    if made(one, kind):
        for offset in OFFSETS.get(kind, ()):
            if there := struct.unpack_from("<I", data, offset)[0]:
                struct.pack_into("<I", data, offset, there - at)
    out.append(f"loaded {word(one + 8):08x} {data.hex()}")


loads.loaded = loaded


def graphics():
    loads.resources()
    put(word(loads.MANAGER) + 0x78, 0x153918)
    put(files.VTABLE + 0x30, QUIET)
    call(0x5FA448)   # how the units and what is asked of them begin
    call(0x1715D8)
    call(0x54AB6C)
    records.clear()
    records.update({word(POOL + 4 * i): i for i in range(512)})
    uc.mem_write(files.SCRATCH + 0x400, one_picture(8, 8, 7, 1, bytes(64)))


def one_picture(width, height, form, sizes, texels, count=1, gap=0):
    """A CTPK of one picture."""
    at = 0x48 + gap
    lengths = struct.pack("<2I", len(texels), 0)
    record = struct.pack("<4I2H2BH2I", 0, len(texels), gap, form, width, height, sizes, 2, 0, 0x40 // 4, 0)
    return struct.pack("<4s2H6I", b"CTPK", 1, count, 0x48, len(texels), 0, 0, 0, 0) + record + lengths + bytes(at - 0x48) + texels


def fill(many):
    for _ in range(many):
        call(0x54A488, files.SCRATCH + 0x3F0, 8, 8, 7, files.SCRATCH + 0x400, 0, 0, 0)
        if one := word(files.SCRATCH + 0x3F0):
            spare.append(one)
    out.append(f"spare {len(spare)}")


def free(which):
    call(0x171318, spare.pop(which))
    out.append(f"spare {len(spare)}")


def set_unit(unit, name):
    one = resource(name)
    thing = made_texture(one)
    call(SET[unit], word(thing + 4) if thing else 0)


def type_of(held):
    """The maker's object around an open file, never used."""
    call(0x1B2D94, files.SCRATCH + 0x10, files.SCRATCH + 0xE0)
    out.append(f"type {u8(call(0x153918, files.held[held], files.SCRATCH + 0x10, 2) + 0x34)}")


files.COMMANDS.update({"graphics": graphics, "fill": fill, "free": free, "set_unit": set_unit, "type": type_of})


def show():
    if not records:
        return
    out.append(f"pool {word(USED)}")
    alive = {}
    for name in files.names:
        one = resource(name)
        if not one or word(one) != 0x6E77C4:
            continue
        line = f"graphics {name} {u8(one + 0x34)}"
        if thing := made_texture(one):
            file = files.text_at(word(word(thing + 0x1C)))
            line += f" [{file}] " + " ".join(str(word(thing + 8 + 4 * i)) for i in range(5))
            if texture := word(thing + 4):
                texels = word(texture + 0x20)
                alive[texels] = name
                line += (f" record {records[texture]} place {word(texture + 0x24)} at {texels - file_of(one)[0]} format {word(texture + 0xC)}"
                         f" {u16(texture + 0x10)}x{u16(texture + 0x12)} {u8(texture + 0x14)}")
        if thing := made(one, GLYPHS):
            line += f" glyphs {word(thing + 0x14)} " + " ".join(str(call(0x5DEF44, thing, c)) for c in CHARACTERS)
        if thing := made(one, FONT):
            texture = word(thing + 4)
            line += f" font {records[texture] if texture else -1} {word(word(thing + 8) + 0x1C)} " + " ".join(str(call(0x5DEF3C, thing, c)) for c in CHARACTERS)
        out.append(line)
    for unit, at in enumerate(UNITS):
        if word(at) not in alive and word(at):   # FIX (A), done to the original: a unit lets go of a texture that is gone
            put(at, 0)
            put(CURRENT + 4 * unit, 1)
        current = word(CURRENT + 4 * unit)
        out.append(f"unit {unit} {records.get(current, -1)} {alive.get(word(at), 'gone')} {u16(at + 4)}x{u16(at + 6)} {u8(at + 8)} {u8(at + 0x15)}")


files.SHOW_TOO.append(show)


# --- the draws -----------------------------------------------------------------------------------------------------------------

CHARACTERS = (0, 32, 65, 66, 67, 300, 0xFFFF)
BITS = {0: 32, 1: 24, 2: 16, 3: 16, 4: 16, 5: 16, 6: 16, 7: 8, 8: 8, 9: 8, 10: 4, 11: 4, 12: 4, 13: 8, 0x10: 32, 0x20: 32, 14: 24, 99: 24}
NAMES = [f"t{i}.bctex" for i in range(6)] + ["maps/textures/t7.bctex", "u0.bcmdl", "u1.bin"]
FONTS, TABLES = ["f0.bfont", "f1.bfont", "fonts/f2.bfont"], ["g0.buct", "g1.buct"]
LETTERS = [b"MMDL", b"MSHD", b"MANM", b"MTXT", b"MCAN", b"MFNT", b"MPSY", b"MLTG", b"MUCT"]


def texture_file(rng, number):
    form, sizes = rng.choice(list(BITS)), rng.choice((0, 1, 1, 2, 3))
    width, height = rng.choice((8, 16, 32)), rng.choice((8, 16, 32))
    length = sum((width >> i) * (height >> i) * BITS[form] // 8 for i in range(max(sizes, 1)))
    picture = one_picture(width, height, form, sizes, rng.randbytes(length), int(rng.random() < 0.9), rng.choice((0, 0x38)))
    at = rng.choice((0x20, 0x80))
    named, pictured = rng.random() < 0.85, rng.random() < 0.92
    header = struct.pack("<4s7I", b"MTXT", 0x40001, *(rng.randrange(1 << 20) for _ in range(4)), (at + len(picture)) * named, at * pictured)
    return header + bytes(at - 0x20) + picture + b"picture%d\0" % number


def glyph_table(rng):
    count, gap = rng.choice((0, 1, 5, 30)), rng.choice((0, 8))
    entries = b"".join(struct.pack("<2HI", rng.choice((*CHARACTERS, rng.randrange(1 << 16))), rng.randrange(1 << 16), rng.choice((rng.randrange(40), rng.randrange(1 << 32))))
                       for _ in range(count))
    return struct.pack("<4s3I", b"MUCT", 0x30001, count, 0x10 + gap) + bytes(gap) + entries


def font_file(rng, texture, table):
    """Its glyphs' numbers are small, or anything."""
    def number():
        return rng.choice((rng.randrange(40), rng.randrange(1 << 16), 0xFFFF - rng.randrange(9)))
    count = rng.choice((0, 1, 2, 7, 40))
    glyphs = b"".join(struct.pack("<7H", *(number() for _ in range(7))) for _ in range(count))
    names = texture.encode() + b"\0", table.encode() + b"\0"
    header = struct.pack("<4s9I", b"MFNT", 0x90001, 0x28, rng.choice((256, 512, 100)), rng.choice((128, 256, 7)), rng.randrange(1 << 32),
                         rng.choice((0, 17, -5, 70000)) & 0xFFFFFFFF, count, 0x28 + len(names[0]), 0x28 + len(names[0]) + len(glyphs))
    return header + names[0] + glyphs + names[1]


def a_run(rng):
    yield ("new",)
    spare.clear()
    records.clear()
    kinds = [f"k{i}.bin" for i in range(8)]
    every = NAMES + FONTS + TABLES + kinds + ["p.pkg"]
    for name in every + ["t7.bctex"]:
        yield "name", name
    there = {name: texture_file(rng, i) if rng.random() < 0.85 else b"none" + rng.randbytes(9) for i, name in enumerate(NAMES)}
    there.update({name: glyph_table(rng) for name in TABLES})
    there.update({name: font_file(rng, rng.choice(NAMES + ["t7.bctex"]), rng.choice(TABLES)) for name in FONTS if rng.random() < 0.9})
    for name in kinds:
        letters = bytearray(rng.choice(LETTERS))
        if rng.random() < 0.3:
            letters[rng.randrange(4)] ^= rng.choice((1, 0x20, 0x80))
        there[name] = bytes(letters) + rng.randbytes(4)
    # Not the tables: the original spoils one's bytes at its first load, and a pack hands out the same bytes again.
    inside = [name for name in there if rng.random() < 0.3 and name not in TABLES]
    entries, data, at = b"", b"", 12 + 12 * len(inside)
    for name in inside:
        entries += struct.pack("<3I", files.name_hash(name), at + len(data), at + len(data) + len(there[name]))
        data += there.pop(name)
    there["p.pkg"] = struct.pack("<3I", at, len(data), len(inside)) + entries + data
    for name, content in there.items():
        yield "file", "rom", name, "whole", content.hex()
    yield ("boot",)
    yield "mount", "p.pkg"
    yield ("graphics",)
    for i, name in enumerate(kinds):
        yield "open", name, i
        yield "type", i
        yield "close", i
    if rng.random() < 0.25:
        yield "fill", rng.randrange(506, 515)
    for _ in range(rng.randrange(20, 60)):
        what, name = rng.randrange(100), rng.choice(NAMES + ["t7.bctex"] + 2 * FONTS + TABLES)
        if what < 35:
            yield "load", name, 1, rng.choice((2, 3, 0xC, 0x1B))
        elif what < 45:
            yield "HOLD", rng.random(), name, 1, 2
        elif what < 68:
            yield "GIVE", rng.random()
        elif what < 88:
            yield "set_unit", rng.randrange(3), name
        elif what < 94:
            yield "fill", rng.randrange(1, 4)
        else:
            yield "FREE", rng.random()
    yield ("GIVE ALL",)


def on_the_way(command):
    if command[0] == "FREE":
        return [("free", int(command[1] * len(spare)))] * bool(spare)
    return loads.on_the_way(command)


if __name__ == "__main__":
    files.main("graphics_requests", a_run, 80, on_the_way)
