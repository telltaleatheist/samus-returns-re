#!/usr/bin/env python3
"""The boxes around shapes, and the spaces that colliders stand in, as ours has them (src/game/collision/space.h, src/game/world/level_shapes.h) and as
the original does: 0x1573BC, 0x157C80, 0x178E5C, 0x1923F4, 0x192C40, 0x1ECE90 with the shapes' tables, 0x1B44D4, 0x1D1EC0, 0x1D2730, 0x1D2248, 0x178FCC,
0x179D28 and 0x179BBC. Both do the same random steps on made-up shapes, and what is there afterwards is written out and compared.

"boxes": the box of every kind of shape, turned, scaled and copied. "steps": rows of steps in the two spaces. Run by the test ledger
(docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests/collision"), str(ROOT / "tests/world"), str(ROOT / "tests"), str(ROOT / "tools")]
import colliders as files  # noqa: E402
import sub_areas as guest  # noqa: E402
from colliders import bits, byte  # noqa: E402
from sub_areas import rows, said, uc, word, words  # noqa: E402

COPY = 0x1C
for its_own in (0x179BBC, 0x1D2248):   # what the test of the sub-areas replaces, and this one doesn't
    uc.hook_del(guest.HOOKS.pop(its_own))


def packed(value):
    return struct.pack("<f", value)


class Original:
    """A scenario of the original, of which only its shapes are there."""

    def __init__(self, walls, cameras):
        guest.begin()
        for at in (0x76F2C0, 0x76ADB4, word(0x1A2734)):
            guest.put(at, 0)
        self.at = guest.allocate(0x600)
        uc.mem_write(self.at, bytes(0x600))
        guest.put(self.at + 0xC, guest.name(b"s0_test"))
        for each in (0x4E0, 0x4FC):
            guest.put(self.at + each, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
        guest.put(guest.SECTION + 4, 0, 0)
        guest.new_name(0x7608B4, b"ActiveScenarioCollider")
        guest.new_name(0x708040, b"collision")
        guest.call(0x178E5C, self.at)
        guest.call(0x1A26A4)
        manager = uc.reg_read(guest.R[0])
        guest.call(0x1923F4, manager, guest.new_name(guest.ARGUMENTS, b"CameraCollisionScene"), 0x200)
        guest.put(self.at + 0x4DC, uc.reg_read(guest.R[0]))
        uc.mem_write(word(self.at + 0x4DC) + 0x1C, b"\0")
        guest.load(cameras)
        guest.call(0x157C80, self.at, guest.ARGUMENTS)
        guest.load(walls)
        guest.call(0x1573BC, self.at, guest.ARGUMENTS)
        self.colliders = [word(word(handle) + 8) for each in (0x4E0, 0x4FC) for handle in rows(self.at + each, 4)]

    def space(self, camera):
        return word(self.at + (0x4DC if camera else 0x4D8))

    def named(self, address, text):
        guest.call(address, self.at, guest.new_name(guest.ARGUMENTS, text), 0)

    def shape(self, which):
        return word(self.colliders[which] + 0x74)

    def do(self, what, which, a, b, more):
        collider = self.colliders[which] if which < len(self.colliders) else 0
        if what == "o":
            uc.mem_write(self.space(a) + 0x1C, bytes([b]))
        elif what == "p":
            uc.mem_write(collider + 0x34, more)
            uc.mem_write(collider + 0x8E, b"\1")
        elif what in "gt":
            uc.mem_write(collider + {"g": 0x8D, "t": 0x8C}[what], bytes([a]))
        elif what == "l":
            guest.call(0x1D2730, collider, a)
        elif what == "c":
            if at := self.shape(which):
                uc.reg_write(guest.arm.UC_ARM_REG_S0, struct.unpack("<I", more)[0])
                guest.call(word(word(at) + 0x14), at)
        elif what == "n":
            if (at := self.shape(which)) and word(at) == 0x6E7610:
                uc.mem_write(at + 0x6C, b"\1")
                for polygon in rows(at + 0x44, 0x30):
                    uc.mem_write(polygon + 0x1D, b"\1")
        elif what in "ar":
            guest.call({"a": 0x1B44D4, "r": 0x1D1EC0}[what], self.space(a), collider)
        elif what == "m":
            uc.mem_write(self.space(a) + 0x3C, b"\1")
        elif what == "s":
            guest.call(0x1D2248, self.space(a))
        elif what in "uw":
            self.named({"u": 0x179BBC, "w": 0x178FCC}[what], more[:-1])
        elif what == "k":
            guest.kept[:] = [more[:-1]]
            table = guest.allocate(12)
            guest.put(table, word(word(0x7608B4) + 0x10), 0, ord("s"))
            guest.put(guest.SECTION + 4, table, b)
            guest.call(0x179D28, self.at)
        elif what == "b":
            guest.call(0x1ECE90, collider)
            return [self.collider(collider), *files.shape(word(collider + 0x74))]
        elif what == "d":
            copy = 0
            if at := self.shape(which):
                guest.call(word(word(at) + COPY), at)
                copy = uc.reg_read(guest.R[0]) if word(at) != 0x6E7558 else at   # that one's copy isn't given back
            return files.shape(copy)
        elif what == "?":
            lines = [line for camera in (0, 1) for line in self.space_lines(self.space(camera))]
            in_use = word(self.at + 0x4F8)
            return [*lines, "in use " + self.name(word(in_use + 8) if in_use else 0), *map(self.collider, self.colliders)]
        return None

    @staticmethod
    def name(collider):
        return said(collider + 0x28) if collider else "none"

    def collider(self, at):
        return f"collider {self.name(at)}" + bits(*words(at + 0x78, 4), word(at + 0x88) & 0xFFFF, word(at + 0x30), int(word(at + 0x2C) != 0), byte(at + 0x8E))

    def named_all(self, what, colliders):
        return what + "".join(" " + self.name(each) for each in colliders)

    def space_lines(self, at):
        chain, link = [], word(at + 0xC)
        while link:
            chain.append(word(link))
            link = word(link + 4)
        if len(chain) != word(at + 8):
            raise SystemExit("the original's list has another count")
        lines = [f"space {said(at)}" + bits(byte(at + 0x1C), word(at + 0x20), byte(at + 0x3C)), self.named_all("colliders", chain),
                 self.named_all("in tree", (word(each) for each in rows(at + 0x40, 4))),
                 "tree" + bits(*(each for node in rows(at + 0x24, 0x14) for each in words(node, 5)))]
        for group in range(at + 0x5C, at + 0x5C + 0x24 * word(at + 0x58), 0x24):
            lines += [f"group {said(group)}" + bits(word(group + 4)), self.named_all("its", (word(each) for each in rows(group + 0xC, 4)))]
        return lines


class Both:
    def __init__(self, walls, cameras):
        self.original = Original(walls, cameras)
        self.send("f", 0, len(walls), len(cameras), walls + cameras)
        self.send("k", 0, 1, 0, b"\0")   # which the original's 0x1573BC did at its end
        self.count = 0

    @staticmethod
    def send(what, which, a, b, more):
        ours.stdin.write(struct.pack("<4I", ord(what), which, a, b) + more)

    def do(self, what, which=0, a=0, b=0, more=b""):
        self.count += 1
        self.send(what, which, a, b, more)
        wanted = self.original.do(what, which, a, b, more)
        if wanted is None:
            return None
        ours.stdin.flush()
        length = ours.stdout.read(4)
        if len(length) != 4:
            raise SystemExit(f"our program stopped with {ours.wait()}")
        got = ours.stdout.read(struct.unpack("<I", length)[0]).decode("latin-1").split("\n")[:-1]
        if got != wanted:
            pair = next(((w, g) for w, g in zip(wanted, got) if w != g), (len(wanted), len(got)))
            raise SystemExit(f"step {self.count} ({what} {which}):\n  the original: {pair[0]!s:.600}\n  ours:         {pair[1]!s:.600}")
        return wanted


def text(name):
    return dict(a=len(name) + 1, more=name + b"\0")


def place(rng, spread, grid):
    x, y, z = (rng.randrange(-spread, spread) * grid for _ in range(3))
    angle, wide, high = rng.choice((0, 0, math.pi, rng.uniform(-9, 9))), rng.choice((1, 1, -1, 2.5)), rng.choice((1, 1, 0.5))
    turn = [[math.cos(angle) * wide, -math.sin(angle) * high, 0], [math.sin(angle) * wide, math.cos(angle) * high, 0], [0, 0, 1]]
    if rng.random() < 0.3:      # also about another axis
        c, s = rng.choice(((0, 1), (0, -1), (math.cos(angle / 3), math.sin(angle / 3))))
        turn = [[row[0] * c - row[2] * s, row[1], row[0] * s + row[2] * c] for row in turn]
    if rng.random() < 0.05:
        turn = [[0] * 3] * 3
    return struct.pack("<16f", *turn[0], x, *turn[1], y, *turn[2], z, 0, 0, 0, 1)


def boxes(rng):
    for _ in range(6):
        kinds = list(files.SHAPES) * 3
        rng.shuffle(kinds)
        both = Both(files.made_up(rng, kinds), files.made_up(rng, []))
        for which in range(len(kinds)):
            for _ in range(3):
                both.do("p", which, more=place(rng, 300, 12.5))
                both.do("g", which, rng.random() < 0.3)
                if rng.random() < 0.5:
                    both.do("n", which)
                if rng.random() < 0.5:
                    both.do("c", which, more=packed(rng.choice((0, 1, -1, 1.1, 3e38, rng.uniform(0, 5)))))
                both.do("b", which)
            both.do("d", which)
    return "the boxes of 144 shapes in three places each are the original's, scaled and copied too"


def file_of(names, layers):
    """Circles, each of its own size, with those names."""
    return b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(names)) + b"".join(
        name + b"\0\0\0" + layer + b"\0\1CIRCLE\0" + struct.pack("<4f", 0, 0, 0, 1 + i % 5) for i, (name, layer) in enumerate(zip(names, layers)))


def steps(rng):
    done = 0
    for count, many in ((8, 120), (40, 400), (40, 400), (300, 700), (300, 330)):
        walls = [b"wall_%d" % i for i in range(count // 2 - 1)] + [b"collision"]
        cameras = [b"camera_%d" % i for i in range(count // 2)]
        layers = lambda: [b"|".join(rng.sample(files.LAYERS, rng.randrange(1, 4))) for _ in range(count // 2)]
        both = Both(file_of(walls, layers()), file_of(cameras, layers()))
        inside = {len(walls) - 1: 0}
        in_use = len(walls) - 1
        both.do("?")
        grid, spread = rng.choice(((50, 4), (1, 5000), (0.25, 2)))          # with many in the same place
        for which in range(count):
            both.do("t", which, rng.random() < 0.8) if which != in_use else None
            both.do("p", which, more=place(rng, spread, grid))
        if many == 330:                                                     # in order, as in a long hall, and all at once
            for which in range(count):
                if which not in inside:
                    both.do("p", which, more=struct.pack("<16f", 1, 0, 0, abs(which % 60 - 30) ** 5, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1))
                    both.do("a", which, 0)
                    inside[which] = 0
            both.do("s")
            both.do("?")
        for i in range(many):
            which, what = rng.randrange(count), rng.random()
            if which == in_use:
                continue
            if what < 0.45:
                if which in inside:
                    both.do("p", which, more=place(rng, spread, grid))
                    both.do("m", a=inside[which])
                else:
                    inside[which] = rng.random() < 0.4
                    both.do("a", which, inside[which])
            elif what < 0.6:
                if which in inside:
                    both.do("r", which, inside.pop(which))
            elif what < 0.75:
                both.do("l", which, rng.choice((0, 0xFFFF, rng.randrange(0x10000), 1 << rng.randrange(16))))
            elif what < 0.8:
                both.do("g", which, rng.random() < 0.3)
            elif what < 0.82:
                both.do("o", a=rng.randrange(2), b=rng.random() < 0.3)
            elif what < 0.95:
                both.do("s", a=rng.randrange(2))
            if i % 20 == 0:
                both.do("?")
        # The walls and cameras by name: such as aren't there, are in use, or stand in the space already.
        for _ in range(12):
            which = rng.randrange(count // 2)
            camera = rng.randrange(count // 2)
            if count // 2 + camera not in inside or inside[count // 2 + camera] == 1:
                inside[count // 2 + camera] = 1
                both.do("u", **text(cameras[camera]))
            if which not in inside:
                inside.pop(in_use)
                in_use, inside[which] = which, 0
                name = text(walls[which])
                both.do("w", **name) if rng.random() < 0.5 else both.do("k", b=1, **name)
            both.do("s", a=1)
            both.do("?")
        both.do("w", **text(b"nowhere"))
        both.do("u", **text(b"nowhere"))
        both.do("k", b=1, **text(b"nowhere"))
        both.do("w", **text(walls[in_use]))
        both.do("?")
        if len(walls) - 1 not in inside:
            both.do("k", b=0, **text(b""))                                  # nothing was kept
            both.do("?")
        done += both.count
    return f"{done} steps leave both spaces as the original's"


if __name__ == "__main__":
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    print({"boxes": boxes, "steps": steps}[sys.argv[1]](random.Random(sys.argv[1])))
