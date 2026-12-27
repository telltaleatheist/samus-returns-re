#!/usr/bin/env python3
"""What is seen of the drops, ours (src/game/world/drop_looks.cpp) against the original's: the two groups of pictures, the strips and the movements made at the program's start (0x12355C, 0x1374B4, 0x1375C8, 0x13662C), and the
pictures that a drop takes as it flies out, with their random numbers (0x3C8EEC, 0x3C812C), until none is left; that they go with it, blink, grow, fade and move with it (0x178968, 0x1572E4, 0x1572A8, 0x1571F8, 0x1570F8);
and their steps (0x3A8108). Bit by bit.

The word that 0x1374B4 leaves unset is 0 here, as ours has it (docs/fixes.md). Stood in for: as in picture_pool.py. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import subprocess
import sys

import picture_pool as pool
from life import bits, byte, guest, room, uc, word

NAMES = {0x708230: b"", 0x707D74: b"ADN", 0x7087D8: b"LIFE", 0x7087DC: b"LIFEBIG", 0x7088F8: b"MISSILE", 0x708AE8: b"POWERBOMB", 0x708D8C: b"SPECIALENERGY", 0x708D90: b"SPECIALENERGYBIG",
         0x708E20: b"SUPERMISSILE", 0x7081F8: b"DROP", 0x708D7C: b"SPAWNPOINT", 0x708D70: b"SPAWNGROUP"}
KINDS = {1: 2, 2: 3, 3: 6, 4: 7, 5: 8, 6: 4, 7: 5}   # which of the ten in the object, by our number
PLACES, DROP = 40, 0xB0
for at, its in {0x12BD28: lambda: guest.arg(0), 0x5497AC: lambda: guest.arg(0), 0x5962A8: lambda: guest.arg(0), 0x1C8C10: lambda: 0}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original(pool.Original):
    def __init__(self):
        super().__init__()
        for at, name in NAMES.items():
            guest.new_name(at, name)
        guest.call(0x6666D4)                                   # the names of this file, by its static constructor
        self.holds = room(0x3318)
        guest.call(0x1377A0, self.holds)
        guest.put(0x76F2AC, self.holds)
        self.entity = room(0x1C8)

    def groups(self, every):
        out = []
        for number in guest.words(self.holds + 0x1B84, 2)[::-1]:
            guest.call(0x1C8ED8, self.pool, number)
            group = uc.reg_read(guest.R[0])
            count, first = guest.words(group + 4, 2)
            out += [number, byte(group + 0x14), byte(word(group + 0xC) + 0xE1)]
            for i in range(count):
                at = first + pool.PICTURE * i
                if not every and not byte(at + 0x14):
                    continue
                strip, movement, drawn = word(at + 0x2C), word(at + 0x4C), word(at + 0xC)
                out += [i, guest.texts[word(strip)].decode() if strip else "-", str(word(movement + 0xC)) if movement else "-", byte(at + 0x15), *guest.words(at + 0x18, 3), byte(at + 0x24), word(at + 0x30), word(at + 0x38),
                        *guest.words(at + 0x54, 2), word(at + 0x68), byte(at + 0x6C), word(at + 0x70), byte(at + 0x7C), *guest.words(at + 0x98, 8), word(at + 0xBC), *guest.words(drawn, 7), *uc.mem_read(drawn + 0x1C, 5)]
        return out

    def drawn(self):
        guest.call(0x103580 | 1)
        return uc.reg_read(guest.R[0])

    def movement(self, bank):
        at = self.found(0x5BC298, bank, b"relax")
        count = [word(at + 0xC), word(at + 0x24), word(at + 0x3C), word(at + 0x54)]
        return [byte(at + 4), *count, *guest.words(word(at + 8), 3 * count[0]), *guest.words(word(at + 0x20), count[1]), *uc.mem_read(word(at + 0x38), count[2]), *(guest.words(word(at + 0x50), count[3]) if count[3] else ())]

    def found(self, address, bank, name):
        first, second = room(4), room(4)
        guest.call(address, self.pool, guest.new_name(first, bank), guest.new_name(second, name))
        return uc.reg_read(guest.R[0])

    def do(self, what, *given):
        out = getattr(self, "do_" + what)(*given)
        return " ".join(each if isinstance(each, str) else f"{each:x}" for each in out)

    def do_looks(self, seed):
        guest.call(0x101000 | 1, seed)
        uc.mem_write(guest.STACK_TOP - 0x1000, bytes(0x1000))
        guest.call(0x12355C, self.holds)
        out = []
        for number in guest.words(self.holds + 0x1B84, 2)[::-1]:
            guest.call(0x1C8ED8, self.pool, number)
            held = word(uc.reg_read(guest.R[0]) + 0xC)
            out += [*self.item(held), *guest.words(word(held + 0xEC) + 0x2E4, 4)]
        out += self.groups(True)
        for bank in (b"Spin", b"Scl", b"Sclfadein", b"SpinScl"):
            out += self.movement(bank)
        return [*out, self.drawn()]

    def do_has(self, bank, name):
        at = self.found(0x1D85EC, bank.encode(), name.encode())
        return [*guest.words(at + 4, 3), byte(at + 0x10), *guest.words(at + 0x14, 3)] if at else []

    def do_fly(self, kind, *rest):
        toward, (distance, seconds), at = rest[:3], rest[3:5], rest[5:]
        guest.put(way := room(12), *toward), guest.put(place := room(12), *at)
        guest.put(guest.STACK_TOP - 64, 0)
        pool.real(distance, seconds)
        guest.call(0x54654C, self.holds + 0x1BC8 + 0x254 * KINDS[kind], self.entity, place, way)
        return [*self.groups(False), self.drawn()]

    def do_drop(self, which, how, *given):
        at = self.holds + 4 + DROP * which
        if how < 2:
            guest.call((0x178968, 0x1572E4)[how], at, *given)
        elif how < 4:
            pool.real(*given)
            guest.call((0x1572A8, 0x1571F8)[how - 2], at)
        else:
            guest.put(place := room(12), *given)
            guest.call(0x1570F8, at, place)
        return [byte(at + 0x7D), byte(at + 0x7E), *guest.words(at + 0x84, 3), *guest.words(at + 0xA0, 2), word(at + 0x4C)]

    def do_all(self, delta):
        pool.real(delta)
        guest.call(0x3A8108, self.pool)
        return self.groups(False)


def main():
    rng = random.Random("drop looks")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    theirs, asked = Original(), []

    def ask(what, *given):
        asked.append(" ".join([what, *(each if isinstance(each, str) else f"{each:x}" for each in given)]))
        print(asked[-1], file=ours.stdin, flush=True)
        mine, expected = ours.stdout.readline().split(), theirs.do(what, *given).split()
        if mine != expected:
            where = next((i for i, (x, y) in enumerate(zip(mine, expected)) if x != y), min(len(mine), len(expected)))
            sys.exit(f"{asked[-6:]}\ndiffers at word {where} of {len(expected)}: theirs {expected[where:where + 9]}, ours {mine[where:where + 9]}")
        return expected

    ask("looks", 1)
    for bank, names in {"LIFE": ("Life0", "Life1", "Life2"), "LIFEBIG": ("LifeBig0", "LifeBig1", "LifeBig2", "LifeBig3"), "MISSILE": ("Missile0", "Missile1"), "SUPERMISSILE": ("SuperMissile0", "SuperMissile1"),
                        "POWERBOMB": ("PowerBomb0", "Powerbomb1"), "SPECIALENERGY": ("SpecialEnergy0", "SpecialEnergy1", "SpecialEnergy2"),
                        "SPECIALENERGYBIG": ("SpecialEnergyBig0", "SpecialEnergyBig1", "SpecialEnergyBig4", "SpecialEnergyBig6")}.items():
        for name in names:
            if len(ask("has", bank, name)) != 7:
                sys.exit(f"no {name}")
    if ask("has", "LIFE", "Missile0") or ask("has", "NOTHING", "Life0"):
        sys.exit("found what isn't there")
    place = lambda: [bits(rng.uniform(-900, 900)) for _ in range(3)]   # noqa: E731
    fly = lambda kind: ask("fly", kind, *(bits(rng.uniform(-1, 1)) for _ in range(3)), bits(rng.uniform(50, 300)), bits(0.4), *place())   # noqa: E731
    flown = set()
    for turn in range(500):
        if turn < 250 or rng.random() < 0.3:
            kind = rng.randrange(1, 8)
            flown.add(kind), fly(kind)
        which = rng.randrange(PLACES)
        how = rng.choice((0, 1, 1, 2, 2, 3, 4))
        given = {0: lambda: [0], 1: lambda: [rng.randrange(2)], 2: lambda: [bits(rng.choice((1.0, 0.3333, rng.uniform(0, 1))))], 3: lambda: [bits(rng.choice((0.0, 1.0, -1.0, 2.0, rng.uniform(0, 1))))], 4: place}[how]()
        ask("drop", which, how, *given)
        ask("all", bits(rng.choice((1 / 30, 1 / 30, 1 / 60, 0.2))))
    for which in range(PLACES):
        ask("drop", which, 0, 0)
    for _ in range(PLACES + 1):                                # two of the plain group each: enough for 40, and the 41st finds no place
        fly(2)
    ask("all", bits(1 / 30))
    if len(flown) != 7:
        sys.exit(f"not every kind: {flown}")
    print(f"{len(asked)} requests")


if __name__ == "__main__":
    main()
