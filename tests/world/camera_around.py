#!/usr/bin/env python3
"""A camera's file that is played around somebody, ours (src/game/camera/animated_camera.h) against the original's (0x2EA308 with an entity, 0x185954, 0x350054,
0x350A9C, 0x3509C0): a drawn creature stands and looks somewhere, with a model that has the joint "DC_Floor" and actions that move it. Files with a camera for
each side, for one or for neither are played around it with drawn options, and it does something else meanwhile, goes back in time, loses its animation part or
goes. The seal's own way to play one (0x2FA4A0) is asked, too. Compared is all that camera_files.py compares, and which of the file's cameras plays, how it is turned and from where, the action that is kept, whom the
camera follows and whether it keeps to its region. Run by the test ledger, which sets MSR_PROGRAM.

The creature is that of actions.py, all of its own functions the original's. Written here in place of the original: what camera_files.py names, that its model steps once as
the file is given (0x1D42CC, left out in both), and the camera kept in its region (0x35C85C, left out; ours has no region here). Entities aren't looked for by name, and the
game's camera (0x1802CC) is the one that is there."""
import math
from pathlib import Path
import struct
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
import actions  # noqa: E402
THEIRS = dict(actions.files.COMMANDS)   # camera.py has only its own
import camera_files  # noqa: E402
from camera_files import OUT, SHARED_ONES, at, bits, byte, camera, call, files, hexed, put, uc, word, zeros  # noqa: E402

steps, trees, GAME = actions.steps, actions.trees, 0x76F314
FLOOR = "DC_Floor"
for address, answer in {0x1D42CC: lambda: 0, 0x35C85C: lambda: 0, 0x1802CC: lambda: at.get("part", 0)}.items():
    files.CALLED[address] = answer
    uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=address, end=address)
WORDS = {0x75B65C: "UseBoundaries", 0x708354: "FullBody", 0x70813C: FLOOR, 0x707F88: "Camera Ignore DC_Floor Offset Update", 0x707E28: "Anim Speed", 0x708D94: "Speed Multiplier"}
now = {}


def fresh(_around):
    at.clear()
    now.clear()
    actions.the.clear()
    files.new()
    OUT.clear()


def store(name, data):
    THEIRS["file"]("rom", name, "whole", data)


def creature():
    """The original's part of it first, with the real way to a file, then all that a camera needs."""
    files.boot()
    camera.actors.register()
    uc.hook_del(camera_files.HOOKS[0x1B17B8])
    actions.creature(actions.MODEL, actions.TREE, actions.ACTOR)
    camera_files.HOOKS[0x1B17B8] = uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=0x1B17B8, end=0x1B17B8)
    once = [(files, "new"), (files, "boot"), (camera.actors, "register")]
    kept = [getattr(*each) for each in once]
    for each in once:
        setattr(*each, lambda: None)
    camera_files.fresh("files")
    for each, function in zip(once, kept):
        setattr(*each, function)
    for place, name in WORDS.items():
        files.name_of(name, place)
    updater = word(steps.ENTITY[0] + 0x160)
    put(word(updater + 0x30) + 0xE8, actions.the["thing"])
    now.update(who=steps.ENTITY[0], acts=actions.the["part"])


def show():
    OUT[:] = [line for line in OUT if not line.startswith("heard ") and line != "quiet"]   # what actions.py compares
    camera_files.show()
    if "part" not in at:
        return
    c = camera.controller("ANIMATED")
    around = word(c + 0x2F4)
    OUT.append(f"around {int(bool(around and word(around + 8)))} {word(c + 0x2D4)}{hexed(c + 0x2F8, 3)} {trees.name_at(c + 0x33C)} {byte(c + 0x390)}{hexed(c + 0x394, 3)} {byte(c + 0x128)}{hexed(c + 0xFC, 6)}{hexed(c + 0x12C, 3)}")


