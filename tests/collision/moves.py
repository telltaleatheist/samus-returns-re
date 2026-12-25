#!/usr/bin/env python3
"""Boxes moved with a speed, step after step, as ours moves them (move() in src/game/collision/mover.h) and as the original does (0x5432A8). What the
listener is told, in its order, the state that is kept, the place and the speed are compared after each step.

"drawn": among boxes, lines and polygons; many things met at once; boxes that rest on others. "real": the cartridge's boxes that fall and slide in
the walls of five of its levels. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import ctypes
import math
import os
import random
import struct
import subprocess
import sys

import finds
import lines
import shapes
import space
import ways
from space import bits, byte, guest, uc, word, words

MET, ROUND, DONE = (guest.RETURN + each for each in (0x600, 0x700, 0x800))
KEEPS, GOES_ON, LISTENS, STOPS = 1, 2, 4, 8
OF_A_STEP = (0, 0xC, 0x18, 0x28, 0x38, 0x44, 0x50)
told, answers, stops = [], 0, False
f32 = lambda x: ctypes.c_float(x).value


def on_stack(i):
    return word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4 * i)


def vectors(at, *offsets):
    return bits(*(each for offset in offsets for each in words(at + offset, 3)))


def state(at):
    count = word(at + 0x4C)
    return ["state" + bits(byte(at), word(at + 8)) + vectors(at, 0xC, 0x18, 0x24, 0x30, 0x3C) + bits(word(at + 0x48), count, word(at + 0x750) & 0xFFFF),
            *(finds.touch(at + 0x50 + 0x38 * i) for i in range(count)), finds.touch(at + 0x754)]


def stop(speed, toward):
    v, t = (struct.unpack("<3f", uc.mem_read(at, 12)) for at in (speed, toward))
    into = 0.0
    for i in range(3):
        into = f32(into + f32(v[i] * t[i])) if i else f32(v[i] * t[i])
    if into > 0:
        left = [f32(a - f32(b * into)) for a, b in zip(v, t)]
        guest.put(speed, *(0x7FC00000 if x != x else struct.unpack("<I", struct.pack("<f", x))[0] for x in left))


def met():
    touch, at = guest.arg(1), on_stack(2)
    told.append("at " + finds.touch(touch))
    if stops:
        stop(at + 0x18, touch + 0x14)
        stop(at + 0x24, touch + 0x14)
    met.count += 1
    return answers >> (met.count - 1) % 32 & 1 ^ 1


def round_done():
    (touches, count), options, motion, step, at = words(guest.arg(1), 2), guest.arg(2), guest.arg(3), on_stack(0), on_stack(1)
    told.append("round" + bits(byte(options + 5), word(motion)) + vectors(motion, 4, 0x28, 0x4C) + vectors(step, *OF_A_STEP) +
                bits(*(word(step + each) for each in (0x24, 0x34, 0x5C, 0x60))))
    told.extend(finds.touch(touches + 0x38 * i) for i in range(count))
    told.extend(state(at))
    return 0


def done():
    told.append("done")
    told.extend(state(guest.arg(3)))
    return 0


for at, its in ((MET, met), (ROUND, round_done), (DONE, done)):
    guest.CALLED[at] = its
    uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original(ways.Original):
    def __init__(self, walls, cameras):
        super().__init__(walls, cameras)
        self.options, self.motion, self.moved, self.state, self.step, game = (guest.allocate(size) for size in (0x4C, 0x5C, 0x24, 0x78C, 4, 0x400))
        guest.put(finds.THE_GAME, game)
        guest.put(game + 0x318, self.at)
        # What the game's start puts there: the scale 1, no surface yet, no answer, and what 0x1408F0 is asked of.
        guest.put(0x7C47E0, *[0x3F800000] * 3)
        guest.put(0x770008, 1, 0)
        guest.put(0x76FFA0, 1, 0)
        guest.put(0x76F368, self.step)

    def do(self, what, which, a, b, more):
        global answers, stops
        if what != ">":
            return super().do(what, which, a, b, more)
        rounds, leaves, every, in_level, layers, pushing, pushing_last, answers = struct.unpack("<8I", more[:32])
        stops, met.count = bool(a & STOPS), 0
        told.clear()
        margin, *down = struct.unpack("<4I", more[32:48])
        calls = [each for at in (MET, ROUND, DONE) for each in (0, at if a & LISTENS else 0)]
        guest.put(self.options, rounds, leaves | every << 8, margin, 0, *calls, self.colliders[which], b, self.space(1), self.space(0), in_level | layers << 16,
                  pushing | pushing_last << 16, *down)
        uc.mem_write(self.motion, more[48:])
        if not a & GOES_ON:
            uc.mem_write(self.state, bytes(0x78C))
            guest.call(0x1E527C, self.state + 0x754)
        guest.put(guest.STACK_TOP - 64, self.state if a & KEEPS else 0)     # where call() has the stack
        guest.call(0x5432A8, 0, self.options, self.motion, self.moved)
        return [*told, *(state(self.state) if a & KEEPS else ()), "moved" + vectors(self.moved, 0, 0xC, 0x18)]


space.Original = Original
found = collections.Counter()


class Thing:
    """One that moves, from step to step."""

    def __init__(self, both, which, place, speed, **how):
        self.both, self.which, self.place, self.speed = both, which, place, speed
        self.how = dict(rounds=1, leaves=1, every=1, in_level=1, layers=1, pushing=0xFFFF, last=0xFFFF, answers=0, margin=15, down=(0, -1, 0), seconds=1 / 30,
                        angles=(0, 0, 0), more=(0, 0, 0), added=(0, 0, 0), m40=(0, 0, 0), carried=(0, 0, 0), flattest=-0.3, listens=LISTENS | STOPS, spaces=0) | how

    def go(self, **new):
        how = self.how | new
        asked = struct.pack("<8I", *(int(how[each]) for each in ("rounds", "leaves", "every", "in_level", "layers", "pushing", "last", "answers")))
        asked += struct.pack("<4f", how["margin"], *how["down"])
        asked += struct.pack("<23f", how["seconds"], *self.place, *how["angles"], *how["more"], *self.speed, *how["added"], *how["m40"], *how["carried"], how["flattest"])
        said = self.both.do(">", self.which, how["listens"], how["spaces"], asked)
        numbers = struct.unpack("<9f", b"".join(struct.pack("<I", int(each, 16)) for each in said[-1].split()[1:]))
        self.place, self.speed = numbers[:3], numbers[3:6]
        found["steps"] += 1
        found["with contacts"] += any(each.startswith("at ") for each in said)
        found["on ground"] += len(said) > 1 and said[-2].startswith("touched ") and not said[-2].startswith("touched none")
        return said


def summary():
    return ", ".join(f"{count} {what}" for what, count in found.items())


def file_of(kinds, made, layers):
    return b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(kinds)) + b"".join(
        b"thing_%d\0\0\0" % i + layer + b"\0\1" + kind + b"\0" + data for i, (kind, layer, (data, _)) in enumerate(zip(kinds, layers, made)))


def drawn(rng):
    few = lambda: tuple(rng.choice((0, 0, 1, -1, rng.uniform(-9, 9))) for _ in range(3))
    for turn in range(10):
        kinds = [ways.KINDS[i % 4] for i in range(12)]
        made = [shapes.shape(rng, kind) for kind in kinds]
        both = space.Both(file_of(kinds, made, [rng.choice(lines.LAYERS[:3]) if turn > 5 else lines.LAYERS[0] for _ in kinds]), space.file_of([], []))
        spots = []
        for i, (_, points) in enumerate(made):
            x, y = rng.randrange(-15, 16), rng.randrange(-15, 16)
            both.do("p", i, more=shapes.at_place(x, y, 0))
            both.do("t", i, rng.random() < 0.6)
            both.do("a", i, i % 5 == 4)                                         # some in the other space
            spots += [[(a + x, b + y) for a, b in points]]
        both.do("s", a=0)
        both.do("s", a=1)
        for i in range(60):
            which = rng.choice((0, 0, 0, 1, 2)) + 4 * rng.randrange(3)          # mostly a box
            other = rng.choice([each for each in range(len(kinds)) if each != which])
            start, way = ways.way_of(rng, ways.HOW[i % len(ways.HOW)], made[which][1], spots[other])
            odd = rng.random() < 0.05
            seconds = rng.choice((1 / 30, 1 / 30, 1 / 60, 1, 0.1)) if not odd else rng.choice((0, -1, 1e-8, *lines.ODD))
            speed = [min(max(each / (seconds or 1), -3e38), 3e38) if each == each else each for each in way]
            thing = Thing(both, which, (*start, 0), (*speed, rng.choice((0, 0, 1))), seconds=seconds, rounds=rng.choice((1, 1, 2, 2, 3, 0)), leaves=rng.random() < 0.6,
                          every=rng.random() < 0.6, layers=rng.choice((1, 0x43)), pushing=rng.choice((0xFFFF, 1, 0)), last=rng.choice((0xFFFF, 1, 0)),
                          margin=rng.choice((15, 15, 4, 1, 0)), down=rng.choice(((0, -1, 0), (0, -1, 0), (0, 1, 0), (-0.6, -0.8, 0), (0, 0, 0))),
                          flattest=rng.choice((-0.3, -0.3, -0.8, 1, -1)), spaces=rng.choice((0, 0, 1, 2)), in_level=rng.random() < 0.9, more=rng.choice(((0, 0, 0), few())),
                          added=rng.choice(((0, 0, 0), (0, -900, 0), few())), m40=few(), carried=rng.choice(((0, 0, 0), few())), angles=rng.choice(((0, 0, 0), few())),
                          listens=rng.choice((LISTENS | STOPS, LISTENS | STOPS, LISTENS, 0)) | KEEPS)
            for step in range(8):
                goes_on = step and rng.random() < 0.3 and word(both.original.state + 0x4C) <= 4
                thing.go(answers=rng.choice((0, rng.getrandbits(32))), listens=thing.how["listens"] | (GOES_ON if goes_on else 0))
                if any(each != each or abs(each) > 1e6 for each in (*thing.place, *thing.speed)):
                    break
    crowd(rng)
    rest(rng)
    return summary()


def crowd(rng):
    """Many at the same distance: the list of 16 full and overfull, in the order of the sort."""
    for count in (2, 7, 15, 16, 17, 40):
        kinds = [b"AABOX2D"] * (count + 1)
        both = space.Both(file_of(kinds, [(struct.pack("<5f", 0, 0, 0, 10, 10), None)] * len(kinds), [b"GENERIC"] * len(kinds)), space.file_of([], []))
        for distances in ((30,), (30, 40), (30, 30.000001, 50, 20)):
            for i in range(1, count + 1):
                both.do("p", i, more=shapes.at_place(rng.choice(distances), rng.randrange(-4, 5), 0))
                both.do("r", i) if distances != (30,) else None
                both.do("t", i, rng.random() < 0.5)
                both.do("a", i)
            both.do("s")
            Thing(both, 0, (0, 0, 0), (1800, 0, 0)).go()
            Thing(both, 0, (0, 0, 0), (1800, 0, 0), listens=LISTENS, rounds=2).go()


def rest(rng):
    """Boxes that come down on another, straight or nearly along it, for many steps. As long as the listener takes away the speed into it, they stay on it;
    those that keep it are in it after a step or two, and go through, in the original too."""
    both = space.Both(file_of([b"AABOX2D"] * 2, [(struct.pack("<5f", 0, 0, 0, 90, 170), None), (struct.pack("<5f", 0, 0, 0, 20000, 200), None)], [b"GENERIC"] * 2),
                      space.file_of([], []))
    both.do("a", 1)
    both.do("s")
    for turn in range(16):
        across, down = ((3000, 0), (3000, -0.03), (600, -0.6), (600, -12), (600, -180), (60, -60), (6, -600), (0, -3000))[turn % 8]
        stays = turn < 8
        thing = Thing(both, 0, (rng.uniform(-900, 0), 185 + rng.choice((0, 0.01, 3)), 0), (across, down, 0), rounds=1 + turn % 3 % 2,
                      listens=LISTENS | (STOPS if stays else 0), added=(0, -900 if stays else 0, 0))
        for _ in range(40):
            thing.go()
        if stays and abs(thing.place[1] - 185) > 0.01:
            raise SystemExit(f"a box didn't stay on another: {thing.place}")
        found["went through"] += thing.place[1] < 15


def real(rng):
    import colliders
    files = sorted(colliders.of_the_dump(), key=lambda data: (len(data), data))
    walls = [data for data in files if b"collision\0" in data and shapes.POLYGONS in data][-5:]
    things = [data for data in files if shapes.POLYGONS not in data and b"AABOX2D" in data]
    for data, its in zip(walls, rng.sample(things, len(walls))):
        both = space.Both(data, its)
        level = next(i for i, each in enumerate(both.original.colliders) if space.said(each + 0x28) == "collision")
        both.do("s")
        at = both.original.colliders[level]
        points = [struct.unpack("<2f", uc.mem_read(corner, 8)) for polygon in space.rows(word(at + 0x74) + 0x44, 0x30) for corner in space.rows(polygon, 0xC)]
        dx, dy = (struct.unpack("<f", uc.mem_read(at + 0x40 + each, 4))[0] for each in (0, 0x10))
        ones = [i for i, each in enumerate(both.original.colliders) if word(each + 0x74) and word(word(each + 0x74)) == 0x6E74B8]
        for _ in range(8):
            x, y = rng.choice(points)
            thing = Thing(both, rng.choice(ones), (x + dx + rng.uniform(-200, 200), y + dy + rng.uniform(50, 400), 0), (rng.uniform(-600, 600), 0, 0), rounds=2, layers=0xB,
                          pushing=0xB, last=0xB, added=(0, -1800, 0))
            for _ in range(60):
                thing.go()
    return summary()


if __name__ == "__main__":
    space.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    print({"drawn": drawn, "real": real}[sys.argv[1]](random.Random(sys.argv[1])))
