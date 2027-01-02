#!/usr/bin/env python3
"""The part of Samus that has the Baby Metroid, ours (src/game/world/baby_creation.cpp) against the original's: how the Baby is made with her (0x42F154), when it is there (0x42F2B8) and how it becomes hers (0x42F524). Compared after
each request: what is called, whether the Baby is on, whose list it is in, whether its model is left out, whether it is put at its goal, and how many of it she has.

Stood in for on both sides: the making of the entity (0x1C8540), her items (0x1C895C, 0x1A9FBC). In the original only: her (0x1A5654), turning an entity (0x1B9B64), a level's list (0x1D7F6C) and what a class is (0x1EB828). Not compared: that
the picture of a loading level has the Baby (src/game/world/baby_creation.h). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from branches import Branches  # noqa: E402
from cutscene_waits import room  # noqa: E402
from sub_areas import arg, put, uc, word  # noqa: E402

S0 = guest.arm.UC_ARM_REG_S0
MAKE, SHOW, SPAWN = (0x42F154, 352), (0x42F2B8, 408), (0x42F524, 212)
found = collections.Counter()
now = None
byte = lambda at: uc.mem_read(at, 1)[0]                                          # noqa: E731
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]            # noqa: E731


def say(line):
    now.said.append(line)
    found[line.split()[0]] += 1
    return 0


def makes():
    assert guest.said(arg(2)) == "babyhatchling"
    say(f"makes {guest.text_at(word(arg(1))).decode()} {byte(arg(3)):x}")
    return now.baby if now.can_make else 0


def amount():
    assert arg(0) == now.items and guest.said(arg(1)) == "ITEM_BABY_HATCHLING"
    uc.reg_write(S0, now.has)
    return 0


def gives():
    assert arg(0) == now.items and arg(1) == guest.hash_of(b"ITEM_BABY_HATCHLING")
    now.has = bits(float(arg(2)))
    return say(f"gives {now.has:x}")


def turns():
    uc.mem_write(arg(0) + 0x1C4, bytes([arg(1)]))
    return 0


def comes_in():
    assert arg(0) == now.level
    put(arg(1) + 0x60, arg(0))
    return 0


STANDS = {0x1C8540: makes, 0x1A5654: lambda: now.her if now.is_there else 0, 0x1C895C: amount, 0x1A9FBC: gives, 0x1B9B64: turns, 0x1D7F6C: comes_in, 0x19B3C4: lambda: 0, 0x20A154: lambda: 0, 0x1EB828: lambda: 1, 0x1378F0: lambda: 1}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS[at])
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def new(self):
        guest.begin()
        self.said, self.is_there, self.can_make, self.has = [], 1, 1, 0
        for at, name in ((0x708744, b"ITEM_BABY_HATCHLING"), (0x725258, b"Baby Hatchling"), (0x72525C, b"babyhatchling")):
            guest.new_name(at, name)
        put(0x706AF4, 0x2E)                                  # as 0x62D000 sets it
        put(0x76F260, room(0x40)), put(0x76F2A0, room(0x1DC))
        self.her, self.items, self.baby, self.part, self.level = room(0x1D0), room(0x40), room(0x1D0), room(0x34), room(0x100)
        self.model, self.held, self.ai = room(0x60), room(0x100), room(0x1900)
        put(self.part + 8, self.her), put(self.her + 0x18C, self.items)
        put(self.baby + 0x160, self.model), put(self.model + 0x30, self.held), put(self.baby + 0x16C, self.ai)
        uc.mem_write(self.baby + 0x120, b"\1"), uc.mem_write(self.baby + 0x1C4, b"\1")

    def do(self, what, *given):
        global now
        now = self
        if what == "new":
            self.new()
        self.said.clear()
        part, baby = self.part, self.baby
        if what == "make":
            self.can_make = given[0]
            guest.call(MAKE[0], part)
            last = word(part + 0x30)
            say(f"made {int(bool(last) and word(last + 8) == baby)}")
        elif what == "is":
            self.is_there, has_items, self.has, in_level, on, waits, inside, left_out, goal = given
            put(self.her + 0x18C, self.items if has_items else 0)
            put(self.her + 0x60, self.level if in_level else 0)
            put(baby + 0x60, self.level if inside else 0)
            for at, value in ((baby + 0x1C4, on), (baby + 0x120, waits), (self.held + 0xDC, left_out), (self.ai + 0x185E, goal)):
                uc.mem_write(at, bytes([value]))
        elif what in ("show", "spawn"):
            guest.call(SHOW[0] if what == "show" else SPAWN[0], part)
            say(f"answers {arg(0)}")
        found["in"] += bool(word(baby + 0x60))
        return [*self.said, f"baby on {byte(baby + 0x1C4)} in {int(word(baby + 0x60) != 0)} left out {byte(self.held + 0xDC)} to its goal {byte(self.ai + 0x185E)}"]


def requests(rng):
    a = rng.choice
    some = lambda often: int(rng.random() < often)                               # noqa: E731
    yield ("new",)
    if some(0.9):
        yield "make", some(0.9)
    for _ in range(rng.randrange(1, 8)):
        if some(0.7):
            yield "is", some(0.9), some(0.9), a((0, bits(1), bits(1), bits(-1), bits(1e-8), 0x80000000, 0x7FC00000)), some(0.8), some(0.4), some(0.7), some(0.5), some(0.5), some(0.5)
        yield (a(("show", "show", "spawn")),)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    rng, original, ways, count, last = random.Random("baby"), Original(), Branches(uc, *((at, at + size) for at, size in (MAKE, SHOW, SPAWN))), 0, []
    for _ in range(2000):
        for line in requests(rng):
            last = [*last, line] if line[0] != "new" else [line]
            wanted, got = original.do(*line), send(*line)
            count += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {last}\n  original {wanted}\n  ours     {got}")
    print(f"{count} requests alike, {ways.check(20, NEVER)} conditions either way, {dict(found)}")


HANDLE, STILL = "the counts of a handle", "the Baby was there a moment before"
NEVER = {(0x42F180, 0x42F198): "the actor files are there", (0x42F1C8, 0x42F280): HANDLE, (0x42F374, 0x42F37C): STILL, (0x42F388, 0x42F394): STILL, (0x42F3C0, 0x42F3D4): STILL,
         (0x42F400, 0x42F41C): "the picture of a loading level is there", (0x42F5BC, 0x42F5D8): "the Baby has its mind"}

if __name__ == "__main__":
    main()
