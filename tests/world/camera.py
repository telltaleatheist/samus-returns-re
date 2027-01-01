#!/usr/bin/env python3
"""The game's own camera, ours (src/game/camera/camera_component.h) against the original's: the entity with its two parts (0x26C724), the twelve controllers
as they are made (0x2EAA24), one and another of them played, those at play stepped at drawn speeds, all of them dropped as a level is left
(0x148C88), and a level's camera shown. After each command the
entity, the part's numbers, who is at play, every controller's numbers and how the scene's camera stands and sees are compared bit by bit. Run by the test
ledger (docs/testing.md), which sets MSR_PROGRAM.

Once they are made, the original's controllers have the functions of the class that they share (0x6CBC30) in place of their own, which aren't ported, so
nothing here shows what METROID and the others do of their own; only the part's own calls are made, without the call by name (0x2EB9D8). Written here
in place of the original: the renderer's settings by name (0x1741D0), the room for the camera's matrices (0x155634, 0x194634) and what puts a thing in a pass and takes it out (0x19B1B4, 0x173FF0). A level's
camera is given, not looked for (0x1801E8). Left empty: the player, and the presets that shake the camera."""
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import entities  # noqa: E402
import entity_lists as lists  # noqa: E402
from entities import GAME, PARTS, actors, byte, call, files, hexed, name_at, put, reflection, uc, word  # noqa: E402

FRAME, SHARED, OUT = 0x76F360, 0x6CBC30, files.out
CONTROLLERS = ["METROID", "PUREFOLLOW", "ADN", "FREECAMERA", "ANIMATED", "RIDLEYPRESETCHANGE", "SYNCRONIZEDBLOCK", "MELEE", "MANICMINERBOTSTUN", "QUEENGRAPPLE",
               "BOSS", "death"]
SHARED_ONES = [name for name in CONTROLLERS if name not in ("METROID", "ADN", "ANIMATED", "SYNCRONIZEDBLOCK", "MELEE", "MANICMINERBOTSTUN", "QUEENGRAPPLE", "BOSS", "death")]   # these have their own functions here: metroid_camera.py, boss_camera.py, melee_camera.py, stun_camera.py, queen_camera.py, dna.py, camera_files.py, ../engine/test_death_camera.py
NUMBERS = {"default_interp": 0xE4, "interp_change": 0xF0, "other_interp": 0xF4, "other_for": 0xF8, "on_for": 0xC74, "field": 0xCC, "roll": 0xD0, "depth": 0x34, "farthest": 0xD8,
           "wait": 0xC84}
FLAGS = {"free": 0xFC, "ignores": 0xC70}
KEPT = set()   # controllers that keep their own functions
at = {}

def into_pass():
    """0x19B1B4, which actor_files.py leaves out for the effects: of what it does only the mark."""
    if not files.arg(1):
        return 0
    marks = files.arg(1) + 4
    put(marks, word(marks) & 0xFFFF0FFF | (files.arg(2) & 0xF) << 12)
    return 1


files.CALLED[0x19B1B4] = into_pass
for address, answer in {0x1741D0: lambda: 1, 0x155634: lambda: put(files.arg(0) + 0x114, zeros(0xA8)) or 0, 0x194634: lambda: 0, 0x173FF0: lambda: 0}.items():
    files.CALLED[address] = answer
    uc.hook_add(files.UC_HOOK_CODE, files.at_call, begin=address, end=address)


def bits(number):
    return struct.unpack("<I", struct.pack("<f", number))[0]


def zeros(size):
    made = files.allocate(size)
    uc.mem_write(made, bytes(size))
    return made


def with_float(x, function, *arguments):
    uc.reg_write(files.arm.UC_ARM_REG_S0, int(x, 16))
    return call(function, *arguments)


def fresh():
    files.new()
    files.boot()
    actors.register()
    lists.ready()
    put(word(GAME) + 0x374, bits(1.0))
    frame, held, passes, one, layer = (zeros(size) for size in (0x400, 0x80, 8, 4, 0x8C))
    allocator = call(0x18F964)
    put(held + 4, allocator)
    put(held + 0x10, zeros(4), 1, 1, 8)
    put(held + 0x24, allocator)
    put(held + 0x60, 8)
    put(held + 0x68, allocator)
    put(layer + 0x3C, 400, 240)
    put(one, layer)
    put(passes, one, 1)
    put(frame + 0x210, held, passes)
    put(FRAME, frame)
    put(0x76F348, zeros(0xD000))   # the drawer
    at.clear()
    at.update(layer=layer)
    OUT.clear()


