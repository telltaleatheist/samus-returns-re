#!/usr/bin/env python3
"""What a spawn point makes, ours (src/game/world/spawn_point.cpp) against the original's (0x204514, with 0x20F708): under which name and with which flags, where it is put and how turned, on the ground or not, which scenario it
comes into, the action that it begins with, and what its parts hear, all in its order; then what the point keeps of it. Also the two shapes that a level's list gives a point (0x38A128, 0x38AC48). Actor files that aren't there, creatures
without some of their parts, points with and without a group, and actions that the creature hasn't.

Stood in for on both sides, and noted: the making of the entity (0x1C8540), the ground (0x1F923C), its placing and turning (0x1D73E0, 0x1D7200), what its movement is told (0x1E9714), its actions and the steps of its parts
(0x1E1FF8, 0x1D42CC). The functions of scripts that are asked first aren't there, as on the cartridge (0x20F41C). tests/world/spawns.py has the group, and the points without a limit: one of those that has no group reads through null in the original (0x20F72C). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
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

arm = guest.arm
CODE = {0x204514: 1300, 0x38A128: 500, 0x38AC48: 500}
STEPS, HEARS = 0x5E5A24, 0x389D00                        # two functions of the original that nothing here calls, for the tables of made-up parts
found = collections.Counter()
now = None
byte = lambda at: uc.mem_read(at, 1)[0]                                          # noqa: E731
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]            # noqa: E731
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]            # noqa: E731
s = lambda i: uc.reg_read(getattr(arm, f"UC_ARM_REG_S{i}"))                      # noqa: E731


def say(line):
    now.said.append(line)
    found[line.split()[0]] += 1
    return 0


def three(what, at):
    return say(what + "".join(f" {each:x}" for each in guest.words(at, 3)))


def makes():
    assert word(arg(2)) == word(now.part + 0x30)
    say(f"makes {guest.text_at(word(arg(1))).decode()} {byte(arg(3)):x}")
    return now.makes


def ground():
    three("ground under", arg(1))
    x, y, _ = guest.words(arg(1), 3)
    for i, value in enumerate((x, bits(real(y) - 64), bits(5.0))):
        uc.reg_write(getattr(arm, f"UC_ARM_REG_S{i}"), value)
    return 0


def told():
    assert guest.said(arg(1)) == "MOVEMENT" and byte(arg(1) + 0x30)
    return say(f"tells {guest.said(arg(1) + 4)} {word(word(arg(1) + 8 + 0x14)):x}")


def plays():
    say(f"plays {guest.said(arg(1))} {s(0):x} {arg(2):x}")
    return int(guest.said(arg(1)) != now.missing)


def comes_in():
    if word(arg(1) + 0x60) == 0:
        put(arg(1) + 0x60, arg(0))
    return 0


STANDS = {0x1C8540: makes, 0x1E1ED0: lambda: int(guest.said(arg(1)) != "unknown"), 0x1F923C: ground, 0x1D73E0: lambda: three("put", arg(1)), 0x1D7200: lambda: three("faces", arg(1)), 0x1E9714: told, 0x1E1FF8: plays,
          0x1D42CC: lambda: say(f"model steps {s(0):x} {arg(1)}"), 0x1D7F6C: comes_in, 0x1E9878: lambda: 0, STEPS: lambda: say(f"animation steps {s(0):x}"),
          HEARS: lambda: say(f"AI hears it, made by {guest.said(now.creature + 0xE0)}"), 0x307608: lambda: 1}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS[at])
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def new(self, makes_what, action, on_ground, most, count, died):
        guest.begin()
        self.said, self.missing = [], ""
        for at, name in ((0x70891C, b"MOVEMENT"), (0x708230, b""), (0x708D70, b"SPAWNGROUP"), (0x708C78, b"SCRIPT")):
            guest.new_name(at, name)
        put(0x706AF4, 0x2E)                                  # as 0x62D000 sets it
        put(0x76F260, room(0x40))
        put(0x76F2C0, 0)
        self.it, self.group, self.creature, self.part = room(0x1D0), room(0x1D0), room(0x1D0), room(0xA0)
        self.level, self.of_group, self.animation, self.model, self.ai, table = room(0x10), room(0x10), room(0x60), room(0x60), room(0x60), room(0x180)
        put(table + 0x54, STEPS), put(table + 0x150, HEARS)
        put(self.animation, table), put(self.ai, table)
        guest.new_name(self.it + 0x3C, b"SP"), guest.new_name(self.group + 0x3C, b"SG")
        guest.new_name(self.creature + 0xE0, b"")
        for at, name in ((0x30, makes_what), (0x34, f"SP_{makes_what}"), (0x3C, action), (0x8C, "")):
            guest.new_name(self.part + at, name.encode())
        put(self.part + 8, self.it)
        put(self.part + 0x70, most)
        put(self.part + 0x94, count)
        uc.mem_write(self.part + 0x68, bytes([on_ground]))
        uc.mem_write(self.part + 0x90, bytes([died]))
        put(self.it + 0xBC, 1)
        self.makes = self.creature
        self.shape = room(0x80)
        guest.call(0x1E53EC, self.shape)

    def do(self, what, *given):
        global now
        now = self
        if what == "new":
            self.new(*given)
        self.said.clear()
        it, part, creature = self.it, self.part, self.creature
        if what == "place":
            put(it + 0x70, given[0]), put(it + 0x80, given[1]), put(it + 0x90, given[2])
            put(it + 0xA4, *given[3:])
        elif what == "in":
            put(it + 0x60, self.level if given[0] else 0)
            handle = room(0xC)
            put(handle, 0x6E6DEC, 100, self.group)
            put(part + 0x38, handle if given[1] else 0)
            put(self.group + 0x60, self.of_group if given[2] else 0)
        elif what == "has":
            put(creature + 0x15C, self.animation if given[0] else 0)
            put(creature + 0x160, self.model if given[1] else 0)
            put(self.model + 0x30, room(0x100) if given[1] == 2 else 0)
            put(creature + 0x16C, self.ai if given[2] else 0)
            guest.new_name(self.animation + 0x44, given[3].encode())
            self.missing = given[4]
            self.makes = creature if given[5] else 0
        elif what == "make":
            guest.call(0x204514, part)
            made, last, where = arg(0), word(part + 0x98), word(creature + 0x60)
            say(f"made {int(made == creature)} by {guest.said(creature + 0xE0)} count {word(part + 0x94)} last {int(bool(last) and word(last + 8) == creature)} died {byte(part + 0x90)} "
                f"in {'the level' if where == self.level else 'the group' + chr(39) + 's' if where else 'none'}")
        elif what in ("area", "edge"):
            guest.call(0x38A128 if what == "area" else 0x38AC48, part, self.shape)
            its, space = guest.words(part + (0x74 if what == "area" else 0x7C), 2)
            say(f"area layers {word(its + 0x88) & 0xFFFF:x} from the file {byte(its + 0x8A)} in a tree {byte(its + 0x8C)} the shape {int(word(its + 0x74) == self.shape)}")
            if what == "edge":
                say(f"space {guest.said(space)} has it {int(word(its + 0x2C) == space)}")
        return list(self.said)


def requests(rng):
    a = rng.choice
    some = lambda often: int(rng.random() < often)                               # noqa: E731
    actions = ("", "spawn", "relax", "spawnsurprise")
    number = lambda: bits(a((0.0, -1200.5, 431.25, 64.0)))                       # noqa: E731
    yield "new", a(("rat", "bat", "bat", "unknown")), a(actions), some(0.4), a((0, 1, 3)), rng.randrange(3), some(0.5)
    yield "place", number(), number(), number(), 0, bits(a((1.5707964, -1.5707964, 0.0))), 0
    yield "in", some(0.8), some(0.5), some(0.8)
    yield "has", some(0.9), rng.randrange(3), some(0.7), a(actions), a(actions), some(0.9)
    yield ("make",)
    for what in rng.choices(("area", "edge"), k=rng.randrange(4)):           # again: another in its place
        yield (what,)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each or "-" if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    rng, original, ways, count, last = random.Random("makes"), Original(), Branches(uc, *((at, at + size) for at, size in CODE.items())), 0, []
    for _ in range(1500):
        for line in requests(rng):
            last = [*last, line] if line[0] != "new" else [line]
            wanted, got = original.do(*line), send(*line)
            count += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {last}\n  original {wanted}\n  ours     {got}")
    print(dict(sorted(found.items())))
    print(f"{count} requests alike, {ways.check(20, NEVER)} conditions either way")


NAME, ROOM, HANDLE = "the empty name's count of users", "there is room", "the counts of a handle"
NEVER = {0x204580: NAME, 0x20459C: NAME, 0x2045B8: NAME, 0x2045E8: "no function of a script is asked first", (0x2045F8, 0x204614): "the actor files are there", (0x20464C, 0x204668): "the same",
         0x2046B4: "its place is worked out", (0x2048F0, 0x2049B0): HANDLE,
         0x38A154: "a space has what it is given", 0x38A188: NAME, (0x38A1DC, 0x38A244): ROOM, 0x38A2CC: NAME, 0x38AC74: "a space has what it is given", 0x38ACA8: NAME, (0x38ACFC, 0x38AD64): ROOM, 0x38ADEC: NAME}

if __name__ == "__main__":
    main()
