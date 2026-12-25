#!/usr/bin/env python3
"""What is kept of contacts, and the questions with one answer, as ours has them (src/game/collision/find_contact.h) and as the original does: its three
listeners (0x6B91C0, 0x6B93CC, 0x6B9DB4), the ground under a thing (0x1F2B28), two colliders (0x1F3480), a wall between two points (0x158E4C) and
whose polygons hold a point (0x159030).

"drawn": among circles, boxes, lines and polygons. "real": the cartridge's circles and boxes let down in the walls of five of its levels, and points
in and around the rock. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import struct
import subprocess
import sys

import lines
import shapes
import space
from space import bits, guest, uc, word, words

THE_GAME = 0x76F314
LAST, NEAREST, LIST = 0x6E759C, 0x6E75C4, 0x6E7674


def yes():
    return "yes" if uc.reg_read(guest.R[0]) else "no"


def touch(at):
    handle = word(at)
    return "touched " + (space.said(word(handle + 8) + 0x28) if handle else "none") + bits(*words(at + 4, 12), space.byte(at + 0x34))


class Original(shapes.Original):
    def __init__(self, walls, cameras):
        super().__init__(walls, cameras)
        guest.put(0x76F2C4, 0)                  # what tests two colliders, made once: its memory was taken back
        self.game, self.samus, self.hers = (guest.allocate(size) for size in (0x400, 0x200, 0x200))
        for at, size in ((self.game, 0x400), (self.samus, 0x200), (self.hers, 0x200)):
            uc.mem_write(at, bytes(size))
        guest.put(THE_GAME, self.game)
        guest.put(self.game + 0x318, self.at)
        guest.put(self.game + 0xFC, self.samus)                           # whose +8 is Samus, here the same block
        guest.put(self.samus + 8, self.samus)
        guest.put(self.samus + 0x14C, self.hers)
        guest.put(self.hers + 8, self.samus)

    def do(self, what, which, a, b, more):
        if what == "x":
            at, listener = guest.allocate(24), guest.allocate(0x710)
            uc.mem_write(at, more[:24])
            uc.mem_write(listener, bytes(0x710))
            if b < 2:
                guest.call(0x1E527C, listener + 4)
            guest.put(listener, (LAST, NEAREST, LIST)[b])
            if b == 1:
                uc.mem_write(listener + 0x40, more[:8] + more[24:])
            guest.call(0x20B438, self.space(0), a, at, listener)
            answer = yes()
            return [*(touch(listener + 8 + 0x38 * i) for i in range(word(listener + 4))), answer] if b == 2 else [touch(listener + 4), answer]
        if what == "e":
            place, down, stands_at, kept = (guest.allocate(size) for size in (12, 12, 12, 0x38))
            uc.mem_write(place, more[:12])
            uc.mem_write(down, more[12:24])
            uc.mem_write(stands_at, bytes(12))
            guest.call(0x1E527C, kept)
            below, above, back, flattest = struct.unpack("<4I", more[24:])
            for register, value in enumerate((flattest, below, above, back)):
                uc.reg_write(guest.arm.UC_ARM_REG_S0 + register, value)
            guest.put(guest.STACK_TOP - 64, kept if b & 2 else 0, down)     # where call() has the stack
            guest.call(0x1F2B28, self.colliders[which], a, place, stands_at if b & 1 else 0)
            answer = yes()
            return [touch(kept), "at" + bits(*words(stands_at, 3)), answer]
        if what == "i":
            thing = guest.allocate(0xC4)
            guest.put(thing + 0xC0, self.colliders[which])
            guest.put(self.hers + 0x1C0, self.colliders[a])
            guest.call(0x1F3480, thing)
            return [yes()]
        if what == "v":
            at = guest.allocate(16)
            uc.mem_write(at, more)
            guest.call(0x158E4C, 0, at, at + 8)
            return [yes()]
        if what == "H":
            at = guest.allocate(8)
            uc.mem_write(at, more)
            guest.call(0x159030, self.at, at, a, self.colliders[b] if b < len(self.colliders) else 0)
            its = uc.reg_read(guest.R[0])
            return [space.said(its + 0x28) if its else "none", yes()]
        return super().do(what, which, a, b, more)


space.Original = Original
found = collections.Counter()


def ask(both, what, *rest):
    answer = both.do(what, *rest)
    found[what, answer[-1]] += 1


def told():
    names = {"x": "lines", "e": "things over ground", "i": "pairs", "v": "ways between points", "H": "points in polygons"}
    return "; ".join(f"{name}: {found[what, 'yes']} found, {found[what, 'no']} not" for what, name in names.items() if found[what, "yes"] + found[what, "no"])


def ground(rng, place):
    """Down as Samus and creatures ask, or along another way."""
    down = rng.choice(((0, -1, 0), (0, -1, 0), (0, -1, 0), (0, 1, 0), (1, 0, 0), (-1, 0, 0), (0.6, -0.8, 0), (0, -1, 0.5)))
    return struct.pack("<10f", *place, *down, rng.choice((0, 1, 5, 20, 400)), rng.choice((0, 0.5, 3, 50, 1000)), rng.choice((0, 0, 0, 2, -1)),
                       rng.choice((0, -0.5, -0.7, -1, 1)))


def drawn(rng):
    for turn in range(12):
        kinds = [shapes.POLYGONS if i % 2 else shapes.PLAIN[i // 2 % 3] for i in range(16)]
        made = [shapes.shape(rng, kind) for kind in kinds]
        file = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(kinds)) + b"".join(
            b"thing_%d\0\0\0GENERIC\0\1" % i + kind + b"\0" + data for i, (kind, (data, _)) in enumerate(zip(kinds, made)))
        both = space.Both(file, space.file_of([], []))
        spots, close = [], rng.choice((3, 8, 13))
        for i, (_, points) in enumerate(made):
            x, y = rng.randrange(-close, close), rng.randrange(-close, close)
            both.do("p", i, more=shapes.at_place(x, y, rng.choice((0, 25))))
            both.do("t", i, rng.random() < 0.6)
            both.do("a", i, 0)
            spots += [[(a + x, b + y) for a, b in points]]
        both.do("s")
        near = lambda: [v + rng.choice((0, 0, 1, 1e-6, rng.uniform(-3, 3))) for v in rng.choice(rng.choice(spots))]
        for _ in range(60):
            points = rng.choice(spots)
            ask(both, "x", 0, 1, rng.randrange(3), lines.drawn_line(rng, points) + struct.pack("<f", rng.choice((0, 25, 3e6))))
            place = [*near(), rng.choice((0, -7))]
            if rng.random() < 0.03:
                place[rng.randrange(3)] = rng.choice(lines.ODD)
            ask(both, "e", rng.randrange(len(kinds)), 1, rng.choice((3, 3, 3, 0, 1, 2)), ground(rng, place))
            ask(both, "v", 0, 0, 0, struct.pack("<4f", *near(), *near()) if rng.random() < 0.95 else struct.pack("<2f", *near()) * 2)
            which = rng.randrange(len(kinds))
            both.do("p", which, more=shapes.at_place(*near(), 0))
            ask(both, "i", which, rng.randrange(len(kinds)))
    crowd(rng)
    held(rng)
    return told()


def held(rng):
    """Points in, on and beside the polygons of some shapes, which stand as the camera's."""
    for _ in range(12):
        made = [shapes.shape(rng, shapes.POLYGONS) for _ in range(8)]
        file = b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(made)) + b"".join(
            b"thing_%d\0\0\0" % i + rng.choice((b"GENERIC", b"CAMERA_RED")) + b"\0\1" + shapes.POLYGONS + b"\0" + data
            for i, (data, _) in enumerate(made))
        both = space.Both(space.file_of([], []), file)
        for i in range(len(made)):
            both.do("a", i, 1)
        for _ in range(60):
            x, y = rng.choice(rng.choice(made)[1])
            if rng.random() < 0.8:
                x, y = (v + rng.choice((0, 0, 1, -1, 0.0005, rng.uniform(-3, 3))) for v in (x, y))
            ask(both, "H", 0, rng.choice((1, 4, 5)), rng.choice((99, 99, rng.randrange(8))), struct.pack("<2f", x, y))


