#!/usr/bin/env python3
"""How the Lightning Armor looks on Samus and on the ball, ours (src/game/world/energy_shield.cpp) against the original's: as it goes on and off (0x373228), the lightning of a hit (0x37A100), its flashes (0x372934) and its own color
(0x5B75D4). Compared, in its order: which parts of her model are shown, between which colors her suit goes and in how many seconds, which effects go on and off, and which color her shield's material gets.

The original's colors are those that its own 0x645398 sets. Stood in for on both sides: what the parts do with it (0x3A8288, 0x404920, 0x1C5C40, 0x17FF4C, 0x586048); in the original also what a class is (0x1EB828) and the color that the
material has (0x5E0D98): which of two colors comes next hangs on it, and the two are the same. The parts' names are those of 0x372E10. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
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
FLASH, SHOW, HIT, COLOR = (0x372934, 416), (0x373228, 456), (0x37A100, 152), (0x5B75D4, 76)
found = collections.Counter()
now = None
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]            # noqa: E731


def say(line):
    now.said.append(line)
    found[line.split()[0]] += 1
    return 0


def colors(at):
    return " ".join(f"{each:x}" for each in guest.words(at, 4))


def color_now():
    assert guest.said(arg(1)) == "MP_EnergyShieldMtl00" and arg(2) == 0
    put(arg(3), *now.color)
    return 0


STANDS = {0x3A8288: lambda: say(f"part {now.whose[arg(0)]} {guest.said(arg(1))} {arg(2)}"), 0x404920: lambda: say(f"suit {now.whose[arg(0)]} {colors(arg(1))} {colors(arg(2))} {uc.reg_read(S0):x}"),
          0x1C5C40: lambda: say(f"effect {now.whose[arg(0)]} {guest.said(arg(1))} {arg(2)} {arg(3)}"), 0x17FF4C: lambda: say(f"particles {now.whose[arg(0)]} {guest.said(arg(1))} {arg(2)} {arg(3)}"),
          0x586048: lambda: say(f"material {now.whose[arg(0)]} {guest.said(arg(1))} {arg(2)} {colors(arg(3))}"), 0x5E0D98: color_now, 0x125F0C: lambda: 1, 0x1EB828: lambda: 1}
guest.begin()
guest.call(0x645398)                                     # the colors, before anything is stood in for
COLORS = bytes(uc.mem_read(0x77AD8C, 0xB0))
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS[at])
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def new(self, her, ball):
        guest.begin()
        uc.mem_write(0x77AD8C, COLORS)
        self.said, self.color, self.whose, self.part = [], (0, 0, 0, 0), {}, room(0x200)
        for at, name in ((0x70E44C, b"lightningarmor"), (0x708928, b"MP_EnergyShieldMtl00"), (self.part + 0x13C, b"C01_LABasic_Ch"), (self.part + 0x140, b"C01_LAUpgrade_Ch"), (self.part + 0x148, b"LABasic")):
            guest.new_name(at, name)
        for at, name, there in ((guest.GAME + 0xF0, "her", her), (guest.GAME + 0xF4, "ball", ball)):
            handle, who, model, held, drawn, effects = room(0xC), room(0x1D0), room(0x60), room(0x100), room(0x10), room(0x10)
            put(handle, 0x6E6DEC, 100, who if there == 1 else 0)
            put(at, handle if there != 2 else 0)
            put(who + 0x160, model), put(who + 0x194, effects), put(model + 0x30, held), put(held + 0xF0, drawn)
            self.whose.update({model: name, effects: name, drawn: name})

    def do(self, what, *given):
        global now
        now = self
        if what == "new":
            self.new(*given)
        self.said.clear()
        if what == "flash":
            self.color = given[:4]
            put(self.part + 0x1D0, given[4])
            guest.call(FLASH[0], self.part)
        elif what == "color":
            guest.call(COLOR[0], self.part, its := room(0x10))
            say(f"color {colors(its)}")
        elif what != "new":
            guest.call(SHOW[0] if what == "show" else HIT[0], self.part, given[0])
        return list(self.said)


def requests(rng):
    a = rng.choice
    her, ball = a((1, 1, 1, 1, 0, 2)), a((1, 1, 1, 1, 0, 2))             # there, gone, or never there
    yield "new", her, ball
    for _ in range(rng.randrange(1, 8)):
        what = a(("show", "hit", "flash", "color"))
        if what == "flash":
            yield what, *(bits(a((0, 0.5, 0.25, 0.75, 1))) for _ in range(4)), bits(a((0, 0.125, -1)))
        elif what == "color":
            yield (what,)
        elif what == "show" or her == ball == 1:             # the original reads through null without one of them
            yield what, a((0, 1))


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    rng, original, ways, count, last = random.Random("armor"), Original(), Branches(uc, *((at, at + size) for at, size in (FLASH, SHOW, HIT, COLOR))), 0, []
    for _ in range(1500):
        for line in requests(rng):
            last = [*last, line] if line[0] != "new" else [line]
            wanted, got = original.do(*line), send(*line)
            count += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {last}\n  original {wanted}\n  ours     {got}")
    print(f"{count} requests alike, {ways.check(20, NEVER)} conditions either way, {dict(found)}")


NEVER = {0x373298: "she has a model", 0x3732B0: "the same", 0x3732D0: "a part's name is never empty", 0x373310: "the same", (0x37336C, 0x37338C): "the ball has a model",
         (0x37A128, 0x37A130): "both are there, or the original reads through null", 0x37A168: "the same"}

if __name__ == "__main__":
    main()
