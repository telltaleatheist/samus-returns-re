#!/usr/bin/env python3
"""Arachnus on his feet, ours (src/game/world/arachnus.h, src/game/behavior/arachnus_behaviors.h) against the original's: his settings (0x41E008, 0x41D88C, 0x41DED4), what is there from the start
(0x37E908), when he rolls up (0x37E77C, 0x37D278) and how (0x37DA28), what his actions set off (0x37D4F8), his death: where he and Samus are put, and its camera (0x37DE10); whose spawn point counts (0x37D49C, 0x5A0A34); what a hit does (0x5C5AB8,
0x37E8E4), the fight that he shares with the ball (0x37D42C), what the camera keeps in view (0x5C5B18), that he is the boss (0x37ECA4), and how he goes after her (0x294504, 0x294250). Places, angles,
actions and what stands around are drawn. The end of his death's camera (0x37DBAC) is seen in play alone.

Stood in for: as in tests/world/arachnus_ball.py, and the chance (0x103580), the thing by its name (0x1C5E0C), the place of a joint (0x19DFBC), the red of a hurt creature (0x2666E8, 0x1E07F0), the camera
and its file (0x1802CC, 0x2EA308) with the list of its options, a script's function (0x18406C), and what every boss and every creature does before (0x3D2B60, 0x3D23D4, 0x2E98F8, 0x2E6DD0, 0x2E9274,
0x2E79BC, 0x25C318, 0x281FE8, 0x5BAA4C is the original's). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from arachnus_ball import S0, STANDS, bits, byte, floats, guest, now, out, real, room, row, say, stand_in, uc, word  # noqa: E402

NAMES = {0x708354: b"FullBody", 0x7049F8: b"", 0x708DE8: b"STOMP", 0x70852C: b"Ignore Attack", 0x708ECC: b"Turn", 0x723724: b"entity_SG_Arachnus_001_deaths", 0x723714: b"LE_PowerUp_Springball", 0x723728: b"collision_camera_006", 0x707EA4: b"Back",
         0x72371C: b"C01_Fang_SKN", 0x723720: b"SpringBallPosition", 0x723718: b"drop", 0x70820C: b"Duration", 0x708278: b"ExitInterpStoringValues", 0x70827C: b"ExitInterpTime",
         0x708288: b"ExitWantsToForceEntitiesInFOV", 0x7084EC: b"HideGUI", 0x708618: b"IniFrame", 0x708638: b"InitInterpFactor", 0x70863C: b"InitInterpTime", 0x708680: b"InvertAng", 0x708684: b"InvertSide",
         0x708B5C: b"RawChange", 0x708BA4: b"ReplaceCurrentCameraAnimation", 0x708BAC: b"ResetInterpOnPossess", 0x708DD0: b"StartCallback", 0x708F30: b"UpdateGoalParamsOnExitInterpolation"}
ACTIONS = ("relax", "relax2mb", "attack", "turn", "drop", "jumpfront")
WHO = ("feet", "ball", "left")
QUARTER, LIFE, BASE = math.pi / 2, guest.RETURN + 0x950, guest.RETURN + 0x960
found = collections.Counter()
whole = lambda at: struct.unpack("<i", uc.mem_read(at, 4))[0]     # noqa: E731
yes = lambda value: "yes" if value & 0xFF else "no"               # noqa: E731
its_name = lambda: guest.said(guest.arg(1))                       # noqa: E731


def play():
    who, name, flags = WHO[now["animations"].index(guest.arg(0))], its_name(), guest.arg(2)
    if name not in ACTIONS or (name == now["plays"][who] and not flags & 2) or (now["busy"] and who == "feet" and not flags & 3):
        return 0
    now["plays"][who] = name
    return say(f"{who} plays '{name}' {uc.reg_read(S0):x} {flags}", 1)


def find_action():
    if guest.said(guest.arg(2)) != "jumpfront":
        return 0
    at = room(0x20)
    guest.put(at + 0x10, bits(1))
    return at


def motion():
    x, y, z = now["moves"]
    guest.put(word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4), bits(1), 0, 0, x, 0, bits(1), 0, y, 0, 0, bits(1), z, 0, 0, 0, bits(1))
    return 0


def has_tag():
    name = guest.said(guest.arg(1))
    return int((now["plays"]["feet"], name) in (("attack", "Ignore Attack"), ("turn", "Turn")))


def section():
    guest.put(now["values"] + 4, now["entries"], 1)
    guest.put(now["entries"], guest.hash_of(now["entry"][0]), 0, ord(now["entry"][1]))
    return now["values"]


def reads():
    guest.put(guest.arg(1), *now["entry"][2])
    return 4 * len(now["entry"][2])


def joint():
    if its_name() != "C01_Fang_SKN" or not now["mouth"]:
        return 0
    x, y, z = now["mouth"]
    guest.put(guest.arg(2), bits(1), 0, 0, x, 0, bits(1), 0, y, 0, 0, bits(1), z, 0, 0, 0, bits(1))
    return 1


def writes():
    """Into the list of a camera's options, or what is kept of the Spring Ball."""
    size = guest.arg(2)
    if size == 12:
        now["kept"] = list(guest.words(guest.arg(1), 3))
    elif size == 4:
        now["options"].append(f"IniFrame {whole(guest.arg(1))}")
    else:
        raise SystemExit(f"the original writes {size} bytes")
    return size