def looks(*numbers):
    uc.mem_write(now["who"] + 0x64, struct.pack("<16I", *(int(x, 16) for x in numbers), 0, 0, 0, bits(1.0)))
    put(now["who"] + 0xBC, 4)
    call(0x1D53C8, actions.the["thing"], now["who"] + 0x64)   # its model is there too


def advance(seconds):
    """Its action, then its model."""
    if acts():
        THEIRS["advance"](seconds)
        put(0x7049FC, word(0x7049FC) + 1)
        actions.with_float(seconds, 0x1D54F4, actions.the["thing"], 1)


def acts():
    return word(now["who"] + 0x15C)


def gone():
    held = word(now["who"] + 0x124)
    if held:
        put(held + 8, 0)
        put(now["who"] + 0x124, 0)


def player(*place):
    if "player" not in at:
        at.update(player=zeros(0x1D0), held=zeros(12))
        put(at["held"] + 4, 1, at["player"])
        put(word(GAME) + 0xFC, at["held"])
    for offset, x in zip((0x70, 0x80, 0x90), place):
        put(at["player"] + offset, int(x, 16))
    uc.mem_write(at["player"] + 0xF8, b"\1")   # it was moved


def seal(name, which, seconds, other, loops):
    """As the seal does it: 0x2FA4A0."""
    for i, each in enumerate((name, which)):
        files.name_of(each, files.SCRATCH + 0x740 + 4 * i)
    uc.reg_write(files.arm.UC_ARM_REG_S0, int(seconds, 16))
    call(0x2FA4A0, 0, now["who"], files.SCRATCH + 0x740, word(files.SCRATCH + 0x744), int(other), int(loops))


files.COMMANDS.update({
    "seal": seal,
    "fresh": fresh, "store": store, "creature": creature, "looks": looks, "gone": gone, "player": player,
    "around": lambda name, *options: camera_files.animate(name, *options, around=now["who"]), "acts": lambda on: put(now["who"] + 0x15C, now["acts"] if int(on) else 0),
    "starts": lambda name: acts() and actions.start(name, 0.0, 2, 0, -1), "advance": advance, "backward": THEIRS["backward"]})
files.show = show


def with_floor(model):
    """The first joint gets the name that is looked for."""
    data = bytearray(model)
    name = len(data)
    data.extend(FLOOR.encode() + b"\0" * 4)
    was, found = b"joint0\0", -1
    while (found := model.find(was, found + 1)) >= 0:
        for place in range(0, len(model) - 3, 4):
            if struct.unpack_from("<I", model, place)[0] == found:
                struct.pack_into("<I", data, place, name)
    return bytes(data)


def moved(animation):
    return animation.replace(struct.pack("<I", zlib.crc32(b"joint0") ^ 0xFFFFFFFF), struct.pack("<I", zlib.crc32(FLOOR.encode()) ^ 0xFFFFFFFF))


