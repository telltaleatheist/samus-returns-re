#!/usr/bin/env python3
"""How a Gamma Metroid gets on along the ground, ours (src/game/behavior/gamma_behaviors.h, src/game/world/gamma_climb.cpp) against the original's: that it goes after Samus over walls (0x28F168 with 0x281FE8 and
0x282B7C, 0x282D34, 0x282C7C), that it flees, thaws and goes back (0x27DCDC, 0x27DA00, 0x27DCAC with its states 0x27D3D0, 0x27D4F8, 0x27DA44, 0x27DBBC, 0x27DAC4), and, in both, whether it can climb what is before it
(0x31111C, 0x313124) and what wall or drop that is (0x5ADA64 with 0x5A16A0 and 0x5A2B78). Each goes through several steps with what came of the one before. The level is made up: steps of the heights that it
climbs, others nearly or not at all so high, slopes, a rock that is part of the level or a block; its spaces are the original's own. Numbers that a compare turns at and those next to them are drawn on purpose, and each
instruction with a condition has to go either way often enough (branches.py).

Stood in for: as in `gamma_lands`, and the order to its navigation (0x1E2360: only what an order leaves in it), and whether it is turning (0x354068). It has chosen no valve (0x311130: `gamma_valves`) and no attack.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gamma_lands as lands  # noqa: E402
from gamma_lands import bits, byte, gamma_attacks, guest, now, out, real, room, space, uc, word  # noqa: E402
from branches import Branches  # noqa: E402

WALLS, OWN, ROCK, HERS = range(4)
BLOCK = 0x798340
HAS = "navigation target animation movement collider her_movement her_collider".split()
FLAGS = "climbing turns turning frozen reached sees her_in_air floor_blocks rock_blocks ai".split()
NODES = {"chase": (0x282D9C, 0x6E2718, 0x5C, {"begin": 0x282D34, "run": 0x28F168, "ends": 0x282C7C}), "flee": (0x27DD1C, 0, 0x108, {"begin": 0x27DCDC, "run": 0x27DA00, "ends": 0x27DCAC})}
CODE = {0x28F168: 828, 0x27D3D0: 220, 0x27DCDC: 64, 0x27DCAC: 48, 0x27D4F8: 1284, 0x27DAC4: 244, 0x27DBBC: 232, 0x27DA44: 124, 0x27DA00: 52, 0x31111C: 20, 0x313124: 836, 0x5ADA64: 3320, 0x282D34: 100, 0x282C7C: 172}
# What no state that is drawn can turn, with why.
ALWAYS = (   # it has itself, its AI and its settings, she is where she is asked for, and the level has walls with shapes
    0x28F194, 0x28F198, 0x28F1BC, 0x28F1C0, 0x28F1C4, 0x28F1D8, 0x27D44C, 0x27D450, 0x27D454, 0x27D46C, 0x27D470, 0x27D474, 0x27D518, 0x27D51C, 0x27D528, 0x27D540,
    0x27D544, 0x27D558, 0x27D564, 0x27DADC, 0x27DAE0, 0x27DAF0, 0x27DB08, 0x27DB0C, 0x27DB20, 0x27DB2C, 0x27DBD4, 0x27DBE0, 0x27DBF8, 0x27DC6C, 0x27DA54, 0x27DA58,
    0x27DA5C, 0x27DA74, 0x27DA78, 0x27DA7C, 0x313154, 0x5ADA88, 0x5ADA94, 0x5ADAD8, 0x5ADAE8, 0x5ADAFC, 0x5ADB00, 0x5ADB1C, 0x5ADB28, 0x5ADB58, 0x5ADB5C, 0x5ADB60,
    0x5ADCD0, 0x5ADCD4, 0x5ADCD8, 0x5ADCE4, 0x5ADDAC, 0x5ADDB0, 0x5ADDB4, 0x5ADDC0, 0x5ADE28, 0x5ADE2C, 0x5ADE30, 0x5ADE34, 0x5ADE38, 0x5ADE68, 0x5AE56C, 0x5AE570,
    0x5AE574, 0x5AE578, 0x5AE57C, 0x282D74, 0x282D78, 0x282C94, 0x282C98)
ITS_TREE = (   # the state after this one is begun at once, and nothing ends it in between
    0x28F184, 0x27DD0C, 0x27DD10, 0x27DD14, 0x27DCCC, 0x27DCD0, 0x27DCD4, 0x27D8B8, 0x27D8BC, 0x27D8C0, 0x27DC90, 0x27DC94, 0x27DC98, 0x27DA18)
NEVER = {**dict.fromkeys(ALWAYS, "always there"), **dict.fromkeys(ITS_TREE, "its tree's"), 0x27D708: "into a valve: gamma_valves", 0x313218: "what climb_into_valve answers", (0x5ADE74, 0x5AE2A8): "how high a wall is: gamma_climb",
         **dict.fromkeys((0x5AE3CC, 0x5AE4C4, 0x5AE4C8), "a path without a line has ended before")}
f32 = lambda value: real(bits(value))                                            # noqa: E731
near = lambda value, by: real(bits(value) + by)                                  # noqa: E731


def order():
    at, whole, goes = guest.arg(1), guest.arg(2), now["goes"]
    if word(at + 0x28) != 1 or byte(at + 0x24):
        raise SystemExit("it is told to go otherwise")
    for name, flag, offsets in (("look", 0x10, (4, 8, 0xC)), ("much", 0x18, (0x14,)), ("place", 0x38, (0x2C, 0x30, 0x34))):
        if byte(at + flag):
            goes[name] = [word(at + each) for each in offsets]
        elif whole:
            goes[name] = None
    return 0


for each in (0x30FCD0, 0x6A9920, 0x5E19D4, 0x19E888, 0x1BBCD4, 0x5B3938):
    lands.OF_THIS.pop(each)
lands.OF_THIS.update({0x1E2360: order, 0x354068: lambda: now["turning"]})


class Original(lands.Original):
    def __init__(self, walls):
        super().__init__(walls)
        self.rocks, self.block, self.points = self.shapes.colliders[ROCK], room(0x40), room(12 * 64)
        now["is"][self.block] = (BLOCK,)
        uc.mem_write(self.gamma + 0x1C0, bytes(8))   # it has chosen no attack
        guest.put(self.entity + 0x190, 0)
        guest.put(self.game + 0x318, self.shapes.at)
        self.node, self.kind, self.of_level = 0, "", word(self.rocks + 8)

    def put(self, has, flags, numbers, whole, path):
        a, entity, moves, its = self.gamma, self.entity, self.its_moves, self.settings
        there, flag = ({name: bits_of >> i & 1 for i, name in enumerate(names)} for names, bits_of in ((HAS, has), (FLAGS, flags)))
        x, y, angle, floor, her_x, her_y, her_speed, up_from, down_from, most, for_fleeing, left, least_far, most_far = numbers
        least_climbs, most_climbs, drawn, closed = whole
        guest.put(entity + 0x19C, self.looks if there["navigation"] else 0)
        guest.put(entity + 0x15C, self.animations[0] if there["animation"] else 0)
        guest.put(self.animations[0] + 0x30, self.tree)
        for offset in (0x148, 0x158):
            guest.put(entity + offset, moves if there["movement"] else 0)
        guest.put(moves + 0x1BC, self.own if there["collider"] else 0)
        guest.put(moves + 0x48, bits(1), 0, 0)
        guest.put(entity + 0x160, self.hers_model)
        guest.put(self.hers_model + 0x38, floor)
        guest.put(entity + 0x16C, a if flag["ai"] else 0)
        now.update(target=self.target if there["target"] else 0, turning=flag["turning"], random=[drawn])
        for offset in (0x148, 0x14C):
            guest.put(self.target + offset, self.hers_moves if there["her_movement"] else 0)
        guest.put(self.hers_moves + 0x1BC, self.shapes.colliders[HERS] if there["her_collider"] else 0)
        guest.put(self.hers_moves + 0x1C0, 0)
        uc.mem_write(self.hers_moves + 0x81, bytes([flag["her_in_air"]]))
        guest.put(self.hers_moves + 0x90, her_speed)
        now["tags"][0].clear()
        now["tags"][0].update(each for each, name in (("Climbing", "climbing"), ("Turn", "turns")) if flag[name])
        for whom, at in ((entity, (x, y)), (self.target, (her_x, her_y))):
            guest.put(whom + 0x70, at[0])
            guest.put(whom + 0x80, at[1])
            guest.put(whom + 0x90, 0)
        guest.put(entity + 0xA4, 0, angle, 0)
        guest.put(entity + 0xBC, 3)
        for offset, value in ((0xCCC, flag["frozen"]), (0x2E, flag["reached"]), (0xD15, flag["sees"]), (0xCEC, 0), (0xCD4, 1), (0x68, closed)):
            uc.mem_write(a + offset, bytes([value]))
        guest.put(a + 0xCD0, left)
        guest.put(a + 0xD30, 0)
        guest.put(a + 0xD34, 0)
        guest.put(its + 0x26C, up_from, down_from)
        guest.put(its + 0x1F0, most, least_climbs, most_climbs)
        guest.put(its + 0x200, for_fleeing)
        guest.put(its + 0x9C, least_far, most_far)
        for collider, blocks in ((self.shapes.colliders[WALLS], flag["floor_blocks"]), (self.rocks, flag["rock_blocks"])):
            guest.put(collider + 8, self.block if blocks else self.of_level)
        for i in range(len(path) // 2):
            guest.put(self.points + 12 * i, *path[2 * i:2 * i + 2], 1)
        guest.put(a + 0x4C, self.points, len(path) // 2)

    def do(self, what, kind, *given):
        if what == "new":
            make, table, size, _ = NODES[kind]
            self.node, self.kind = room(size), kind
            guest.call(make, self.node)
            if table:
                guest.put(self.node, table)
                guest.put(self.node + 0x40, 2)       # which the original leaves to its begin, and the others to what its tree says
                guest.put(self.node + 0x4C, *map(bits, (-1, -1)))
                guest.put(self.node + 0x58, bits(100))
            guest.put(self.node + 0xC, self.entity)
        elif what == "is":
            for offset, value in zip((0x24, 0x28, 0x2C, 0x34, 0x38), given):
                guest.put(self.node + offset, value)
        else:
            self.put(*given)
            now["goes"] = {"look": None, "much": None, "place": None}
            uc.reg_write(lands.S0, bits(1 / 30))
            guest.call(NODES[self.kind][3][what], self.node, 2)
            if what == "run":
                out.append(f"is {uc.reg_read(guest.R[0])}")
            self.tell()
        self.tell_node(kind)
        done = out[:]
        out.clear()
        return done

    def tell(self):
        a = self.gamma
        out.append("goes " + " ".join(name + " " + ("-" if its is None else " ".join(f"{each:x}" for each in its)) for name, its in now["goes"].items()))
        out.append(f"its {word(a + 0xD30)} {byte(a + 0xCEC)} {byte(a + 0xCD4)} {word(a + 0xCD0):x} drawn {1 - len(now['random'])}")

    def tell_node(self, kind):
        n = self.node
        if kind == "chase":
            out.append("node " + " ".join(f"{word(n + each):x}" for each in (*range(0x18, 0x34, 4), *range(0x3C, 0x4C, 4))))
        else:
            does = word(n + 0x70) if word(n + 0x70) != 5 else word(word(n + 0x44) + 8) if word(n + 0x44) else 1
            out.append("node " + " ".join(f"{word(n + each):x}" for each in range(0x18, 0x30, 4)) + f" {byte(n + 0x30)} {word(n + 0x34)} {word(n + 0x38)} {does}")


def level(rng):
    """The corners of a closed floor with steps, a round rock, and the file with them, her circle and the Gamma's own."""
    a = rng.choice
    x, y = -3000.0, 0.0
    corners = [(x, y)]
    while x < 3000:
        kind = rng.random()
        x += a((600, 900, 1000, 1400, 2000))
        corners.append((x, y))
        if kind < 0.1:
            x, y = x + 300, y + a((20, -20, 60))
        elif kind < 0.9:
            high = a((200, 200, 300, 300, 400, 400, 500, 600, 180, 220, 319, 321, 420.5, 250, 100, 700, 50)) * a((1, 1, -1))
            if rng.random() < 0.2:
                corners.append((x + a((0, 3, -3)), y + high / 2))
            y += high
        corners.append((x, y))
    corners = [each for i, each in enumerate(corners) if not i or each != corners[i - 1]]
    corners += [(x, -5000.0), (-3000.0, -5000.0)]
    at = lambda *all_of_them: struct.pack(f"<{len(all_of_them)}f", *all_of_them)                   # noqa: E731
    first = rng.randrange(len(corners))
    polygons = struct.pack("<I", 1) + struct.pack("<I", len(corners)) + at(0) + b"\1" + b"".join(at(*each) + struct.pack("<I", 1) for each in corners[first:] + corners[:first]) + at(0, 0, 0, 0) + at(0, 0, 0, 0) + b"\0"
    one = lambda name, layers, kind, data: name + b"\0\0\0" + layers + b"\0\1" + kind + b"\0" + data    # noqa: E731
    size, hers, i = a((60, 75)), a((40, 60)), rng.randrange(len(corners) - 3)
    rock = (corners[i][0] + rng.uniform(-500, 500), corners[i][1] + a((0, 50, 150, 220)), 80.0)
    if rng.random() < 0.4:                           # or beside an edge, where it is looked down from it
        rock = (corners[i][0] + a((-1, 1)) * (size + a((10, 20, 40)) - a((0, size))), min(corners[i][1], corners[i + 1][1]), 80.0)
    return corners, size, rock, b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", 4) + one(b"collision", b"GENERIC", b"POLYCOLLECTION2D", at(0, 0, 0) + polygons) + \
        one(b"its", b"CHARACTER_ENEMY", b"CIRCLE", at(0, 0, 0, size)) + one(b"rock", b"GENERIC", b"CIRCLE", at(0, 0, 0) + at(rock[2])) + one(b"her", b"HITTABLE_PLAYER", b"CIRCLE", at(0, 0, 0, hers))


