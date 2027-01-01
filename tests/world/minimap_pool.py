#!/usr/bin/env python3
"""A pool that goes down on the map (src/game/minimap/minimap_signs.cpp), ours against the original's (0x509054 with 0x4E7D78), for each of the pools on the maps of the player's dump: after each step
which squares have its color still, or have that of the other pool that takes its place, and what every sign shows. The original has the squares of each step written out;
ours takes them from the map's own squares. So this also says that both come to the same.

The original names ten places where the map has no square. They can't be told on the map, and are left out.
Stood in for: what draws a square (0x1AF310), which is asked when it does. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import struct
import sys

import minimap as base
import minimap_signs as signs
from minimap import Ours, allocate, arg, bits, found, guest, put, said, same, single, uc, word

S0, S1 = guest.arm.UC_ARM_REG_S0, guest.arm.UC_ARM_REG_S1
ONLY, FIRST, SECOND = (f"entity_LE_HazarousPool{each}_enabled" for each in ("", "_001", "_002"))
POOLS = (("s000_surface", ONLY), ("s010_area1", ONLY), ("s028_area2c", ONLY), ("s030_area3", ONLY), ("s040_area4", FIRST), ("s040_area4", SECOND), ("s060_area6", ONLY), ("s070_area7", FIRST),
         ("s070_area7", SECOND), ("s090_area9", ONLY))
colored = {}                          # by square, whether it was poisoned as it was drawn last
there = signs.there


def is_poisoned(square):
    looks, first, second = uc.mem_read(square + 0x1B, 1)[0], *uc.mem_read(there["map"] + 0x2B4, 2)
    return not looks & 3 and bool(looks & 4 and first or looks & 8 and second)


def draws():
    if square := word(arg(0)):
        colored[square] = is_poisoned(square)
    return 0


for address in (0x20FAA0, 0x509054, 0x4EDA44, 0x4EF484):       # the original's own here
    if address in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(address))
        del guest.CALLED[address]
MENU = allocate(0x40)
uc.mem_write(MENU, bytes(0x3C) + b"\1\0\0\0")
for address, its in {0x1AF310: draws, 0x508424: lambda: 1, 0x18CDE0: lambda: MENU, 0x4A8408: lambda: 0}.items():     # that the map is seen, and how it is drawn
    if address not in guest.HOOKS:
        guest.HOOKS[address] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=address, end=address)
    guest.CALLED[address] = its


class Drains(signs.Signs):
    def candidates(self):
        """As it is before: the first pool is there, or only the second still."""
        for name, there_still in ((ONLY, 1), (FIRST, int(self.pool == FIRST)), (SECOND, int(self.pool == SECOND))):
            if name == ONLY or "HazarousPool_0" in self.pool:
                signs.section_of(guest.hash_of(self.level.encode())).set(name, "b", there_still)
                self.ours.send("set", self.level, name, "b", there_still)
        yield from (each for each in super().candidates() if "HazarousPool" not in each[1])

    def state(self, whole):
        head, *rest = self.dump() if whole else (self.states_line(),)
        step = word(self.object + 0x2B8)
        return [f"step {step}", "poisoned" + "".join(f" {i}" for i, each in enumerate(self.squares) if colored[each]), *(each for each in [head, *rest] if each.startswith(("states", "lights")) or each[0].isdigit())]

    def go(self, maps):
        rng = self.rng
        while True:
            for each in self.lights:                     # show() makes the map anew
                uc.mem_write(each + 0x84, b"\0")
            self.show()
            if self.names[word(self.map.object + 0x20C)] == self.level:
                break
        states = bytes(rng.choice((1, 1, 1, 1, 3, 0, 2)) for _ in self.cells)
        self.map.set_states(states)
        for each in maps:
            put(each.object + 0x1EC, int(each is self.map))
        put(self.map.object + 0x154, allocate(12 * 0x400), 0, 0x400, 10), put(self.map.object + 0x210, bits(-1.0))
        menus, holder = allocate(0xF00), allocate(12)
        uc.mem_write(menus, bytes(0xF00)), put(word(0x4EDD98), menus), put(holder, 0, 1, self.object), put(self.map.object + 0x218, holder)
        colored.update({square: is_poisoned(square) for square in self.squares})
        before = dict(colored)
        self.cells_of = [self.cell_of(each) for each in self.squares]
        lasts = single(rng.choice((4.0, 7.0, 7.0, rng.uniform(2, 12))))
        slot = guest.new_name(allocate(4), self.pool.encode())
        if self.pool == ONLY:                            # which is kept as gone by then
            board = signs.section_of(guest.hash_of(self.level.encode()))
            at = next(at for at in guest.rows(board.at + 4, 12) if word(at) == guest.hash_of(ONLY.encode()))
            board.data[word(at + 4)] = 0
            self.ours.send("set", self.level, ONLY, "b", 0)
        guest.call(0x16BF5C, self.object, 1, slot)
        self.ours.send("states", states.hex())
        self.same("as it begins", self.ours.send("pool", self.pool, 0, 0, 0))
        left, steps = lasts, 0
        while left >= 0:
            delta = single(rng.choice((1 / 30, 1 / 30, 1 / 60, 0.1)))
            left = single(left - delta)
            uc.reg_write(S0, bits(left)), uc.reg_write(S1, bits(lasts))
            guest.call(0x509054, self.object, int(left < 0), 0)
            uc.reg_write(S0, bits(delta))
            guest.call(0x4EDA44, self.map.object)
            self.same(f"with {left} of {lasts} s left", self.ours.send("pool", "-", bits(left), bits(lasts), bits(delta)), whole=word(self.object + 0x2B8) != steps or left < 0)
            steps = max(steps, word(self.object + 0x2B8))
        found["pools"] += 1
        found["rows"] += steps
        found["squares that lose the color"] += sum(before[each] and not colored[each] for each in before)
        found["squares that get it"] += sum(colored[each] and not before[each] for each in before)
        found["squares that she doesn't know of"] += sum(before[each] == colored[each] and is_poisoned(each) != colored[each] for each in before)

    def states_line(self):
        return f"states {self.map.states().hex()} poison {uc.mem_read(self.object + 0x2B4, 1)[0]} {uc.mem_read(self.object + 0x2B5, 1)[0]}"

    def same(self, what, got, whole=True):
        """Which of them she knows of: of the others neither shows anything. The signs (`whole`) only where a row changes, as they take long."""
        step, _, rest = got[0].partition(" of ")
        known = {i for i, at in enumerate(self.cells_of) if at and uc.mem_read(at + 4, 1)[0] not in (0, 4, 8)}
        ours = [step, "poisoned" + "".join(f" {each}" for each in rest.split("poisoned")[1].split() if int(each) in known), *(got[1:] if whole else [each for each in got[1:] if each.startswith("states")])]
        theirs = self.state(whole)
        theirs[1] = "poisoned" + "".join(f" {each}" for each in theirs[1].split()[1:] if int(each) in known)
        same(f"{self.pool} of {self.level} goes down, {what}", theirs, ours)

    def cell_of(self, square):
        column, row = uc.mem_read(square + 0x19, 2)
        return next((at for at in self.cells if word(at) == square), None) if column < self.map.columns and row < self.map.rows else None


def main():
    import packs
    rng, ours = random.Random("minimap_pool"), Ours()
    there["elsewhere"] = guest.MEMORY + 0xF00000
    signs.begin()
    dump = packs.RomFs(os.environ["MSR_DUMP"])
    base.files.update({path: dump.read(path) for path in dump.files if path.startswith("gui/minimaps/")})
    maps, _ = base.read_maps("c10_samus")
    ours.read_maps("c10_samus")
    there["map"] = there["elsewhere"]
    there["samus"], there["true"] = allocate(0x200), allocate(0x100)
    put(there["samus"] + 0x18C, there["samus"]), put(there["true"], *(0x18E528,) * 64)
    for each in maps:
        put(each.object + 0xD0, word(each.data + 4))
        guest.call(0x1CBC24, each.object, each.data)
        for i, sign in enumerate(sign for square in guest.rows(each.data + 0x74, 0x1C) for sign in signs.Signs.signs_of(square)):
            put(sign + 0x4C, bits(float(i)), bits(0.0))      # a place of its own, by which its light is known
    for level, pool in POOLS:
        for _ in range(2):
            number = next(i for i, each in enumerate(maps) if level in each.levels)
            its = Drains(rng, ours, maps, number)
            its.level, its.pool = level, pool
            its.go(maps)
    if found["pools"] != 20 or found["rows"] != 2 * (7 + 7 + 7 + 6 + 3 + 3 + 7 + 11 + 20 + 12) or found["squares that get it"] < 50:
        raise SystemExit(f"not all of them: {found}")
    print("alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