def by_name():
    """The part's controllers."""
    node = word(at["part"] + 0x74)
    while node:
        controller = word(node + 0x14)
        yield text(controller + 0x10), controller
        node = word(node + 0x18)


def text(string):
    return files.text_at(word(string))


def make(name):
    where = files.SCRATCH + 0x700
    uc.mem_write(where, name.encode() + b"\0")
    call(0x26C724, word(GAME), where)
    waiting = list(lists.nodes(word(GAME) + 0x21C))
    OUT.append(f"waiting {len(waiting)}")
    if "part" in at or not waiting:
        return
    at["entity"] = waiting[-1]
    at["part"] = word(at["entity"] + entities.WAYS.start + 4 * [word(w) != 0 for w in range(at["entity"] + 0x128, at["entity"] + 0x1BC, 4)].index(True))
    parts = at["entity"] + PARTS
    for i in range(word(parts + 4)):
        part = word(word(parts) + 4 * i)
        if name_at(word(part + 0x28) + 8) == "CAMERA":
            at["part"] = part
    at["controllers"] = dict(by_name())
    for name, controller in at["controllers"].items():
        if name in KEPT:
            continue
        table = files.allocate(0x74)
        uc.mem_write(table, bytes(uc.mem_read(SHARED, 0x74)))
        put(table + 8, word(word(controller) + 8))
        put(controller, table)


def vector(numbers):
    put(files.SCRATCH + 0x780, *(int(x, 16) for x in numbers))
    return files.SCRATCH + 0x780


def level_camera(name, is_static, position, direction, field, interp, at_once, takes_interp, plays):
    camera = zeros(0x5C)
    where = files.SCRATCH + 0x7A0
    uc.mem_write(where, name.encode() + b"\0")
    call(0x1912A8, camera + 0x1C, where)
    uc.mem_write(camera + 0x30, bytes([int(is_static)]))
    put(camera + 0x34, *(int(x, 16) for x in (position + "," + direction).split(",")), int(field, 16), 0, 0, int(interp, 16))
    call(0x162564, at["part"], camera, int(at_once), int(takes_interp), int(plays))


def controller(name):
    return at["controllers"][name]


def play(name, at_once):
    where = files.SCRATCH + 0x7C0
    uc.mem_write(where, name.encode() + b"\0")
    call(0x1912A8, files.SCRATCH + 0x740, where)
    call(0x1C6B84, at["part"], files.SCRATCH + 0x740, int(at_once))


def drop():
    files.slot(at.pop("part"), 4)


def at_play():
    node = word(at["part"] + 0x44)
    while node:
        yield text(word(node) + 0x10)
        node = word(node + 4)


def show():
    if "entity" not in at:
        return
    e = at["entity"]
    parts = "".join(f" {name_at(s + 8)}/{name_at(s + 0xC)}:{word(s + 0x14)}:{word(p + 0x10):08x}:{byte(p + 0x18)}"
                    for p in (word(word(e + PARTS) + 4 * i) for i in range(word(e + PARTS + 4))) for s in [word(p + 0x28)]) if "part" in at else ""
    OUT.append(f"entity {name_at(e + 0x3C)} {byte(e + 0xE9)} {byte(e + 0x120)} {byte(e + 0x1C4)}{parts} seen_through {int(word(at['layer'] + 4) != 0)}")
    if "part" not in at:
        return
    p = at["part"]
    waits_for = word(p + 0xC88)
    waits_for = text(word(waits_for + 8) + 0x10) if waits_for else "-"
    OUT.append(f"part{hexed(p + 0x34, 1)}{hexed(p + 0xC0, 7)}{hexed(p + 0xE4, 6)} {byte(p + 0xFC)} {byte(p + 0xC70)}{hexed(p + 0xC74, 1)}{hexed(p + 0xC84, 1)} {waits_for}")
    OUT.append(" ".join(["play", *at_play()]))
    for name in CONTROLLERS:
        c = controller(name)
        OUT.append(f"{name} {byte(c + 8)} {int(word(c + 0xC) != 0)} {word(c + 0x24)}{hexed(c + 0x28, 2)} {byte(c + 0x30)} {byte(c + 0x31)}{hexed(c + 0x34, 18)} {byte(c + 0x7C)} {byte(c + 0x7D)}"
                   f"{hexed(c + 0x80, 2)}{hexed(c + 0x88, 1) if word(c + 0x28) else ' -'} {int(word(c + 0x90) != 0)}{hexed(c + 0x94, 2)}")
    camera = word(p + 0x30)
    view = word(camera + 0xEC)
    OUT.append(f"camera {word(camera + 4) >> 12 & 0xF} {hexed(camera + 0x10 + 0x34, 0)}{hexed(view + 0x44, 25)}")


