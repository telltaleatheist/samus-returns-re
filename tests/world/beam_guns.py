#!/usr/bin/env python3
"""The guns of the five beams, ours (src/game/combat/guns.h) against the original's: power 0x2B07D0 with 0x2B0A94, ice 0x24EBB0, wave 0x2788CC with 0x278BB0, plasma
0x2C3A80 with 0x2C3E14, spazer 0x2CEB10 with 0x2CEEA0, each made by its class (0x2AF698, 0x24DB5C, 0x2771FC, 0x2C2584, 0x2CD63C) and with its own numbers (0x5A86DC,
0x59FE70, 0x5A4E64, 0x5A99EC, 0x5AA504 and those after them). In each case she stands before, at or in a wall, moves, aims somewhere (0x5A63F4) and fires, in one of
four actions; every shot that this makes is compared bit by bit, also those that end in the wall at once. In some cases there is hardly a place left for a shot.

Shots of the Beam Burst too: which of a pattern's places they leave from (0x41BDC0, 0x41BF90), what is drawn for that, and that the camera shakes.

Stood in for: the camera (0x26EFC0), that her scripts are told (0x20F0F0: what they hear is compared), the sound of a wall (each gun's +0x74), her model (she has none, so shots
leave from her place), and what shots.py names. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
import random
import struct
import subprocess

import shots
from shots import CHARGED, MOST, SHOT, THREE, bits, floats, found, guest, space, uc, word, words

NAMES = "power", "ice", "wave", "plasma", "spazer"
CREATE = 0x2AF698, 0x24DB5C, 0x2771FC, 0x2C2584, 0x2CD63C
NUMBERS = 0x79001C, 0x78FC4C, 0x79066C, 0x78FEE8, 0x790438
# Where each has its kinds and its numbers, in the order in which ours reads them; the last of two is how far to the side its shots are.
FIELDS = (0x4C, 0x38, 0x3C, 0x48, 0x64), (0x40, 0x38, 0x3C, 0x58, 0x5C), (0x4C, 0x38, 0x3C, 0x48, 0x64, 0x68, 0x6C, 0x74, 0x78, 0x7C), \
    (0x54, 0x40, 0x44, 0x50, 0x6C, 0x70, 0x74, 0x7C, 0x80, 0x84, 0x38), (0x50, 0x3C, 0x40, 0x4C, 0x68, 0x6C, 0x70, 0x78, 0x7C, 0x80, 0x38)
SHAKES = {2: 0x70, 3: 0x78, 4: 0x74}                                # and the name of how the camera shakes
shaken = []
MAY = 8                                                            # the gun can have a charge
NODE = 0x77A1A8                                                    # the class of her upper half in the animation tree


def tells():
    """Her script hears of a shot: whether it was a charged one, and of the last three beams whether it is of a burst."""
    beam = space.now.fires
    of_burst = [word(uc.reg_read(guest.arm.UC_ARM_REG_SP))] if beam >= 2 else []
    shaken.append("tells" + bits(guest.arg(3), *of_burst))
    found[NAMES[beam], f"tells of a charge {guest.arg(3)}"] += 1
    return 0


def shakes():
    if guest.said(guest.arg(1)) == "a shake":
        shaken.append("shakes" + bits(*words(guest.arg(2), 3)))
    return 0


for at, its in {0x1337E8: lambda: 0, 0x26EFC0: shakes, 0x20F0F0: tells, **{each: lambda: 0 for each in (0x2AFA18, 0x24EA68, 0x2785B8, 0x2C2878, 0x2CD940)}}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original(shots.Original):
    def __init__(self, walls, cameras):
        super().__init__(walls, cameras)
        guest.put(0x76F31C, self.shots)
        guest.new_name(0x7049F8, b"")
        guest.new_name(0x708EB0, b"Top")
        self.top, tree, row, rows, aim = (self.room(size) for size in (0x180, 0x100, 0x14, 4, 0x200))
        guest.put(self.top + 0x80, NODE)
        guest.put(row, word(0x708EB0), self.top)
        guest.put(rows, row)
        guest.put(tree + 0x7C, rows, 1, 1)
        guest.put(self.hers + 0x30, tree)
        guest.put(self.samus + 0x1A8, aim)
        guest.put(aim + 8, self.samus)
        for beam, field in SHAKES.items():
            guest.new_name(NUMBERS[beam] + field, b"" if NAMES[beam] == "spazer" else b"a shake")
        self.guns = []
        for create in CREATE:
            guest.call(create, 0)
            self.guns.append(gun := uc.reg_read(guest.R[0]))
            guest.put(gun + 0xC, self.samus)
            guest.put(gun + 0x3C, self.room(4))

    def do(self, what, which, a, b, more):
        if what != "z":
            return super().do(what, which, a, b, more)
        guest.put(self.samus + 0xA4, 0, struct.unpack("<I", more[:4])[0], 0)
        guest.put(self.samus + 0xBC, 1)                                 # her angles are known
        uc.mem_write(self.top + 0xA9, bytes([a]))
        for i, field in enumerate(FIELDS[which]):
            uc.mem_write(NUMBERS[which] + field, more[8 + 4 * i:12 + 4 * i])
        guest.call(0x101001, *struct.unpack("<I", more[4:8]))
        for i in range(MOST):
            uc.mem_write(word(self.shots) + SHOT * i + 0xBC, floats(-1))
        guest.put(self.given, 2 if b & THREE else 0, bool(b & CHARGED))
        uc.mem_write(self.guns[which] + 0x40, bytes([bool(b & MAY)]))
        self.fires, space.now = which, self
        guest.call(0x2B07D0 if which == 0 else word(word(self.guns[which]) + 0x18), self.guns[which], self.given)
        fires = uc.reg_read(guest.R[0])
        guest.call(0x103581)
        lines = [*shaken, "fires" + bits(fires, uc.reg_read(guest.R[0]))]
        found[NAMES[which], "shakes"] += sum(each.startswith("shakes") for each in shaken)
        shaken.clear()
        its_shots = 0
        for i in range(MOST):
            at = word(self.shots) + SHOT * i
            if word(at + 0xBC) != 0xBF800000:
                lines += [self.shot(i), "told" + bits(*words(at + 8, 2), *words(at + 0x10, 3))]
                its_shots += 1
                found[NAMES[which], "flies" if i in self.flying() else "ends at once"] += 1
        found[NAMES[which], f"makes {its_shots}" + " in a burst" * (b & (THREE | CHARGED) == THREE | CHARGED)] += 1
        return lines


space.Original = Original


def main(rng):
    may = random.Random("which may have a charge")
    for turn in range(20):
        both = shots.walls(rng, (300, 0, 200, 900), (0, -700, 2000, 200))
        for i in range(2):
            both.do("l", i, (1, 0x81)[i])              # the shots of the last three beams only stop at the second
        for i in range(80):
            full = i % 8 >= 6
            for _ in range(MOST - rng.randrange(3) if full else 0):
                both.do("F", 0, 0, 0, floats(-3000, 0, 0, 1, 0, 0, 0, 0, 0))
            at = rng.choice((0, 0, 150, 195, 250, rng.uniform(-200, 600))), rng.choice((0, -560, -595, rng.uniform(-600, 400))), rng.choice((0, 5))
            speed = tuple(rng.choice((0, 0, v, -v)) for v in (600, 400, 30))
            shots.shooter(both, at, speed, rng.choice((7, 7, 7, 3, 1)), rng.randrange(4))
            beam = rng.randrange(5)
            how = rng.choice((0, 0, CHARGED, THREE, *[THREE | CHARGED] * 4))
            numbers = struct.pack("<I", rng.randrange(1 << 20)) + floats(*(rng.choice((1, rng.uniform(0, 90))) for _ in FIELDS[beam][1:]))
            both.do("z", beam, rng.randrange(7), how | MAY * (may.random() < 0.6), floats(rng.choice((-1, 1)) * math.pi / 2) + struct.pack("<I", rng.randrange(1 << 32)) + numbers)
            both.do("E")
    lone = [(name, each) for name in NAMES for each in ("flies", "ends at once", "makes 0")] + [(name, "makes 1") for name in NAMES] + [(name, "makes 3") for name in NAMES[3:]] + \
        [(name, f"makes {i} in a burst") for name in ("power", "wave") for i in (0, 1)] + [(name, f"makes {i} in a burst") for name in NAMES[3:] for i in (0, 1, 2)] + [(name, "shakes") for name in ("wave", "plasma")] + \
        [(name, f"tells of a charge {i}") for name in NAMES for i in (0, 1)]
    if few := [each for each in lone if found[each] < 3]:
        raise SystemExit(f"hardly any case of {few}: {dict(found)}")


if __name__ == "__main__":
    space.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    main(random.Random("beam guns"))
    print("; ".join(f"{a} {b}: {n}" for (a, b), n in sorted(found.items())))
