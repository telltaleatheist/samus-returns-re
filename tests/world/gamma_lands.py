#!/usr/bin/env python3
"""The attacks with which a Gamma Metroid goes another way, ours (src/game/world/gamma_attacks.h) against the original's: whether it may climb at Samus (0x5AE81C), land where it is (0x5B5E5C) and take off
(0x5B66C0), how landing begins (0x366CE0), that it ends near the ground (0x366C4C with 0x5B6474), and how taking off begins (0x366E18). The level is made up: a floor with flat parts, slopes, steps and holes, and a
round rock over it; its spaces are the original's own. Numbers that a compare turns at, those next to them and NaN are drawn on purpose, and each instruction with a condition has to go either way often enough
(branches.py).

Stood in for: as in `gamma_attacks`, and what all attacks ask for before they are chosen (0x5E19D4, which `attack_choice` has), the action that lands (0x1BBCD4), how it moves (0x5B3938: here ours says how) and whether
it goes on (0x19E888), what all creatures' movements do for another state (0x6A9920), and the end of its ice, with which it takes off (0x30FCD0, which `gamma_state` has).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1] / "collision")]
import space  # noqa: E402

OF_SPACES = {each: space.guest.CALLED[each] for each in space.guest.HOOKS}                 # what stands in as a level's shapes are made; the rest comes after this
import gamma_attacks  # noqa: E402
from gamma_attacks import ATTACKS, CLIMB, LANDING, TAKEOFF, attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402
from gamma_ai import real  # noqa: E402
from branches import Branches  # noqa: E402

S0, SP = attack_choice.S0, attack_choice.attack.SP
ACTION, WALLS, OWN, ROCK = "attacklandinginit", 0, 1, 2
HAS = "animation tree level movement collider shape navigation part target ai action".split()
MAY = {CLIMB: 0x5AE81C, LANDING: 0x5B5E5C, TAKEOFF: 0x5B66C0}
CODE = {0x5AE81C: 580, 0x5B5E5C: 1560, 0x5B66C0: 124, 0x366CE0: 104, 0x366C4C: 136, 0x5B6474: 556, 0x366E18: 96}
ITS_OWN, ANGLES, TOUCHED = "an attack has its creature, and that is a Gamma that moves", "its angles are known", "what was touched is there: a handle to it, its shape and its edge"
NEVER = {**dict.fromkeys((0x5AE848, 0x5AE86C, 0x5B5E7C, 0x5B5E80, 0x5B5E9C, 0x5B5EE4, 0x5B5EE8, 0x5B5EEC, 0x5B5EF0, 0x5B5EF4, 0x5B5EF8, 0x5B66D8, 0x5B66DC, 0x5B66F8, 0x366D2C, 0x366E48, 0x5B6494, 0x5B6500), ITS_OWN), 0x5B5F08: "the same",
         **dict.fromkeys((0x5AE8B8, 0x5AE918, 0x5B5F2C, 0x5B6040), ANGLES), **dict.fromkeys((0x5B6320, 0x5B6324, 0x5B6328, 0x5B632C, 0x5B6330, 0x5B6360, 0x5B6454, 0x5B6680), TOUCHED),
         **dict.fromkeys((0x5B6498, 0x5B649C), "its step has asked for its animation"), 0x5AE9E0: "where she can't be climbed at it has ended before"}
f32 = lambda value: real(bits(value))                                            # noqa: E731
near = lambda value, by: real(bits(value) + by)                                  # noqa: E731


def finds():
    if guest.said(guest.arg(1)) != "FullBody" or guest.said(guest.arg(2)) != ACTION or guest.arg(3):
        raise SystemExit("another action is looked for")
    return now["action"]


def moves_so():
    matrix = word(uc.reg_read(SP) + 4)
    if guest.arg(1) != now["action"] or guest.arg(2) or guest.arg(3) != 1 or uc.reg_read(S0) or word(word(uc.reg_read(SP))) != 2:
        raise SystemExit("the way of an action is asked for otherwise")
    guest.put(matrix, *(bits(row == column) if column < 3 else now["motion"][row] for row in range(3) for column in range(4)))
    return matrix


def goes_on():
    if guest.arg(0) != now["tree"] or guest.said(guest.arg(1)) != ACTION or guest.arg(2):
        raise SystemExit("whether another action goes on is asked")
    return now["goes_on"]


def thaws():
    """With what comes of it here: another state of its movement has it climb no more."""
    if word(guest.arg(0) + 0xD30) and now["is_to_fly"]:
        guest.put(guest.arg(0) + 0xD30, 0)
    return out.append(f"thaws {guest.arg(1)}") or 0


STANDS = {0x1BBCD4: finds, 0x5B3938: moves_so, 0x19E888: goes_on, 0x5E19D4: lambda: now["base"], 0x6A9920: lambda: out.append(f"over to {word(guest.arg(0) + 0x34)}") or 0, 0x30FCD0: thaws}
REAL = 0x5DE638, 0x20B438, 0x1FBB34, 0x1F7364, 0x1FDFD0                           # what the tests before stand in for and this one needs
ALWAYS = 0x19E928, 0x19E958                                                      # these two have a hook of their own in tests/collision/colliders.py
OF_THIS = {**{each: guest.CALLED[each] for each in guest.HOOKS if each not in REAL}, **STANDS}


def only(stands):
    """These alone stand in from now on."""
    for each in list(guest.HOOKS):
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED.update(stands)
    guest.HOOKS.update({each: uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each) for each in stands if each not in ALWAYS})


class Original(gamma_attacks.Original):
    def __init__(self, walls):
        only(OF_SPACES)
        shapes = space.Original(walls, b"MSCD" + bytes(8))
        only(OF_THIS)
        begins, guest.begin = guest.begin, lambda: None
        try:
            super().__init__()
        finally:
            guest.begin = begins
        only(OF_THIS | {each: guest.CALLED[each] for each in guest.HOOKS if each not in REAL})
        guest.put(0x76F2C4, 0)                       # what does the tests of ways, made once
        guest.put(0x77B95C, 0, bits(1), 0)           # upward
        guest.put(0x784B44, 0, bits(1), 0)
        for at, text in ((0x708354, b"FullBody"), (0x708494, b"Hang")):
            guest.new_name(at, text)
        self.shapes, self.game = shapes, word(0x76F314)
        for collider in shapes.colliders:
            uc.mem_write(collider + 0x8E, b"\1")
        uc.mem_write(shapes.shape(0) + 0x6C, b"\1")
        for polygon in space.rows(shapes.shape(0) + 0x44, 0x30):
            uc.mem_write(polygon + 0x1D, b"\1")
        guest.call(0x1B44D4, shapes.space(0), shapes.colliders[ROCK])            # the walls are in it already
        self.own = shapes.colliders[OWN]
        self.own_shape = word(self.own + 0x74)
        guest.put(self.its_moves + 0x228, state := room(0xC))
        self.state, self.looks, self.eases, self.tree = state, room(0x100), room(0x84), room(0x10)
        guest.put(self.eases + 8, self.entity)
        guest.put(now_action := room(0x40), 0)
        guest.put(now_action + 0x10, bits(1))
        self.action = now_action
        self.handle = room(0xC)
        guest.put(self.handle, 0, 1000, self.own)
        super().do("settings", 0, *[bits(1)] * 10)
        for which in (CLIMB, LANDING, TAKEOFF):
            guest.new_name(self.settings + ATTACKS[which][1] + 0x20, ACTION.encode())

    def move_rock(self, rock):
        guest.put(self.shapes.colliders[ROCK] + 0x34, bits(1), 0, 0, bits(rock[0]), 0, bits(1), 0, bits(rock[1]), 0, 0, bits(1), 0, 0, 0, 0, bits(1))
        uc.mem_write(self.shapes.colliders[ROCK] + 0x8E, b"\1")
        uc.mem_write(self.shapes.space(0) + 0x3C, b"\1")

    def put(self, has, state):
        """All that is asked about."""
        a, entity, moves = self.gamma, self.entity, self.its_moves
        there = {name: has >> i & 1 for i, name in enumerate(HAS)}
        x, y, angle, seen, look, least, ends, her_x, her_y, normal, landing_in, takeoff_in, takeoff_at_last = state[:13]
        which, forced, base, wants_to_land, wants_to_go, over_floor, frozen, climb, kind, her_in_air, holds, touches, hangs, goes_on, lands, moving, protects, thawing = state[13:]
        guest.put(entity + 0x15C, self.animations[0] if there["animation"] else 0)
        guest.put(self.animations[0] + 0x30, self.tree if there["tree"] else 0)
        guest.put(self.game + 0x318, self.shapes.at if there["level"] else 0)
        guest.put(entity + 0x148, moves if there["movement"] else 0)
        guest.put(entity + 0x158, moves if there["movement"] else 0)
        guest.put(moves + 0x1BC, self.own if there["collider"] else 0)
        guest.put(self.own + 0x74, self.own_shape if there["shape"] else 0)
        guest.put(entity + 0x19C, self.looks if there["navigation"] else 0)
        guest.put(entity + 0x190, self.part if there["part"] else 0)
        guest.put(entity + 0x16C, a if there["ai"] else 0)
        now.update(target=self.target if there["target"] else 0, action=self.action if there["action"] else 0, base=int(base and there["ai"]), goes_on=goes_on, tree=self.tree, is_to_fly=there["movement"] and moving != 3)
        for whom, at in ((entity, (x, y)), (self.target, (her_x, her_y))):
            guest.put(whom + 0x70, at[0])
            guest.put(whom + 0x80, at[1])
            guest.put(whom + 0x90, 0)
        guest.put(entity + 0xA4, 0, angle, 0)
        guest.put(entity + 0xBC, 3)
        guest.put(entity + 0x168, self.eases)
        uc.mem_write(self.eases + 0x18, b"\1")
        uc.mem_write(entity + 0x1C4, b"\1")
        uc.mem_write(entity + 0x120, b"\0")
        guest.put(self.eases + 0x30, x, y, 0, 0, seen, 0)
        guest.put(self.looks + 0x48, look, 0, 0)
        landing = self.settings + ATTACKS[LANDING][1]
        guest.put(landing + 0x8C, least, ends)
        guest.new_name(a + 0x8B8, guest.said(self.settings + ATTACKS[which][1] + 0x24).encode() if forced else b"")
        for offset, value in ((0xCED, wants_to_land), (0xCEE, wants_to_go), (0xD20, over_floor), (0xCCC, frozen), (0xCEC, thawing), (0xD8C, protects)):
            uc.mem_write(a + offset, bytes([value]))
        guest.put(a + 0xCF4, landing_in, takeoff_in, takeoff_at_last)
        guest.put(a + 0xD30, climb)
        guest.put(self.target + 0x150, self.hers_moves if kind == 0 else 0, self.ball if kind == 1 else 0)
        uc.mem_write(self.ball + 0x81, bytes([her_in_air]))
        uc.mem_write(self.ball + 0x284, bytes([holds]))
        guest.put(self.ball + 0xA0, self.handle if touches else 0)
        guest.put(self.ball + 0xC0, 0, normal, 0)
        now["tags"][1].clear()
        now["tags"][1].update({"Hang"} if hangs else ())
        uc.mem_write(a + ATTACKS[LANDING][0] + 0x18, bytes([lands]))
        guest.put(self.state + 8, moving)

    def do(self, what, has, state):
        self.put(has, state)
        a, which = self.gamma, state[13]
        attack, result = a + ATTACKS[which][0], 0
        if what == "may":
            guest.call(0x2E3E90, asked := room(0x30), self.entity, a + 0x1DC)
            guest.call(MAY[which], attack, asked, 0)
            result = uc.reg_read(guest.R[0]) & 0xFF
        elif what == "near":
            guest.put(height := room(4), bits(-7))
            guest.call(0x5B6474, attack, height)
            result = f"{uc.reg_read(guest.R[0]) & 0xFF} {word(height):x}"
        elif what == "begins":
            guest.call(0x366CE0 if which == LANDING else 0x366E18, attack)
        else:
            guest.call(0x366C4C, attack)
        out.append(f"{what} {which} {result}")
        out.append("then " + " ".join(f"{byte(a + each)}" for each in (0xCED, 0xCEE, 0xD8C)) + " " + " ".join(f"{word(a + each):x}" for each in (0xCF4, 0xCF8, 0xCFC, 0xD30)) + f" {byte(a + ATTACKS[LANDING][0] + 0x18)}")
        done = out[:]
        out.clear()
        return done


def level(rng):
    """The corners of a closed floor, a round rock, and the file with them and the Gamma's own circle."""
    a = rng.choice
    x, y = -2000.0, a((0.0, 40.0))
    corners = [(x, y)]
    while x < 2000:
        kind = rng.random()
        if kind < 0.65:
            x += a((100, 120, 130, 250, 600, 900))
        elif kind < 0.8:
            x, y = x + a((50, 150, 300)), y + a((20, -20, 100, -100, 200))
        else:
            y += a((100, 250, -100, -250, 700))
        corners.append((x, y))
    corners += [(x, -3000.0), (-2000.0, -3000.0)]
    first = rng.randrange(len(corners))              # so that the edge from the last one to the first is any
    at = lambda *all_of_them: struct.pack(f"<{len(all_of_them)}f", *all_of_them)                   # noqa: E731
    polygons = struct.pack("<I", 1) + struct.pack("<I", len(corners)) + at(0) + b"\1" + b"".join(at(*each) + struct.pack("<I", 1) for each in corners[first:] + corners[:first]) + at(0, 0, 0, 0) + at(0, 0, 0, 0) + b"\0"
    one = lambda name, layers, kind, data: name + b"\0\0\0" + layers + b"\0\1" + kind + b"\0" + data    # noqa: E731
    size, rock = a((60, 75)), (rng.uniform(-1500, 1500), rng.uniform(0, 400), 100.0)
    return corners, size, rock, b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", 3) + one(b"collision", b"GENERIC", b"POLYCOLLECTION2D", at(0, 0, 0) + polygons) + \
        one(b"its", b"CHARACTER_ENEMY", b"CIRCLE", at(0, 0, 0, size)) + one(b"rock", b"GENERIC", b"CIRCLE", at(0, 0, 0) + at(rock[2]))


