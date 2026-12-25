#!/usr/bin/env python3
"""A run of text as it is drawn, ours (src/game/graphics/text_item.h) against the original's: its text, font, place, color and the rest are set, and after
each step both show the corners, the indices and what else the drawing reads. The font is made up, and the vertices are looked at as they are handed over.
Run by the test ledger, which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "text"))
import label_requests as layout  # noqa: E402
from label_requests import allocate, bits, call, files, put, uc, word  # noqa: E402

SCENE, DRAWN_THINGS = 0x76F360, 0x76F338
ORDER_CHANGED = 0x57EDD0   # a function that does nothing, in the layer's table
GLYPHS = 7
SIZE, LINE, ACROSS, DOWN = 11, 13, 128, 64
the, held, told = {}, {}, []


def glyph(i):
    """Its width, height, place on the texture, place from the pen and advance, as text_item_probe.cpp has them."""
    return i + 3, 2 * i + 1, 5 * i, 3 * i + 1, i - 2, 4 - i, i + 4


def halves(at):
    return struct.unpack("<H", uc.mem_read(at, 2))[0]


def make_buffer(kind):
    def make():
        at = allocate(0x40)
        uc.mem_write(at, bytes(0x40))
        put(files.arg(0), at)
        held[kind] = {"at": at, "bytes": files.arg(1), "flags": files.arg(3)}
        if kind == "vertices":
            held["parts"] = {}
    return make


def set_attribute():
    if not files.arg(0):
        return
    sp = uc.reg_read(files.SP)
    numbers, data, size = (word(sp + 4 * i) for i in range(3))
    held["parts"][files.arg(1)] = (files.arg(3), numbers, size, bytes(uc.mem_read(data, size)) if size else b"")


def set_indices():
    sp = uc.reg_read(files.SP)
    data, size = word(sp), word(sp + 4)
    held["indices"]["data"] = bytes(uc.mem_read(data, size))
    put(files.arg(0) + 0x20, files.arg(1))   # how many there are, and that all are drawn
    put(files.arg(0) + 0x24, 0xFFFFFFFF)
    put(files.arg(0) + 0xC, files.arg(1))


CALLED = {0x15B088: lambda: 0, 0x19B1B4: lambda: 0, 0x1B7B3C: lambda: told.append(f"shown {files.arg(2)}"), 0x1B7B1C: lambda: told.append(f"steps {files.arg(2)}"), 0x1B4AD0: make_buffer("vertices"), 0x1B488C: make_buffer("indices"),
          0x193768: set_attribute, 0x19366C: lambda: 0, 0x1B493C: set_indices, 0x193478: lambda: 0, 0x193518: lambda: 0,
          0x5E08AC: lambda: files.arg(1) % (GLYPHS + 2), ORDER_CHANGED: lambda: told.append("order changed")}


def at_call(uc_, address, _size, _data):
    uc_.reg_write(files.R[0], (CALLED[address]() or 0) & 0xFFFFFFFF)
    uc_.reg_write(files.PC, uc_.reg_read(files.LR))


# --- the steps, on the original's side ---
def new():
    files.new()
    held.clear()
    scene, manager = allocate(0x300), allocate(0x300)
    uc.mem_write(scene, bytes(0x300))
    put(SCENE, scene)
    kept, bucket = allocate(0x40), allocate(4)   # a list of what is drawn, empty
    uc.mem_write(kept, bytes(0x40))
    put(bucket, 0)
    put(kept + 8, files.ALLOCATOR)
    put(kept + 0x14, bucket, 1, 1)
    put(DRAWN_THINGS, kept)
    where = allocate(4)
    call(0x449774, manager, where, 1)
    the["item"] = word(where)
    the["drawn"] = word(word(the["item"] + 0xF0) + 0x44)
    font = the["font"] = allocate(0x100)
    uc.mem_write(font, bytes(0x100))
    part = font + 0x10
    put(part + 0x44, part)
    put(part + 0x48, 0x5555, ACROSS, DOWN, GLYPHS)
    uc.mem_write(part + 0x58, struct.pack("<4H", LINE, 9, SIZE, SIZE))
    for at, take in ((0x60, lambda g: g[0:2]), (0x78, lambda g: (g[2] / ACROSS, g[3] / DOWN)), (0x90, lambda g: g[4:6]), (0xA8, lambda g: g[6:7])):
        numbers = [bits(float(n)) for i in range(GLYPHS) for n in take(glyph(i))]
        place = allocate(4 * len(numbers))
        put(place, *numbers)
        put(part + at, place)


def enter(width):
    layer, scene_pass = allocate(0x20), allocate(0x80)
    things, functions = allocate(4), allocate(0x44)
    put(layer + 4, things)
    put(things, functions)
    put(functions + 0x40, ORDER_CHANGED)
    put(layer + 0xC, scene_pass)
    put(scene_pass + 0x3C, width, 240)
    call(0x57EEF4, the["item"] + 0x14, layer)


def text(given):
    chars = allocate(2 * len(given) + 2)
    uc.mem_write(chars, given.encode("utf-16-le") + b"\0\0")
    call(0x5855F4, word(the["item"] + 0xF0), chars)
    uc.mem_write(the["item"] + 0xE7, b"\1")


def font():
    put(word(the["item"] + 0xF0) + 0x48, the["font"] + 0x10)
    uc.mem_write(word(the["item"] + 0xF0) + 0x95, b"\1")
    uc.mem_write(the["item"] + 0xE7, b"\1")


def scale(x, y):
    put(word(the["item"] + 0xF0) + 0x58, bits(x), bits(y))
    uc.mem_write(the["item"] + 0xE7, b"\1")


def numbers(address, inside):
    def give(*values):
        at = allocate(4 * len(values))
        put(at, *map(bits, values))
        call(address, inside(), at)
    return give


STEPS = {"new": new, "enter": enter, "text": text, "font": font, "scale": scale, "place": numbers(0x57EDD4, lambda: the["item"] + 0x14),
         "color": numbers(0x555E54, lambda: the["drawn"]), "glyphs": lambda n: call(0x556004, the["drawn"], n),
         "blending": lambda n: call(0x5850E8, word(the["item"] + 0xF0), n), "fill": lambda: call(0x57EEA0, the["item"] + 0x14),
         "on": lambda n: call(0x57ED20, the["item"] + 0x14, n), "order": lambda n: call(0x57ED8C, the["item"] + 0x14, n)}


def shown():
    d, item = the["drawn"], word(the["item"] + 0xF0)
    lines = [*told, f"held {word(the['item'] + 4):x} on {uc.mem_read(the['item'] + 0xE5, 1)[0]} order {word(the['item'] + 0xBC)} hidden by the camera {uc.mem_read(the['item'] + 0xE3, 1)[0]}"]
    told.clear()
    lines += [f"drawn {halves(item):x} {halves(item + 2)} place {' '.join(f'{word(d + 0x24 + 4 * i):08x}' for i in range(6))} settled {uc.mem_read(d + 0x144, 1)[0]} "
             f"blend {word(d + 0xDC)} {word(d + 0xE0)} {word(d + 0xE4)} look {word(d + 0x140)} color {bytes(uc.mem_read(d + 0x148, 4)).hex()} texture {int(word(d + 0xD8) != 0)}"]
    uc.mem_write(d + 0x144, b"\1")   # as if it had been drawn
    if word(d + 0xD4):
        i = held["indices"]
        lines.append(f"indices {i['bytes']} flags {i['flags']} {word(i['at'] + 0xC)} {word(i['at'] + 0x24)} {i['data'].hex()}")
    if word(d + 0xC8):
        lines.append(f"vertices {held['vertices']['bytes']} flags {held['vertices']['flags']}")
        for use, (_offset, kind, size, data) in sorted(held["parts"].items()):
            lines.append(f"part {use} {kind >> 16} {size} {struct.pack(f'>{size // 4}I', *struct.unpack(f'<{size // 4}I', data)).hex()}")
    return lines


def runs():
    """One by hand, each step about one thing, then some drawn."""
    fill = ("fill",)
    yield [fill, ("enter", 400), ("text", "a"), fill, ("font",), fill, ("text", "Hello\2x, \tQ!"), ("place", -0.25, 0.5, 0.75), ("scale", 1.0, 1.5), fill,
           ("place", -0.25, 0.5005, 0.75), fill, ("place", -0.25, 0.502, 0.75), fill, ("glyphs", 3), fill, ("glyphs", 0), ("glyphs", -1), ("glyphs", 12),
           ("text", "one that needs more room"), fill, ("text", "less"), fill, ("text", ""), fill, ("blending", 1), ("blending", 2), ("blending", 0), ("color", 0.25, 0.1, 2.0, -1.0), fill]
    yield [("order", 3), ("on", 0), ("font",), ("enter", 320), ("text", "off"), fill, ("on", 0), ("on", 1), fill, ("order", 3), ("order", 4)]
    yield [("text", ""), ("font",), fill, ("text", "\3"), fill, ("enter", 320), ("text", "\t\1 b\t"), fill, ("scale", 1.0005, 1.0), fill]
    rng = random.Random("text_item")
    for _ in range(8):
        steps = [("enter", rng.choice((400, 320))), ("font",)]
        for _ in range(8):
            steps += [rng.choice([
                lambda: ("text", "".join(chr(rng.choice((rng.randrange(1, 12), rng.randrange(32, 200), rng.randrange(1, 0x500)))) for _ in range(rng.randrange(14)))),
                lambda: ("place", *(rng.uniform(-1, 1) for _ in range(3))), lambda: ("scale", rng.uniform(0.2, 2), rng.uniform(0.2, 2)), lambda: ("glyphs", rng.randrange(9)),
                lambda: ("color", *(rng.uniform(-0.1, 1.1) for _ in range(4)))])(), fill]
        yield steps


if __name__ == "__main__":
    for address in CALLED:
        uc.hook_add(files.UC_HOOK_CODE, at_call, begin=address, end=address)
    asked, wanted = [], []
    for run, steps in enumerate(runs()):
        for step in [("new",), *steps]:
            STEPS[step[0]](*step[1:])
            asked.append(" ".join([step[0], *(v.encode("utf-16-le").hex() if isinstance(v, str) else str(bits(v)) if isinstance(v, float) else str(v) for v in step[1:])]))
            wanted.append((run, step, shown()))
    ours = subprocess.run([os.environ["MSR_PROGRAM"]], input="\n".join(asked) + "\n", stdout=subprocess.PIPE, text=True, check=True).stdout.splitlines()
    at = 0
    for run, step, lines in wanted:
        for line in lines:
            if (got := ours[at] if at < len(ours) else "nothing") != line:
                raise SystemExit(f"run {run}, {step}:\n  the original: {line}\n  ours:         {got}")
            at += 1
    if at != len(ours):
        raise SystemExit(f"ours says more: {ours[at]}")
    print(f"{len(wanted)} steps as in the original, {at} lines")