def a_run(rng):
    def number(low, high):
        return f"{bits(rng.uniform(low, high)):08x}"

    def way():
        angle = rng.choice((math.pi / 2, -math.pi / 2, 0.0, rng.uniform(-3, 3)))
        sine, cosine = math.sin(angle), math.cos(angle)
        return [f"{bits(x):08x}" for x in (cosine, 0, sine, rng.uniform(-900, 900), 0, 1, 0, rng.uniform(-900, 900), -sine, 0, cosine, rng.uniform(-90, 90))]
    yield "fresh", "around"
    model = actions.drawn_model(rng, actions.SHADERS[:1], ["stone"], jointed=True)
    count = actions.joints_of(model)
    tree = b"MSAT\1\0\2\0" + trees.listed([trees.text("FullBody") + trees.text(trees.ANIMATED[1]) + trees.listed([trees.text("RootMotion") + b"b\0"])]) + trees.listed([]) + trees.listed([]) + trees.text("FullBody")
    extra = actions.does
    actions.does = lambda rng, frames: [*(row for row in extra(rng, frames) if b"DC_Root" not in row), *([struct.pack("<I", 1) + trees.text(WORDS[0x707F88]) + struct.pack("<2i", 0, frames) + actions.values()] if rng.random() < 0.2 else [])]
    actor = actions.actor(rng, ["FullBody"])
    actions.does = extra
    for name, data in zip([actions.MODEL, actions.TREE, actions.ACTOR, *actions.PLAYED], [with_floor(model), tree, actor, *(moved(actions.drawn_animation(rng, count)) for _ in range(3))]):
        yield "store", name, data.hex()
    yield ("creature",)
    yield "make", "MainCamera"
    for i, names in enumerate((("CameraLeft", "CameraRight"), ("CameraRight", "Camera1"), rng.choice((("CameraLeft", "Other"), ("Camera0", "Camera1"))))):
        yield "cut", f"cut{i}", camera_files.a_file(rng, names=names)
    few = ["PUREFOLLOW", *rng.sample([c for c in SHARED_ONES if c != "PUREFOLLOW"], 2)]
    for name in few:
        yield "want", name, *(number(-900, 900) for _ in range(3)), *(number(-1, 1) for _ in range(3))
    yield "play", few[0], "1"
    yield "looks", *way()
    yield "starts", "relax"
    yield "advance", 1 / 30   # until its model has stepped once, what isn't moved stands otherwise in the two

    def options():
        for each in camera_files.options(rng):
            if not each.startswith("AnimID"):
                yield each
        for key, chance, values in (("AnimID", 0.25, ("s:CameraLeft", "s:Camera1", "s:Nobody", "s:CameraRight")), ("InvertSide", 0.5, ("b:1", "b:0")), ("InvertAng", 0.5, ("b:1", "b:0")),
                                    ("UseBoundaries", 0.4, ("b:0", "b:1"))):
            if rng.random() < chance:
                yield f"{key}:{rng.choice(values)}"
    draws = {
        "step": lambda: (rng.choice((f"{bits(1 / 30):08x}", f"{bits(1 / 60):08x}", number(0, 0.2)),),), "advance": lambda: (rng.choice((1 / 30, 1 / 60, 0.1)),),
        "around": lambda: (rng.choice(("cut0", "cut0", "cut1", "cut2")), *options()), "seal": lambda: (rng.choice(("cut0", "cut1", "cut2")), rng.choice(("CameraLeft", "Camera1", "Nobody")), rng.choice((number(0, 1), "3f8ccccd", "bf800000")), rng.randrange(2), rng.randrange(2)),
        "animate": lambda: (rng.choice(("cut0", "cut2")), *camera_files.options(rng)),
        "looks": way, "starts": lambda: (rng.choice(actions.ACTIONS[:4]),), "acts": lambda: (rng.choice("011"),), "backward": lambda: (rng.randrange(2),), "stop": tuple, "gone": tuple,
        "player": lambda: tuple(number(-900, 900) for _ in range(3)), "play": lambda: (rng.choice((*few, "ANIMATED")), rng.choice("01")), "carrier": lambda: tuple(number(-3, 3) for _ in range(6)),
    }
    kinds = ["step"] * 20 + ["advance"] * 12 + ["around"] * 4 + ["seal"] * 3 + ["starts", "starts", "looks", "looks", "acts", "backward", "player", "play", "animate", "carrier", "stop", "gone"]
    yield "around", "cut0", *options()
    for _ in range(80):
        kind = rng.choice(kinds)
        yield kind, *draws[kind]()
    yield ("drop",)


if __name__ == "__main__":
    camera.entities.learn()
    actions.classes_wanted()
    camera.actors.initializers.extend(sorted(trees.initializers - set(camera.actors.initializers)))   # all once, by actor_files.py
    trees.initializers.clear()
    camera.actors.without_fields[:] = [record for record in camera.actors.without_fields if record not in trees.records or trees.records[record] not in {*trees.NODES, *trees.CONTROLS, "CAnimatedNode", "CAnimTreeElement", "CAnimTreeControl", "CCharClass"}]
    camera.entities.real_ones.update(("CCameraComponent", "CScriptComponent"))
    camera.KEPT.add("ANIMATED")
    files.main("camera_around", a_run, 16, lambda command: [command])