def option(line):
    return lambda: now["options"].append(line()) or 0


def plays_file():
    sp = uc.reg_read(guest.arm.UC_ARM_REG_SP)
    then = word(word(sp + 4) + 4)                    # the step before 0x37DBAC, which falls into it
    if (guest.arg(0), guest.arg(2)) != (now["camera"], now["feet"]):
        raise SystemExit("a camera's file is played otherwise")
    return say(f"plays {guest.said(guest.arg(3))}, first {int(word(word(sp) + 4) == 0x6B7A48)}, then {int(then == 0x37DBA8)} " + " ".join(now["options"]))


def calls():
    if guest.text_at(guest.arg(0)) != b"Scenario.ActivateDefaultCamera":
        raise SystemExit("another function of a script is asked")
    return say("the usual camera")


def takes_a_name():
    guest.put(guest.arg(0), guest.name(guest.text_at(guest.arg(1))))
    return guest.arg(0)


def first(_=None):
    return guest.arg(0)


def hurts():
    guest.put(guest.arg(0) + 0x78, uc.reg_read(S0))
    return 0


def route():
    """The name of the route of its own spawn point (0x5A0A68), as every creature has it."""
    life = word(word(guest.arg(0) + 8) + 0x12C)
    point = life and word(life + 0x30)
    return word(point + 8) + 0x84 if point else 0x7049F8


STANDS_HERE = {
    0x5A0A68: route,
    0x2C1148: lambda: 0,                             # who made it is looked for by its name: there is none
    0x1E1FF8: play, 0x1BBCD4: find_action, 0x5B3938: motion, 0x1ED38C: has_tag, 0x1C5428: section, 0x1D1230: reads, 0x19DFBC: joint, 0x1D1378: writes, 0x103580: lambda: now["random"],
    0x1C5E0C: lambda: now["left"] if its_name() == "LE_PowerUp_Springball" and now["there"] else 0, 0x2666E8: hurts, 0x1E07F0: lambda: guest.put(guest.arg(0) + 0x78, 0) or 0, 0x1802CC: lambda: now["camera"],
    0x18406C: calls, 0x2EA308: plays_file, 0x1DCE6C: option(lambda: f"{its_name()} {uc.reg_read(S0):x}"), 0x218A3C: option(lambda: f"{its_name()} {yes(guest.arg(2))}"),
    0x1E4CD4: option(lambda: f"StartCallback '{guest.text_at(guest.arg(1)).decode()}'"), 0x1DB920: lambda: 0, 0x18F964: lambda: guest.ALLOCATOR, 0x1D13D4: lambda: 0, 0x1D12C0: lambda: 0, 0x1D1414: first,
    0x1D9F34: lambda: guest.put(guest.arg(0), guest.name(b"level")) or 0, 0x1B2D94: takes_a_name, 0x3D2B60: first, 0x3D23D4: lambda: 0, 0x43F164: first, 0x43F29C: first, 0x41E164: first, 0x1337E8: first, 0x2E98F8: lambda: 0, 0x2E6DD0: lambda: 0, 0x2E9274: lambda: 0,
    0x2E79BC: lambda: 0, 0x25C318: lambda: 0, 0x281FE8: lambda: 2, 0x2E6DF4: lambda: uc.mem_write(guest.arg(0) + 0xA5C, bytes([guest.arg(1) & 0xFF])) or 0, 0x1231D4: lambda: 1, 0x1211C4: lambda: 1,
    LIFE: lambda: say(f"the ball dies {guest.arg(1)} {guest.arg(2)}"), 0x5B4BCC: lambda: now["kind"],
    0x1A5654: lambda: now["target"], 0x145164: lambda: say(f"she hears nothing {guest.arg(1)} {guest.arg(2)}"),
}


