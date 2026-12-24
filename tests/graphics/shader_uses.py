#!/usr/bin/env python3
"""The list of shaders, ours against the original's, on the same drawn requests: asked for by path as the drawing code does, read as
materials, given back, and destroyed. Both load from the devices of tests/file/device_requests.py, booted from a made-up
cartridge.

After each request it compares the files opened, and every shader and every loaded file with their uses. Every name and byte is made up.
Run by the test ledger, which sets MSR_PROGRAM."""
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "file"))
import device_requests as files  # noqa: E402
from device_requests import SCRATCH, allocate, call, name_hash, name_of, out, put, uc, word  # noqa: E402
from shader_files import made_up  # noqa: E402

RESOURCES, NAMED, EVERY = 0x76F2D8, 0x76F334, 0x76F338
held = {}   # by slot: ("shader", the object that asked) or ("material", its name, the file)


def shaders():
    held.clear()
    call(0x6294B8)   # the ending of a shader file's name
    # Without the renderer's maker a file's object ends before +0x34, where 0x57A4C8 looks for a shader read in it: zeros there.
    uc.mem_write(files.top, bytes(1 << 20))
    manager = call(0x113E94)
    call(0x112ED4, manager)
    call(0x16C8BC, manager, name_of("maps/textures/", SCRATCH + 0x300))
    call(0x1B3180, SCRATCH + 0x300)
    put(EVERY, call(0x153DF4, allocate(0x4C)))
    put(NAMED, call(0x15394C, allocate(0x3C)))


def c_text(text):
    uc.mem_write(SCRATCH + 0x400, text.encode() + b"\0")
    return SCRATCH + 0x400


def ask(name, slot):
    at = allocate(0x280)
    uc.mem_write(at, bytes(0x280))
    call(0x1B2FE0, at + 4)
    call(0x1D514C, at, c_text(name))
    shader = word(at + 8)
    held[slot] = "shader", at
    out.append(f"answers {word(shader + 0x28) if shader else 0}")


def material(name, slot):
    """What 0x0013E284 does for each file."""
    path, id = SCRATCH + 0x320, SCRATCH + 0x340
    call(0x19E2B8, path, word(NAMED), c_text(name))
    call(0x1B2EBC, id, path)
    file = call(0x1B17B8, word(RESOURCES), id, 1, 9, 0, 0)
    call(0x1B3180, id)
    call(0x1B28E8, path)
    call(0x193B78, word(NAMED), c_text(name), file)
    held[slot] = "material", name, file
    shader = shader_of(name) if file else 0
    out.append(f"answers {word(shader + 0x28) if shader else 0}")


def give_back(slot):
    kind, *what = held.pop(slot)
    if kind == "shader":
        call(0x584004, what[0])
    elif what[1]:
        call(0x18FA6C, word(RESOURCES), what[1])
        call(0x193E68, word(NAMED), c_text(what[0]))


def shader_of(name):
    shader = call(0x1D95E4, word(NAMED), name_of(name, SCRATCH + 0x300))
    call(0x1B3180, SCRATCH + 0x300)
    return shader


def file_of(name):
    manager = word(RESOURCES)
    entry = word(word(manager + 0x14) + 4 * (name_hash(name) % word(manager + 0x1C)))
    while entry and word(entry) != name_hash(name):
        entry = word(entry + 0x10)
    return word(entry + 4) if entry else 0


def show():
    if not word(NAMED):
        return
    for name in files.names:
        if shader := shader_of(name):
            out.append(f"shader {name} {word(shader + 0x28)} {word(shader + 0x18)}")
        if file := file_of(name):
            out.append(f"resource {name} {word(file + 4)}")


files.COMMANDS.update({"shaders": shaders, "shader": ask, "material": material, "return": give_back,
                       "destroy": lambda: call(0x153B98, word(EVERY))})
files.show = show

STEMS = [f"s{i}" for i in range(5)] + ["mp_a", "mp_b"]


def a_run(rng):
    yield ("new",)
    path = "system/shd/{}_ctr.bshdat".format
    for name in STEMS + [path(stem) for stem in (*STEMS, "error")]:
        yield "name", name
    there = {path(stem): made_up(rng) for stem in STEMS if rng.random() < 0.8}
    if rng.random() < 0.5:
        there[path("error")] = made_up(rng)
    if rng.random() < 0.5:
        there[files.TABLE] = struct.pack("<I", len(there)) + b"".join(struct.pack("<2I", name_hash(name), 1) for name in there)
    for name, content in there.items():
        yield "file", "rom", name, "whole", content.hex()
    yield ("boot",)
    yield ("shaders",)
    slots = []
    for slot in range(rng.randrange(15, 50)):
        what = rng.random()
        if what < 0.5 or not slots:
            slots.append(slot)
            yield rng.choice(("shader", "shader", "material")), rng.choice(STEMS), slot
        elif what < 0.85:
            yield "return", slots.pop(rng.randrange(len(slots)))
        else:
            yield ("destroy",)
    for slot in slots:
        yield "return", slot
    yield ("destroy",)


if __name__ == "__main__":
    files.main("shader_uses", a_run, 60)
