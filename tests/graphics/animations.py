#!/usr/bin/env python3
"""A model's animations at play, ours (src/game/graphics/animation.h) against the original's: a model hangs in a pose, and one animation after
another moves it, step by step. After each step every joint's place, in its parent and in the model, is compared bit by bit, with the frame and
how far one animation has passed over into the next. With "real": some of the player's own. Run by the test ledger, which sets MSR_PROGRAM."""
import os
from pathlib import Path
import struct
import sys
import zlib

sys.path[:0] = [str(Path(__file__).resolve().parent)]
import model_object  # noqa: E402
from model_object import SHADERS, allocate, call, drawn_model, files, hexed, models, out, put, resource, the, uc, word  # noqa: E402
from harness.original import RETURN, STACK_TOP  # noqa: E402
from model_files import Builder  # noqa: E402
from unicorn import arm_const as arm  # noqa: E402

MODEL, ANIMATIONS = "one.bcmdl", ["a.bcskla", "b.bcskla"]
SCENE, POSE, PLAYER = 0x2C8, 0xB0, 0xAC
files.CALLED[0x1E924C] = lambda: 0   # where the thing's middle is, for the camera
uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=0x1E924C, end=0x1E924C)


def bits(x):
    return struct.unpack("<I", struct.pack("<f", x))[0]


def with_float(x, function, *arguments):
    uc.reg_write(arm.UC_ARM_REG_S0, bits(x))
    return call(function, *arguments)


def begin():
    put(STACK_TOP - 64, 0, RETURN)   # the end of an initializer: what a track that the file lacks is
    call(0x63431C)
    models.models()


def scene():
    """As 0x1B8E68 does it, for a thing that has nothing else."""
    model_object.make()
    s = the["scene"] = allocate(SCENE)
    uc.mem_write(s, bytes(SCENE))
    put(s + 0x44, the["object"])
    call(0x1D3A48, s + POSE, 0)
    call(0x1D39E4, s + POSE)
    call(0x1D3A38, s + POSE, len(the["joints"]))
    for joint in the["joints"]:
        call(0x1D3984, s + POSE, word(word(joint + 0x54) + 0x10), word(joint + 8))
    call(0x1D3AA4, the["object"], s + POSE)
    the["main"] = call(0x1B9328, s)
    uc.mem_write(the["main"] + 0x2D, b"\1")
    uc.mem_write(s + 0x2C1, b"\1")
    uc.mem_write(s + 0x2BD, b"\1")
    the["loaded"] = {}


def fetch(name):
    models.load(name)
    held = the["loaded"][name] = allocate(0x5C)
    call(0x1B9690, held)
    # The list of all such objects, with room for this one.
    objects = allocate(0x50)
    uc.mem_write(objects, bytes(0x50))
    put(objects + 8, files.ALLOCATOR)
    put(objects + 0x14, objects + 0x4C, 1, 1)
    was = word(word(0x1F84A8))
    put(word(0x1F84A8), objects)
    call(0x1F82F4, held, resource(name))
    put(word(0x1F84A8), was)
    out.append(f"length {word(held + 0x58)} {word(held + 0x50):08x}")


def play(name, seconds):
    with_float(seconds, 0x58E874, the["main"], word(the["loaded"][name] + 0x44))


def step(seconds, is_held):
    s = the["scene"]
    uc.mem_write(s + 0x2C0, bytes([is_held]))
    uc.mem_write(s + 0x2C2, b"\0")
    with_float(seconds, 0x1D5504, s, 0)


def show():
    if "main" not in the:
        return
    s, main = the["scene"], the["main"]
    out.append(f"at {hexed(main + 0xC, 2)} mixed {hexed(main + 0x78, 3)} only {word(main + 0x18)} changed {uc.mem_read(word(s + PLAYER) + 0x38, 1)[0]}")
    show_joints()


def show_joints():
    for i, joint in enumerate(the["joints"]):
        moved = word(joint + 0x50)
        out.append(f"joint {i} {hexed(word(joint + 8), 16)} {hexed(joint + 0xC, 16)} {hexed(moved, 16) if moved else '-'}")
    for mesh in the["meshes"]:
        for i in range(word(mesh + 8)):
            rows, _, count = struct.unpack("<3I", uc.mem_read(word(mesh + 0xC) + 0x14 * i, 12))
            out.append(f"part {zlib.crc32(uc.mem_read(rows, 48 * count)):08x}")


files.COMMANDS.update({
    "models": begin, "scene": scene, "fetch": fetch, "play": play, "step": step,
    "speed": lambda x: put(the["main"] + 0x10, bits(x)),
    "frame": lambda x: with_float(x, 0x58F1DC, the["main"]),
    "only": lambda i: call(0x58ED7C, the["main"], word(word(the["joints"][i] + 0x54) + 0x10)),
    "only_from": lambda i: call(0x58EE84, the["main"], word(word(the["joints"][i] + 0x54) + 0x10)),
    "turns": lambda: uc.mem_write(the["main"] + 0x2E, b"\1"),
    "over": lambda: uc.mem_write(word(the["scene"] + PLAYER) + 0x8C, b"\1")})
files.show = show


