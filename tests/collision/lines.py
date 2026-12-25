#!/usr/bin/env python3
"""Lines against a space, as ours tests them (Space::test_line in src/game/collision/space.h) and as the original does (0x20B438). What the listener
is told, in its order, and the answer are compared.

"drawn": spaces with every kind of shape, and lines that start, end or pass exactly at their corners, sides and middles, have no length, or
aren't numbers. "real": lines through the walls of levels on the player's cartridge. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
import random
import struct
import subprocess
import sys

import space
from space import bits, guest, uc, word, words

LISTENER, TOLD = guest.RETURN + 0x200, guest.RETURN + 0x300
told, answers = [], 0


def listen():
    touch = guest.arg(2)
    collider = word(word(touch) + 8)
    told.append("touched " + space.said(collider + 0x28) + bits(*words(touch + 4, 12), space.byte(touch + 0x34)))
    guest.put(guest.arg(0), answers >> 2 * ((len(told) - 1) % 16) & 3)
    return guest.arg(0)


guest.CALLED[TOLD] = listen
uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=TOLD, end=TOLD)


class Original(space.Original):
    def __init__(self, walls, cameras):
        super().__init__(walls, cameras)
        for at in (0x20B7EC, 0x213E50):       # what does the tests, made once: its memory was taken back
            guest.put(word(at), 0)
        guest.put(LISTENER, LISTENER + 4, TOLD)

    def do(self, what, which, a, b, more):
        global answers
        if what != "q":
            return super().do(what, which, a, b, more)
        told.clear()
        answers = b
        at = guest.allocate(24)
        uc.mem_write(at, more)
        guest.call(0x20B438, self.space(0), a, at, LISTENER if which else 0)
        return [*told, "yes" if uc.reg_read(guest.R[0]) else "no"]


space.Original = Original


def line(x0, y0, x1, y1, more=None):
    f32 = lambda v: struct.unpack("<f", struct.pack("<f", v))[0]
    x0, y0, x1, y1 = map(f32, (x0, y0, x1, y1))
    return struct.pack("<6f", x0, y0, x1, y1, *(more or (x1 - x0, y1 - y0)))


def polygons(rng, counts=(2, 3, 4, 4, 8), rings=False):
    """Some of whole numbers' corners, and a true tree of their edges. The first number of each is its z. With rings, some are a hole in a larger one."""
    count, data, edges = rng.choice((1, 2, 3)), b"", []
    ring = rings and count == 2
    for i in range(count):
        x, y = rng.randrange(-6, 7), rng.randrange(-6, 7)
        turn = rng.choice((1, -1))            # its outside, or its inside
        n, size = rng.choice(counts), 4
        if ring:
            x, y, turn, n, size = 0, 0, 1 - 2 * i, 8, 8 - 4 * i
        corners = [(x + round(size * math.cos(turn * k * math.tau / n)), y + round(size * math.sin(turn * k * math.tau / n))) for k in range(n)]
        if rng.random() < 0.3:
            corners.insert(1, corners[0])     # an edge of no length
        if rng.random() < 0.3 and n > 1:      # one in the middle of a straight side
            corners.insert(1, tuple((a + b) / 2 for a, b in zip(corners[0], corners[1])))
        closed = rng.random() < 0.6 or ring
        data += struct.pack("<If?", len(corners), rng.choice((0, 0.5, -3)), closed)
        data += b"".join(struct.pack("<2fI", *c, rng.randrange(4)) for c in corners) + box_of(corners)
        edges.append([(i << 16 | k, (corners[k], corners[(k + 1) % len(corners)])) for k in range(len(corners) - (not closed))])
    every = [c for its in edges for _, pair in its for c in pair] or [corners[0]]
    data = struct.pack("<I", count) + data + box_of(every)
    if rng.random() < 0.4:
        return data + b"\0", every
    nodes = [None]
    for its in edges:
        nodes += [struct.pack("<I", len(nodes) + 1 + len(its)) + box_of([c for _, pair in its for c in pair])]
        nodes += [struct.pack("<I", 0x80000000 | number) + box_of(pair) for number, pair in its]
    nodes[0] = struct.pack("<I", len(nodes)) + box_of(every)
    return data + b"\1" + struct.pack("<I", len(nodes)) + b"".join(nodes), every


def box_of(points):
    return struct.pack("<4f", *(f((p[i] for p in points), default=0) for f in (min, max) for i in (0, 1)))


def shape(rng, kind):
    """What a file says of it, and the points of it that matter."""
    r, w, h = rng.choice((1, 2, 5)), rng.choice((2, 4, 10)), rng.choice((2, 6, 0))
    corners = [(x * w / 2, y * h / 2) for x in (-1, 0, 1) for y in (-1, 0, 1)]
    if kind == b"SEGMENT2D":
        a, b = ((rng.randrange(-5, 6), rng.randrange(-5, 6)) for _ in range(2))
        return struct.pack("<4f", *a, *b), [a, b, ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)]
    where = struct.pack("<3f", *(rng.choice((0, 0, 1, -2)) for _ in range(3)))
    x, y, _ = struct.unpack("<3f", where)
    if kind == b"CIRCLE":
        data, points = struct.pack("<f", r), [(0, 0), (r, 0), (-r, 0), (0, r), (0, -r), (r * 0.6, r * 0.8)]
    elif kind == b"AABOX2D":
        data, points = struct.pack("<2f", w, h), corners
    elif kind == b"CAPSULE2D":
        data, points = struct.pack("<2f", r, h), [(a * r, b * h / 2 + c * r) for a, b, c in ((1, 1, 0), (1, -1, 0), (-1, 1, 0), (0, 1, 1), (0, -1, -1), (0, 0, 0), (1, 0, 0))]
    elif kind == b"OBOX2D":
        angle = rng.choice((0, 90, 45, 180, -30, 400))
        c, s = math.cos(math.radians(angle)), math.sin(math.radians(angle))
        data, points = struct.pack("<3f", angle, w, h), [(a * c - b * s, a * s + b * c) for a, b in corners]
    elif kind == b"POLYCOLLECTION2D":
        data, points = polygons(rng)
    else:
        data, points = b"\0" * 4, [(0, 0)]
    return where + data, [(a + x, b + y) for a, b in points]