class Original:
    def __init__(self):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        for at, its in {**STANDS, **STANDS_HERE}.items():
            stand_in(at, its)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, scenario := room(0x54C))
        guest.put(scenario + 0x4D8, room(0x10))
        self.entity, self.other, self.her, self.left = (room(0x1C8) for _ in range(4))
        self.ai, self.others, self.settings, self.chase, self.attack, self.its = room(0xAF8), room(0xAEC), room(0x3CC), room(0x6C), room(0x24), room(0x94)
        self.life, self.others_life, self.attacks, self.effects, self.others_effects, self.touched, self.kind = room(0xC0), room(0xC0), room(0x40), room(0xC0), room(0xC0), room(0x90), room(4)
        self.fight_name, self.stomp_name = guest.name(b"FIRE"), guest.name(b"STOMP")
        now.update(animations=[room(0x38) for _ in range(3)], values=room(0x5C), entries=room(0x20), feet=self.entity, left=self.left, camera=room(0x10), kind=self.kind, options=[], kept=[0, 0, 0],
                   entry=(b"none", "n", ()), there=0, mouth=None, moves=(0, 0, 0))
        for its, at in zip((self.entity, self.other, self.left), now["animations"]):
            guest.put(its + 0x15C, at)
            guest.new_name(at + 0x34, b"relax")
        guest.put(now["animations"][2], room(0x60))
        guest.put(word(now["animations"][2]) + 0x54, BASE)
        stand_in(BASE, lambda: 0)
        self.handles = [room(0xC) for _ in range(3)]
        for at, its in zip(self.handles, (self.other, self.left, self.entity)):
            guest.put(at + 4, 9, its)
            guest.put(its + 0x124, at)
        guest.put(self.settings, 0x6DD998)
        guest.put(self.ai, 0x6D4940, 0, self.entity)
        guest.put(self.ai + 0xA84, self.settings)
        guest.put(self.ai + 0x814, self.settings)
        for at, its in ((0x12C, self.life), (0x16C, self.ai), (0x19C, room(0x40)), (0x194, self.effects), (0x1A0, room(0x94))):
            guest.put(self.entity + at, its)
        for at, its in ((0x12C, self.others_life), (0x194, self.others_effects)):
            guest.put(self.other + at, its)
        guest.put(self.others_life, table := room(0x100))
        guest.put(table + 0x88, LIFE)
        guest.put(self.attack, 0x6D6C58, 0, self.entity, self.its, self.its)
        guest.put(self.chase + 0xC, self.entity)
        self.areas, self.states = room(0x1C8), []
        guest.put(0x76F240, self.areas)
        for name in (b"collision_camera_007", b"collision_camera_006"):
            self.states.append(at := room(0x2C))
            guest.put(at, area := room(0x40))
            guest.put(area, guest.name(name))
        guest.put(0x76F360, scene := room(0x240))
        self.drawer = room(0x9010)
        guest.put(scene + 0x230, self.drawer)
        guest.put(self.her + 0x13C, room(4))
        self.turns = room(0x98)
        guest.put(0x76F228, self.turns)
        guest.put(self.chase + 0x5C, guest.name(b""))

    def creatures(self):
        for name, its in (("feet", self.entity), ("ball", self.other), ("she", self.her), ("left", self.left)):
            out.append(f"{name} {byte(its + 0x1C4)} at {row(word(its + 0x70 + 0x10 * i) for i in range(3))} turned {row(guest.words(its + 0xA4, 3))}")
        out.append(f"made {word(self.ai + 0xAEC):x} until {word(self.ai + 0xAF0):x} round {whole(self.ai + 0x810)} hurt {word(self.effects + 0x78):x} {word(self.others_effects + 0x78):x}")

    def scene(self, action, busy, x, y, z, angle, target, her_x, her_y, her_z, size):
        now.update(plays={"feet": ACTIONS[action], "ball": "turn", "left": "relax"}, busy=busy, target=self.her if target else 0)
        for whom, there in ((self.entity, (x, y, z)), (self.her, (her_x, her_y, her_z)), (self.other, (0, 0, 0)), (self.left, (0, 0, 0))):
            for i, value in enumerate(there):
                guest.put(whom + 0x70 + 0x10 * i, value)
            guest.put(whom + 0xA4, 0, angle if whom == self.entity else 0, 0)
            guest.put(whom + 0xBC, 1)
            uc.mem_write(whom + 0x1C4, bytes([whom != self.other]))
        guest.put(self.her + 0xC0, size)
        guest.put(self.her + 0x150, self.her if target == 2 else 0)

    def his(self, ball, dead, attack, turned, until, made, inside, reached, unreached, hurt, left, mouth, x, y, z, has_left, has_right, left_x, right_x, where, fights, other_fights):
        ai = self.ai
        guest.put(ai + 0xAE8, self.handles[0] if ball else 0)
        guest.put(self.other + 0x16C, 0 if ball == 2 else self.others)
        guest.put(self.other + 0x15C, 0 if ball == 2 else now["animations"][1])
        uc.mem_write(self.life + 0x51, bytes([2 if dead else 1]))
        guest.put(self.entity + 0x190, self.attacks if attack else 0)
        uc.mem_write(self.attacks + 0x2D, bytes([attack == 2]))
        guest.put(ai + 0x810, turned)
        guest.put(ai + 0xAF0, until)
        guest.put(ai + 0xAEC, made)
        uc.mem_write(ai + 0x974, bytes([inside]))
        uc.mem_write(ai + 0x2E, bytes([reached]))
        guest.put(ai + 0x34, unreached)
        guest.put(self.effects + 0x78, hurt)
        guest.put(self.others_effects + 0x78, 0)
        guest.put(ai + 0xAF4, self.handles[1] if left else 0)
        now["mouth"] = (x, y, z) if mouth else None
        guest.put(self.entity + 0x160, room(4) if mouth else 0)
        uc.mem_write(ai + 0x928, bytes([has_left]))
        uc.mem_write(ai + 0x938, bytes([has_right]))
        guest.put(ai + 0x92C, left_x, 0, 0)
        guest.put(ai + 0x93C, right_x, 0, 0)
        guest.put(self.areas + 0x138, self.states[where - 1] if where else 0)
        uc.mem_write(ai + 0xA5C, bytes([fights]))
        uc.mem_write(self.others + 0xA5C, bytes([other_fights]))

    def do(self, ours, what, *given):
        ai, entity = self.ai, self.entity
        shows = True
        if what == "random":
            now["random"] = int(ours[0], 16)
            out.append(ours[0])
            shows = False
        elif what == "made":
            at = room(0x3CC)
            guest.call(0x41E008, at)
            out.append(f"{word(at + 0x3B8)} {row(guest.words(at + 0x3BC, 2))} follows {byte(at + 0x99)} ahead {byte(at + 0x11C)}")
            guest.call(0x41D88C, at)
            out[-1] += f" then {byte(at + 0x11C)}"
            shows = False
        elif what == "settings":
            at = self.settings
            guest.put(at + 0x3B4, guest.name(b"relax2mb" if given[0] else b"none"), *given[1:4], guest.name(b"afar"), guest.name(b"close"))
            guest.put(at + 0x9C, *given[4:6])
            guest.put(at + 0x16C, *given[6:9])
            for each in (0x13C, 0x150):
                guest.put(at + each, guest.name(b""))
            guest.call(0x41DED4, at)
            shows = False
        elif what == "scene":
            self.scene(*given)
            shows = False
        elif what == "his":
            self.his(*given)
        elif what == "begins":
            now["there"], now["entry"] = given[0], (b"entity_SG_Arachnus_001_deaths", "i", (given[1],))
            guest.put(ai + 0xAF4, 0)
            guest.call(0x37E908, ai)
            out.append(f"knows it {int(word(ai + 0xAF4) == self.handles[1])}")
        elif what == "step":
            uc.reg_write(S0, given[0])
            guest.call(0x37E77C, ai)
        elif what == "ended":
            guest.put(self.its + 0x20, self.stomp_name if given[0] == 2 else self.fight_name)
            guest.put(self.its + 0x24, self.stomp_name if given[0] == 2 else self.fight_name)
            guest.call(0x37D278, ai, self.attack if given[0] else 0)
        elif what == "event":
            now["entry"], now["kept"] = (b"SpringBallPosition", "v", (0, 0, 0)), [0, 0, 0]
            guest.call(0x37D4F8, ai, given[0], 0)
            out.append(f"kept {row(now['kept'])}")
        elif what == "dies":
            now["options"].clear()
            guest.call(0x37DE10, ai, room(0x80))
        elif what == "camera":                       # of his death begins
            guest.put(0x723700, bits(-1))
            guest.put(self.drawer + 0x9008, given[0])
            guest.call(0x6B7A48)
            out.append(f"slanted {word(self.drawer + 0x9008):x}, before {word(0x723700):x}")
            shows = False
        elif what == "hit":
            guest.new_name(self.kind, (b"", b"Back", b"Front")[given[0]])
            hit = room(0x80)
            guest.put(hit + 0x64, given[1])
            guest.put(hit + 0x20, self.touched if given[2] else 0)
            guest.call(0x5C5AB8, self.settings, entity, hit)
            out.append(f"ignores {uc.reg_read(guest.R[0])}")
            guest.call(0x37E8E4, ai, hit)
            out[-1] += f" answer {uc.reg_read(guest.R[0])}"
        elif what == "fight":
            guest.call(0x37D42C, ai)
            out.append(f"the ball fights {byte(self.others + 0xA5C)}")
        elif what == "box":
            guest.put(entity + 0xCC, *given[:3])
            guest.put(entity + 0xD8, given[3])
            guest.call(0x5C5B18, self.settings, entity, at := room(0x18))
            out.append(f"box {row(guest.words(at, 6))}")
        elif what == "spawn":
            there, *points = given
            guest.put(ai + 0xAE8, self.handles[0] if there else 0)
            guest.put(self.other + 0x16C, 0 if there == 2 else self.others)
            guest.put(self.other + 0x12C, 0 if there == 3 else self.others_life)
            guest.put(self.others, 0x6D8DA8, 0, self.other)
            shapes = []
            for life, name, has, has_shape in ((self.life, b"his", *points[:2]), (self.others_life, b"its", *points[2:])):
                guest.put(at := room(0xC), 0, 9, point := room(0x90))
                guest.put(point + 0x78, room(4) if has_shape else 0)
                guest.put(point + 0x84, guest.name(name))
                guest.put(life + 0x30, at if has else 0)
                shapes.append(word(point + 0x78))
            guest.call(0x37D49C, ai)
            its = uc.reg_read(guest.R[0])
            guest.call(0x5A0A34, ai)
            out.append(f"shape {'none' if not its else 'his' if its == shapes[0] else 'its'}, route '{guest.said(uc.reg_read(guest.R[0]))}'")
            guest.put(self.other + 0x12C, self.others_life)
            guest.put(self.others, 0, 0)
            shows = False
        elif what == "on":
            guest.put(self.turns + 0x90, 0)
            guest.call(0x37ECA4, ai)
            out.append(f"the boss {int(word(self.turns + 0x90) == self.handles[2])}")
        elif what == "chase":
            guest.put(self.chase + 0x5C, guest.name((b"", b"jumpfront", b"nothing")[given[0]]))
            guest.call(0x294504, self.chase)
            out.append(f"way {row(guest.words(self.chase + 0x60, 3))}")
            goal = next(line for line in ours if line.startswith("goal"))      # where the node of every creature goes is that one's test
            guest.put(self.chase + 0x28, int(goal.split()[1], 16))
            guest.call(0x294250, self.chase)
            out.append(goal)
            out.append(f"how {uc.reg_read(guest.R[0])}")
        if shows:
            self.creatures()
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a, f = rng.choice, rng.uniform
    yield ("made",)
    for _ in range(2000):
        least, most = a(((0, 0), (-1, -1), (100, 300), (-1, 200), (200, -1), (0, -1), (-1, 0), (0, 200)))
        yield "settings", int(rng.random() < 0.9), a((1, 1, 2, 3)), bits(f(0, 9)), bits(f(9, 20)), bits(least), bits(most), a((0, 30, 0xFFFFFFFF)), bits(f(0, 3)), bits(f(0, 3))
        yield "random", rng.getrandbits(31)
        x = f(-2900, -1100)
        her_x = x + a((1, 1, -1, -1, 0)) * a((f(0, 499), 499.9, 500, f(501, 1500)))
        plays = a((0, 0, 0, 0, 0, 0, 1, 2, 3))
        yield ("scene", plays, int(rng.random() < 0.1), bits(x), bits(f(-900, 900)), bits(f(-90, 90)), bits(f(0.2, 3) * a((1, -1)) if rng.random() < 0.95 else 0), a((0, 1, 2, 2, 2, 2, 2, 2, 2)),
               bits(her_x), bits(f(-900, 900)), bits(f(-90, 90)), bits(f(30, 200)))
        what = a(("begins", "step", "step", "step", "ended", "ended", "ended", "event", "event", "event", "event", "dies", "dies", "dies", "dies", "camera", "hit", "hit", "fight", "box", "on", "chase", "chase", "chase"))
        yield ("his", a((0, 1, 1, 1, 1, 1, 2)) if what != "fight" else a((1, 1, 2)), int(rng.random() < 0.1), a((0, 1, 1, 1, 1, 2)), a((0, 2, 3, 3, 3, 4)), bits(a((-1, 0, 0.01, f(0, 9)))), rng.randrange(3), int(rng.random() < 0.9),
               int(rng.random() < 0.5), bits(a((0, 1.9, 2, 2.1, 9))), bits(a((0, 0, 0.3))), int(rng.random() < 0.9), int(rng.random() < 0.9), *(bits(f(-900, 900)) for _ in range(3)),
               int(rng.random() < 0.85), int(rng.random() < 0.85), bits(a((-3000, x - 550, x - 720))), bits(a((-1000, -1000, x + 550, x + 720, her_x - 1))), a((0, 1, 2, 2, 2, 2, 2, 2)), rng.randrange(2), rng.randrange(2))
        if what == "begins":
            yield what, int(rng.random() < 0.9), a((0, 0, 1, 2, 0xFFFFFFFF))
        elif what == "step":
            yield what, bits(1 / 30)
        elif what == "ended":
            yield what, a((0, 1, 1, 1, 1, 2))
        elif what == "event":
            yield what, a((92, 92, 98, 98, 189, 189, 91, 193))
        elif what == "camera":
            yield what, bits(a((1, 1, 0.5, -1)))
        elif what == "hit":
            yield what, rng.randrange(3), a((1 << 4, 1, 1 << 24, 1 << 24 | 1)), int(rng.random() < 0.9)
        elif what == "box":
            yield what, *(bits(f(0, 900)) for _ in range(3)), bits(f(-300, 300))
        elif what == "chase":
            yield what, a((0, 1, 1, 1, 2))
        else:
            yield (what,)
    for _ in range(300):                             # whose spawn point says where he fights
        yield "spawn", rng.randrange(4), *(rng.randrange(2) for _ in range(4))


