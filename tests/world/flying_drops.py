#!/usr/bin/env python3
"""A drop flies out, ours (src/game/world/flying_drops.h) against the original's: where from (0x546D20 with 0x5468AC; 0x546738 and 0x54654C from a place that is given), what is kept of it in one of the 40 places
(0x3C8EEC, 0x59CDBC, made at 0x1377A0), and that all go with the level (0x14DF28). Drawn places, turns, joints and colliders, NaN among them, until every place is used. All that the places keep is compared bit by bit,
with how many its creatures' group counts. A joint's matrix is never NaN: whether our angles_of() is right for one isn't checked here.

Stood in for: the kinds of drops without their pictures (0x13C9F8, 0x1337E8), the groups of pictures (0x1C8ED8), who plays (0x1A5654), the parts and entities by name (0x1E9878, 0x1EB828, 0x1C5E0C) and where a joint is
(0x19DFBC). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402, F401
from life import bits, byte, guest, room, uc, word  # noqa: E402

S = [getattr(guest.arm, f"UC_ARM_REG_S{i}") for i in range(5)]
STACK = guest.STACK_TOP - 64
OTHER = guest.RETURN + 0x970
KINDS = {1: 2, 2: 3, 3: 6, 4: 7, 5: 8, 6: 4, 7: 5}   # which of the ten in the object, by our number
NAMES = {0x7081F8: b"DROP", 0x708D7C: b"SPAWNPOINT", 0x708D70: b"SPAWNGROUP"}
found, now = collections.Counter(), {}
# What Samus has: her energy and Aeion, the three kinds of missiles and bombs with the most of each, and how often the menus were told. Drops that only fly out leave it alone.
hers = dict(life=bits(-1), items=[0] * 6, told=0, aeion=lambda: bits(-1))


def joint():
    if now["joint"]:
        guest.put(guest.arg(2), *now["joint"])
    return int(bool(now["joint"]))


for at, its in {0x13C9F8: lambda: guest.arg(0), 0x1337E8: lambda: 0, 0x1C8ED8: lambda: now["pictures"], 0x1A5654: lambda: now["player"], 0x1E9878: lambda: now[guest.said(guest.arg(1))], 0x1EB828: lambda: 1,
                0x1C5E0C: lambda: now["point"], 0x19DFBC: joint, OTHER: lambda: now["other"]}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def signed(at):
    return (word(at) ^ 0x80000000) - 0x80000000


class Original:
    def __init__(self, amounts):
        guest.begin()
        for at, name in NAMES.items():
            guest.new_name(at, name)
        guest.put(0x76F2A4, room(0x94))
        now.update(pictures=room(0x20), player=0)
        self.holds = room(0x3318)
        guest.call(0x1377A0, self.holds)
        guest.put(0x76F2AC, self.holds)
        self.kinds = {}
        for kind, which in KINDS.items():
            self.kinds[kind] = its = self.holds + 0x1BC8 + 0x254 * which
            guest.put(its, 0x6E06D0, 0, kind, OTHER, 0)
            guest.put(its + 0x240, 0, 0, 0)
            guest.put(its + 0x250, amounts[kind - 1])
        self.entity, self.player, self.moves, self.settings = room(0x1C8), room(0x1C8), room(0x420), room(0xD4)
        table, part, point, self.group, group_entity, handle, name = room(0x140), room(0xB4), room(0x9C), room(0x1D8), room(0x1C8), room(0x10), room(4)
        guest.put(table + 0xFC, OTHER)
        guest.put(self.moves, table, 0, self.entity)
        guest.put(part + 0x28, self.settings)
        guest.put(handle, 0, 1, group_entity)
        guest.put(point + 0x38, handle)
        guest.new_name(name, b"some")
        self.some, self.part = word(name), part
        now.update(DROP=0, SPAWNPOINT=point, SPAWNGROUP=self.group)
        self.empty = room(4)
        guest.new_name(self.empty, b"")

    def around(self, how, place, angles, player, joint_at, colliders, offset_of_all):
        """how, bits: 1 there is a target, 2 it moves, 4 its action's or usual collider is there, 8 the other one is, 16 the collider has a shape, 32 it has a model, 64 that has the joint, 128 a DROP part, 256 a group."""
        it = self.entity
        guest.put(it + 0x70, place[0]), guest.put(it + 0x80, place[1]), guest.put(it + 0x90, place[2])
        guest.put(it + 0xFC, *place)
        guest.put(it + 0xA4, *angles)
        guest.put(it + 0xBC, 7)
        guest.put(self.player + 0x90, player)
        now["player"] = self.player if how & 1 else it
        guest.put(it + 0x158, self.moves if how & 2 else 0)
        made = []
        for i in range(2):
            made.append(collider := room(0x90))
            guest.put(collider + 0x34, *colliders[32 * i:32 * i + 16])
            guest.put(shape := room(0x44), 0x6E74E0, *colliders[32 * i + 16:32 * i + 32])
            guest.put(collider + 0x74, shape if how & 16 else 0)
        guest.put(self.moves + 0x1BC, made[0] if how & 4 else 0, 0)
        now["other"] = made[1] if how & 8 else 0
        guest.put(it + 0x160, room(0x40) if how & 32 else 0)
        now["joint"] = joint_at if how & 64 else None
        now["DROP"] = self.part if how & 128 else 0
        guest.put(self.settings + 0xB0, *offset_of_all)
        now["point"] = self.group if how & 256 else 0
        guest.put(it + 0xE0, self.some)

    def fly(self, what, kind, has_joint, toward, distance, offset, raw_offset, seconds, attracted, at_once, fades, place, angles):
        its, it = self.kinds[kind], self.entity
        vectors = [room(12) for _ in range(5)]
        for at, each in zip(vectors, (toward, offset, raw_offset, place, angles)):
            guest.put(at, *each)
        if what == "fly":
            guest.put(STACK, vectors[1], vectors[2], attracted, at_once, fades)
            uc.reg_write(S[0], distance), uc.reg_write(S[1], seconds)
            guest.call(0x546D20, its, it, vectors[0], self.joint_name(has_joint))
        elif what == "turned":
            guest.put(STACK, fades)
            for register, value in zip(S, (*place, distance, seconds)):
                uc.reg_write(register, value)
            guest.call(0x546738, its, it, vectors[4], vectors[0])
        else:
            guest.put(STACK, fades)
            uc.reg_write(S[0], distance), uc.reg_write(S[1], seconds)
            guest.call(0x54654C, its, it, vectors[3], vectors[0])

    def joint_name(self, has_joint):
        guest.put(at := room(4), self.some)
        return at if has_joint else self.empty

    def lines(self):
        out = [" ".join(f"{each:x}" if i == 1 or i > 3 else str(each) for i, each in enumerate((signed(self.group + 0xBC), word(self.group + 0x98), word(self.holds + 0x3314), hers["told"], hers["life"], *hers["items"], hers["aeion"]())))]
        for i in range(40):
            at = self.holds + 4 + 0xB0 * i
            if byte(at + 0x7D):
                handle = word(at + 0xAC)
                out.append(" ".join(f"{each:x}" for each in (i, word(at + 8), byte(at + 0x50), *guest.words(at + 0x54, 10), byte(at + 0x7C), byte(at + 0x7E), *guest.words(at + 0x80, 7), byte(at + 0x9C), byte(at + 0x9D),
                                                             *guest.words(at + 0xA0, 2), byte(at + 0xA8), int(bool(handle) and word(handle + 8) == self.group))))
        return out


