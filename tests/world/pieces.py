#!/usr/bin/env python3
"""How pieces of ice fly off and fall, ours (src/game/world/fake_physics_movement.h) against the original's: made (0x380680, 0x3811D0), begun anew (0x380F40, 0x3806C8), its steps (0x345E24, 0x38079C with 0x344458,
0x381008, 0x38112C, 0x380FF8), and what a frozen creature goes to (0x26D768). Drawn numbers, NaN among them; after each call all that is kept is compared bit by bit. In half of the turns it meets things, as nothing in the
game does: what 0x381008 answers is drawn then.

Stood in for: the next random number (0x103580), the store of the chain of forces, what deletes the piece (0x18002C), and for 0x26D768 the piece out of the store (0x1C8540, which begins it anew: a random number), the scenario
that it goes into (0x1D7F6C), its class (0x1EB828) and the joint (0x1BD000: none). Which of the model's shapes is seen (0x3AB28C, 0x3AB26C) is said.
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
import life as base  # noqa: E402
from life import bits, byte, guest, room, uc, word  # noqa: E402

MAKES, FREES, MEETS = (guest.RETURN + at for at in (0x910, 0x920, 0x930))
S0 = guest.arm.UC_ARM_REG_S0
NUMBERS = (0x17C, 0x198, 0x19C, 0x1A0, 0x1A4, 0x1AC, *range(0x1B0, 0x1CC, 4), 0x1CC, 0x1D0, 0x1D4, 0x1DC, 0x1E0, 0x1E4, 0x1EC, 0x1F0, 0x1F4, *range(0x1F8, 0x21C, 4), 0x220, 0x224)
SWITCHES = (0x179, 0x1A8, 0x1D8, 0x1D9, 0x1DA, 0x1DB, 0x1E8, 0x21C, 0x21D)
found, now = collections.Counter(), {}


def draws():
    now["seed"] = (now["seed"] * 1103515245 + 12345) & 0x7FFFFFFF
    return now["seed"]


def meets():
    if not now["meets"]:
        return 0
    guest.put(guest.arg(1), *now["meets"][:3])
    guest.put(guest.arg(2), *now["meets"][3:])
    return 1


def taken():
    draws()
    now["taken"] += 1
    return now["made"][now["taken"] - 1]


for at, its in {0x103580: draws, MAKES: lambda: room(0x10), FREES: lambda: 0, MEETS: meets, 0x18002C: lambda: uc.mem_write(guest.arg(1) + 0x40, b"\1") or 0, 0x1C8540: taken, 0x1D7F6C: lambda: 0,
                0x1EB828: lambda: 1, 0x1BD000: lambda: 0, 0x3AB26C: lambda: shape("hides"), 0x3AB28C: lambda: shape("shows"), 0x18F964: lambda: now["store"]}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def shape(how):
    now["said"].append(f"{how} {guest.said(guest.arg(1))}")
    return 0


def piece():
    entity, at = room(0x1C8), room(0x22C)
    for i in range(3):
        guest.put(entity + 0x64 + 0x14 * i, bits(1))
        guest.put(entity + 0xB0 + 4 * i, bits(1))
    guest.put(entity + 0xBC, 7)
    guest.put(entity + 0x148, at)
    guest.put(entity + 0x160, room(0x100))
    return entity


class Original:
    def __init__(self, own):
        guest.begin()
        guest.put(0x76F314, guest.GAME)
        guest.put(0x799D60 + 4, 0x799DEC)
        guest.put(0x799DEC + 4, 0x799BBC)
        guest.put(0x76F260, room(0x70))
        guest.put(0x1D71FC, 0x76F218)
        now["store"] = room(4)
        guest.put(now["store"], table := room(0x40))
        guest.put(table + 0x20, MAKES, FREES)
        self.entity = piece()
        guest.call(0x380680, 0)
        self.at = uc.reg_read(guest.R[0])
        guest.put(self.entity + 0x148, self.at)
        guest.put(self.at + 8, self.entity)
        guest.put(self.at + 0x28, settings := room(0x38))
        guest.put(self.at + 0x144, settings)
        if not own:
            table = room(0x140)
            uc.mem_write(table, bytes(uc.mem_read(word(self.at), 0x140)))
            guest.put(table + 0xFC, MEETS)
            guest.put(self.at, table)

    def do(self, what, given):
        if what == "renew":
            guest.call(0x380F40, self.at)
        elif what == "numbers":
            for at, each in zip(NUMBERS, given):
                guest.put(self.at + at, each)
            for at, each in zip(SWITCHES, given[len(NUMBERS):]):
                uc.mem_write(self.at + at, bytes([each]))
        elif what == "stands":
            for i in range(3):
                guest.put(self.entity + 0x70 + 0x10 * i, given[i])
            guest.put(self.entity + 0xA4, *given[3:6])
            guest.put(self.entity + 0xBC, 3)
            guest.put(self.entity + 0xC0, given[6])
        elif what == "step":
            now["meets"] = given[2:] if given[1] else None
            uc.reg_write(S0, given[0])
            guest.call(0x345E24, self.at)
        elif what == "pieces":
            seed, now["taken"], now["made"], now["said"] = now["seed"], 0, [], []
            for i in (0, 1, 2, 3):
                guest.new_name(0x705144 + 4 * i, f"OB_TrozoCarne0{(1, 3, 5, 6)[i]}".encode())
            for _ in range(5):
                guest.call(0x380680, 0)
                now["made"].append(one := piece())
                guest.put(one + 0x148, uc.reg_read(guest.R[0]))
            now["seed"] = seed
            guest.put(least := room(12), *given[3:6])
            guest.put(most := room(12), *given[6:9])
            for i in range(3):
                guest.put(self.entity + 0x70 + 0x10 * i, given[i])
            guest.new_name(name := room(4), b"ice_casquery")
            guest.put(guest.STACK_TOP - 64, least, most)
            guest.call(0x26D768, 0, self.entity, name, 5)
            made = [self.shows("piece", *([word(one + at) for at in (0x70, 0x80, 0x90)] + [word(word(one + 0x148) + at) for at in (0x1BC, 0x1C0, 0x1C4, 0x220, 0x1D0, 0x1CC, 0x1EC, 0x1F0, 0x1F4)])) for one in now["made"]]
            return [line for i in range(5) for line in (*sorted(now["said"][4 * i:4 * i + 4], key=lambda it: it.split()[1]), made[i])]   # in which order makes no difference
        return []

    @staticmethod
    def shows(what, *all_):
        return " ".join([what, *(f"{each:x}" for each in all_)])

    def lines(self):
        at, entity = self.at, self.entity
        if not word(entity + 0xBC) & 1:
            raise SystemExit("the original's angles aren't known")
        return [self.shows("numbers", *(word(at + each) for each in NUMBERS)), self.shows("switches", *(byte(at + each) for each in SWITCHES)), self.shows("real", *guest.words(at + 0x90, 4), *guest.words(at + 0x68, 6)),
                self.shows("at", *(word(entity + 0x70 + 0x10 * i) for i in range(3)), *guest.words(entity + 0xA4, 3), word(entity + 0xC0), byte(entity + 0x40)), self.shows("drew", now["seed"])]


def main():
    rng = random.Random("pieces")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    a = rng.choice
    some = lambda *of: bits(a(of) if rng.random() < 0.97 else math.nan)   # noqa: E731

    def send(what, given):
        print(what, *(f"{each:x}" for each in given), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def numbers():
        r = rng.uniform
        three = lambda most: [some(r(-most, most), 0) for _ in range(3)]   # noqa: E731
        return [some(0, 0, 0.05, -1), some(1, 1, 0.5), *([some(0), some(-1500, -800), some(0)]), some(50, 50, 10), *three(1500), *three(3000), some(-1, -1, 0, 500, 2000), some(0.5, 0.6, 2), a((5, 1, 0, 2, 7)), a((0, 0, 1, 3)),
                *three(3), *three(6), *three(1), *three(3), *three(0.3), some(0, 0, 0.1, 2), some(0), *(int(rng.random() < p) for p in (0.95, 0.9, 0.7, 0.7, 0.7, 0.7, 0.3, 0.3, 0.8))]

    for turn in range(700):
        own = turn % 2 == 0
        now.update(seed=rng.getrandbits(31), meets=None)
        first = now["seed"]
        theirs = Original(own)
        if (mine := send("new", [int(own), first])) != (said := theirs.lines()):
            sys.exit(f"turn {turn}: made differently\n  theirs {said}\n  ours   {mine}")
        steps = [("pieces", [bits(rng.uniform(-9000, 9000)) for _ in range(3)] + [some(-1200, -5), some(-100), some(-100), some(1200, 5), some(1200), some(3000)])] if turn % 7 == 0 else []
        steps += [("stands", [some(rng.uniform(-9000, 9000)) for _ in range(3)] + [some(rng.uniform(-3, 3)) for _ in range(3)] + [bits(a((0, 4, 25)))]), ("numbers", numbers())]
        for _ in range(25):
            normal = a(((0, 1, 0), (0, 1, 0), (1, 0, 0), (0.6, 0.8, 0), (0.59, 0.81, 0), (0, 0, 1)))
            steps.append(("step", [some(1 / 30, 1 / 30, 1 / 60, 0), int(not own and rng.random() < 0.5), *(some(rng.uniform(-900, 900)) for _ in range(3)), *(some(each) for each in normal)]))
        steps.insert(rng.randrange(12, 25), ("renew", []))
        for step in steps:
            before, more = said, theirs.do(*step)
            mine, said = send(*step), theirs.lines()
            if mine != more + said:
                sys.exit(f"turn {turn}, {step}: differs\n  before {before}\n  theirs {more + said}\n  ours   {mine}")
            found[step[0]] += 1
            met, was = step[0] == "step" and step[1][1], before[1].split()
            found["pieces made"] += len(more) // 5
            found["meetings"] += bool(met) and before[4] != said[4]
            found["ends"] += step[0] == "step" and said[3].endswith(" 1") and not before[3].endswith(" 1")
            found["at rest"] += step[0] == "step" and was[1] == "1" and said[1].split()[1] == "0"
            found["lies"] += step[0] == "step" and said[3].split()[7] == f"{bits(4):x}" != before[3].split()[7]
            found["looks along its way"] += step[0] == "step" and was[8] == "1" and said[3].split()[4:7] == said[0].split()[1:][NUMBERS.index(0x204):][:3]
    for each in ("pieces made", "meetings", "ends", "at rest", "lies", "looks along its way"):
        if found[each] < 30:
            sys.exit(f"hardly any case of {each}: {found}")
    print(", ".join(f"{count} {what}" for what, count in found.items()))


if __name__ == "__main__":
    main()
