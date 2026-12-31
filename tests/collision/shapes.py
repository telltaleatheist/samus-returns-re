#!/usr/bin/env python3
"""Shapes against a space, as ours tests them (Space::test_shape in src/game/collision/space.h) and as the original does (0x1BD84C). What the listener
is told, in its order, and the answer are compared.

"plain": circles, boxes and lines, put so that their corners, sides and middles meet exactly or nearly, one inside the other, some of no size or not a
number. "polygons": the same with polygons, open and closed, with a tree of edges and without, and half of the shapes tested two at a time by
test_shapes (0x1FBB34). "capsules": capsules, circles, boxes and lines, then capsules and polygons. "turned": turned boxes with circles, boxes, lines, capsules and each other, some of them turned by their places, half of them two at a time.
"samus": the cartridge's capsules in the walls of five of its levels.
"real": the cartridge's circles and boxes in the walls of five of its levels. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
import random
import struct
import subprocess
import sys

import lines
import space
from space import bits, guest, uc, word, words

MET, AT_MET = guest.RETURN + 0x400, guest.RETURN + 0x500


def meet():
    lines.told.append("met" + bits(*words(guest.arg(2), 12)))
    guest.put(guest.arg(0), lines.answers >> 2 * ((len(lines.told) - 1) % 16) & 3)
    return guest.arg(0)


def look_for_surface(*_):
    """Ours takes 1 for an edge that this shape doesn't have; the original reads outside its lists. docs/fixes.md."""
    polygons, edge = guest.arg(0), guest.arg(1)
    if edge >> 16 >= word(polygons + 4) or edge & 0xFFFF >= word(word(polygons) + 0x30 * (edge >> 16) + 4):
        uc.reg_write(guest.R[0], 1)
        uc.reg_write(guest.arm.UC_ARM_REG_PC, uc.reg_read(guest.arm.UC_ARM_REG_LR))


guest.CALLED[AT_MET] = meet
uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=AT_MET, end=AT_MET)
uc.hook_add(guest.UC_HOOK_CODE, look_for_surface, begin=0x5CE14C, end=0x5CE14C)


class Original(lines.Original):
    def __init__(self, walls, cameras):
        super().__init__(walls, cameras)
        for at in (0x1BDC88, 0x1ECE78):       # what does the tests, made once: its memory was taken back
            guest.put(word(at), 0)
        guest.put(MET, MET + 4, AT_MET)

    def do(self, what, which, a, b, more):
        if what == "h":
            if (at := self.shape(which)) and word(at) == 0x6E7610:
                uc.mem_write(at + 0x8C, bytes([a]))
            return None
        if what == "y":
            return self.pair(self.shape(which), self.shape(a), b, more)
        if what != "z":
            return super().do(what, which, a, b, more)
        lines.told.clear()
        lines.answers, = struct.unpack("<I", more[64:])
        at = guest.allocate(64)
        uc.mem_write(at, more[:64])
        guest.put(guest.STACK_TOP - 64, lines.LISTENER if b & 4 else 0, b & 3)     # where call() has the stack
        guest.call(0x1BD84C, self.space(0), a, self.shape(which), at)
        return [*lines.told, "yes" if uc.reg_read(guest.R[0]) else "no"]

    @staticmethod
    def pair(first, second, how, more):
        lines.told.clear()
        lines.answers, = struct.unpack("<I", more[128:])
        places = guest.allocate(132)
        uc.mem_write(places, more[:128])
        guest.put(places + 128, 0)
        guest.put(guest.STACK_TOP - 64, second, places + 64, MET if how & 4 else 0, how & 3)     # where call() has the stack
        guest.call(0x1FBB34, places + 128, 0, first, places)
        return [*lines.told, str(word(places + 128))]


space.Original = Original
PLAIN, POLYGONS = (b"SEGMENT2D", b"CIRCLE", b"AABOX2D"), b"POLYCOLLECTION2D"
CAPSULES = b"CAPSULE2D", b"CIRCLE", b"AABOX2D", b"SEGMENT2D"
MIDDLES = {b"SEGMENT2D": 2, b"CIRCLE": 0, b"AABOX2D": 4, b"CAPSULE2D": -1}     # which point is the middle


