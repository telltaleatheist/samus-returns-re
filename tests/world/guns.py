#!/usr/bin/env python3
"""The guns of Samus's gun part, ours (src/game/world/gun_component.h, src/game/combat/guns.h) against the original's: made by an actor file's call (0x2A874C,
0x2A8368), chosen by name (0x2AD8C8, 0x2AD648, 0x2A9680, 0x2AA838), the strongest one that she has after a reset (0x2A7CAC, 0x2AA184, 0x2AC024, 0x5CC004,
0x27109C), and renewed (0x2A945C). Drawn guns, all of the power beam's class, in drawn groups. After each call the groups, the gun in use and the part's fields
are compared.

Stood in for in the original: the search for a class by its name, the inventory's amounts, the ability at play (none), the scripts that are told, a beam's effects (0x2AF76C, 0x2AF958), and one
secondary gun that she never has, as ours has none. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from sub_areas import uc, word, words  # noqa: E402

RECORDS = 0x78FFFC, 0x78F79C, 0x790214, 0x78FAA4, 0x7994B0      # the power beam's class and those it derives from
CREATE = 0x2AF698
HERS, OTHERS = 1, 2
amounts = {}
asked, found = [""], collections.Counter()
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]
byte = lambda at: uc.mem_read(at, 1)[0]


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def amount():
    uc.reg_write(guest.arm.UC_ARM_REG_S0, bits(amounts.get((guest.arg(0), guest.said(guest.arg(1))), 0)))
    return bits(amounts.get((guest.arg(0), guest.said(guest.arg(1))), 0))


for each in (0x1D1240, 0x1D1318):                       # texts out of a stream: here the original's own
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x19E928: lambda: guest.allocate(guest.arg(0)), 0x1BEDB4: lambda: guest.allocate(guest.arg(0)), 0x1337E8: lambda: 0,
                0x1912A8: lambda: asked.__setitem__(0, guest.text_at(guest.arg(1))) or guest.arg(0), 0x1B28E8: lambda: guest.arg(0),
                0x1E15D8: lambda: RECORDS[0] if asked[0] == b"CPowerBeamGun" else 0, 0x1C895C: amount, 0x271014: lambda: 0, 0x18406C: lambda: 0,
                0x20F0F0: lambda: 0, 0x1300C8: lambda: 0, 0x6B2838: lambda: 0,
                0x2AF76C: lambda: 0, 0x2AF958: lambda: 0}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def __init__(self, has_inventory):
        guest.begin()
        for at in (0x7049F8,):
            guest.new_name(at, b"")
        for record, parent in zip(RECORDS, RECORDS[1:]):
            guest.put(record + 4, parent, CREATE if record == RECORDS[0] else 0)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        self.entity, other, self.inventory, self.others = room(0x200), room(0x200), room(0x64), room(0x64)
        for at, whose in ((0xF0, self.entity), (0xF4, other)):
            guest.put(guest.GAME + at, link := room(0xC))
            guest.put(link + 8, whose)
        guest.put(self.entity + 0x18C, self.inventory if has_inventory else 0)
        guest.put(other + 0x18C, self.others)
        guest.call(0x2A7EF0, 5)
        self.part = uc.reg_read(guest.R[0])
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x28, room(0x80))
        never, table = room(0x15F0), room(0x100)
        guest.put(table, *[guest.RETURN + 0x104] * 0x40)
        guest.put(never, table)
        guest.new_name(never + 0x14, b"never")
        guest.put(never + 0xC, self.entity)
        guest.put(seconds := room(4), never)
        guest.put(self.part + 0x84, seconds, 1, 1)
        amounts.clear()

    def told(self, address, data):
        stream = room(0x24)
        guest.call(0x1D13D4, stream)
        uc.mem_write(filled := room(len(data) + 1), data)
        uc.mem_write(guest.STACK_TOP - 64, bytes(16))
        guest.call(0x1D1378, stream, filled, len(data), 1)
        guest.call(0x1D1240, stream, 0, 0)
        guest.call(address, self.part, stream)

    def has(self, whose, item, amount):
        amounts[self.inventory if whose == HERS else self.others, item] = amount

    def lines(self):
        part, in_use, out = self.part, "none", []
        for g, group in enumerate(guest.rows(part + 0x6C, 0x18)):
            for i, at in enumerate(guest.rows(group, 4)):
                gun = word(at)
                if gun == word(part + 0x9C):
                    in_use = f"{g} {i}"
                out.append(f"gun {g} {guest.said(gun + 0x10)} {guest.said(gun + 0x14) or '-'} {word(gun + 0x18):x} {word(gun + 0x20):x} {byte(gun + 0x15A9)} {' '.join(map(str, words(gun + 0x15AC, 2)))}")
        return [f"part {in_use} {byte(part + 0xA4)} {word(part + 0xA8):x} {byte(part + 0xAC)} {word(part + 0xB0)} {byte(part + 0xC8)} {byte(part + 0xDA)}", *out]


def main():
    rng = random.Random("guns")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*line, file=ours.stdin, flush=True)
        out = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            out.append(its.rstrip("\n"))
        return out

    for turn in range(40):
        has = turn % 4 != 0
        theirs, items = Original(has), ["", "one", "two"]
        send("new", int(has))
        said = theirs.lines()
        names = [f"beam{i}" for i in range(rng.choice((1, 3, 5, 8)))]
        steps = [("add", name, rng.choice(("CPowerBeamGun",) * 9 + ("CNoGun",)), rng.choice(items), rng.choice((0, 0, 0.25, 0.5)), 0 if i == 0 else rng.randrange(3), rng.randrange(4)) for i, name in enumerate(names)]
        steps[0] = steps[0][:2] + ("CPowerBeamGun",) + steps[0][3:]     # the original reads through null without one in the first group
        for g in (1, 2):
            steps.append(("add", f"last{g}", "CPowerBeamGun", "", 0, g, 0))      # and at a group without any
        steps += [rng.choice((("select", rng.choice(names + ["last1", "last2", "nobody"])), ("select", rng.choice(names)), ("has", rng.choice((HERS, OTHERS)), rng.choice(items[1:]), rng.choice((0, 1, -1, 5))),
                              ("reset",), ("reset",), ("renew",), ("fields",))) for _ in range(25)]
        for step in steps:
            what, *given = step
            before = said
            if what == "add":
                name, kind, item, between, group, rank = given
                texts = b"".join(each.encode() + b"\0" for each in (item, "burst", "charge", "", "", "sound"))
                theirs.told(0x2A874C, name.encode() + b"\0" + kind.encode() + b"\0third\0" + struct.pack("<f", between) + texts + struct.pack("<2i", group, rank))
                mine = send("add", name, kind, item or "-", f"{bits(between):x}", group, rank)
            elif what == "select":
                theirs.told(0x2AD8C8, given[0].encode() + b"\0\1")
                mine = send("select", given[0])
            elif what == "has":
                theirs.has(*given)
                mine = send("has", *given)
            elif what == "reset":
                guest.call(0x2A7CAC, theirs.part)
                mine = send("reset")
            elif what == "renew":
                guest.call(0x2A945C, theirs.part)
                mine = send("renew")
            else:
                uc.mem_write(theirs.part + 0xA8, struct.pack("<f", 0.5))
                uc.mem_write(theirs.part + 0xDA, b"\1")
                mine = send("fields")
            said = theirs.lines()
            if mine != said:
                sys.exit(f"turn {turn}, {step}: differs\n  before " + "\n         ".join(before) + "\n  theirs " + "\n         ".join(said) + "\n  ours   " + "\n         ".join(mine))
            found[what] += 1
            if what != "has":
                found[what + " that changes something"] += said != before
            found["other guns made the first of their group"] += what == "reset" and [each.split()[2] for each in said[1:]] != [each.split()[2] for each in before[1:]]
    if min(found.values()) < 5:
        sys.exit(f"too few of a kind: {dict(found)}")
    print(", ".join(f"{count} {what}" for what, count in found.items()))


main()
