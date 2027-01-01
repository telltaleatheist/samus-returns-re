#!/usr/bin/env python3
"""A creature's path along the outline of the level that it stands on, ours (src/game/world/polygon_path.h) against the original's (0x25A344 with 0x59BB60, 0x6BEA98, 0x6BEC00, 0x213924, 0x38D43C, 0x38D4C4,
0x38D180), which also looks itself where the outline meets the edge that the spawn point has (0x1BD84C). Outlines, closed and open ones, places on them, edges around some of it, one or two, or none, and how far it may go at
most are drawn. The path's points and lengths are compared bit by bit.

Stood in for: half the creature's side (0x5AFD78), which `ways` has. Not in it: an open outline of a single edge, on which the original looks forever for where a longest way ends.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1] / "collision")]
import finds  # noqa: E402
import moves  # noqa: E402
from space import guest, uc, word, words  # noqa: E402

bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]           # noqa: E731
found = collections.Counter()
half_side = 0


def half():
    uc.reg_write(guest.arm.UC_ARM_REG_S0, half_side)
    return 0


guest.CALLED[0x5AFD78] = half
guest.HOOKS[0x5AFD78] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x5AFD78, end=0x5AFD78)
PLACES = {0x25AB54: "a straight piece", 0x25ACAC: "no farther than it may", 0x25AE34: "a straight piece as far as it may", 0x25AF5C: "cut at its beginning", 0x25AF78: "cut at its end", 0x25A65C: "two places to begin at", 0x25A904: "two places to end at",
          0x59BD6C: "begun anew inside", 0x59BE2C: "ended at the edge", 0x59BD04: "met far to near", 0x6BEE54: "round a corner"}
for at in PLACES:
    uc.hook_add(guest.UC_HOOK_CODE, lambda _uc, at, *_: found.update([PLACES[at]]), begin=at, end=at)


def room(size):
    at = guest.allocate(size)
    uc.mem_write(at, bytes(size))
    return at


def file_of(*rows):
    return b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(rows)) + b"".join(rows)


def row(name, kind, data):
    return name + b"\0\0\0AI\0\1" + kind + b"\0" + data


def outlines(several):
    """several: corners, and whether it is closed, of each."""
    box = lambda points: struct.pack("<4f", *(f(p[i] for p in points) for f in (min, max) for i in (0, 1)))                         # noqa: E731
    data = b"".join(struct.pack("<If?", len(its), 7.5, closed) + b"".join(struct.pack("<2fI", *each, 0) for each in its) + box(its) for its, closed in several)
    return row(b"outline", b"POLYCOLLECTION2D", bytes(12) + struct.pack("<I", len(several)) + data + box([each for its, _ in several for each in its]) + b"\0")


class Original(moves.Original):
    def path(self, on, within, x, y, side, after, before):
        global half_side
        half_side = side
        ai, entity, movement, life, point = room(0x900), room(0x1C8), room(0x400), room(0xC0), room(0x9C)
        guest.put(ai + 8, entity)
        guest.put(ai + 696, after, before)
        for at in (ai + 0x4C, ai + 0x4C + 0x30):
            guest.put(at, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)
        guest.put(entity + 0x12C, life)
        guest.put(entity + 0x158, movement)
        guest.put(life + 0x30, a_point := room(12))
        guest.put(a_point, 0, 1000, point)
        guest.put(point + 0x80, self.space(1) if within else 0)
        guest.put(movement + 0xA0, ground := room(12), on, x, y, 0)
        guest.put(ground, 0, 1000, self.colliders[0])
        guest.call(0x25A344, ai)
        its = ai + 0x4C
        return (f"{guest.arg(0)} closed {uc.mem_read(its + 0x1C, 1)[0]}" + "".join(" | {:08x} {:08x} {}".format(*words(at, 3)) for at in guest.rows(its, 0xC)) + " long"
                + "".join(f" {word(at):08x}" for at in guest.rows(its + 0x30, 4)))


def some_outline(rng):
    """Around nothing in particular: a block, a round one, one with a bay, or an open line. On whole numbers or not."""
    a, u = rng.choice, rng.uniform
    kind = a(("block", "round", "bay", "line"))
    if kind == "block":
        w, h = a((100, 200, 600, u(50, 700))), a((100, 200, u(50, 700)))
        its = [(0, 0), (w, 0), (w, -h), (0, -h)]
    elif kind == "round":
        n, r = rng.randrange(3, 13), u(60, 400)
        its = [(r * math.cos(-k * math.tau / n), r * math.sin(-k * math.tau / n)) for k in range(n)]
    elif kind == "bay":
        its = [(0, 0), (200, 0), (200, -150), (400, -150), (400, 0), (600, 50), (600, -400), (0, -400)]
    else:
        its = [(-400, 0)]
        for _ in range(rng.randrange(2, 9)):
            its.append((its[-1][0] + u(20, 250), its[-1][1] + a((0, u(-200, 200)))))
    if rng.random() < 0.3:
        its = its[::-1]                                                         # around a cave
    x, y = a((0, 3000, u(-9000, 9000))), a((0, -4500, u(-9000, 9000)))
    turn = rng.randrange(len(its)) if kind != "line" else 0
    its = its[turn:] + its[:turn]
    return [(px + x, py + y) for px, py in its], kind != "line"


def inside(at, box):
    return all(abs(at[i] - box[i]) < box[2 + i] / 2 for i in (0, 1))


def main():
    rng = random.Random("along polygons")
    a, u = rng.choice, rng.uniform
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    count = 0
    f32 = lambda value: struct.unpack("<f", struct.pack("<f", value))[0]        # noqa: E731
    for _ in range(1800):
        several = [some_outline(rng) for _ in range(rng.randrange(1, 4))]
        which = rng.randrange(len(several))
        its, closed = several[which]
        its = [tuple(map(f32, each)) for each in its]
        some = a(its)
        edges = []
        if rng.random() < 0.75:                                                 # around one of its corners, or most of it
            edges.append((some[0] + u(-90, 90), some[1] + u(-90, 90), a((u(60, 200), u(60, 900))), u(60, 900)))
        if edges and rng.random() < 0.5:                              # and another, so that one line may meet two
            near = a(its)
            edges.append((near[0] + u(-90, 90), near[1] + u(-90, 90), u(20, 300), u(20, 300)))
        edges = edges or [(50000, 0, 100, 100)]
        walls = file_of(outlines(several))
        around = file_of(*(row(b"edge_%d" % i, b"POLYCOLLECTION2D", bytes(12) + struct.pack("<I", 1) + struct.pack("<If?", 4, 0, 1)
                                + b"".join(struct.pack("<2fI", x + sx * w / 2, y + sy * h / 2, 0) for sx, sy in ((-1, 1), (1, 1), (1, -1), (-1, -1)))
                                + struct.pack("<4f", x - w / 2, y - h / 2, x + w / 2, y + h / 2) * 2 + b"\0") for i, (x, y, w, h) in enumerate(edges)))
        theirs = Original(walls, around)
        for each in theirs.colliders[1:]:
            guest.call(0x1B44D4, theirs.space(1), each)
        guest.call(0x1D2248, theirs.space(1))
        commands = []
        for _ in range(12):
            on = rng.randrange(len(its) - (not closed))
            share, (ax, ay), (bx, by) = a((0, 1, 0.5, u(0, 1), u(0, 1), u(0, 1))), its[on], its[(on + 1) % len(its)]
            at = (ax + (bx - ax) * share, ay + (by - ay) * share)
            within = inside(at, edges[0]) and edges[0][0] != 50000
            if not within and rng.random() < 0.7:
                continue
            length = lambda: a((0, 50, 100, 250, 1000, u(0, 600), u(0, 600), 3000))                                 # noqa: E731
            after, before = a(((-1, -1), (-1, -1), (length(), length()), (length(), length()), (length(), -1)))
            use = int(within and rng.random() < 0.85)
            commands.append((which << 16 | on, use, *map(bits, (*at, a((40, 30, 38.5, 0)), after, before))))
        print(walls.hex(), around.hex(), *(" ".join(f"{each:x}" for each in command) for command in commands), "", sep="\n", file=ours.stdin, flush=True)
        for command in commands:
            wanted, got = theirs.path(*command), ours.stdout.readline().rstrip("\n")
            count += 1
            if wanted != got:
                raise SystemExit(f"path {count}: {command} on {its} closed {closed} edge {edges}\n  original {wanted}\n  ours     {got}")
            found["all round"] += " closed 1" in wanted
            found["within an edge"] += command[1]
    if min(found[each] for each in (*PLACES.values(), "all round", "within an edge")) < 20:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} paths alike: " + ", ".join(f"{number} {each}" for each, number in sorted(found.items())))


if __name__ == "__main__":
    main()
