#!/usr/bin/env python3
"""A spawn group and its points, ours (src/game/world/spawn_group.h, spawn_point.h) against the original's: what a level's list tells them (0x387700, 0x38A608 with
0x3872A8), the group's step (0x388BC0 with 0x387514), its beginning (0x1E2240), Samus coming in (0x3881E0), which points make something then (0x1F35C8, 0x2041A0),
whether one may (0x389D90), and what is noted of it (0x20F708, 0x216BC4). The fields that the code compares are drawn, their borders among them.

Stood in for: making the creature itself (0x204514: here only an entity, which 0x20F708 is then told of), the store of entities (0x1C86B0: it has none, so
0x3300CC isn't asked), whether there is a player (0x1A5654: no) and so whether her collider touches the area (0x1F3480), the level's shapes (0x59DA4C: none, so a group
has no area and the two of a point, 0x38A128 and 0x38AC48, aren't made), whether there is room (points here never ask), which files are Metroids (0x59DB00: none), the
blackboard (nothing here is kept), and who else hears of it (0x203D84, 0x213FA4: nobody). tests/world/spawns_in_play_probe.cpp has most of these.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from sub_areas import uc, word  # noqa: E402

S0, PC = guest.arm.UC_ARM_REG_S0, guest.arm.UC_ARM_REG_PC
SEED, TELLS = 0x101000, 0x50000000
out, found = [], collections.Counter()
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]          # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]                                         # noqa: E731
signed = lambda at: struct.unpack("<i", uc.mem_read(at, 4))[0]                  # noqa: E731


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def handle_of(entity):
    if entity not in handles:
        handles[entity] = room(12)
        guest.put(handles[entity], 0, 1000, entity)
    return handles[entity]


def turned():
    uc.mem_write(guest.arg(0) + 0x1C4, bytes([guest.arg(1)]))
    return 0


handles = {}
for each in (0x1D1240, 0x1D1318, 0x1B3180):             # texts out of a stream, and names that go: here the original's own, or nothing
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x1B3180: lambda: guest.arg(0), 0x19E928: lambda: room(guest.arg(0)), 0x1BEDB4: lambda: room(guest.arg(0)), 0x30490C: lambda: 0,
                0x249974: lambda: 0, 0x59DA4C: lambda: 0, 0x59DB00: lambda: 0, 0x1A5654: lambda: 0, 0x1C86B0: lambda: 0, 0x203D84: lambda: 0, 0x213FA4: lambda: 0,
                0x20A154: lambda: guest.SCENARIO, 0x1BB540: lambda: group.entity if guest.said(guest.arg(1)) == "group" else 0,
                0x1E9878: lambda: group.part if guest.arg(0) == group.entity else 0, 0x1EB828: lambda: guest.arg(0), 0x1EEBD4: lambda: handle_of(guest.arg(0)),
                0x1B9B64: turned, 0x1035B8: lambda: uc.mem_write(guest.arg(0), b"\0") or 0}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


# In place of 0x204514: a new entity, of which 0x20F708 is told by a few instructions of our own.
def make(*_):
    point = guest.arg(0)
    creature = room(0x1C8)
    guest.new_name(creature + 0x3C, b"creature")
    guest.put(point + 0x94, word(point + 0x94) + 1)
    made.append(creature)
    uc.reg_write(guest.R[1], creature)
    uc.reg_write(PC, TELLS)


uc.mem_map(TELLS, 0x1000)                      # push {r4-r6, lr}; r4 = r0; r5 = r1; call 0x20F708; r0 = r5; pop {r4-r6, pc}
guest.put(TELLS, 0xE92D4070, 0xE1A04000, 0xE1A05001, 0xE59FC008, 0xE12FFF3C, 0xE1A00005, 0xE8BD8070, 0x20F708)
uc.hook_add(guest.UC_HOOK_CODE, make, begin=0x204514, end=0x204514)
made = []


class Original:
    def new(self, seed, settings):
        global group
        group = self
        guest.begin()
        handles.clear(), made.clear()
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, guest.SCENARIO)
        guest.new_name(word(0x38B878), b"")        # the empty name that a point begins with
        guest.call(SEED | 1, seed)
        self.entity, self.part, self.points = self.one(b"group", 0x1D8, 0x389598), None, []
        self.part = self.last
        guest.call(0x387700, self.part, self.stream(settings))

    def one(self, name, size, constructor):
        entity, self.last = room(0x1C8), room(size)
        guest.new_name(entity + 0x3C, name)
        guest.put(entity + 0x60, guest.SCENARIO)
        uc.mem_write(entity + 0x1C4, b"\1")
        guest.call(constructor, self.last)
        guest.put(self.last + 8, entity)
        return entity

    def stream(self, data):
        at = room(0x24)
        guest.call(0x1D13D4, at)
        uc.mem_write(filled := room(len(data)), data)
        uc.mem_write(guest.STACK_TOP - 64, bytes(16))
        guest.call(0x1D1378, at, filled, len(data), 1)
        guest.call(0x1D1240, at, 0, 0)
        return at

    def started(self):
        at = room(0x18)                            # the list that it notes the names in
        guest.put(at, 0, 0, 0, 0, guest.ALLOCATOR, 0x13)
        return at

    def do(self, what, *given):
        made.clear()
        answer = None
        if what == "new":
            self.new(*given)
        elif what == "point":
            self.one(given[0].encode(), 0x9C, 0x38B738)
            self.points.append(self.last)
            guest.call(0x38A608, self.last, self.stream(given[1]))
        elif what == "poke":
            for offset, value in zip((0x78, 0x7D, 0xC4, 0x94, 0x98, 0xA0, 0xA8, 0xB4, 0xBC), given):
                uc.mem_write(self.part + offset, bytes([value]) if offset in (0x78, 0x7D, 0xC4) else struct.pack("<I", value))
            guest.put(guest.GAME + 0x1860, given[9])
        elif what == "poke_point":
            point = self.points[given[0]]
            uc.mem_write(point + 0x18, bytes([given[1]]))
            uc.mem_write(word(point + 8) + 0x1C4, bytes([given[2]]))
            uc.mem_write(point + 0x90, bytes([given[3]]))
            guest.put(point + 0x94, given[4])
        elif what == "step":
            uc.reg_write(S0, given[0])
            guest.call(0x388BC0, self.part)
        elif what == "begin":
            guest.call(0x1E2240, self.part, self.started())
        elif what == "comes_in":
            guest.call(0x3881E0, self.part, 1)
        elif what == "may_make":
            uc.reg_write(S0, given[1])
            guest.call(0x389D90, self.points[given[0]])
            answer = uc.reg_read(guest.R[0]) & 0xFF
        said = [f"made by {guest.said(each + 0xE0)}" for each in made]
        if answer is not None:
            said.append(f"answers {answer}")
        g, points = self.part, word(self.part + 0x30)
        x, i, b = lambda at: f"{word(at):x}", signed, byte
        said.append(" ".join(map(str, ("group", *(b(g + at) for at in (0x78, 0x79, 0x7A, 0x7B, 0x7C, 0x7D)), *(x(g + at) for at in (0x94, 0x98, 0x9C, 0xA0)),
                                       *(i(g + at) for at in (0xA4, 0xA8, 0xAC, 0xB0, 0xB4)), b(g + 0xB8), i(g + 0xBC), b(g + 0xC4), f"'{guest.said(g + 0xC8)}'", i(g + 0x4C)))))
        for p in (word(points + 4 * n) for n in range(word(g + 0x34))):
            said.append(f"point {guest.said(word(p + 8) + 0x3C)} {guest.said(p + 0x30)} '{guest.said(p + 0x3C)}' '{guest.text_at(word(p + 0x54)).decode()}' {b(p + 0x68)} {b(p + 0x69)} "
                        f"{x(p + 0x6C)} {i(p + 0x70)} '{guest.said(p + 0x84)}' {b(p + 0x88)} {guest.said(p + 0x8C)} {b(p + 0x90)} {i(p + 0x94)}")
        return said


LEAST = 0x34000000
PAUSES = tuple(map(bits, (0, 0, 0, 1, 1, 10))) + (LEAST - 1, LEAST, LEAST + 1, 0x80000000, bits(-1))
TIMES = tuple(map(bits, (0, 0, 0.5, 1, 1 - 1 / 60, 10, 20, -1)))
FEW = (0, 0, 0, 1, 1, 2, 3, 0xFFFFFFFF)


def requests(rng):
    a = rng.choice
    text = lambda *all: b"".join(each.encode() + b"\0" for each in all)         # noqa: E731
    parts = [struct.pack("<BBIII", a((0, 1)), a((0, 0, 0, 1)), a(FEW), a(FEW), a(PAUSES)) + text(*[""] * 9), b"\0", bytes([a((0, 1, 1))]), text(a(("", "a shape"))),
             struct.pack("<6f", *[0.0] * 6), b"\1", bytes(8), struct.pack("<I", a(FEW)), text(a(("", "arena"))), bytes([a((0, 1))])]
    parts[3] = text("a shape")
    yield "new", rng.randrange(1 << 31), b"".join(parts[:a((len(parts), len(parts), len(parts), rng.randrange(4, len(parts))))])
    count = a((0, 1, 2, 3, 4, 7))
    alone = [rng.random() < 0.1 for _ in range(count)]                         # without a group; the original reads through null when what one made has died
    for each in range(count):
        parts = [text("none" if alone[each] else "group", a(("", "hornoad", "moheek")), a(("", "relax")), "", a(("", "Scenario.OnIt"))) + bytes([a((0, 1))]), b"\0",
                 struct.pack("<II", a(TIMES), a((0xFFFFFFFF, 0xFFFFFFFF, 0, 1, 2))), text(""), text(""), bytes([a((0, 1, 1, 1)), 0]), text(a(("", "a route")))]
        yield "point", f"point{each}", b"".join(parts[:a((len(parts), len(parts), rng.randrange(1, len(parts))))])
    for _ in range(5):
        yield ("poke", a((0, 1, 1)), a((0, 0, 0, 1)), a((0, 0, 1)), a(TIMES), a(TIMES), a(TIMES + (bits(-1),) * 3), *(a((0, 0, 1, 2, 3)) for _ in range(2)), a((0, 0, 1, 0xFFFFFFFF)),
               a(tuple(map(bits, (0, 1, 5, 10, 11, 30)))))
        for each in range(count):
            if rng.random() < 0.6:
                yield "poke_point", each, a((0, 1, 1, 1, 1)), a((0, 1, 1, 1, 1)), 0 if alone[each] else a((0, 1)), a((0, 0, 1, 2))
        for _ in range(3):
            what = a(("step", "step", "step", "begin", "comes_in", "may_make"))
            if what == "step":
                yield what, a(tuple(map(bits, (1 / 60, 1 / 30, 1))))
            elif what == "may_make" and count:
                yield what, rng.randrange(count), a(TIMES)
            elif what != "may_make":
                yield (what,)


def main():
    rng = random.Random("spawns")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else each.hex() if isinstance(each, bytes) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    theirs, count = Original(), 0
    for _ in range(1200):
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found[line[0], sum(each[:4] == "made" for each in wanted), "answers 1" in wanted] += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in (("step", 0, False), ("step", 1, False), ("step", 3, False), ("begin", 1, False), ("comes_in", 1, False), ("comes_in", 3, False),
                 ("may_make", 0, True), ("may_make", 0, False)):
        if found[case] < 10:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {sum(times * made for (_, made, _), times in found.items())} creatures made")


if __name__ == "__main__":
    main()
