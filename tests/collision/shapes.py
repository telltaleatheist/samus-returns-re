#!/usr/bin/env python3
"""Shapes against a space, as ours tests them (Space::test_shape in src/game/collision/space.h) and as the original does (0x1BD84C). What the listener
is told, in its order, and the answer are compared.

Circles, boxes and lines, put so that their corners, sides and middles meet exactly or nearly, one inside the other, some of no size or not a number.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import struct
import subprocess

import lines
import space
from space import guest, uc, word


class Original(lines.Original):
    def __init__(self, walls, cameras):
        super().__init__(walls, cameras)
        for at in (0x1BDC88, 0x1ECE78):       # what does the tests, made once: its memory was taken back
            guest.put(word(at), 0)

    def do(self, what, which, a, b, more):
        if what != "z":
            return super().do(what, which, a, b, more)
        lines.told.clear()
        lines.answers, = struct.unpack("<I", more[64:])
        at = guest.allocate(64)
        uc.mem_write(at, more[:64])
        guest.put(guest.STACK_TOP - 64, lines.LISTENER if b & 4 else 0, b & 3)     # where call() has the stack
        guest.call(0x1BD84C, self.space(0), a, self.shape(which), at)
        return [*lines.told, "yes" if uc.reg_read(guest.R[0]) else "no"]


space.Original = Original
KINDS = (b"SEGMENT2D", b"CIRCLE", b"AABOX2D")
MIDDLES = (2, 0, 4)                             # which point is the middle, by kind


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
    else:
        w, h = size(), size()
        data, points = struct.pack("<2f", w, h), [(x * w / 2, y * h / 2) for x in (-1, 0, 1) for y in (-1, 0, 1)]
    x, y = rng.choice((0, 0, 1)), rng.choice((0, 0, -2))
    return struct.pack("<3f", x, y, rng.choice((0, 3))) + data, [(a + x, b + y) for a, b in points]


def drawn(rng):
    asked = contacts = 0
    for turn in range(12):
        kinds = [KINDS[i % 3] for i in range(12)]
        shapes = [shape(rng, kind) for kind in kinds]
        layers = [lines.LAYERS[0] if turn < 6 else rng.choice(lines.LAYERS) for _ in kinds]
        file = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(kinds)) + b"".join(
            b"thing_%d\0\0\0" % i + layer + b"\0" + bytes([rng.random() < 0.95]) + kind + b"\0" + data for i, (kind, layer, (data, _)) in enumerate(zip(kinds, layers, shapes)))
        both = space.Both(file, space.file_of([], []))
        spots = []
        for i, (_, points) in enumerate(shapes):
            x, y = rng.randrange(-12, 13), rng.randrange(-12, 13)
            both.do("p", i, more=struct.pack("<16f", 1, 0, 0, x, 0, 1, 0, y, 0, 0, 1, rng.choice((0, 25)), 0, 0, 0, 1))
            both.do("t", i, rng.random() < 0.6)
            both.do("a", i, 0)
            spots += [[(a + x, b + y) for a, b in points]]
        both.do("s")
        for _ in range(500):
            which = rng.randrange(len(kinds))
            other = rng.randrange(len(kinds))
            (x, y), (a, b) = rng.choice(spots[other]), rng.choice(shapes[which][1])     # one of its points onto one of another's
            if rng.random() < 0.15:           # or middle onto middle of one of its own kind
                other = which % 3 + 3 * rng.randrange(4)
                (x, y), (a, b) = (each[MIDDLES[which % 3]] for each in (spots[other], shapes[which][1]))
            at = [v + rng.choice((0, 0, 0, 0, 1, -1, 1e-6, -1e-6, rng.uniform(-3, 3))) for v in (x - a, y - b)]
            if rng.random() < 0.02:
                at[rng.randrange(2)] = rng.choice(lines.ODD)
            place = struct.pack("<16f", 1, 0, 0, at[0], 0, 1, 0, at[1], 0, 0, 1, rng.choice((0, -7)), 0, 0, 0, 1)
            answers = rng.choice((0x55555555, 0x55555555, 0, 0xFFFFFFFF, rng.getrandbits(32)))
            both.do("z", which, 1 if turn < 6 else rng.choice(lines.ASKED), (rng.random() < 0.9) * 4 | rng.choice((0, 0, 0, 1, 2, 3)), place + struct.pack("<I", answers))
            asked += 1
            contacts += len(lines.told)
    return f"{asked} shapes find what the original's do, in {contacts} contacts"


if __name__ == "__main__":
    space.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    print(drawn(random.Random("shapes")))