def request(rng, what, which, corners, size, rock, motion):
    a, u = rng.choice, rng.uniform
    likely = lambda chance: int(rng.random() < chance)                           # noqa: E731
    odd = lambda value: float("nan") if rng.random() < 0.03 else value           # noqa: E731
    has = {name: likely(0.97) for name in HAS}
    has["action"] = likely(0.85)
    if what in ("near", "step"):                     # which reads its movement through null
        has["movement"] = 1
    if what == "near":                               # its step has asked for that
        has["animation"] = 1
    angle = a((math.pi / 2, math.pi / 2, -math.pi / 2, -math.pi / 2, -math.pi / 2, u(-3, 3), 0.0, -0.0))
    angle = f32(angle)
    seen = a((angle, angle, angle, f32(angle + 0.1), f32(angle + f32(0.2)), near(f32(angle + f32(0.2)), 1), f32(angle - f32(0.2)), near(f32(angle - f32(0.2)), 1), u(-3, 3))) if angle else a((0.0, 0.2, -0.2, 0.21, -0.21))
    look = a((1, -1, 1, -1, 0.5, -0.5, near(0.5, 1), near(-0.5, 1), 0, u(-1, 1)))
    # Over a part of the floor, so high that what it asks for turns there.
    i = rng.randrange(len(corners) - 3)
    (left, low), (right, high) = corners[i], corners[i + 1]
    share = a((0.5, 0.5, 0.5, rng.random(), 0, 1))
    x, floor = left + (right - left) * share, low + (high - low) * share
    if rng.random() < 0.15:
        x = a((left + size, right - size, left + size + 0.01, right - size - 0.01))
    if rng.random() < 0.15:
        x, floor = rock[0] + u(-50, 50), rock[1] + rock[2]
    least, ends, up = 200.0, 300.0, a((60, 75, 150, 200, 210, 249.9, 250, 250, 260, 300, 300, 301, 400, 700, 1500, 5000))
    if what == "may" and which == LANDING:
        up = a((60, 150, 200, 210, 300, 400, 700, 1500, 5000))
        if has["action"]:
            way = motion[2] * (1 if angle > 0 else -1)
            x, up = x - way, up - motion[1]
    y = floor + up
    her_x, her_y = x + a((1, -1)) * a((0, 100, 299.9, 300, 301, u(0, 400))), y + a((320, near(320, 1), 319, 330, 400, 429, 430, 440, 449, 450, 460, 100, u(0, 600)))
    if which == CLIMB:
        x, y = a((0.0, float(round(u(-900, 900))))), 0.0
        her_x, her_y = x + a((1, -1)) * a((0, 100, 200, 250, 299.5, 300, 301, u(0, 400))), a((320, near(320, 1), 319, 330, 340, 400, 429, 430, 440, 449, 450, 460, u(0, 600)))
        angle, x, y, her_x, her_y = map(odd, (angle, x, y, her_x, her_y))
    if which == TAKEOFF:
        has["ai"] = likely(0.8)
    normal = a((0, 0.05, 0.1, near(0.1, -1), near(0.1, 1), -0.05, -0.1, near(f32(-0.1), 1), near(f32(-0.1), -1), 0.9, -0.9))
    numbers = (x, y, angle, odd(seen), odd(look), odd(least), odd(ends), her_x, her_y, odd(normal), a((-1, 3)), a((-1, 3)), a((-1, 3)))
    wants = (1, 0) if which == LANDING else (0, 1) if which == TAKEOFF else (0, 0)
    whole = (which, likely(0.3), likely(0.9), wants[0] if likely(0.9) else likely(0.5), wants[1] if likely(0.8) else likely(0.5), likely(0.9), likely(0.1), a((3, 3, 3, 7, 7, 0, 1, 2, 6)), a((0, 0, 1, 1, 1, 2)), likely(0.3),
             a((2, 2, 2, 0, 1)), likely(0.85), likely(0.6), likely(0.2), likely(0.2), a((1, 2, 3)), likely(0.5) if what != "may" else 0, likely(0.1))
    return what, sum(has[name] << i for i, name in enumerate(HAS)), [*map(bits, numbers), *whole]