def main():
    rng = random.Random("flying drops")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    a = rng.choice

    def send(what, *given):
        print(what, *(f"{each & 0xFFFFFFFF:x}" for each in given), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    some = lambda most: bits(rng.uniform(-most, most) if rng.random() < 0.99 else math.nan)   # noqa: E731
    three = lambda most: [some(most) for _ in range(3)]                                       # noqa: E731
    for turn in range(12):
        amounts = [bits(rng.uniform(1, 90)) for _ in range(7)]
        theirs = Original(amounts)
        send("new", *amounts)
        for step in range(60):
            if step == 50:
                guest.call(0x14DF28, theirs.holds)
                mine = send("forget")
            else:
                how = sum(1 << i for i, p in enumerate((0.8, 0.7, 0.7, 0.7, 0.8, 0.8, 0.8, 0.6, 0.6)) if rng.random() < p)
                around = (three(3000), three(3), some(50), [bits(rng.uniform(-2, 2)) for _ in range(12)] + [0, 0, 0, bits(1)], [bits(rng.uniform(-9, 9)) for _ in range(64)], three(60) if rng.random() < 0.5 else [0] * 3)
                theirs.around(how, *around)
                send("around", how, *around[0], *around[1], around[2], *around[3], *around[4], *around[5])
                what = a(("fly", "fly", "fly", "turned", "placed"))
                given = (a(list(KINDS)), rng.randrange(2), three(1), some(90), three(20), a(([0] * 3, three(20))), some(1), rng.randrange(2), rng.randrange(2), rng.randrange(2), three(500), three(3))
                theirs.fly(what, *given)
                mine = send(what, *(x for each in given for x in (each if isinstance(each, list) else [each])))
                found[what] += 1
                found["from a joint"] += what == "fly" and given[1] and how & 96 == 96
                found["from a collider"] += what == "fly" and not given[1] and how & 2 and bool(how & 12)
            said = theirs.lines()
            found["all used"] += len(said) == 41
            if mine != said:
                differ = next((pair for pair in zip(said, mine) if pair[0] != pair[1]), (said[-1], mine[-1:]))
                sys.exit(f"turn {turn}, step {step}, {what} with {how:x}: differs\n  theirs {differ[0]}\n  ours   {differ[1]}")
    for each in ("fly", "turned", "placed", "from a joint", "from a collider", "all used"):
        if found[each] < 40:
            sys.exit(f"hardly any case of {each}: {found}")
    print(", ".join(f"{count} {what}" for what, count in sorted(found.items())))


if __name__ == "__main__":
    main()
