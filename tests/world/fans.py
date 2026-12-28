#!/usr/bin/env python3
"""The fans that draw bombs in, ours (src/game/world/bomb_fan.h) against the original's: how one begins (0x30DC40), is turned on and off (0x30DE30), draws the bombs before it to itself (0x30E434 with
0x203F0C) and swallows them (0x30E174). Drawn fans and bombs, which go on by the speed that they are given; after each call all that the fan and its bombs keep is compared bit by bit, and what it asks
of its effect, of its model's colors, of its script and of the effects that are fired once (effects_noted.py).

Stood in for in the original: the effect that it carries (0x1C5C40, 0x17FF4C), the colors (0x586048), what scripts hear (0x20F0F0) and what deletes a bomb (0x1D71EC): each
only says that it was called, the script once for two bombs."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import effects_noted  # noqa: E402
import sounds_noted  # noqa: E402
import sub_areas as guest  # noqa: E402
from sub_areas import uc, word, words  # noqa: E402

FAN, BOMB, POWER = 0x6D01D4, 0x6CCA6C, 0x6D251C
CLASSES = 0x793388, 0x7931A4, 0x7944DC                   # the power bomb's movement, the bomb's and what they derive from
NAMES = {0x7469CC: b"actors/props/fan/fx/powerexplosion.bcptl", 0x7469D0: b"actors/props/fan/fx/explosion.bcptl", 0x708230: b"", 0x7469D4: b"props/fan/fan_loop.wav", 0x7049F8: b""}
asked, found = [], collections.Counter()
real, bits = effects_noted.real, effects_noted.bits
byte = lambda at: uc.mem_read(at, 1)[0]
named = lambda at: guest.text_at(word(word(at))).decode()
at_stack = lambda i: word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4 * i)


def notes(line, result=0):
    asked.append(line)
    return result


for at, its in {0x1C5C40: lambda: notes(f"wind {named(guest.arg(1))} {guest.arg(2)} {guest.arg(3)}"),
                0x17FF4C: lambda: notes(f"wind {named(guest.arg(1))} {guest.arg(2)} {guest.arg(3)} over"),
                0x586048: lambda: notes(" ".join([f"color {named(guest.arg(1))} {guest.arg(2)}", *(f"{each:x}" for each in words(guest.arg(3), 4))])),
                0x20F0F0: lambda: notes(f"script {guest.text_at(guest.arg(1)).decode()}"), 0x1D71EC: lambda: uc.mem_write(guest.arg(0) + 0x40, b"\1") or 0}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
effects_noted.listen()
sounds_noted.listen()


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


class Original:
    def __init__(self, place, angles, length, drift, works, has):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        for record, parent in zip(CLASSES, CLASSES[1:]):
            guest.put(record + 4, parent)
        for at, alpha in ((0x78E2C8, 1), (0x78E2D8, 0)):   # the colors on and off, as 0x62CE7C makes them
            for i in range(4):
                uc.reg_write(guest.arm.UC_ARM_REG_S0 + i, bits(alpha if i == 3 else 1))
            guest.call(0x19921C, at)
        guest.put(0x76F218, room(4))                     # what fires effects is there
        self.level, self.fan, settings = room(0x600), room(0x50), room(0x34)
        self.entity = self.placed(place, angles)
        guest.put(settings + 0x30, length)
        guest.put(self.entity + 0x11C, drift)
        guest.put(self.entity + 0x140, room(0x40))
        guest.put(self.fan, FAN)
        guest.put(self.fan + 8, self.entity)
        guest.put(self.fan + 0x28, settings)
        uc.mem_write(self.fan + 0x40, bytes([works]))
        guest.new_name(self.fan + 0x44, b"wind")
        if has & 1:
            guest.put(self.entity + 0x194, room(0x108))
        if has & 2:
            guest.put(self.entity + 0x160, updater := room(0x100))
            guest.put(updater + 0x30, drawn := room(0x100))
            guest.put(drawn + 0xF0, room(0x100))
        self.bombs = []

    def placed(self, place, angles=(0, 0, 0)):
        entity = room(0x1C8)
        for i in range(3):
            guest.put(entity + 0x64 + 0x14 * i, 0x3F800000)
            guest.put(entity + 0x70 + 0x10 * i, place[i])
            guest.put(entity + 0xA4 + 4 * i, angles[i])
            guest.put(entity + 0xB0 + 4 * i, 0x3F800000)
        guest.put(entity + 0xBC, 3)
        guest.put(entity + 0x60, self.level)
        return entity

    def do(self, what, *given):
        if what == "begin":
            guest.call(0x30DC40, self.fan)
        elif what == "works":
            guest.call(0x30DE30, self.fan, given[0])
        elif what == "bomb":
            is_power, flags, *numbers = given
            at, entity = room(0x2F4), self.placed(numbers[:3])
            guest.put(at, POWER if is_power else BOMB)
            guest.put(at + 8, entity)
            guest.put(entity + 0x148, at)
            uc.mem_write(at + 0x18, bytes([flags & 1]))
            uc.mem_write(entity + 0x1C4, bytes([flags >> 1 & 1]))
            uc.mem_write(entity + 0x120, bytes([flags >> 2 & 1]))
            if not flags & 8:
                guest.put(entity + 0x60, 0)
            guest.put(at + 0x128, *numbers[3:6])
            guest.put(at + 0x2CC, *numbers[6:9])
            self.bombs.append(at)
            chain = 0                                    # {bomb, next}, the last one first
            for each in reversed(self.bombs):
                guest.put(link := room(8), each, chain)
                chain = link
            guest.put(self.level + 0x210, chain)
        elif what == "place":
            for i in range(3):
                guest.put(word(self.bombs[given[0]] + 8) + 0x70 + 0x10 * i, given[1 + i])
        else:
            uc.reg_write(guest.arm.UC_ARM_REG_S0, given[0])
            guest.call(0x30E434, self.fan)
        line = lambda what, *all: " ".join([what, *(f"{each:x}" for each in all)])
        said = [*dict.fromkeys(asked), *effects_noted.said(), *sounds_noted.said(), line("fan", *words(self.fan + 0x30, 4), byte(self.fan + 0x40), *(word(self.entity + 0x70 + 0x10 * i) for i in range(3)))]
        asked.clear()
        return said + [line("bomb", byte(word(at + 8) + 0x40), *words(at + 0x128, 3), *words(at + 0x2CC, 3)) for at in self.bombs]


def main():
    rng = random.Random("fans")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(what, *given):
        print(what, *(f"{each:x}" for each in given), file=ours.stdin, flush=True)
        out = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            out.append(its.rstrip("\n"))
        return out

    floats = lambda *values: [bits(value) for value in values]
    for turn in range(400):
        at = [rng.uniform(-9000, 9000), rng.uniform(-9000, 9000), rng.choice((0, -52, 10))]
        angles = [0, rng.choice((math.pi / 2, -math.pi / 2)), 0] if turn % 3 == 0 else [rng.uniform(-4, 4), rng.uniform(-4, 4), rng.choice((0, rng.uniform(-4, 4)))]
        length = rng.choice((3, 300, 600, 900, 1200, math.nan if turn % 40 == 0 else 450))
        given = [*floats(*at, *angles, length, rng.choice((1, 1, 0.4))), int(rng.random() < 0.8), rng.choice((3, 3, 3, 1, 2, 0))]
        theirs = Original(given[:3], given[3:6], *given[6:])
        send("new", *given)
        places = []

        def both(*step):
            said, mine = theirs.do(*step), send(*step)
            if mine != said:
                sys.exit(f"turn {turn}, {step}: differs\n  theirs " + "\n         ".join(said) + "\n  ours   " + "\n         ".join(mine))
            found[step[0]] += 1
            return said

        fan = next(each for each in both("begin") if each.startswith("fan")).split()
        way, side = ([real(int(each, 16)) for each in fan[i:i + 2]] for i in (1, 3))
        delta = rng.choice((1 / 60, 1 / 30, 1 / 30))
        for _ in range(rng.choice((1, 2, 3))):
            ahead, aside = rng.choice((rng.uniform(-150, 1.2 * (length if length == length else 300) + 40), rng.uniform(-130, 60))), rng.choice((0, 0.3, rng.uniform(-60, 60), rng.uniform(-60, 60)))
            place = [at[i] - way[i] * 20 + way[i] * ahead + side[i] * aside for i in range(2)] + [0]
            if turn % 50 == 1:
                place[rng.randrange(2)] = math.nan
            speed = rng.choice(((0, 0, 0), (0, -200, 0), (rng.uniform(-900, 900), rng.uniform(-900, 900), 0), (30, 40, 50)))
            both("bomb", int(rng.random() < 0.3), rng.choice((15, 15, 15, 11, 7, 3, 14, 13)), *floats(*place, *speed, rng.uniform(0, 0.8), rng.choice((0, 0.2)), rng.choice((0, 3))))
            places.append(place)
        gone, before = set(), []
        for step in range(rng.choice((20, 60))):
            if rng.random() < 0.03:
                both("works", rng.randrange(2))
            said = both("step", bits(delta if rng.random() < 0.9 else rng.uniform(0.001, 0.06)))
            bombs = [each.split() for each in said if each.startswith("bomb")]
            found["effects of bombs"] += any("fan/fx/explosion" in each for each in said)
            found["effects of power bombs"] += any("powerexplosion" in each for each in said)
            for i, bomb in enumerate(bombs):
                if bomb[1] == "1":
                    found["swallowed"] += i not in gone
                    gone.add(i)
                found["steps in which one is drawn in"] += bool(before) and before[i] != bomb
                places[i] = [real(bits(places[i][k] + real(int(bomb[2 + k], 16)) * delta)) for k in range(3)]
                both("place", i, *floats(*places[i]))
            before = bombs
    if min(found.values()) < 20:
        sys.exit(f"too few of a kind: {dict(found)}")
    print(", ".join(f"{count} {what}" for what, count in found.items()))


main()
