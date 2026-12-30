#!/usr/bin/env python3
"""A model that hangs on a joint of another's, as the Baby Metroid does on Ridley's hand, ours (CModelUpdaterComponent::link_to and unlink, src/game/graphics/attachment.h) against the original's (0x3AA630 with 0x57D31C,
0x3AAD80, 0x194FC4, 0x1B608C): it is hung there with a place and angles of its own, the joint moves, it is put elsewhere, which does nothing as long as it hangs (0x1733B0, 0x173384), it is off or hidden, and it lets go. After
each the place and the angles that the model is drawn with are compared. Places and joints are drawn.

Stood in for: a joint by its name and by its number (0x19E630, 0x5E0A50, 0x1D9AA8), and what takes the place and the angles (0x1B67C0, 0x1B6690). What a script gives (0x3AAC48) is taken apart here as the original reads it:
without the yes or no that is written before the angles. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import struct
import subprocess

from queen_combos import bits, call, host, name_at, now, put, stand_in, text_in, uc, word


def words(at, count):
    return struct.unpack(f"<{count}I", uc.mem_read(at, 4 * count))


def joint_into(at):
    put(at, *now["joint"], 0, 0, 0, bits(1))
    return 1


def takes(what):
    def does():
        now[what] = words(host.arg(1), 3)
        return 0
    return does


for at, does in {0x19E630: lambda: joint_into(host.arg(2)) if name_at(host.arg(1)) == "hand" else 0, 0x5E0A50: lambda: 0, 0x1D9AA8: lambda: joint_into(host.arg(2)),
                 0x1B67C0: takes("place"), 0x1B6690: takes("angles")}.items():
    stand_in(at, does)


class Original:
    def __init__(self):
        make = lambda size: (at := host.allocate(size), uc.mem_write(at, bytes(size)))[0]  # noqa: E731
        self.parts, self.held = [make(0x300) for _ in range(2)], [make(0x1B4) for _ in range(2)]
        self.name, self.numbers = make(8), make(0x40)
        for part, held in zip(self.parts, self.held):
            put(part + 0x30, held)
            put(held + 0xF0, held)
            call(0x1B6314, held + 0xF4, 1, held)
            put(held + 0x104, 1, held)
            for i in range(4):
                put(held + 0x10C + 20 * i, bits(1))  # it is nowhere yet
            put(held + 0x164, 4)
            uc.mem_write(held + 0x1B1, b"\1")

    def do(self, what, *given):
        part, held = self.parts[0], self.held[0]
        if what == "joint":
            now["joint"] = given
            call(0x1734CC, self.held[1] + 0xF4)
        elif what == "links":
            there, numbers = given[0], given[1:]
            call(0x1B2D94, self.name, text_in(host.SCRATCH, b"hand" if there else b"nowhere"))
            raw = struct.pack("<3I", *numbers[:3]) + bytes([numbers[3]]) + struct.pack("<3I", *numbers[4:7])
            uc.mem_write(self.numbers, raw[:24])
            call(0x3AA630, part, self.parts[1], self.name, 0, self.numbers, self.numbers + 12)
        elif what == "unlinks":
            call(0x3AAD80, part)
        elif what == "puts":
            put(self.numbers, *given)
            call(0x1733B0, held, self.numbers)
            call(0x173384, held, self.numbers + 12)
        elif what == "is":
            uc.mem_write(held + 0xE0, bytes(given))
        return [f"at {' '.join(f'{each:x}' for each in (*now['place'], *now['angles']))} hangs {int(word(part + 0x2DC) != 0)}{int(word(held + 0xF4) != 0)}"]


def requests(rng):
    a = rng.choice
    u = lambda low, high: bits(rng.uniform(low, high))  # noqa: E731
    yield "is", 1, 1
    yield "puts", *[0] * 6
    for i in range(6000):
        what = "joint" if not i else a(("joint", "joint", "joint", "links", "links", "unlinks", "puts", "puts", "is"))
        if what == "joint":
            yield what, *(u(-900, 900) if i % 4 == 3 else u(-1, 1) for i in range(12))
        elif what == "links":
            angles = struct.pack("<3f", *(rng.uniform(-3, 3) for _ in range(3))) + bytes([rng.randrange(256)])   # as they are read
            yield what, a((0, 1, 1, 1, 1)), *(u(-200, 200) for _ in range(3)), angles[0], *struct.unpack("<3I", angles[1:])
        elif what == "puts":
            yield what, *(u(-900, 900) for _ in range(3)), *(u(-3, 3) for _ in range(3))
        elif what == "is":
            yield what, a((0, 1, 1, 1)), a((0, 1, 1, 1))
        else:
            yield (what,)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, found, before = Original(), collections.Counter(), collections.Counter(), []
    now.update(place=(0, 0, 0), angles=(0, 0, 0))
    for what, *given in requests(random.Random("hung_model")):
        line = " ".join([what, *(f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said, wanted = [ours.stdout.readline().rstrip("\n")], original.do(what, *given)
        before = [*before[-3:], line]
        if said != wanted:
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}:\n  the original: {wanted}\n  ours:         {said}")
        asked[what] += 1
        found[f"{what} {wanted[0][-2:]}"] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    if rare := [each for each in ("joint 11", "links 11", "links 00", "unlinks 00", "puts 11", "puts 00") if found[each] < 50]:
        raise SystemExit(f"hardly any case of {rare}")
    print(", ".join(f"{n} {what}" for what, n in asked.items()))


if __name__ == "__main__":
    main()
