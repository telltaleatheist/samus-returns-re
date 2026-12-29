#!/usr/bin/env python3
"""Boxes, circles and capsules, and lines and polygons against them, moved along a way in a space, as ours tests them (Space::test_way in
src/game/collision/space.h) and as the original does (0x5DE638). What the listener is told, in its order, and the answer are compared.

"drawn": boxes among boxes, lines and polygons, each of the cases in HOW. "round": the same with circles and capsules among everything. "turned": circles and lines among
turned boxes, and those among them. "real": the cartridge's boxes moved in the walls of five of its levels. "samus": the cartridge's capsules there, Samus's two and one more. Run by the test ledger
(docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import struct
import subprocess
import sys

import lines
import shapes
import space
from space import guest, uc, word


class Original(shapes.Original):
    def __init__(self, walls, cameras):
        super().__init__(walls, cameras)
        guest.put(0x76F2C4, 0)                  # what does the tests, made once: its memory was taken back

    def do(self, what, which, a, b, more):
        if what != "j":
            return super().do(what, which, a, b, more)
        lines.told.clear()
        lines.answers, = struct.unpack("<I", more[72:])
        at = guest.allocate(72)
        uc.mem_write(at, more[:72])
        guest.put(guest.STACK_TOP - 64, at + 64, lines.LISTENER if b else 0)     # where call() has the stack
        guest.call(0x5DE638, self.space(0), a, self.shape(which), at)
        return [*lines.told, "yes" if uc.reg_read(guest.R[0]) else "no"]


space.Original = Original
KINDS = b"AABOX2D", shapes.POLYGONS, b"SEGMENT2D", shapes.POLYGONS
ROUND = b"CAPSULE2D", shapes.POLYGONS, b"CIRCLE", b"AABOX2D", b"CIRCLE", b"SEGMENT2D"
TURNED = b"OBOX2D", b"CIRCLE", b"SEGMENT2D", b"CIRCLE", b"OBOX2D", b"AABOX2D"
HOW = "from afar", "touching at the start", "corner to corner", "along an edge", "inside at the start", "no length", "not a number"
asked, found = collections.Counter(), collections.Counter()


def ask(both, how, which, layers, listens, place, way, answers):
    told = both.do("j", which, layers, listens, shapes.at_place(*place) + struct.pack("<2f", *way) + answers)
    asked[how] += 1
    found[how] += told[-1] == "yes"


def told():
    return "; ".join(f"{how}: {asked[how]} ways, {found[how]} touch" for how in HOW if asked[how])


def way_of(rng, how, its, other):
    """Where a shape with those points starts and which way it goes, so as to meet one with the others."""
    (a, b), (x, y) = rng.choice(its), rng.choice(other)
    way = [rng.choice((0, 0, 1, -1, 4, -4, 10, rng.uniform(-20, 20))) for _ in "xy"]
    share = rng.choice((0.5, 0.5, 0.25, 1, rng.random()))
    if how == "touching at the start":
        share = 0
    elif how == "corner to corner":
        way = [rng.choice((-8, -4, 4, 8)) for _ in "xy"]
        share = rng.choice((0.25, 0.5, 1))
    elif how == "along an edge":
        i = rng.randrange(len(other))
        (x, y), (x1, y1), by = other[i], other[i - 1], rng.choice((1, 2, -1, -2))
        way = [(x1 - x) * by, (y1 - y) * by]
        share = rng.choice((0, 0.5, 1))
    elif how == "inside at the start":
        (a, b), (x, y) = (tuple(sum(each) / len(points) for each in zip(*points)) for points in (its, other))
        share = 0
    elif how == "no length":
        way = [0, 0]
    start = [v - w - each * share for v, w, each in zip((x, y), (a, b), way)]
    if how == "from afar":
        start[rng.randrange(2)] += rng.choice((0, 0, 1e-6, -1e-6, rng.uniform(-3, 3)))
    elif how == "not a number":
        where = rng.choice((start, way))
        where[rng.randrange(2)] = rng.choice(lines.ODD)
    fits = lambda v: v if v != v or abs(v) == float("inf") else max(-3e38, min(v, 3e38))     # some shapes are of an odd size
    return [*map(fits, start)], [*map(fits, way)]


def drawn(rng, those=KINDS, movers=(0, 0, 0, 0, 1, 2)):
    for turn in range(12):
        kinds = [those[i % len(those)] for i in range(12)]
        made = [shapes.shape(rng, kind) for kind in kinds]
        layers = [lines.LAYERS[0] if turn < 9 else rng.choice(lines.LAYERS) for _ in kinds]
        file = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(kinds)) + b"".join(
            b"thing_%d\0\0\0" % i + layer + b"\0\1" + kind + b"\0" + data for i, (kind, layer, (data, _)) in enumerate(zip(kinds, layers, made)))
        both = space.Both(file, space.file_of([], []))
        spots = []
        for i, (_, points) in enumerate(made):
            x, y = rng.randrange(-15, 16), rng.randrange(-15, 16)
            both.do("p", i, more=shapes.at_place(x, y, rng.choice((0, 25))))
            both.do("t", i, rng.random() < 0.6)
            both.do("a", i, 0)
            spots += [[(a + x, b + y) for a, b in points]]
        both.do("s")
        for i in range(350):
            how = HOW[i % len(HOW)]
            which = rng.choice(movers) + len(those) * rng.randrange(12 // len(those))       # mostly the first kind
            other = rng.choice([each for each in range(len(kinds)) if each != which])
            start, way = way_of(rng, how, made[which][1], spots[other])
            ask(both, how, which, 1 if turn < 9 else rng.choice(lines.ASKED), rng.random() < 0.9, (*start, rng.choice((0, -7))), way, shapes.answers(rng))
    return told()


def of_the_cartridge():
    """The walls of five levels, and the files with things in them."""
    import colliders
    files = sorted(colliders.of_the_dump(), key=lambda data: (len(data), data))
    return [data for data in files if b"collision\0" in data and shapes.POLYGONS in data][-5:], [data for data in files if shapes.POLYGONS not in data]


def points_of(kind, at):
    """The points of a shape of the cartridge's that matter."""
    a, b, c, d = struct.unpack("<4f", uc.mem_read(at + 0x44, 16))
    if kind == CAPSULE:                                                        # its middle, half its straight length, its radius
        return [(a + x * d, b + y * c) for x in (-1, 1) for y in (-1, 0, 1)] + [(a, b + c + d), (a, b - c - d), (a + 0.6 * d, b - c - 0.8 * d)]
    return [(a, b), (a, d), (c, b), (c, d)]