def shape(rng, kind):
    """What a file says of it, and the points of it that matter."""
    size = lambda: rng.choice(lines.ODD) if rng.random() < 0.02 else rng.choice((0, 1, 2, 2, 5, 5, 10, 1e-4))
    if kind == b"SEGMENT2D":
        a = rng.randrange(-5, 6), rng.randrange(-5, 6)
        b = rng.choice(((a[0], rng.randrange(-5, 6)), (rng.randrange(-5, 6), a[1]), (rng.randrange(-5, 6), rng.randrange(-5, 6)), a, (a[0] + 5e-4, a[1])))
        return struct.pack("<4f", *a, *b), [a, b, ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)]
    if kind == b"CIRCLE":
        r = size()
        data, points = struct.pack("<f", r), [(0, 0), (0, 0), (r, 0), (-r, 0), (0, r), (0, -r), (r * 0.6, r * 0.8)]
    elif kind == b"CAPSULE2D":                  # upright; its length is without its round ends
        r, half = size(), rng.choice((0, 1, 3, 3, 8))
        data, points = struct.pack("<2f", r, 2 * half), [(x * r, y * half) for x in (-1, 0, 1) for y in (-1, 1)] + [
            (0, half + r), (0, -half - r), (r * 0.6, half + r * 0.8), (-r * 0.6, -half - r * 0.8), (0, 0)]
    elif kind == POLYGONS:
        data, points = lines.polygons(rng, (1, 2, 3, 4, 4, 8), True)
        points = points + [tuple((v + w) / 2 for v, w in zip(rng.choice(points), rng.choice(points))) for _ in points]
    elif kind == b"OBOX2D":                     # its angle is in degrees
        w, h, angle = size(), size(), rng.choice((0, 30, 45, 90, -60, 180, rng.uniform(-180, 180)))
        across, up = [(math.cos(math.radians(angle + more)), math.sin(math.radians(angle + more))) for more in (0, 90)]
        data, points = struct.pack("<3f", angle, w, h), [tuple(x * w / 2 * a + y * h / 2 * b for a, b in zip(across, up)) for x in (-1, 0, 1) for y in (-1, 0, 1)]
    else:
        w, h = size(), size()
        data, points = struct.pack("<2f", w, h), [(x * w / 2, y * h / 2) for x in (-1, 0, 1) for y in (-1, 0, 1)]
    x, y = rng.choice((0, 0, 1)), rng.choice((0, 0, -2))
    return struct.pack("<3f", x, y, rng.choice((0, 3))) + data, [(a + x, b + y) for a, b in points]


def at_place(x, y, z, turn=0):
    c, s = math.cos(turn), math.sin(turn)
    return struct.pack("<16f", c, 0 - s, 0, x, s, c, 0, y, 0, 0, 1, z, 0, 0, 0, 1)


def answers(rng):
    return struct.pack("<I", rng.choice((0x55555555, 0x55555555, 0, 0xFFFFFFFF, rng.getrandbits(32))))


