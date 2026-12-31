#!/usr/bin/env python3
"""The Morph Ball's bombs, ours (src/game/world/bomb_movement.h, CBombGun in src/game/combat/guns.h) against the original's: whether one can be laid (0x5E3468, 0x5CC408), laid (0x5959C4, with
0x5E3438, 0x5E3448, 0x5E3458, 0x5CC3EC) where the ball is (0x2A5488), made (0x2A4A44, 0x2A5A38), begun anew (0x2A5060, 0x2E27F4), that it goes round with ground that turns itself (0x2A52E0), and its steps (0x345E24, 0x2A4C24, 0x344458) until it goes off
(0x2A48C4), its blast has grown and it is gone. Drawn bombs; after each call all that is kept is compared bit by bit. And the power bomb in the same way (0x5A87B8, 0x2B17E8, 0x347A84, 0x347C34,
0x347C5C, 0x347AF4, 0x347718), with the flash that it asks for. And the effects that both fire (effects_noted.py), the explosion that the power bomb holds (0x26A488, 0x267330, 0x1E0858), and which actor is laid, as a tag of the ball's action may name
another one (drawn: 0x5B33F8).

Stood in for in the original: the bomb out of the store (0x1C8540) and how many are at rest there (0x3300CC), the player's items (0x27109C, 0x1C895C, 0x1A9FE0), the flash (0x14369C, 0x15C8F8), the camera's
shaking (0x26EFC0), what the blast meets (0x2A5554), the
effect that it carries (0x1C5C40), what scripts hear (0x20F0F0), its model, which only says whether it is seen, and what deletes it (0x1D71EC), which here only says so."""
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
import sub_areas as guest  # noqa: E402
from sub_areas import uc, word, words  # noqa: E402

SEES = guest.RETURN + 0xA00
PLAIN = dict(create=0x2A4A44, table=0x6E0918, numbers=0x78F848, can=0x5E3468, fire=0x5959C4)
POWER = dict(create=0x347A84, table=0x6CCE38, numbers=0x790130, can=0x5A87B8, fire=0x2B17E8)
CLASSES = 0x793388, 0x7931A4, 0x7944DC                   # the power bomb's movement, the bomb's and what they derive from
TAGGED, NAMED = 0x7496CC, 0x707FE0                      # "Tweak Bomb CharClass", and "CharClass", what it says; a Power Bomb's: 0x74A990
found, amount, at_rest, laid = collections.Counter(), [0], [1], [0, 0]
asked, tag = [], [0]                                 # the actors that were asked for, and what the ball's action says
explosion = [0] * 7                                  # what the power bomb holds: where it is, whether it is on and emits, how often it began, how large it is
flash = [0, 33, 0x3F800000, 0x3E19999A, 0]                # out or in, its milliseconds with a step more, its red, and the alphas from and to
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]
byte = lambda at: uc.mem_read(at, 1)[0]


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def gives_amount():
    uc.reg_write(guest.arm.UC_ARM_REG_S0, amount[0])
    return amount[0]


def flashes(out):
    numbers = [uc.reg_read(guest.arm.UC_ARM_REG_S0 + i) for i in range(3)]
    seconds, alpha = (numbers[0], numbers[1]) if out else (numbers[1], numbers[2])
    if guest.arg(0) != word(0x76F314) + 0x78C or not out and numbers[0]:                 # the second of the game's fades, which is what ours says
        raise SystemExit("another fade, or one that waits")
    seconds = struct.unpack("<f", struct.pack("<I", seconds))[0]
    flash[:] = [out, round((seconds if out else seconds + 1 / 30) * 1000), word(guest.arg(1)), *((0, alpha) if out else (alpha, 0))]
    return 0


def its_explosion():
    if guest.texts[word(guest.arg(1))] != b"explosion":
        raise SystemExit("another effect than the explosion")
    return explosion[0]


def explosion_emits():
    explosion[2] = guest.arg(2)
    if guest.arg(3):
        raise SystemExit("the explosion ends by itself")
    return 0