def main():
    rng = random.Random("arachnus")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(3):
        theirs = Original()
        now["moves"] = [int(each, 16) for each in send("new", *(bits(rng.uniform(-500, 500)) for _ in range(3)))[0].split()]
        for line in requests(rng):
            got = send(*line)
            wanted = theirs.do(got, *line)
            count += 1
            found.update(f"{line[0]}: {' '.join(each.split()[:3])}" for each in wanted)
            if line[0] == "event":
                found[f"event {line[1]}"] += 1
            if sorted(wanted) != sorted(got):
                raise SystemExit(f"request {count}: {line}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    for case in ("spawn: shape its, route", "spawn: shape none, route", "begins: left 0 at", "begins: left 1 at", "step: feet plays 'relax2mb'", "ended: feet plays 'relax2mb'", "event: feet 0 at", "event: ball plays 'relax'", "event: left plays 'drop'", "event 98",
                 "dies: plays afar, first", "dies: plays close, first", "dies: the ball dies", "camera: she hears nothing", "hit: ignores 1 answer", "hit: ignores 0 answer", "chase: feet plays 'jumpfront'"):
        if found[case] < 8:
            raise SystemExit(f"hardly any case of {case}: {found[case]}\n{found}")
    rolled = found["step: feet plays 'relax2mb'"] + found["ended: feet plays 'relax2mb'"]
    print(f"{count} requests alike; he rolled up {rolled} times and died {found['dies: the ball dies']} times")


if __name__ == "__main__":
    main()
