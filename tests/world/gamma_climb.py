#!/usr/bin/env python3
"""How high a wall before a Gamma Metroid is, ours (src/game/world/gamma_climb.h) against the original's: the part of 0x5ADA64 from the edge that it met to the height, 0x5ADE74 to
0x5AE2A8. Walls are drawn: one steep edge or several, upright or nearly, with level ground, a slope, a ledge over nothing or a point at each end, polygons that are closed and
that aren't. Whether it is heard of at all, and what it does then, isn't compared here.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from sub_areas import uc  # noqa: E402

arm = guest.arm
FIRST, LAST = 0x5ADE74, 0x5AE2A8
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]          # noqa: E731


def original(edge, foot, closed, corners):
    guest.begin()
    at = guest.allocate(12 * len(corners))
    for i, (x, y) in enumerate(corners):
        guest.put(at + 12 * i, bits(x), bits(y), 1)
    polygon = guest.allocate(0x30)
    guest.put(polygon, at, len(corners), len(corners), 4, 0, 0, 0)
    uc.mem_write(polygon + 0x1C, bytes([closed, 1, 0, 0]))
    frame = guest.STACK_TOP - 0x400
    guest.put(frame + 0x1A4, bits(foot))
    for register, value in ((arm.UC_ARM_REG_SP, frame), (guest.R[0], edge), (arm.UC_ARM_REG_R4, polygon), (arm.UC_ARM_REG_S22, 0)):
        uc.reg_write(register, value)
    uc.emu_start(FIRST, LAST, count=20000)
    assert uc.reg_read(arm.UC_ARM_REG_PC) == LAST, hex(uc.reg_read(arm.UC_ARM_REG_PC))
    return uc.reg_read(arm.UC_ARM_REG_S16)


# The corners around a wall on the right of who stands at 0, and the edges that are steep.
def wall(rng):
    a = rng.choice
    steps = a((1, 1, 2, 2, 3, 4))
    height = a((200, 300, 400, 250, rng.uniform(50, 500), 179, 181))
    x, y = rng.uniform(100, 900), rng.uniform(-500, 500)
    cuts = sorted(rng.uniform(0.05, 0.95) for _ in range(steps - 1))
    steep = [(x + (rng.uniform(-3, 3) if 0 < i < steps and rng.random() < 0.5 else 0), y + height * part) for i, part in enumerate([0, *cuts, 1])]
    ends = lambda way: a(((way * 200, 0), (way * 200, 0), (way * 200, rng.uniform(-150, 150)), (-way * 200, 0), (-way * 150, rng.uniform(-40, 40))))      # noqa: E731
    low, high = ends(-1), ends(1)
    corners = [(x + low[0], y + low[1]), *steep, (steep[-1][0] + high[0], y + height + high[1])]
    if rng.random() < 0.25:                          # down again as far or nearly, as a pillar is
        way = corners[-1]
        corners += [(way[0], y + a((0, 0.0005, 30))), (way[0] + 200, y)]
    edges = list(range(1, 1 + steps))
    if rng.random() < 0.5:                           # seen from its other side
        corners.reverse()
        edges = [len(corners) - 2 - each for each in edges]
    closed = rng.random() < 0.6
    if closed:
        turn = rng.randrange(len(corners))
        corners, edges = corners[turn:] + corners[:turn], [(each - turn) % len(corners) for each in edges]
    return a(edges), y + a((0, 0, rng.uniform(-300, 300))), closed, corners, steps


def main():
    rng, found = random.Random("gamma climb"), collections.Counter()
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    for number in range(20000):
        edge, foot, closed, corners, steps = wall(rng)
        (left, low), (right, high) = corners[edge], corners[(edge + 1) % len(corners)]
        if abs(high - low) < 0.981 * math.hypot(right - left, high - low):        # one that isn't steep never gets here
            continue
        print(*(f"{each:x}" for each in (edge, bits(foot), closed, len(corners), *(bits(part) for at in corners for part in at))), file=ours.stdin, flush=True)
        wanted, got = original(edge, foot, closed, corners), int(ours.stdout.readline(), 16)
        found[steps, wanted == 0] += 1
        if wanted != got:
            raise SystemExit(f"wall {number}, edge {edge}, asked from {foot}, closed {closed}: {corners}\n  original {struct.unpack('<f', struct.pack('<I', wanted))[0]}, ours {struct.unpack('<f', struct.pack('<I', got))[0]}")
    if min(found[steps, none] for steps in (1, 2, 3, 4) for none in (False, True)) < 50:
        raise SystemExit(f"hardly any case of one kind: {found}")
    print(f"{sum(found.values())} walls alike, {sum(found[each, True] for each in (1, 2, 3, 4))} of them without a height")


if __name__ == "__main__":
    main()