def cameras(rng):
    """The camera's own shapes in the player's levels, and points in and around them."""
    import colliders
    files = sorted((data for data in colliders.of_the_dump() if b"collision_camera_" in data), key=lambda data: (len(data), data))
    for data in files[::3]:
        both = space.Both(space.file_of([], []), data)
        points = []
        for i, at in enumerate(both.original.colliders):
            both.do("a", i, 1)
            points += [struct.unpack("<2f", uc.mem_read(corner, 8)) for polygon in space.rows(word(at + 0x74) + 0x44, 0x30) for corner in space.rows(polygon, 0xC)]
        for _ in range(40):
            x, y = (v + rng.uniform(-900, 900) for v in rng.choice(points))
            ask(both, "H", 0, 4, 99999, struct.pack("<2f", x, y))
        found["files", "yes"] += 1


def crowd(rng):
    """More contacts than the list has room for, and exactly as many."""
    for count in (31, 32, 33, 40):
        both = space.Both(space.file_of([b"thing_%d" % i for i in range(count)], [b"GENERIC"] * count), space.file_of([], []))
        for i in range(count):
            both.do("p", i, more=shapes.at_place(10 * i, 0, 0))
            both.do("a", i, 0)
        for each in range(3):
            ask(both, "x", 0, 1, each, lines.line(-20, 0, 1000, 0) + bytes(4))
        ask(both, "v", 0, 0, 0, struct.pack("<4f", -20, 0, 1000, 0))


