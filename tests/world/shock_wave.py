#!/usr/bin/env python3
"""A wave that runs out from a place or along the floor, ours (src/game/world/shock_wave.h) against the original's: how it is sent (0x36FA54, 0x3C7EBC, 0x2CF3D8), what a step does (0x370108), which way it goes out
(0x36F808, 0x3C7E34), whom it reaches (0x36FFCC, 0x3C7ED8, 0x538CD4, 0x5927BC, 0x213098) and hurts (0x36FBBC, with the Aeion that it takes, 0x3BC088), and how it begins anew (0x36F70C). Places, sizes, sides and what is asked of it are drawn.

Stood in for: classes (0x1EB828), the floor (0x5DE3CC), how it is put somewhere (0x1D73E0), what is deleted (0x1D71EC), who plays (0x1A5654) and her parts, what comes of her abilities (0x305940, which `abilities` has), her flash and a life's own part of a hit. Not in it: how its actor is made (0x36F4A0), which
`arachnus_in_play` sees. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from life import S0, bits, guest, out, room, uc, word  # noqa: E402

SIDES = {1: 0x79AA68, 4: 0x79AAE8, 2: 0x79AAA8}
found, now = collections.Counter(), {}
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]                       # noqa: E731
row = lambda values: " ".join(f"{value:x}" for value in values)                             # noqa: E731
HIT = guest.RETURN + 0x940


def stand_in(at, its):
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def floor():
    (x, y, _), (_, low, _) = guest.words(guest.arg(2), 3), guest.words(guest.arg(3), 3)
    if guest.arg(1) != 1 or not real(low) <= now["floor"] <= real(y):
        return 0
    guest.put(word(uc.reg_read(guest.arm.UC_ARM_REG_SP)) + 8, x, bits(now["floor"]), 0)
    return 1


def put_there():
    for i, value in enumerate(guest.words(guest.arg(1), 3)):
        guest.put(guest.arg(0) + 0x70 + 0x10 * i, value)
    return 0


def hit():
    at, which = guest.arg(1), now["lives"].index(guest.arg(0))
    out.append(f"hits {which} for {word(at + 4):x} by the wave {int(word(at + 8) == now['wave'])}, she has {word(now['her_aeion'] + 0x34):x} {now['off']:x}")
    return now["answers"][which]


def takes():
    value = uc.reg_read(S0)
    guest.put(guest.arg(0) + 0x34, value if real(value) > 0 else 0)
    return 0


def flashes():
    """What is seen of her as she loses Aeion: when, and which way it goes."""
    now["flashes"].append(f"flashes in {uc.reg_read(S0):x} anew {guest.arg(1)} to the {'left' if real(word(guest.arg(2))) < 0 else 'right'}")
    found["flashes"] += 1
    return 0


def disables():
    now["off"] = uc.reg_read(S0)
    return 0


class Original:
    def __init__(self):
        guest.begin()
        for at, its in {0x1EB828: lambda: 1, 0x5DE3CC: floor, 0x1D73E0: put_there, 0x1D71EC: lambda: out.append("goes") or 0, HIT: hit, 0x1A5654: lambda: now["player"],
                        0x144C58: lambda: now["aeion"], 0x270C60: lambda: now["abilities"], 0x168724: takes, 0x305940: disables, 0x266B14: flashes, 0x20F0F0: lambda: 0}.items():
            stand_in(at, its)
        guest.put(guest.GAME + 0x318, scenario := room(0x54C))
        guest.put(scenario + 0x4D8, room(0x10))
        self.entity, self.sender, self.so, self.handle = room(0x1C8), room(0x1C8), room(0xFC), room(0xC)
        guest.put(self.handle, 0, 9, self.sender)
        self.aeion, self.abilities = room(0x3C), room(0xD4)
        now.update(flashes=[], player=0, aeion=0, abilities=0, her_aeion=self.aeion, off=bits(-1))
        now["wave"] = self.entity
        self.waves = []
        for table in (0x6D43A0, 0x6D96D8):
            self.waves.append(at := room(0x158))
            guest.call(0x2CF2F4, at + 0x30)
            guest.put(at, table, 0, self.entity)
            guest.put(at + 0x28, room(0x20))
            guest.put(at + 0x13C, guest.ALLOCATOR, 0x13)
        self.at = self.waves[0]
        guest.call(0x2CF2F4, self.so)
        self.those, now["lives"], now["answers"] = [], [], [0] * 4
        for _ in range(4):
            whom, life, side, moves = room(0x1C8), room(0x100), room(0x48), room(0x100)
            guest.put(whom + 0x194, room(0x108))
            guest.put(life, table := room(0x100))
            guest.put(table + 0x8C, HIT)
            guest.put(side + 8, whom)
            now["lives"].append(life)
            self.those.append((whom, life, side, moves))

    def do(self, what, *given):
        if what == "send":
            self.at, so = self.waves[given[0]], self.so
            guest.call(0x36F70C, self.at)
            reaches_all, side, x, y, z, on_floor, most, wide, tilt, seconds, stays, speed, goes, right, left, damage, has_sender, angle, low, player, aeion, takes_it, taken, disables_it, seconds_off, parts = given[1:]
            now["player"] = self.those[player][0] if player < 4 else 0
            now["aeion"], now["abilities"] = self.aeion if parts & 1 else 0, self.abilities if parts & 2 else 0
            guest.put(self.aeion + 0x34, aeion)
            now["off"], self.had = bits(-1), aeion
            uc.mem_write(so + 0xDC, bytes([takes_it]))
            uc.mem_write(so + 0xE4, bytes([disables_it]))
            guest.put(so + 0xE0, taken)
            guest.put(so + 0xE8, seconds_off)
            uc.mem_write(so + 0x80, bytes([reaches_all]))
            uc.mem_write(so + 0x98, bytes([on_floor]))
            guest.put(so + 8, damage)
            guest.put(so + 0x84, side)
            guest.put(so + 0x8C, x, y, z)
            guest.put(so + 0x9C, most, wide, tilt, seconds, stays)
            guest.put(so + 0xEC, speed, goes, right, left)
            guest.put(so + 0xD0, self.handle if has_sender else 0)
            guest.put(self.sender + 0xA4, 0, angle, 0)
            guest.put(self.sender + 0xBC, 1)
            now["floor"] = real(low)
            guest.call(word(word(self.at) + 0x80), self.at, so)
            out.append(f"sent {row(guest.words(self.at + 0x144, 4))} {row(guest.words(self.at + 0xCC, 5))}")
        elif what == "who":
            lists = {side: [] for side in SIDES}
            for i, (whom, life, side, moves) in enumerate(self.those):
                its_side, x, y, wide, high, middle, has_moves, in_air, now["answers"][i], has_life = given[10 * i:10 * i + 10]
                for at, value in zip((0x70, 0x80, 0x90), (x, y, 0)):
                    guest.put(whom + at, value)
                guest.put(whom + 0xCC, wide, high, bits(50), middle)
                uc.mem_write(moves + 0x81, bytes([in_air]))
                guest.put(whom + 0x148, moves if has_moves else 0)
                guest.put(whom + 0x12C, life if has_life else 0)
                guest.put(side + 0x44, its_side)
                lists[its_side].append(side)
            for side, at in SIDES.items():
                node = 0
                for each in reversed(lists[side]):
                    guest.put(new := room(8), each, node)
                    node = new
                guest.put(at + 8, node)
        elif what == "step":
            uc.reg_write(S0, given[0])
            guest.call(0x370108, self.at)
            if "goes" in out:                                     # once or twice is the same
                out[:] = [each for each in out if each != "goes"] + ["goes"]
            out.append(f"far {row(guest.words(self.at + 0x144, 4))} stays {word(self.at + 0xDC):x} she {word(self.aeion + 0x34):x} {now['off']:x}")
            out.extend(now["flashes"])
            now["flashes"].clear()
            found["has"] += word(self.aeion + 0x34) != self.had
            found["no"] += now["off"] != bits(-1)
            now["off"] = bits(-1)                         # for a second time to be seen
        out.append(f"at {row(word(self.entity + each) for each in (0x70, 0x80))}")
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a, u, all_around = rng.choice, rng.uniform, bits(2 * math.pi)
    for _ in range(2500):
        x, y = u(-500, 500), u(-300, 300)
        yield ("send", a((0, 1, 1)), int(rng.random() < 0.1), a((1, 1, 1, 7, 4, 2, 5)), bits(x), bits(y), 0, a((0, 1)), bits(a((325, 500, 100, 0))), a((all_around, all_around, bits(0.5), bits(1.2), bits(2.5))),
               bits(a((0, 0, 0.4, -0.4, 1.5))), bits(a((0, 0.3, 0.4, 0.05))), bits(a((0, 0, 0.1, -1))), bits(a((0, 0, 900))), bits(a((1, -1))), bits(x + a((60, 300, 5000))), bits(x - a((60, 300, 5000))),
               bits(a((50, 50, 50, 0))), int(rng.random() < 0.9), bits(a((1.4, -1.4, 0))), bits(y - a((0, 20, 90, 1400, 1600))),
               a((0, 1, 2, 4)), bits(a((0, 300, 1000))), a((0, 1)), bits(a((-1, 0, 100, 400))), a((0, 1)), bits(a((0, 5))), a((3, 3, 3, 1, 2)))
        whose = []
        for _ in range(4):
            whose += [a((1, 1, 1, 4, 2)), bits(x + a((0, 40, 120, 250, 400, 600)) * a((1, -1)) + u(-9, 9)), bits(y + a((0, 0, 0, 30, -40, 49, 51, -51, -90))), bits(u(20, 120)), bits(u(60, 200)), bits(u(0, 90)),
                      int(rng.random() < 0.9), int(rng.random() < 0.15), a((0, 1, 1, 7)), int(rng.random() < 0.95)]
        yield ("who", *whose)
        for _ in range(rng.randrange(1, 6)):
            yield "step", bits(a((1 / 30, 0.1, 0.2)))


def alike(theirs, ours):
    """To the bit, but for how high it is: our floor is one that is searched for, theirs is a number."""
    if theirs[:-1] != ours[:-1] or len(theirs) != len(ours):
        return False
    (_, x, y), (_, our_x, our_y) = theirs[-1].split(), ours[-1].split()
    return x == our_x and abs(real(int(y, 16)) - real(int(our_y, 16))) < 0.001


def main():
    rng = random.Random("shock_wave")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    theirs, count = Original(), 0
    for line in requests(rng):
        wanted, got = theirs.do(*line), []
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        while (its := ours.stdout.readline()) not in (".\n", ""):
            got.append(its.rstrip("\n"))
        count += 1
        found.update(each.split()[0] for each in wanted)
        if not alike(wanted, got):
            raise SystemExit(f"request {count}: {line}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    if min(found["hits"], found["goes"]) < 200 or min(found["has"], found["no"]) < 30 or found["flashes"] < 30:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} requests alike; it hit someone {found['hits']} times and went {found['goes']} times, took Aeion {found['has']} times and the abilities {found['no']} times")


if __name__ == "__main__":
    main()
