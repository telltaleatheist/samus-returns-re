#!/usr/bin/env python3
"""How a thing moves that only its action moves or that hangs on another, ours (src/game/world/dummy_movement.h) against the original's: from its constructor (0x2B6F80) on where it begins (0x2B6F4C),
its steps (0x2B6A50 with 0x344458, 0x2B6D30 and 0x2B6DCC), what it hangs on (0x2B6E00), and as it is taken out of the store again (0x2B6CEC).
And what a blow is to a chute leech, which moves so (0x5C8664). Drawn places, speeds and settings; all that it keeps is
compared bit by bit after each call.

Stood in for in the original: how the action carries it (0x5B4078 with 0x351BB8), which is drawn and which `actions` has."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import effects_noted  # noqa: E402
import sub_areas as guest  # noqa: E402
from sub_areas import uc, word, words  # noqa: E402

found, motion = collections.Counter(), [None]
bits = effects_noted.bits
byte = lambda at: uc.mem_read(at, 1)[0]
S0 = guest.arm.UC_ARM_REG_S0


def moves():
    """Its matrix, of which only the place counts."""
    guest.put(word(uc.reg_read(guest.arm.UC_ARM_REG_SP)), *(motion[0][i // 4] if i % 4 == 3 else 0x3F800000 if i % 5 == 0 else 0 for i in range(12)))
    return 0


for at, its in {0x19E928: lambda: guest.allocate(guest.arg(0)), 0x351BB8: lambda: int(motion[0] is not None), 0x5B4078: moves}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


class Original:
    def __init__(self, can_fall, friction, *place):
        guest.begin()
        guest.new_name(0x7049F8, b"")
        self.entity, self.other, self.at, settings = self.placed(), self.placed(), room(0x198), room(0x3C)
        guest.put(settings + 0x34, friction)
        uc.mem_write(settings + 0x38, bytes([can_fall]))
        guest.call(0x2B6F80, self.at)
        for offset, value in ((8, self.entity), (0x28, settings), (0x144, settings), (0x188, settings)):
            guest.put(self.at + offset, value)
        guest.put(self.entity + 0x148, self.at)
        self.do("place", *place)

    def placed(self):
        entity = room(0x1C8)
        for i in range(3):
            guest.put(entity + 0x64 + 0x14 * i, 0x3F800000)
            guest.put(entity + 0xB0 + 4 * i, 0x3F800000)
        guest.put(entity + 0xBC, 7)
        return entity

    def do(self, what, *given):
        at, entity = self.at, self.entity
        if what in ("place", "other"):
            for i in range(3):
                guest.put((entity if what == "place" else self.other) + 0x70 + 0x10 * i, given[i])
            if what == "place":
                guest.put(entity + 0xA4, *given[3:])
                guest.put(entity + 0xBC, 3)
        elif what == "begin":
            guest.call(0x2B6F4C, at)
        elif what == "renew":
            guest.call(0x2B6CEC, at)
        elif what == "struck":
            frozen, life, settings = room(0x100), room(0x200), room(0x124)
            guest.put(entity + 0x1B4, frozen if given[0] else 0)
            uc.mem_write(frozen + 0x44, bytes([given[0] >> 1]))
            guest.put(entity + 0x138, life if given[1] else 0)
            guest.put(settings + 0xC0, given[2])
            guest.call(0x5C8664, settings, entity)
            says = [f"struck {uc.reg_read(guest.R[0])} {byte(life + 0xD4)}"]
            guest.put(entity + 0x138, 0)
            guest.put(entity + 0x1B4, 0)
            return says
        elif what == "speeds":
            guest.put(at + 0x90, *given[:3])
            guest.put(at + 0x128, *given[3:6])
            uc.mem_write(at + 0x81, bytes([given[6]]))
        elif what == "hang":
            off = room(12)
            guest.put(off, *given[1:])
            guest.call(0x2B6E00, at, self.other, off if given[0] else 0)
        else:
            motion[0] = given[2:] if given[1] else None
            guest.put(entity + 0x15C, room(0x140) if given[1] else 0)
            guest.put(word(entity + 0x15C) + 8, entity) if given[1] else None
            uc.reg_write(S0, given[0])
            guest.call(0x2B6A50, at)
            guest.put(entity + 0x15C, 0)
        line = lambda what, *all: " ".join([what, *(f"{each:x}" for each in all)])
        hangs = word(at + 0x178)
        return [line("at", *(word(entity + 0x70 + 0x10 * i) for i in range(3))), line("from", *words(at + 0x68, 6)), line("speeds", *words(at + 0x90, 4), *words(at + 0x128, 3)),
                line("air", byte(at + 0x81), byte(at + 0x82), *words(at + 0x148, 2)), line("hangs", int(hangs != 0 and word(hangs + 8) == self.other), *words(at + 0x17C, 3)), line("began", *words(at + 0x18C, 3))]


def main():
    rng = random.Random("dummy movement")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(what, *given):
        print(what, *(f"{each:x}" for each in given), file=ours.stdin, flush=True)
        out = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            out.append(its.rstrip("\n"))
        return out

    floats = lambda *values: [bits(value) for value in values]
    number = lambda: rng.choice((0, rng.uniform(-900, 900), rng.uniform(-900, 900), math.nan if rng.random() < 0.05 else 1))
    place = lambda: floats(rng.uniform(-9000, 9000), rng.uniform(-300, 300), rng.choice((0, rng.uniform(-90, 90))), *(rng.uniform(-3, 3) for _ in range(3)))
    for turn in range(500):
        given = [rng.randrange(2), *floats(rng.choice((0, 0, 1, 40))), *place()]
        theirs = Original(*given)
        send("new", *given)
        for step in [("begin",)] + [None] * 40:
            if step is None:
                what = rng.choice(("step",) * 10 + ("speeds", "speeds", "place", "other", "hang", "renew", "begin", "struck"))
                step = (what, *{"step": lambda: floats(rng.choice((1 / 30, 1 / 60, 0, rng.uniform(0, 0.06)))) + [rng.randrange(2), *floats(number(), rng.choice((-40, 0, 20, number())), number())],
                                "speeds": lambda: floats(*(number() for _ in range(6))) + [rng.randrange(2)], "struck": lambda: [rng.randrange(4), rng.randrange(2), rng.randrange(4)], "place": place, "other": lambda: place()[:3],
                                "hang": lambda: [rng.randrange(2), *floats(number(), number(), number())], "renew": list, "begin": list}[what]())
            said, mine = theirs.do(*step), send(*step)
            if mine != said:
                sys.exit(f"turn {turn}, {step}: differs\n  theirs " + "\n         ".join(said) + "\n  ours   " + "\n         ".join(mine))
            found[step[0]] += 1
            if step[0] == "step":
                at, was, began = ([effects_noted.real(int(each, 16)) for each in said[i].split()[1:]] for i in (0, 1, 5))
                found["steps on another"] += said[4].startswith("hangs 1")
                found["steps by its action"] += step[2]
                found["steps that end where it began"] += not given[0] and at[1] == began[1] < was[1]
                found["steps that aren't taken"] += not given[0] and at == was[:3] and at[1] <= began[1] and step[2]
    if min(found.values()) < 100:
        sys.exit(f"too few of a kind: {dict(found)}")
    print(", ".join(f"{count} {what}" for what, count in found.items()))


main()