def drawn_animation(rng, joints):
    """For a drawn model's joints, and now and then one that it doesn't have, never as the first: the original reads through null when that is turned."""
    moved = rng.sample(range(joints), rng.randrange(1, joints + 1)) + ([joints] if rng.random() < 0.3 else [])
    length = float(rng.randrange(4, 40))
    b = Builder(rng, bytes(0x14 + 0x28 * len(moved)))

    def track(low, high, may_break):
        frames = sorted(rng.sample(range(1, int(length)), rng.choice((0, 1, 4 if length > 5 else 2))))
        frames = [0, *frames, int(length)] if frames and rng.random() < 0.7 else [0, *frames] if frames else []
        if may_break and rng.random() < 0.02:   # nothing between which to go: not a number. For an angle the original never returns from it
            frames = rng.choice(([0], [2, 3]))
        numbers = b"".join(struct.pack("<4f", frame, rng.uniform(low, high), rng.uniform(-0.3, 0.3), rng.uniform(-0.3, 0.3)) for frame in frames)
        return b.put(struct.pack("<2H", len(frames), 2) + (numbers or struct.pack("<If", 0, rng.uniform(low, high)))) if rng.random() < 0.8 else 0
    kinds = 3 * [(-90, 90, True)] + 3 * [(-3.2, 3.2, False)] + 3 * [(0.5, 1.5, True)]
    entries = b"".join(struct.pack("<10I", ~zlib.crc32(b"joint%d" % i) & 0xFFFFFFFF, *(track(*kind) for kind in kinds)) for i in moved)
    b.data[:0x14 + len(entries)] = struct.pack("<4s2IfI", b"MANM", 0x60001, rng.randrange(3), length, len(moved)) + entries
    return bytes(b.data)


def run_of(rng, model, animations, drawn):
    joints = joints_of(model)
    lengths = [struct.unpack_from("<f", data, 0xC)[0] for data in animations]
    yield ("new",)
    path = "system/shd/{}_ctr.bshdat".format
    for name in [MODEL, *ANIMATIONS, *map(path, SHADERS), *SHADERS]:
        yield "name", name
    for name, data in zip([MODEL, *ANIMATIONS], [model, *animations]):
        yield "file", "rom", name, "whole", data.hex()
    yield ("boot",)
    yield ("models",)
    yield ("scene",)
    for name in ANIMATIONS:
        yield "fetch", name
    third = 1 / 30
    # At its first key, on keys, between them, then over the end, twice over it, and back over the start.
    yield "play", ANIMATIONS[0], -1.0
    if rng.random() < 0.5:
        yield ("over",)
    for seconds in (0.0, third, third, 0.0123, 0.4 * lengths[0] / 30, lengths[0] / 30, 2.3 * lengths[0] / 30):
        yield "step", seconds, 0
    for frame in (lengths[0], lengths[0] + 0.25, -1.5, 0.0, rng.uniform(0, lengths[0])):
        yield "frame", frame
        yield "step", third, 1
    # Into the second, a third of a second long, then into the first again before that is done.
    yield "play", ANIMATIONS[1], 1 / 3
    if drawn and rng.random() < 0.5:
        yield ("turns",)
    for seconds in (0.0, 0.05, 0.11):
        yield "step", seconds, 0
    yield "play", ANIMATIONS[0], 0.1
    yield "speed", rng.choice((-30.0, 12.5, 60.0))
    for seconds in (0.03, third, 0.05, third):
        yield "step", seconds, 0
    if joints > 1:
        yield rng.choice(("only", "only_from")), rng.randrange(joints)
        yield "play", ANIMATIONS[1], 0.0
        for seconds in (third, 0.21):
            yield "step", seconds, 0


def joints_of(data):
    def at(place):
        return struct.unpack_from("<I", data, place)[0]
    count, entry = 0, at(at(0x24)) if at(0x24) else 0
    while entry:
        count, entry = count + 1, at(entry + 4)
    return count


def real():
    """Two of the animations beside a model, of six models: those with the fewest bytes that have at least 12 joints, and the first creature's."""
    import packs
    rom, found = packs.RomFs(os.environ["MSR_DUMP"]), {}
    for path in rom.files:
        if not path.endswith(".pkg"):
            continue
        pack = rom.read(path)
        entries = {name: pack[start:end] for name, start, end in packs.read_pack(pack) if pack[start:start + 4] in (b"MMDL", b"MANM")}
        animations = sorted((data for data in entries.values() if data[:4] == b"MANM"), key=len)
        for name, data in entries.items():
            if data[:4] != b"MMDL" or name in found or joints_of(data) < 12:
                continue
            own = names_of(data)
            fit = [a for a in animations if len(moved := moved_by(a)) > 8 and moved <= own and struct.unpack_from("<f", a, 0xC)[0] > 8]
            if len(fit) > 1:
                found[name] = (data, [fit[0], fit[len(fit) // 2]])
    return sorted(found.values(), key=lambda one: len(one[0]))[:6]


def names_of(data):
    entry, names = struct.unpack_from("<I", data, struct.unpack_from("<I", data, 0x24)[0])[0], set()
    while entry:
        joint, entry = struct.unpack_from("<2I", data, entry)
        name = struct.unpack_from("<I", data, joint + 4)[0]
        names.add(~zlib.crc32(data[name:data.index(b"\0", name)]) & 0xFFFFFFFF)
    return names


def moved_by(data):
    return {struct.unpack_from("<I", data, 0x14 + 0x28 * i)[0] for i in range(struct.unpack_from("<I", data, 0x10)[0])}


if __name__ == "__main__":
    own = real() if sys.argv[1:] == ["real"] else None
    given = iter(own or [])

    def draw(rng):
        if own:
            model, animations = next(given)
        else:
            model = drawn_model(rng, SHADERS[:1], ["stone"], jointed=True)
            animations = [drawn_animation(rng, joints_of(model)) for _ in ANIMATIONS]
        return run_of(rng, model, animations, own is None)
    files.main("animations", draw, len(own) if own else 40, lambda command: [command])