def explosion_on():
    explosion[1], explosion[3] = guest.arg(2), explosion[3] + guest.arg(3)
    return 0


def scales():
    if guest.arg(0) != explosion[0] + 0x14:
        return effects_noted.scales()
    explosion[4:] = words(guest.arg(1), 3)
    return 0


def asks(at, gives):
    asked.append(at)
    return gives


def says():
    if guest.arg(1) not in (TAGGED, 0x74A990):
        raise SystemExit("the original asks for another tag")
    return tag[0]


def takes_one():
    amount[0] = uc.reg_read(guest.arm.UC_ARM_REG_S0)
    return 0


for at, its in {0x14369C: lambda: flashes(1), 0x15C8F8: lambda: flashes(0), 0x1A9FE0: takes_one, 0x26EFC0: lambda: 0, 0x26D0CC: lambda: 0, 0x19E928: lambda: guest.allocate(guest.arg(0)), 0x1337E8: lambda: 0, 0x1912A8: lambda: guest.arg(0), 0x1C8540: lambda: asks(guest.arg(1), laid[0]), 0x3300CC: lambda: asks(word(guest.arg(1)), at_rest[0] if guest.texts[word(guest.arg(1))] else 0), 0x5B33F8: says, 0x1ED38C: lambda: 0,
                0x1E9878: lambda: laid[1], 0x27109C: lambda: 1, 0x1C895C: gives_amount, 0x2A5554: lambda: 0, 0x1C5C40: lambda: 0, 0x20F0F0: lambda: 0,
                0x163ACC: lambda: guest.arg(0), 0x184768: lambda: guest.arg(0), 0x15D4F0: lambda: guest.arg(0), 0x1D71EC: lambda: uc.mem_write(guest.arg(0) + 0x40, b"\1") or 0,
                SEES: lambda: guest.put(guest.arg(0) + 0x34, guest.arg(1)) or 0}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
