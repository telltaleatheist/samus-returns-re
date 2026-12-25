#!/usr/bin/env python3
"""A model at play, ours (src/game/graphics/model_object.h) against the original's: drawn models are loaded and an object is made of each, then
its joints get other places and are settled again, its materials move on, then it goes. Its joints, meshes, materials, their animations, ids and nodes are compared whole.
With "real": some of the player's own models. Run by the test ledger, which sets MSR_PROGRAM."""
from pathlib import Path
import struct
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent / "resource"), str(HERE)]
import model_requests as models  # noqa: E402
from model_requests import allocate, call, drawn_model, files, name_of, out, put, resource, uc, word  # noqa: E402
from device_requests import blocks, give_back  # noqa: E402
from model_files import of_the_dump  # noqa: E402
from unicorn import arm_const as arm  # noqa: E402

NAME, SHADERS = "one.bcmdl", ["mp_a", "error"]
the = {}


files.CALLED[0x1BEDB4] = lambda: allocate(files.arg(0))   # room for a list
files.CALLED[0x2FE4A0] = lambda: give_back(files.arg(0))
for called in (0x1BEDB4, 0x2FE4A0):
    uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=called, end=called)


def hexed(at, count):
    return struct.pack(f">{count}I", *struct.unpack(f"<{count}I", uc.mem_read(at, 4 * count))).hex()


def make():
    models.load(NAME)
    the["had"] = set(blocks)
    the["object"] = call(0x1D3C08, allocate(0x53C))
    call(0x1B52FC, the["object"], resource(NAME))
    the["file"] = models.graphics.file_of(resource(NAME))[0]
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


def step(seconds, new):
    """As the thing whose model it is does it; `new`: in another step of the game."""
    put(0x7049FC, word(0x7049FC) + new)
    uc.reg_write(arm.UC_ARM_REG_S0, *struct.unpack("<I", struct.pack("<f", seconds)))
    call(0x1D3B78, the["object"])


def run(which, runs, held_at):
    count = word(the["object"] + 0x24)
    if animation := count and word(word(the["object"] + 0x38) + 4 * (which % count)):
        put(animation + 0x14, *struct.unpack("<I", struct.pack("<f", held_at)))
        uc.mem_write(animation + 0x18, bytes([runs]))


def go():
    call(0x55404C, the["object"])
    if left := set(blocks) - the["had"]:
        raise SystemExit(f"the original leaves {len(left)} blocks behind")
    the.clear()
    out.append(f"gone {word(resource(NAME) + 4)}")


def byte(at):
    return uc.mem_read(at, 1)[0]


def by(name):
    """A shader's file name, of those that are there."""
    return {models.shader_of(one): one for one in SHADERS if models.shader_of(one)}.get(name, "-")


def curves(at, numbers):
    """What moves some numbers: where they are now, then of each number its keys."""
    if not at:
        return " -"
    return f" {hexed(at, numbers)}" + "".join(
        f" {hexed(at + 4 * numbers + 20 * i, 4)}@{keys - the['file'] if (keys := word(at + 4 * numbers + 20 * i + 16)) else -1}" for i in range(numbers))