def main():
    rng = random.Random("gamma_lands")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    ways = Branches(uc, *((first, first + size) for first, size in CODE.items()))
    count = lands = 0
    for _ in range(int(os.environ.get("ROUNDS", 120))):
        corners, size, rock, walls = level(rng)
        motion = [rng.uniform(-30, 30), rng.choice((0, -100, rng.uniform(-200, 50))), rng.choice((0, 200, rng.uniform(-100, 500)))]
        theirs = Original(walls)
        now["motion"] = [int(each, 16) for each in send("new", walls.hex(), *map(bits, rock), *map(bits, motion))[0].split()]
        theirs.move_rock(rock)
        for what, which, times in (("may", CLIMB, 60), ("may", LANDING, 90), ("may", TAKEOFF, 10), ("begins", LANDING, 8), ("begins", TAKEOFF, 4), ("near", LANDING, 25), ("step", LANDING, 25)):
            for _ in range(times):
                what, has, state = request(rng, what, which, corners, size, rock, motion)
                got, wanted = send(what, has, *state), theirs.do(what, has, state)
                count += 1
                lands += what == "may" and which == LANDING and wanted[0][-1] == "1"
                if wanted != got:
                    raise SystemExit(f"request {count}: {what} {which} without {[name for i, name in enumerate(HAS) if not has >> i & 1]}, {[real(each) for each in state[:13]]} {state[13:]}\n  original " + "\n           ".join(wanted)
                                     + "\n  ours     " + "\n           ".join(got))
    conditions = ways.check(20, NEVER)
    print(f"{count} calls alike, each of {conditions} conditions both ways; {lands} times it may land")


if __name__ == "__main__":
    main()