def scene(rng, kind, corners, size):
    """Where all are and what is so, for a few steps of one node."""
    a, u = rng.choice, rng.uniform
    likely = lambda chance: int(rng.random() < chance)                           # noqa: E731
    # Its path: a flat part of the floor between two steps, or more.
    flat = [i for i in range(len(corners) - 3) if abs(corners[i][1] - corners[i + 1][1]) < 100 and corners[i + 1][0] - corners[i][0] > 200]
    i = rng.choice(flat)
    (left, low), (right, high) = corners[i], corners[i + 1]
    path = [left + size, low, right - size, high]
    if rng.random() < 0.15:
        path = [left + size, low, (left + right) / 2, (low + high) / 2, right - size, high]
    if rng.random() < 0.1:
        path = [left + u(50, 300), low, right - u(50, 300), high]
    if rng.random() < 0.04:
        path = a(([], path[:2]))
    closed = likely(0.05)
    up_from, down_from = a((500, 300, 200, 150)), a((125, 125, 200))
    side = a((1, -1))
    wall = right if side > 0 else left
    from_ = a((up_from, up_from, up_from, down_from))
    x = wall - side * (from_ + a((0, 0, 0, 0, 0, 3, 5, -5, 5.001, -5.001, 20, -20, 100, 400, -100)))
    middle = rng.random() < 0.3
    if middle:
        x = (left + right) / 2 + a((0, 5, 12, 12.5, 12.51, 13, -12.5, -13, 100))
    floor = a((0.0, 60.0))
    y = low + (high - low) * (x - left) / (right - left) + floor + a((0.5, 0.5, 1, 30))
    fields = dict(least=a((1, 1, 2)), most=a((1, 2, 3, 4)), up_from=up_from, down_from=down_from, far=a((2500, 300, 100, 0)), fleeing=a((5, 0.5)))

    def step(first=False):
        nonlocal x
        if not first and rng.random() < 0.5:
            x = f32(x + side * a((1, 5, 30, 200)))
        way = a((side, side, side, side, -side))
        angle = a((*[math.pi / 2] * 9, 1.5, near(1.5, 1), near(1.5, -1), 1.4, 1.3, 1.9)) * way
        flee_her = a((-side, -side, -side, side)) * (a((-1, -1, -1, -1, 1)) if kind == "chase" else 1)
        her_x = x + flee_her * a((50, 200, 400, 600, 900))
        numbers = (x, y, angle, floor, her_x, y + a((0, 50, 100, 300)), u(-500, 500), up_from, down_from, fields["far"], fields["fleeing"], a((0, 0, -1, 1)), a((-1, 100, 300)), a((-1, 400, 800)))
        numbers = list(numbers)
        if rng.random() < 0.05:
            numbers[a((7, 8, 9, 10, 11))] = math.nan
        has = sum((likely(0.93 if name == "navigation" else 0.96) or kind == "chase" and name == "animation") << i for i, name in enumerate(HAS))      # the chase reads its actions through null
        chances = dict(climbing=0.05, turns=0.05, turning=0.05, frozen=0.6, reached=0.7, sees=0.7, her_in_air=0.3, floor_blocks=0.03, rock_blocks=0.5, ai=0.98 if kind == "chase" else 1)
        return has, sum(likely(chances[name]) << i for i, name in enumerate(FLAGS)), [bits(each) for each in numbers], [fields["least"], fields["most"], rng.randrange(1 << 31), closed], [bits(each) for each in path]
    return step