effects_noted.listen()
for at, its in {0x26A488: its_explosion, 0x267330: explosion_emits, 0x1E0858: explosion_on, 0x581A78: scales}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def __init__(self, power):
        self.power, self.kind = power, POWER if power else PLAIN
        guest.begin()
        guest.new_name(0x7049F8, b"")
        guest.new_name(0x7525EC, b"explosion")
        uc.mem_write(guest.GAME, bytes(0x1C00))
        for record, parent in zip(CLASSES, CLASSES[1:]):
            guest.put(record + 4, parent)
        guest.put(0x76F228, room(0x98))                  # no boss
        self.ball, self.floor, self.gun = self.placed(), room(0xC), room(0x15B4)
        guest.put(self.ball + 0x148, room(0x178))
        guest.put(self.ball + 0x18C, room(0x50))
        guest.put(self.floor + 4, 100, room(0x100))
        guest.put(self.gun, self.kind["table"])
        guest.new_name(self.gun + 0x15AC, b"left")
        guest.put(self.gun + 0xC, self.ball)
        guest.put(self.gun + 0x3C, room(4))
        self.ground = room(0x90)
        guest.put(self.ground + 0x74, room(0x54))
        self.entity, self.at = self.bomb()
        guest.put(self.entity + 0x194, room(0x100))
        explosion[:] = [room(0x118), 0, 0, 0, *[bits(1)] * 3]
        guest.put(explosion[0] + 8, 6 << 24)              # particles
        settings = room(0x74)
        guest.put(settings + 0x5C, 0x5A)
        guest.call(0x2E3454, self.at, settings, 0)       # it forgets its entity
        guest.put(self.at + 8, self.entity)
        self.table = word(self.at)

    def placed(self):
        entity = room(0x1C8)
        for i in range(3):
            guest.put(entity + 0x64 + 0x14 * i, 0x3F800000)
            guest.put(entity + 0xB0 + 4 * i, 0x3F800000)
        guest.put(entity + 0xBC, 7)
        return entity

    def bomb(self):
        entity = self.placed()
        guest.put(updater := room(0x100), table := room(0x100))
        guest.put(updater + 0x34, 1)
        guest.put(table + 0x70, SEES)
        guest.put(entity + 0x160, updater)
        guest.call(self.kind["create"], 0)
        at = uc.reg_read(guest.R[0])
        if self.power:
            guest.put(at + 0x2EC, bits(1500), bits(1500))   # as its class's fields say
        guest.put(at + 8, entity)
        guest.put(entity + 0x148, at)
        return entity, at

    def slot(self, offset, *arguments, seconds=None):
        if seconds is not None:
            uc.reg_write(guest.arm.UC_ARM_REG_S0, seconds)
        guest.call(word(self.table + offset), self.at, *arguments)

    def stands(self, given):
        for i in range(3):
            guest.put(self.ball + 0x70 + 0x10 * i, given[i])
        guest.put(self.ball + 0xC0, given[3])
        moves = word(self.ball + 0x148)
        guest.put(moves + 0xA0, self.floor if given[4] else 0)
        guest.put(moves + 0xB4, *given[5:8])

    def do(self, what, given):
        """What it says before the bomb's own lines."""
        at = self.at
        if what == "renew":
            uc.mem_write(self.entity + 0x40, b"\0")       # taken out of the store again, it goes nowhere and is seen
            guest.put(word(self.entity + 0x160) + 0x34, 1)
            self.slot(0x38)
            self.slot(0x34)
        elif what == "numbers":
            guest.put(at + 0x2B4, *given[:4])
            if self.power:
                guest.put(at + 0x2EC, *given[4:])
        elif what == "effect":
            guest.new_name(at + 0x2AC, b"boom" if given[0] else b"")
            guest.put(self.entity + 0x11C, given[1])
        elif what == "speed":
            guest.put(at + 0x128, *given[:3])
            guest.put(at + 0x2D4, given[3])
        elif what == "ground":
            guest.put(self.ground + 0x34, *given[:12], 0, 0, 0, 0x3F800000)
            guest.put(word(self.ground + 0x74) + 4, *given[12:], 0, 0, 0, 0x3F800000)
        elif what == "rides":
            guest.call(0x2A52E0, at, self.ground if given[0] else 0)
        elif what == "held":
            uc.mem_write(at + 0x2B0, bytes(given))
        elif what == "laid":
            self.stands(given)
            guest.put(self.entity + 0xC0, given[8])
            place, angles = room(12), room(12)
            self.slot(0x10C, self.ball, place, angles)
            guest.call(0x1D73E0, self.entity, place, 0)
            guest.call(0x1D7200, self.entity, angles)
        elif what == "fire":
            self.stands(given)
            guest.put(self.kind["numbers"] + 0x38, *given[8:10])
            guest.put(self.kind["numbers"] + 0x54, given[10])
            guest.put(guest.GAME + 0x1860, given[11])
            guest.put(self.gun + 0x18, given[13])
            guest.put(self.gun + 0x20, given[12])
            amount[0], at_rest[0] = given[14:16]
            usual = b"powerbomb" if self.power else b"bomb"
            for address, text in ((TAGGED, b"Tweak Bomb CharClass"), (0x74A990, b"Tweak Power Bomb CharClass"), (NAMED, b"CharClass"), (0x707F1C, b"bomb"), (0x708AEC, b"powerbomb")):
                guest.new_name(address, text)
            guest.put(self.ball + 0x15C, room(0x40) if given[17] else 0)
            tag[0] = 0
            if given[17] > 1:                            # 2: it names no actor
                tag[0], entry, text = room(0x50), room(12), room(32)
                uc.mem_write(text, b"\0\0\0" + usual + b"queen\0")
                guest.put(entry, word(word(NAMED) + 0x10) + (given[17] == 2), 3, ord("s"))
                guest.put(tag[0], entry, 1)
                guest.put(tag[0] + 0x44, text)
            asked.clear()
            lies = word(self.floor + 8)                  # the ground under the ball
            guest.put(lies + 0x34, *words(self.ground + 0x34, 16), word(self.ground + 0x74))
            guest.put(lies + 0x88, given[16])
            laid[:] = self.bomb()
            entity, its = laid
            out = []
            for address, *more in ((self.kind["can"], self.gun), (self.kind["fire"], self.gun, room(8))):
                guest.call(address, *more)
                out.append(uc.reg_read(guest.R[0]))
            if not out[1]:
                return [f"fires {out[0]:x} 0"]
            made = guest.texts[asked[-1]].decode()
            found[f"laid: '{made}'"] += 1
            shooter = word(its + 0x178)
            line = lambda what, *all: " ".join([what, *(f"{each:x}" for each in all)])
            goes_round = line("goes round", int(word(its + 0x2D8) != 0), word(its + 0x2DC))
            guest.call(word(word(its) + 0x38), its)           # and back in the store at once
            return [line("fires", *out), f"actor {made}", line("left", amount[0]), goes_round, line("shot", int(shooter != 0 and word(shooter + 8) == self.ball), word(its + 0x208), word(its + 0x268), *words(its + 0x270, 2)),
                    line("at", *(word(entity + 0x70 + 0x10 * i) for i in range(3))), line("angles", *words(entity + 0xA4, 3))]
        elif what == "step":
            self.slot(0x54, seconds=given[0])
        return []

    def lines(self):
        at, entity = self.at, self.entity
        line = lambda what, *all: " ".join([what, *(f"{each:x}" for each in all)])
        shooter = word(at + 0x178)
        if not word(entity + 0xBC) & 1:
            raise SystemExit("the original's angles aren't known")
        return [*effects_noted.said(), line("speed", *words(at + 0x128, 3)), line("added", *words(at + 0x150, 3)), line("air", byte(at + 0x81), *words(at + 0x148, 2)), line("numbers", *words(at + 0x2B4, 4)),
                line("bomb", byte(at + 0x2B0), byte(at + 0x2C4), *words(at + 0x2C8, 4)), line("rides", int(word(at + 0x2D8) != 0), word(at + 0x2DC)), line("hits", word(at + 0x208), word(at + 0x268), *words(at + 0x270, 2), int(shooter != 0)),
                line("at", *(word(entity + 0x70 + 0x10 * i) for i in range(3))), line("angles", *words(entity + 0xA4, 3)), line("going", byte(entity + 0x40), word(word(entity + 0x160) + 0x34)),
                line("flash", *flash), line("explosion", *explosion[1:4]), line("as large as", *explosion[4:]), *([line("wave", byte(at + 0x2E0), byte(at + 0x2E1), *words(at + 0x2E4, 4))] if self.power else [])]


