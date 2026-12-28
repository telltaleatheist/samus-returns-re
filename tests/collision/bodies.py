#!/usr/bin/env python3
"""A shape against the colliders of one part, as ours tests it (CCollisionComponent::test_shape, test_colliders in src/game/collision/space.h) and as the original does
(0x5B4C1C), by which Samus's blow finds whom it touches. What the listener is told, in its order, and the answer are compared, with circles, boxes and lines put as
`shapes.py` puts them. The original also takes flags, for which both of its callers give 0, so ours has none. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import struct
import subprocess

import lines
import shapes
import space
from space import guest, uc


class Original(shapes.Original):
    def __init__(self, walls, cameras):
        super().__init__(walls, cameras)
        for at in (0x76FFA4, 0x76F2C4):       # what does the tests, made once: its memory was taken back
            guest.put(at, 0)
        rows = guest.allocate(0x1C * len(self.colliders))
        for i, each in enumerate(self.colliders):
            guest.put(rows + 0x1C * i, 0, 0, 0, 0, 0, 0, each)
        self.body = guest.allocate(0x40)
        guest.put(self.body + 0x30, rows, len(self.colliders))

    def do(self, what, which, a, b, more):
        if what != "z":
            return super().do(what, which, a, b, more)
        lines.told.clear()
        lines.answers, = struct.unpack("<I", more[64:])
        at = guest.allocate(64)
        uc.mem_write(at, more[:64])
        guest.put(guest.STACK_TOP - 64, lines.LISTENER if b else 0, 0)     # where call() has the stack
        guest.call(0x5B4C1C, self.body, a, self.shape(which), at)
        return [*lines.told, "yes" if uc.reg_read(guest.R[0]) & 0xFF else "no"]


def main():
    rng, found = random.Random("bodies"), collections.Counter()
    space.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    space.Original = Original
    for turn in range(24):
        kinds = [shapes.PLAIN[i % 3] for i in range(9)]
        its = [shapes.shape(rng, kind) for kind in kinds]
        layers = [rng.choice(lines.LAYERS) for _ in kinds]
        both = space.Both(b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", len(kinds)) + b"".join(
            b"thing_%d\0\0\0" % i + layer + b"\0" + bytes([rng.random() < 0.9]) + kind + b"\0" + data for i, (kind, layer, (data, _)) in enumerate(zip(kinds, layers, its))),
            space.file_of([], []))
        spots = []
        for i, (_, points) in enumerate(its):
            x, y = rng.randrange(-6, 7), rng.randrange(-6, 7)
            both.do("p", i, more=shapes.at_place(x, y, rng.choice((0, 25))))
            spots += [[(a + x, b + y) for a, b in points]]
        for _ in range(500):
            which, other = rng.randrange(len(kinds)), rng.randrange(len(kinds))
            (x, y), (a, b) = rng.choice(spots[other]), rng.choice(its[which][1])     # one of its points onto one of another's
            at = [v + rng.choice((0, 0, 0, 0, 0, 1, -1, 1e-6, -1e-6, rng.uniform(-3, 3))) for v in (x - a, y - b)]
            if rng.random() < 0.02:
                at[rng.randrange(2)] = rng.choice(lines.ODD)
            says = both.do("z", which, rng.choice((0xFFFF, 0xFFFF, *lines.ASKED)), int(rng.random() < 0.85), shapes.at_place(*at, rng.choice((0, -7))) + shapes.answers(rng))
            found[says[-1]] += 1
            found["contacts"] += len(says) - 1
            found["touches of two and more"] += len({each.split()[1] for each in says[:-1]}) > 1
    for each in ("yes", "no", "contacts", "touches of two and more"):
        if found[each] < 500:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{24 * 500} shapes find of a part's colliders what the original's do: " + ", ".join(f"{count} {each}" for each, count in found.items()))


if __name__ == "__main__":
    main()
