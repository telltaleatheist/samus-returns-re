#!/usr/bin/env python3
"""What shakes the camera, ours (src/game/camera/camera_fx.h, camera_presets.h) against the original's: presets of each kind with drawn settings, made by their
own create functions, are started and stopped by name (0x26EFC0, 0x26F3C8) and all at once (0x1C6B10, and with the region as a level is left, 0x2EA524), several at a time, while the camera's part steps
(0x2EB3B0). Everything that camera.py compares is compared, which shake it and in what order, what each preset keeps, and after each command the next
of the game's random numbers, which shows that as many were drawn. NaN is drawn among the settings, the directions and the seconds.
Run by the test ledger, which sets MSR_PROGRAM.

The presets are put into the game object's map by hand, in place of 0x26E2D4. The rest is as in camera.py, whose controllers and stand-ins these are."""
import math
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import camera  # noqa: E402
from camera import GAME, OUT, SHARED_ONES, at, bits, byte, call, files, hexed, put, uc, vector, word, zeros  # noqa: E402

MADE_BY = {"still": 0x59C284, "plain": 0x2D48A8, "cross": 0x37F428, "motion": 0x391F34, "random": 0x35D6E0, "turning": 0x3B35B4}
CURVES = ("-", "l", "s", "diss", "r", "R", "sr")
presets = {}


def interned(text, to=None, string=False):
    where, to = zeros(0x40), to or zeros(4)
    uc.mem_write(where, (b"" if text == "-" else text.encode()) + b"\0")
    call(0x1912A8 if string else 0x1B2D94, to, where)
    return to


def fresh(_shakes):
    camera.fresh()
    call(0x101000 | 1, 1)
    presets.clear()
    put(word(GAME) + 0x1354, zeros(4), 0, 1)
    OUT.clear()


def preset(kind, name, *given):
    made = call(MADE_BY[kind])
    presets[name] = kind, made
    interned(name, made + 8)
    numbers = [x if x in CURVES else int(x, 16) for x in given]
    places = {"still": (), "plain": (0x18,), "cross": (0x18, 0x24, 0x28), "motion": (0x18, 0x24, 0x28), "random": (0x18, 0x24, 0x28, 0x2C), "turning": (0x18, 0x24, 0x28, 0x3C)}[kind]
    for place, value in zip(places, numbers):
        if isinstance(value, str):
            interned(value, made + place, kind == "turning")
        elif place == 0x3C:
            uc.mem_write(made + place, bytes([value]))
        else:
            put(made + place, value)
    buckets = word(word(GAME) + 0x1354)
    node = zeros(0x14)
    put(node, word(made + 8), made, 0, 0, word(buckets))
    put(buckets, node)
    put(word(GAME) + 0x1358, len(presets))


def player(x, y, z, above, there):
    if "player" not in at:
        at.update(player=zeros(0x1D0), held=zeros(12))
        put(at["held"] + 4, 1, at["player"])
    for place, value in {0x70: x, 0x80: y, 0x90: z, 0xC8: above}.items():
        put(at["player"] + place, int(value, 16))
    put(word(GAME) + 0xFC, at["held"] if int(there) else 0)


def region():
    """It keeps to one: a handle that others have too."""
    handle = zeros(12)
    put(handle + 4, 2, zeros(0x40))
    put(at["part"] + 0xC80, handle)


def show():
    camera.show()
    if "part" not in at:
        return
    names, node = ["shakes"], word(at["part"] + 0x88)
    while node:
        names.append(camera.name_at(word(node) + 8))
        node = word(node + 4)
    OUT.append(" ".join(names) + f"; region {int(word(at['part'] + 0xC80) != 0)}")
    for name, (kind, made) in presets.items():
        over = 1 if kind == "still" else byte(made + 0x20)
        OUT.append(f"{name} {over}{hexed(made + 0xC, 3)}{hexed(made + 0x1C, 1) if kind != 'still' else ''}{hexed(made + 0x30, 4) if kind == 'random' else ''}")
    OUT.append(f"random {call(0x103580 | 1)}")


files.COMMANDS.update({
    "fresh": fresh, "preset": preset, "player": player, "end_shakes": lambda: call(0x1C6B10, at["part"]), "region": region,
    "forget": lambda: call(0x2EA524, at["part"]),
    "shake": lambda name, *way: call(0x26EFC0, word(GAME), interned(name), vector(way)), "end_shake": lambda name: call(0x26F3C8, word(GAME), interned(name)),
})
files.show = show


def a_run(rng):
    def number(low, high, odd=0.02):
        return f"{bits(rng.choice((math.nan, 0, -1)) if rng.random() < odd else rng.uniform(low, high)):08x}"

    def way(odd=0.02):
        return [number(-1, 1, odd) for _ in range(3)]
    yield "fresh", "shakes"
    yield "make", "MainCamera"
    names = []
    for i, kind in enumerate(("still", "plain", "cross", "motion", "motion", "random", "random", "turning", "turning")):
        names.append(f"{kind}{i}")
        curve, seconds, distance = rng.choice(CURVES), number(0.05, 0.6, 0.1), number(1, 90, 0.05)
        yield "preset", kind, names[-1], *{"still": (), "plain": (seconds,), "cross": (seconds, distance, number(1, 5)), "motion": (seconds, distance, curve),
                                           "random": (seconds, curve, distance, number(-0.3, 0.3)), "turning": (seconds, number(0.1, 9, 0.05), curve, rng.choice("01"))}[kind]
    controller = rng.choice(SHARED_ONES)
    yield "play", controller, "1"
    draws = {
        "step": lambda: (rng.choice((f"{bits(1 / 30):08x}", f"{bits(1 / 60):08x}", number(0, 0.1), "00000000")),),
        "shake": lambda: (rng.choice((*names, "nobody")), *way()), "end_shake": lambda: (rng.choice((*names, "nobody")),), "end_shakes": tuple, "region": tuple, "forget": tuple,
        "want": lambda: (controller, *(number(-9000, 9000, 0) for _ in range(3)), *way(0.01)),
        "player": lambda: (*(number(-9000, 9000, 0.01) for _ in range(3)), number(0, 90), rng.choice("0111")),
    }
    yield "want", *draws["want"]()
    kinds = ["step"] * 20 + ["shake"] * 7 + ["end_shake"] * 2 + ["end_shakes", "region", "forget"] + ["want"] * 2 + ["player"] * 2
    for _ in range(90):
        kind = rng.choice(kinds)
        yield kind, *draws[kind]()
    yield ("drop",)


if __name__ == "__main__":
    camera.entities.learn()
    camera.entities.real_ones.update(("CCameraComponent", "CScriptComponent"))
    files.main("camera_shakes", a_run, 25, lambda command: [command])