BOX, CAPSULE = 0x6E74B8, 0x6E7508                                              # their tables


def ones_of(both, kind):
    return [i for i, each in enumerate(both.original.colliders) if word(each + 0x74) and word(word(each + 0x74)) == kind]


def real(rng, kind=BOX, name=b"AABOX2D"):
    walls, things = of_the_cartridge()
    things = [data for data in things if name in data]
    for data, its in zip(walls, rng.sample(things, len(walls)) if len(things) >= len(walls) else things * 3):
        both = space.Both(data, its)
        level = next(i for i, each in enumerate(both.original.colliders) if space.said(each + 0x28) == "collision")
        both.do("s")
        at = both.original.colliders[level]
        polygons = [[struct.unpack("<2f", uc.mem_read(corner, 8)) for corner in space.rows(polygon, 0xC)] for polygon in space.rows(word(at + 0x74) + 0x44, 0x30)]
        dx, dy = (struct.unpack("<f", uc.mem_read(at + 0x40 + each, 4))[0] for each in (0, 0x10))
        ones = ones_of(both, kind)
        for i in range(210):
            which, polygon = rng.choice(ones), rng.choice(polygons)
            points = points_of(kind, word(both.original.colliders[which] + 0x74))
            how = HOW[i % 5]                                                    # the drawn ones have the rest
            start, way = way_of(rng, how, points, [(x + dx, y + dy) for x, y in polygon])
            if how in HOW[:2]:
                way = [each * 20 for each in way]
            ask(both, how, which, 0xB, True, (*start, 0), way, struct.pack("<I", 0x55555555))
    return told()


if __name__ == "__main__":
    space.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    modes = {"drawn": drawn, "round": lambda rng: drawn(rng, ROUND, (0, 0, 0, 1, 2, 3, 4, 5)), "turned": lambda rng: drawn(rng, TURNED, (0, 0, 1, 1, 2, 2, 3)), "real": real,
             "samus": lambda rng: real(rng, CAPSULE, b"CAPSULE2D")}
    print(modes[sys.argv[1]](random.Random(sys.argv[1])))