files.COMMANDS.clear()
files.COMMANDS.update({
    "fresh": fresh, "make": make, "play": play, "show": level_camera, "drop": drop, "leave": lambda: call(0x148C88, at["part"]),
    "put": lambda *to: call(0x2EBDAC, at["part"], vector(to)), "turn": lambda *to: call(0x2EBD70, at["part"], vector(to)),
    "want": lambda name, *to: (files.slot(controller(name), 0x4C, vector(to[:3])), files.slot(controller(name), 0x50, vector(to[3:]))),
    "step": lambda delta: with_float(delta, 0x2EB3B0, at["part"]), "first": lambda: call(0x13455C, at["part"]),
    "enable": lambda on: call(0x17F5A0, at["part"], int(on)),
    "number": lambda name, x: put(at["part"] + NUMBERS[name], int(x, 16)), "flag": lambda name, on: uc.mem_write(at["part"] + FLAGS[name], bytes([int(on)])),
    "speed": lambda x: put(word(GAME) + 0x374, int(x, 16)), "allow": lambda name, on: uc.mem_write(controller(name) + 8, bytes([int(on)])),
    "pace": lambda name, pace, round_: (uc.mem_write(controller(name) + 0x7D, bytes([int(pace)])), put(controller(name) + 0x84, int(round_, 16))),
})
files.show = show


def a_run(rng):
    def number(low, high):
        return f"{bits(rng.uniform(low, high)):08x}"

    def place():
        return [number(-9000, 9000) for _ in range(3)]

    def way():
        return [number(-1, 1) for _ in range(3)]
    yield ("fresh",)
    yield "make", "MainCamera"
    yield "make", "MainCamera"
    few = rng.sample(SHARED_ONES, 3)
    draws = {
        "step": lambda: (rng.choice((f"{bits(1 / 30):08x}", f"{bits(1 / 60):08x}", number(0, 0.4), number(0, 3), "00000000")),),
        "play": lambda: (rng.choice((*few, *few, rng.choice(SHARED_ONES), "NOBODY")), rng.choice("01")),
        "want": lambda: (rng.choice(few), *place(), *way()),
        "put": place, "turn": way, "first": tuple, "leave": tuple,
        "show": lambda: (rng.choice(few), rng.choice("01"), ",".join(place()), ",".join(way()), number(20, 90), rng.choice((number(0.5, 20), "bf800000")), *rng.choices("01", k=3)),
        "enable": lambda: (rng.choice("011"),), "allow": lambda: (rng.choice(few), rng.choice("011")), "flag": lambda: (rng.choice(list(FLAGS)), rng.choice("001")),
        "speed": lambda: (number(0.1, 1.5),), "pace": lambda: (rng.choice(few), rng.choice("012"), number(0, 0.3)),
    }
    limits = {"default_interp": (0.5, 40), "interp_change": (-2, 20), "other_interp": (0.5, 20), "other_for": (-1, 2), "on_for": (-1, 2), "field": (20, 90), "roll": (-2, 2),
              "depth": (-1, 3000), "farthest": (9000, 60000), "wait": (-1, 0.5)}
    draws["number"] = lambda: (which := rng.choice(list(limits)), number(*limits[which]))
    kinds = ["step"] * 14 + ["play"] * 5 + ["want"] * 4 + ["show"] * 2 + ["number"] * 3 + ["allow", "put", "turn", "first", "enable", "flag", "speed", "pace", "leave"]
    for _ in range(70):
        kind = rng.choice(kinds)
        yield kind, *draws[kind]()
    yield ("drop",)


if __name__ == "__main__":
    entities.learn()
    entities.real_ones.update(("CCameraComponent", "CScriptComponent"))
    files.main("camera", a_run, 25, lambda command: [command])