def flat_line(line):
    return [each for some in line for each in ((len(some), *some) if isinstance(some, list) else (some,))]


def main():
    rng = random.Random("gamma_goes")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    ways = Branches(uc, *((first, first + size) for first, size in CODE.items()))
    count = 0

    def same(theirs, *line):
        nonlocal count
        print(*(each if isinstance(each, str) else f"{each:x}" for each in flat_line(line)), file=ours.stdin, flush=True)
        got = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            got.append(its.rstrip("\n"))
        wanted = theirs.do(*line)
        count += 1
        if wanted != got:
            told = "" if len(line) < 5 else f"without {[name for i, name in enumerate(HAS) if not line[2] >> i & 1]}, {[name for i, name in enumerate(FLAGS) if line[3] >> i & 1]} {[real(each) for each in line[4]]} {line[5]} path {[real(each) for each in line[6]]}"
            raise SystemExit(f"request {count}: {line[:2]} {told}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
        return wanted

    for _ in range(int(os.environ.get("ROUNDS", 150))):
        corners, size, rock, walls = level(rng)
        print("level", walls.hex(), *(f"{bits(each):x}" for each in rock), file=ours.stdin, flush=True)
        ours.stdout.readline()
        theirs = Original(walls)
        theirs.move_rock(rock)
        for _ in range(12):
            for kind in ("chase", "flee", "flee"):
                step = scene(rng, kind, corners, size)
                same(theirs, "new", kind)
                same(theirs, "begin", kind, *step(True))
                for _ in range(4):
                    if kind == "flee" and rng.random() < 0.4:
                        a = rng.choice
                        small = lambda: a((0, 0, 0, 0, 0, 0, 0.001, near(0.001, 1), -0.001, -0.002))         # noqa: E731
                        side = a((1, -1))
                        same(theirs, "is", kind, *map(bits, (side + small(), small(), small())), a((0, 0, 1, 3)), a((1, 2, 3)))
                    if "is 5" in same(theirs, "run", kind, *step()):
                        break                        # it is done, and its tree goes on to another
                same(theirs, "ends", kind, *step())
    conditions = ways.check(20, NEVER)
    print(f"{count} calls alike, each of {conditions} conditions both ways")


if __name__ == "__main__":
    main()