KINDS = (b"SEGMENT2D", b"CIRCLE", b"AABOX2D", b"CAPSULE2D", b"OBOX2D", b"POLYCOLLECTION2D", b"COMPOUND2D")
LAYERS = (b"GENERIC", b"AI", b"CHARACTER_ENEMY", b"DAMAGE", b"LISTENER", b"GENERIC|DAMAGE")
ASKED = (0x1, 0x2, 0x40, 0x100, 0x43, 0x101, 0x4000, 0xFFFF, 0x10001, 0)
ODD = (math.nan, math.inf, -math.inf, 3e38, 1e-40, -0.0)


def drawn_line(rng, points):
    near = lambda: tuple(v + rng.choice((0, 0, 0, 1e-6, -1e-6, 1e-3, rng.uniform(-3, 3))) for v in rng.choice(points))
    away = lambda: rng.choice(((8, 0), (-8, 0), (0, 8), (0, -8), (8, 8), (-6, 8), (rng.uniform(-20, 20), rng.uniform(-20, 20))))
    (x, y), (dx, dy) = near(), away()
    way = rng.random()
    if way < 0.35:                            # through it
        ends = x - dx, y - dy, x + dx * rng.choice((1, 0.5, 2)), y + dy * rng.choice((1, 1, 2))
    elif way < 0.55:                          # to it
        ends = x + dx, y + dy, x, y
    elif way < 0.7:                           # from it
        ends = x, y, x + dx, y + dy
    elif way < 0.9:                           # from one point to another
        ends = x, y, *near()
    else:                                     # of no length, or hardly any
        ends = x, y, x + rng.choice((0, 0, 1e-7, 1e-4, 3e-4)), y + rng.choice((0, 0, -1e-7, 1e-4))
    if rng.random() < 0.03:
        ends = [rng.choice((v, v, rng.choice(ODD))) for v in ends]
    if rng.random() < 0.02:
        return line(*ends, (rng.choice(ODD), rng.choice((*ODD, 1))))
    return line(*ends)


def drawn(rng):
    lines = touches = 0
    for turn in range(24):
        kinds = [KINDS[turn % 7]] * 6 if turn < 14 else [rng.choice(KINDS) for _ in range(16)]
        shapes = [shape(rng, kind) for kind in kinds]
        file = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(kinds)) + b"".join(
            b"thing_%d\0\0\0" % i + (LAYERS[0] if turn < 14 else rng.choice(LAYERS)) + b"\0" + bytes([rng.random() < 0.95]) + kind + b"\0" + data
            for i, (kind, (data, _)) in enumerate(zip(kinds, shapes)))
        both = space.Both(file, space.file_of([], []))
        spots = []
        for i, (_, points) in enumerate(shapes):
            place = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, rng.choice((0, 25))]
            if turn % 3:
                place[3], place[7] = rng.randrange(-20, 21), rng.randrange(-20, 21)
            both.do("p", i, more=struct.pack("<16f", *place, 0, 0, 0, 1) if rng.random() < 0.9 else space.place(rng, 10, 1))
            both.do("t", i, rng.random() < 0.6)
            both.do("a", i, 0)
            spots.append([(x + place[3], y + place[7]) for x, y in points])
        both.do("s")
        for _ in range(300):
            points = rng.choice(spots)
            asked = 1 if turn < 14 else rng.choice(ASKED)
            both.do("q", rng.random() < 0.9, asked, rng.choice((0x55555555, 0, 0xFFFFFFFF, rng.getrandbits(32))), drawn_line(rng, points))
            lines += 1
            touches += len(told)
    return f"{lines} lines find what the original's do, in {touches} contacts"


def real(rng):
    import colliders
    lines = touches = 0
    files = [data for data in colliders.of_the_dump() if b"collision\0" in data and b"POLYCOLLECTION2D" in data]
    for data in sorted(files, key=len)[-5:]:
        both = space.Both(data, space.file_of([], []))
        walls = next(each for each in both.original.colliders if space.said(each + 0x28) == "collision")
        both.do("s")
        points = [struct.unpack("<2f", uc.mem_read(corner, 8)) for polygon in space.rows(word(walls + 0x74) + 0x44, 0x30) for corner in space.rows(polygon, 0xC)]
        dx, dy = (struct.unpack("<f", uc.mem_read(walls + 0x40 + at, 4))[0] for at in (0, 0x10))
        points = [(x + dx, y + dy) for x, y in points]
        for _ in range(300):
            x, y = rng.choice(points)
            if rng.random() < 0.5:            # along the way from one corner to another, or somewhere past it
                x1, y1 = rng.choice(points)
            else:
                angle, far = rng.uniform(0, math.tau), rng.choice((100, 1000, 5000))
                x, y = x + rng.uniform(-300, 300), y + rng.uniform(-300, 300)
                x1, y1 = x + far * math.cos(angle), y + far * math.sin(angle)
            both.do("q", 1, 0xB, 0x55555555, line(x, y, x1, y1))
            lines += 1
            touches += len(told)
    return f"{lines} lines through five levels find what the original's do, in {touches} contacts"


if __name__ == "__main__":
    space.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    print({"drawn": drawn, "real": real}[sys.argv[1]](random.Random(sys.argv[1])))