def drawn(rng, polygons, plain=PLAIN, first=None):
    asked = contacts = 0
    turned = lambda: rng.choice((0, 0, 0, math.pi / 6, rng.uniform(-4, 4))) if first else 0
    for turn in range(12):
        kinds = [POLYGONS if polygons and i % 2 else plain[i % len(plain)] for i in range(12)]
        if first:
            kinds[0] = first
        shapes = [shape(rng, kind) for kind in kinds]
        layers = [lines.LAYERS[0] if turn < 6 else rng.choice(lines.LAYERS) for _ in kinds]
        file = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(kinds)) + b"".join(
            b"thing_%d\0\0\0" % i + layer + b"\0" + bytes([rng.random() < 0.95]) + kind + b"\0" + data for i, (kind, layer, (data, _)) in enumerate(zip(kinds, layers, shapes)))
        both = space.Both(file, space.file_of([], []))
        spots = []
        for i, (_, points) in enumerate(shapes):
            x, y = rng.randrange(-12, 13), rng.randrange(-12, 13)
            both.do("p", i, more=at_place(x, y, rng.choice((0, 25)), turned()))
            both.do("t", i, rng.random() < 0.6)
            both.do("a", i, 0)
            if polygons:
                both.do("h", i, rng.random() < 0.7)
            spots += [[(a + x, b + y) for a, b in points]]
        both.do("s")
        for _ in range(500):
            which, other = rng.randrange(len(kinds)), rng.randrange(len(kinds))
            if first and rng.random() < 0.8:
                which, other = rng.choice(((0, other), (other, 0)))
            (x, y), (a, b) = rng.choice(spots[other]), rng.choice(shapes[which][1])     # one of its points onto one of another's
            if not polygons and not first and rng.random() < 0.15:                                    # or middle onto middle of one of its own kind
                other = which % len(plain) + len(plain) * rng.randrange(12 // len(plain))
                (x, y), (a, b) = (each[MIDDLES[kinds[which]]] for each in (spots[other], shapes[which][1]))
            elif polygons and which % 2 == 0 and rng.random() < 0.3:                    # or its middle down the slope from a corner
                (a, b), far = shapes[which][1][MIDDLES[kinds[which]]], rng.randrange(1, 9)
                x, y = x - far, y - far
            at = [v + rng.choice((0, 0, 0, 0, 0, 0, 0, 1, -1, 1e-6, -1e-6, rng.uniform(-3, 3))) for v in (x - a, y - b)]
            if rng.random() < 0.02:
                at[rng.randrange(2)] = rng.choice(lines.ODD)
            place, how = at_place(*at, rng.choice((0, -7)), turned()), (rng.random() < 0.9) * 4 | rng.choice((0, 0, 0, 1, 2, 3))
            if polygons and rng.random() < 0.2:
                both.do("n", other)
            if (polygons or first) and rng.random() < 0.5:
                (x, y), (a, b) = spots[other][0], shapes[other][1][0]
                both.do("y", which, other, how, place + at_place(x - a, y - b, rng.choice((0, 25)), turned()) + answers(rng))
            else:
                both.do("z", which, 1 if turn < 6 else rng.choice(lines.ASKED), how, place + answers(rng))
            asked += 1
            contacts += len(lines.told)
    return f"{asked} shapes find what the original's do, in {contacts} contacts"


def real(rng, those=(0x6E74E0, 0x6E74B8), names=(b"CIRCLE", b"AABOX2D")):
    import colliders
    asked = contacts = 0
    files = sorted(colliders.of_the_dump(), key=lambda data: (len(data), data))
    walls = [data for data in files if b"collision\0" in data and POLYGONS in data][-5:]
    things = [data for data in files if POLYGONS not in data and any(name in data for name in names)]
    for data, its in zip(walls, rng.sample(things, len(walls)) if len(things) >= len(walls) else things * 3):
        both = space.Both(data, its)
        level = next(i for i, each in enumerate(both.original.colliders) if space.said(each + 0x28) == "collision")
        both.do("h", level, 1)
        both.do("s")
        at = both.original.colliders[level]
        points = [struct.unpack("<2f", uc.mem_read(corner, 8)) for polygon in space.rows(word(at + 0x74) + 0x44, 0x30) for corner in space.rows(polygon, 0xC)]
        dx, dy = (struct.unpack("<f", uc.mem_read(at + 0x40 + each, 4))[0] for each in (0, 0x10))
        ones = [i for i, each in enumerate(both.original.colliders) if word(each + 0x74) and word(word(each + 0x74)) in those]
        for _ in range(200):
            (x, y), (x1, y1), share = rng.choice(points), rng.choice(points), rng.choice((0, 0, 0.5, rng.random()))     # near a corner, or between two
            x, y = (v + (w - v) * share + d + rng.choice((0, rng.uniform(-150, 150))) for v, w, d in ((x, x1, dx), (y, y1, dy)))
            how, which = rng.choice((4, 4, 4, 5, 0)), rng.choice(ones)
            if rng.random() < 0.5:
                both.do("z", which, 0xB, how, at_place(x, y, 0) + answers(rng))
            else:
                both.do("y", *rng.choice(((which, level), (level, which))), how, at_place(x, y, 0) + at_place(dx, dy, 0) + answers(rng))
            asked += 1
            contacts += len(lines.told)
    return f"{asked} shapes in five levels find what the original's do, in {contacts} contacts"


if __name__ == "__main__":
    space.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    run = random.Random("shapes" if sys.argv[1] == "plain" else sys.argv[1])
    modes = {"turned": lambda: drawn(run, False, (b"SEGMENT2D", b"OBOX2D", b"CIRCLE", b"CAPSULE2D", b"AABOX2D", b"OBOX2D", b"CAPSULE2D"), first=b"OBOX2D"), "plain": lambda: drawn(run, False), "polygons": lambda: drawn(run, True), "real": lambda: real(run),
             "capsules": lambda: drawn(run, False, CAPSULES) + "; " + drawn(run, True, CAPSULES[:1]), "samus": lambda: real(run, (0x6E7508,), (CAPSULES[0],))}
    print(modes[sys.argv[1]]())