def real(rng):
    import colliders
    files = sorted(colliders.of_the_dump(), key=lambda data: (len(data), data))
    walls = [data for data in files if b"collision\0" in data and shapes.POLYGONS in data][-5:]
    things = [data for data in files if shapes.POLYGONS not in data and (b"CIRCLE" in data or b"AABOX2D" in data)]
    for data, its in zip(walls, rng.sample(things, len(walls))):
        both = space.Both(data, its)
        level = next(i for i, each in enumerate(both.original.colliders) if space.said(each + 0x28) == "collision")
        both.do("s")
        at = both.original.colliders[level]
        points = [struct.unpack("<2f", uc.mem_read(corner, 8)) for polygon in space.rows(word(at + 0x74) + 0x44, 0x30) for corner in space.rows(polygon, 0xC)]
        dx, dy = (struct.unpack("<f", uc.mem_read(at + 0x40 + each, 4))[0] for each in (0, 0x10))
        ones = [i for i, each in enumerate(both.original.colliders) if word(each + 0x74) and word(word(each + 0x74)) in (0x6E74E0, 0x6E74B8)]
        near = lambda: [v + d + rng.uniform(-150, 150) for v, d in zip(rng.choice(points), (dx, dy))]
        for _ in range(100):
            x, y = near()
            how = struct.pack("<10f", x, y, 0, 0, -1, 0, rng.choice((5, 100, 1000)), rng.choice((20, 50, 1000)), 0, rng.choice((0, -0.5, -0.7)))
            ask(both, "e", rng.choice(ones), 0xB, 3, how)
            (x1, y1), which = near(), rng.choice(ones)
            ask(both, "v", 0, 0, 0, struct.pack("<4f", x, y, x1, y1))
            both.do("p", which, more=shapes.at_place(x, y, 0))
            ask(both, "i", which, level)
    cameras(rng)
    return told()


if __name__ == "__main__":
    space.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    print({"drawn": drawn, "real": real}[sys.argv[1]](random.Random(sys.argv[1])))