def main():
    rng = random.Random("bombs")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(what, given):
        print(what, *(f"{each:x}" for each in given), file=ours.stdin, flush=True)
        out = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            out.append(its.rstrip("\n"))
        return out

    floats = lambda *values: [bits(value) for value in values]
    ball = lambda: floats(rng.uniform(-9000, 9000), rng.uniform(-9000, 9000), 0, rng.choice((42, 42, 30))) + [int(rng.random() < 0.7)] + floats(*rng.choice(((0, -1, 0), (0, -1, 0), (0.6, -0.8, 0),
                                                                                                                                                       (-1, 0, 0), (0, 1, 0))))
    def ground():
        """Where it is, and its shape on it, each turned about z."""
        out = []
        for far in (900, rng.choice((0, 0, 50))):
            angle = rng.uniform(-4, 4)
            x, y = (rng.uniform(-far, far) for _ in range(2))
            out += floats(math.cos(angle), -math.sin(angle), 0, x, math.sin(angle), math.cos(angle), 0, y, 0, 0, 1, rng.choice((0, 30)))
        return out

    for turn in range(180):
        power = turn >= 120
        theirs = Original(power)
        said = theirs.lines()
        if (mine := send("new", [int(power)])) != said:
            sys.exit(f"turn {turn}: made differently\n  theirs {said}\n  ours   {mine}")
        steps = []
        for lies in range(2):
            steps += [("renew", []), ("effect", [int(rng.random() < 0.8), bits(rng.choice((1, 1, 0.4)))]), ("laid", ball() + floats(rng.choice((10, 25))))]
            if turn % 2:
                steps.append(("numbers", floats(rng.choice((100, 60, 0)), rng.choice((0.35, 0.1, 0.02, 0, math.nan, math.nan)), rng.choice((0.5, 0.2, 0)), rng.choice((0.81, 0.1, 0)),
                                               rng.choice((1500, 300, 0, math.nan)), rng.choice((1500, 4000, 700, 700, math.nan)))))
            steps.append(("ground", ground()))
            steps += [("fire", ball() + floats(rng.uniform(0, 90)) + [rng.randrange(0x400000)] + floats(rng.random(), 5, rng.choice((0, 4.9, 5)), rng.choice((0, 0, 0.1, 0.5)),
                       rng.choice((1, 1, 1, 0, 0.5, 2))) + [rng.choice((0, 1, 1, 1)), rng.choice((1, 0x8000, 0x8001)), rng.choice((0, 1, 3, 3, 3, 2) if not power else (0, 1, 3, 3))]) for _ in range(3)]
            if rng.random() < 0.3:
                steps.append(("speed", floats(*rng.choice(((0, 0, 0), (100, 0, 0), (0, -300, 0), (0, 0, 40), (5e-6, -5e-6, 0), (20, 30, 40))), rng.choice((0, 0, 3, -2, 5e-6)))))
            length = rng.choice((1 / 60, 1 / 30, 0))
            if rides := rng.random() < 0.4:
                steps += [("ground", ground()), ("rides", [1])]
            for i in range(rng.choice((50, 90, 140) if power else (50, 90))):
                if rides and rng.random() < 0.3:
                    steps.append(("ground", ground()))
                if rides and rng.random() < 0.01:
                    steps.append(("rides", [rng.choice((0, 1))]))
                if rng.random() < 0.004:
                    steps.append(("held", [rng.choice((0, 1))]))
                steps.append(("step", [bits(length or rng.uniform(0, 0.06))] if rng.random() < 0.99 else [0]))
        for step in steps:
            before = said
            more = theirs.do(*step)
            mine, said = send(*step), theirs.lines()
            if mine != more + said:
                sys.exit(f"turn {turn}, {step}: differs\n  before " + "\n         ".join(before) + "\n  theirs " + "\n         ".join(more + said) + "\n  ours   " + "\n         ".join(mine))
            found[step[0]] += 1
            if step[0] == "fire":
                found["laid to go round"] += any(each.startswith("goes round 1") for each in more)
                found[("power bombs " if power else "") + ("laid by the gun" if len(more) > 1 else "not laid")] += 1
            now, was = ({each.split()[0]: each.split() for each in lines} for lines in (said, before))
            if step[0] == "step":
                if said[0].startswith("fired"):
                    found["effects of power bombs" if power else "effects of bombs"] += 1
                found["go off"] += now["bomb"][2] != was["bomb"][2]
                if power:
                    for what, i in (("power bombs go off", 1), ("waves are at their widest", 2), ("steps in which a wave changes", 3)):
                        found[what] += now["wave"][i] != was["wave"][i]
                    found["power bombs end"] += now["going"][1] != was["going"][1]
                found["steps in which the blast grows"] += now["bomb"][3] != was["bomb"][3]
                found["times that the radius isn't a number"] += now["bomb"][3] != was["bomb"][3] and int(now["bomb"][3], 16) & 0x7FFFFFFF > 0x7F800000
                found["steps in which it moves"] += now["at"] != was["at"]
                found["steps in which it turns"] += now["angles"] != was["angles"]
                found["steps in which it goes round"] += now["rides"][2] != was["rides"][2]
                found["ends"] += now["going"][1] != was["going"][1]
    if min(found.values()) < 10:
        sys.exit(f"too few of a kind: {dict(found)}")
    print(", ".join(f"{count} {what}" for what, count in found.items()))


main()