def show_materials(one):
    file = the["file"]
    count = word(one + 0x20)
    materials = [word(word(one + 0x34) + 4 * i) for i in range(count)]
    animations = [word(word(one + 0x38) + 4 * i) for i in range(word(one + 0x24))]
    places = {a + 0x1C: f"a{i}" for i, a in enumerate(animations) if a}
    out.append(f"object {word(one + 0x14)} {word(one + 0x18)} {word(one + 0x80):08x} {hexed(one + 0x40, 16)} {hexed(one + 0x84, 2)} {hexed(one + 0x11C, 264)}")

    def lead(at, own):
        return places.get(at, "-" if not at else "file" if at == own else "?")
    for m in materials:
        source = word(m)
        colors = [lead(word(m + at), source + own) for at, own in ((0x10, 0x10), (0x14, 0x1C), (0x18, 0x28), (0x1C, 0x38), (0x20, 0x48), (0x24, 0x58), (0x28, 0x68), (0x2C, 0x78))]
        held = bytes(uc.mem_read(m + 0x30, 0x1B))
        light = [held[9 + i::2][:3].hex() for i in range(2)]
        mix = [held[15 + i::3][:4].hex() for i in range(3)]
        pictures = [models.owner(word(t)) if (t := word(m + 0x4C + 4 * i)) and word(t) else "-" for i in range(3)]
        textures = [lead(word(m + 0x4C + 4 * i), word(source + 0x98 + 8 * i)) for i in range(3)]
        out.append(f"material {by(word(m + 4))} {hexed(m + 8, 2)} {' '.join(colors)} {held[:9].hex()} {' '.join(light + mix)} {' '.join(textures)} {' '.join(pictures)} {hexed(m + 0x58, 3)}"
                   f" {word(m + 0x64):08x} {uc.mem_read(m + 0xB8, 5).hex()} {hexed(m + 0x68, 5)} {hexed(word(m + 0x7C), 3)} {hexed(word(m + 0x80), 3)} {hexed(m + 0x84, 8)} {word(m + 0xA4) - word(materials[0] + 0xA4)} {byte(m + 0xBE)}")
    for a in animations:
        if not a:
            out.append("still")
            continue
        texture = word(a) == 0x6E7854
        head = f"{word(a + 4)} {hexed(a + 8, 2)} {word(word(a + 0x10) + 0x10):08x} {hexed(a + 0x14, 1)} {byte(a + 0x18)}"
        out.append(f"moves {head} texture {hexed(a + 0x20, 14)}{curves(word(a + 0x58), 2)}{curves(word(a + 0x5C), 1)}{curves(word(a + 0x60), 2)}" if texture
                   else f"moves {head} color {hexed(a + 0x1C, 4)}{curves(word(a + 0x2C), 4)}")
    ids, entry = [], word(one + 0xE8)
    while entry:
        ids.append(word(entry + 4))
        entry = word(entry + 8)
    out.extend(f"id {word(word(i) + 0x10):08x} {byte(i + 4)} {byte(i + 5)}" for i in ids)
    for i in range(word(one + 0x28)):
        node = word(one + 0x2C) + 0x14 * i
        mesh, material, own, m0C = struct.unpack("<4I", uc.mem_read(node, 16))
        out.append(f"node {the['meshes'].index(mesh)} {materials.index(material)} {ids.index(own) if own else -1} {m0C} {byte(node + 0x10)} {byte(node + 0x11)}")


def show():
    if "joints" not in the:
        return
    show_materials(the["object"])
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


files.COMMANDS.update({"new": begin, "make": make, "move": move, "step": step, "run": run, "go": go})
files.show = show


def run_of(rng, data):
    yield ("new",)
    path = "system/shd/{}_ctr.bshdat".format
    for name in [NAME, *map(path, SHADERS), *SHADERS]:
        yield "name", name
    yield "file", "rom", NAME, "whole", data.hex()
    yield ("boot",)
    yield ("models",)
    yield ("make",)
    yield ("move",)
    # Its materials: at the start, between keys, over the end and twice over it; not twice in a step of the game, nor in too short a one.
    third = 1 / 30
    for seconds, new in ((0.001, 1), (0.0011, 1), (third, 1), (third, 0), (0.0123, 1), (0.31, 1), (1.4, 1), (3.3, 1), (third, 1)):
        yield "step", seconds, new
    for held_at in (-1.0, 4.25, -0.5):
        for which in range(3):
            yield "run", which, int(rng.random() < 0.3), held_at
        yield "step", third, 1
    yield ("go",)


def kinds_of(data):
    """How the parts of its meshes take their joints, whether a joint comes before its parent, and the kinds of its materials' animations."""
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
    return frozenset(at(part + 4) for mesh in things(at(0x10)) for part in things(at(mesh + 0x54))), late, frozenset(at(moves + 8) for moves in things(at(0x2C)))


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
    files.main("model_object", lambda rng: run_of(rng, next(given) or drawn_model(rng, SHADERS[:1], ["stone"], jointed=True)), len(own), lambda command: [command])
