#!/usr/bin/env python3
"""The joints and meshes of a model at play, ours (src/game/graphics/skeleton.h, object_mesh.h) against the original's: drawn models are loaded,
their joints and meshes made, then the joints get other places and are settled again. All of a joint and a mesh is compared, bit for bit.
With "real": some of the player's own models. Run by the test ledger, which sets MSR_PROGRAM."""
from pathlib import Path
import struct
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent / "resource"), str(HERE)]
import model_requests as models  # noqa: E402
from model_requests import allocate, call, drawn_model, files, name_of, out, put, resource, uc, word  # noqa: E402
from model_files import of_the_dump  # noqa: E402
from harness.original import RETURN  # noqa: E402

NAME, SHADERS = "one.bcmdl", ["mp_a", "error"]
MESHES_DONE = 0x55369C   # in 0x553400, which goes on with the materials
the = {}


def stop(_uc, _address, _size, _data):
    uc.reg_write(files.PC, RETURN)


uc.hook_add(files.UC_HOOK_CODE, stop, begin=MESHES_DONE, end=MESHES_DONE)
files.CALLED[0x1BEDB4] = lambda: allocate(files.arg(0))   # room for a list
uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=0x1BEDB4, end=0x1BEDB4)


def hexed(at, count):
    return struct.pack(f">{count}I", *struct.unpack(f"<{count}I", uc.mem_read(at, 4 * count))).hex()


def make():
    models.load(NAME)
    the["object"] = allocate(0x11C)
    uc.mem_write(the["object"], bytes(0x11C))
    call(0x553400, the["object"], word(word(resource(NAME) + 0x30) + 4) + 8)
    skeleton = word(the["object"] + 0x3C)
    the["joints"] = [word(skeleton + 4) + 0x74 * i for i in range(word(skeleton))]
    the["meshes"] = [word(word(the["object"] + 0x30) + 4 * i) for i in range(word(the["object"] + 0x1C))]


def move():
    """Each joint to where another is at rest, but for those that stay."""
    joints = the["joints"]
    for i, joint in enumerate(joints):
        put(joint + 8, word(joints[(i * 7 + 3) % len(joints)] + 4))
        uc.mem_write(joint + 0x70, bytes([i % 5 == 4]))
    for joint in joints:
        call(0x1E601C, joint)
    for mesh in the["meshes"]:
        call(0x1E6404, mesh)


def show():
    if "joints" not in the:
        return
    joints = the["joints"]
    for i, joint in enumerate(joints):
        children, child = [], word(joint + 0x60)
        while child:
            children.append(str(joints.index(word(child))))
            child = word(child + 4)
        back, moved = word(joint + 0x4C), word(joint + 0x50)
        out.append(f"joint {i} {word(word(joint + 0x54) + 0x10):08x} under {joints.index(word(joint)) if word(joint) else -1} over {','.join(children)} {hexed(joint + 0xC, 16)}"
                   f" {hexed(back, 16) if back else '-'} {hexed(moved, 16) if moved else '-'}")
    places = {joint + 0xC: f"{i}" for i, joint in enumerate(joints)} | {word(joint + 0x50): f"{i}m" for i, joint in enumerate(joints) if word(joint + 0x50)}
    for mesh in the["meshes"]:
        out.append(f"mesh {word(word(mesh) + 0x14):x} {word(mesh + 4):x} {hexed(mesh + 0x10, 57)} {uc.mem_read(mesh + 0xF4, 1)[0]}")
        for i in range(word(mesh + 8)):
            rows, indices, count, pointers = struct.unpack("<4I", uc.mem_read(word(mesh + 0xC) + 0x14 * i, 16))
            out.append(f"part {word(indices + 0x20)} {uc.mem_read(word(mesh + 0xC) + 0x14 * i + 0x10, 1)[0]} {' '.join(places[word(pointers + 4 * j)] for j in range(count))} {hexed(rows, 12 * count)}")


def begin():
    the.clear()
    models.files.new()


files.COMMANDS.update({"new": begin, "make": make, "move": move})
files.show = show


def run_of(data):
    yield ("new",)
    path = "system/shd/{}_ctr.bshdat".format
    for name in [NAME, *map(path, SHADERS), *SHADERS]:
        yield "name", name
    yield "file", "rom", NAME, "whole", data.hex()
    yield ("boot",)
    yield ("models",)
    yield ("make",)
    yield ("move",)


def kinds_of(data):
    """How the parts of its meshes take their joints, and whether a joint comes before its parent."""
    def at(place):
        return struct.unpack_from("<I", data, place)[0]

    def things(entry):
        while entry:
            yield at(entry)
            entry = at(entry + 4)

    def text(place):
        return data[place:data.index(b"\0", place)] if place else None
    before, late = {None}, False
    for joint in things(at(at(0x24))):
        late |= text(at(joint + 8)) not in before
        before.add(text(at(joint + 4)))
    return frozenset(at(part + 4) for mesh in things(at(0x10)) for part in things(at(mesh + 0x54))), late


def real():
    """The first two small ones of each combination."""
    seen = {}
    for data in of_the_dump():
        if data[:4] == b"MMDL" and len(data) < 0x20000 and seen.setdefault(kinds := kinds_of(data), 0) < 2:
            seen[kinds] += 1
            yield data


if __name__ == "__main__":
    own = list(real()) if sys.argv[1:] == ["real"] else [None] * 40
    given = iter(own)
    files.main("model_object", lambda rng: run_of(next(given) or drawn_model(rng, SHADERS[:1], ["stone"], jointed=True)), len(own), lambda command: [command])
