#!/usr/bin/env python3
"""What the ball lays inside the Metroid Queen, ours (src/game/world/queen_inside.h, and in queen_mouth.cpp what she makes of it) against the original's: a bomb and a Power Bomb there, how each is made (0x329994, 0x3B8AC8), begun anew (0x329B04, 0x3B8C2C),
turned on (0x329D00, 0x3B8E1C), laid (0x329B2C, 0x3B8C48) and stepped until it is gone (0x3299EC, 0x3B8B14); what she does once it hurt her (0x31B19C, 0x31D3F8), and what she adds up of the harm (0x31B3C8). And the waves of energy (0x365818, 0x3C77E8), of
which nothing of the original fires the second: how they are begun anew (0x365800, 0x3C7840), turn to whom they fly after (0x2D6E10, 0x365928, 0x3C7AC8), fly (0x36AAFC, 0x3C7864), strike (0x3659C4, 0x3C7C04), meet someone (0x365888), and are over
(0x2D6ECC, 0x3C7B78). How the second leaves the ball: tests/world/ball_in_queen.py.

Stood in for: as in `queen_mouth`, the harm that the Queen takes (told, with a drawn answer), a joint of a model (0x19DFBC, 0x1BD000: drawn), what the blast meets (0x2A5554), the flash of a Power Bomb, shakes, effects, scripts, and what deletes an actor.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import subprocess

import queen_mouth
from queen_ai import TUNABLE
from queen_combos import S0, bits, byte, call, host, name_at, now, put, stand_in, text_in, uc, word

found, is_now, given_joint = collections.Counter(), queen_mouth.is_now, {}
CREATE = (0x329994, 0x3B8AC8, 0x365818, 0x3C77E8)
TAGS = ("Queen Bomb Core Damage", "Queen Power Bomb Core Damage")
HURT = 0x7100
floats = lambda at, count: " ".join(f"{word(at + 4 * i):x}" for i in range(count))  # noqa: E731


def says(text):
    host.out.append(text + "\n")
    return 0


def hurts():
    found["harms her"] += 1
    says(f"hurts the queen {word(host.arg(1) + 4):x} {word(host.arg(1) + 0x64):x}")
    return now["answer"]


def joint(name, only_place):
    def does():
        if not given_joint["there"] or name_at(host.arg(1)) != name:
            return 0
        for i in range(3):
            if only_place:
                put(host.arg(2) + 4 * i, given_joint["rows"][4 * i + 3])
            else:
                put(host.arg(2) + 16 * i, *given_joint["rows"][4 * i:4 * i + 4])
        return 1
    return does


def flash():
    is_now["flash"] = uc.reg_read(S0)
    found["flash"] += 1
    return 0


def ends_flash():
    is_now["flash"] = 0
    return 0


def deletes():
    uc.mem_write(host.arg(0) + 0x40, b"\1")
    return 0


def shows():
    found["shows"] += 1
    return says(f"shows {floats(host.arg(1), 3)} {floats(host.arg(2), 3)} {word(host.arg(3)):x} '{name_at(word(uc.reg_read(host.SP)))}'")


def tag():
    name = name_at(host.arg(1))
    return now["tags"] >> TAGS.index(name) & 1 if name in TAGS else 0


for at, does in {0x1ED38C: tag, 0x19DFBC: joint("C01_Body_Ch", False), 0x1BD000: joint("body", True), 0x2666E8: flash, 0x19B834: ends_flash, 0x1D71EC: deletes, 0x36AD98: shows, 0x5B51F8: lambda: host.arg(1) & 2,
                 0x36AC98: lambda: found.update(["no harm"]) or says(f"no harm {floats(host.arg(1), 3)} {floats(host.arg(2), 3)}"),
                 **{each: (lambda: 0) for each in (0x523158, 0x2A5554, 0x1C5C40, 0x20F0F0, 0x14369C, 0x15C8F8, 0x26EFC0, 0x1337E8, 0x2A59C4)}}.items():
    stand_in(at, does)
stand_in(HURT, hurts)
for initializer in (0x634904, 0x65FAD4, 0x665570):
    call(initializer)
for at, name in {0x75223C: b"C01_Body_Ch", 0x752410: b"C01_Body_Ch", 0x752240: TAGS[0].encode(), 0x752414: TAGS[1].encode()}.items():
    call(0x1B2D94, at, text_in(host.SCRATCH, name))
for at in (0x7935CC, 0x793658):
    put(at, *[bits(1)] * 3)
host.START = host.keep()


class Original(queen_mouth.Original):
    def __init__(self):
        super().__init__()
        self.make = lambda size: (at := host.allocate(size), uc.mem_write(at, bytes(size)))[0]
        self.table, self.model, self.scratch, self.touch, self.skin = (self.make(size) for size in (0x200, 0x100, 0x100, 0x100, 0x200))
        put(self.life, self.table)
        put(self.table + 0x8C, HURT)
        put(self.inside + 0x194, self.model)
        put(self.ball_part + 0x8, self.samus)
        self.of_her = self.pointer(self.entity)
        self.held_skin = self.pointer(self.skin)
        put(0x76F228, word(0x76F228) or self.make(0x98))
        put(0x76F300, self.make(0x20))
        self.laid = 0

    def tell(self):
        its, entity = self.laid, self.thing if self.laid else 0
        if its:
            text = f"flash {is_now.get('flash', 0):x} going {byte(entity + 0x40)}"
            if self.kind < 2:
                text += f" off {byte(its + 0x2C4)} waited {word(its + 0x2CC):x} stayed {word(its + 0x2D0):x}"
                text += f" hurts {byte(its + 0x2F4)} reach {word(its + 0x2E4):x} grows {byte(its + 0x2E1)}" if self.kind else f" hurts {byte(its + 0x2E0)} since {word(its + 0x2E4):x}"
            else:
                text += f" way {floats(its + 0x30, 3)} speed {word(its + 0x60):x} away {word(its + 0x348):x} velocity {floats(its + 0x2D4, 3)} left {word(its + 0x338):x}"
                text += f" leaves {byte(its + 0x370)} ahead {word(its + 0x374):x}" if self.kind == 3 else ""
            says(text)
        super().tell()

    def slot(self, offset, *arguments, seconds=None):
        return call(word(word(self.laid) + offset), self.laid, *arguments, floats=() if seconds is None else (seconds,))

    def do(self, what, *given):
        ai, its, own, samus = self.ai, self.laid, self.entity, self.samus
        if what in ("new", "numbers", "stands", "abilities", "pull", "ends", "takes", "lets", "step"):
            if what == "new":
                self.laid = 0
            said = super().do(what, *given)
            if what == "stands":
                put(word(0x76F314) + 0xFC, self.points["samus"] if given[6] & 1 else 0)
            return said
        host.out.clear()
        if what == "hurts":
            angry, harm, most, dead, now["answer"], now["tags"], there, *rows, has_model = given
            put(ai + 0x984, angry)
            put(ai + 0x1784, harm)
            put(TUNABLE + 0x98, most)
            uc.mem_write(self.life + 0x51, bytes([2 if dead else 0]))
            put(self.life + 0x38, bits(9000))
            given_joint.update({"there": there, "rows": rows})
            put(samus + 0x160, self.model if there or has_model else 0)
            is_now["flash"] = 0
        elif what == "harmed":
            put(self.hit + 4, given[0])
            call(0x31B3C8, ai, self.hit)
            says(f"harm {word(ai + 0x16F0):x} inside {word(ai + 0x1784):x}")
        elif what in ("bombed", "power_bombed"):
            call(0x31B19C if what == "bombed" else 0x31D3F8, ai)
        elif what == "made":
            self.kind, self.thing = given[0], self.make(0x1C8)
            for i in range(3):
                put(self.thing + 0x64 + 0x14 * i, bits(1))
                put(self.thing + 0xB0 + 4 * i, bits(1))
            put(self.thing + 0xBC, 7)
            uc.mem_write(self.thing + 0x1C4, b"\1")
            self.laid = its = call(CREATE[self.kind], 0)
            put(its + 8, self.thing)
            put(self.thing + 0x148, its)
            uc.mem_write(its + 0x18, b"\1")
            put(its + 0x144, self.make(0x80))
            if self.kind == 1:
                put(its + 0x2EC, bits(1500), bits(1500))   # as its class's fields say
            if self.kind > 1:
                put(its + 0x2AC, bits(-1), bits(-1))
            self.slot(0x34)
            self.slot(0x18)
        elif what == "renews":
            self.slot(0x34)
        elif what == "turned_on":
            put(samus + 0x15C, self.model)
            self.slot(0x58)
            put(samus + 0x15C, 0)
        elif what == "hits":
            put(its + 0x208, given[0])
            put(its + 0x268, given[1])
        elif what == "waits":
            put(its + 0x2C0, given[0])
            put(its + 0x2BC, given[1])
            if self.kind == 1:
                put(its + 0x2EC, given[2])
        elif what == "laid":
            put(self.thing + 0xC0, given[0])
            put(samus + 0xC0, given[1])
            put(samus + 0x148, self.ball_part)
            self.slot(0x10C, samus, self.scratch, self.scratch + 0x20)
            says(f"laid {floats(self.scratch, 3)} turned {floats(self.scratch + 0x20, 3)}")
        elif what == "goes_off":
            self.slot(0x54, seconds=given[0])
        elif what == "wave":
            for i in range(3):
                put(self.thing + 0x70 + 0x10 * i, given[i])
            put(its + 0x30, *given[3:6])
            put(its + 0x60, given[6])
            put(its + 0x2D4, *given[7:10])
            put(its + 0x354, *given[10:13])
            put(its + 0x34C, self.of_her if given[13] else 0)
            call(0x1B2D94, its + 0x350, text_in(host.SCRATCH, b"body" if given[14] else b""))
            if self.kind == 3:
                uc.mem_write(its + 0x370, bytes([given[15]]))
            put(its + 0x338, given[16])
            uc.mem_write(its + 0x280, given[17].to_bytes(2, "little"))
            uc.mem_write(own + 0x1C4, bytes([given[18]]))
            put(own + 0x160, self.model)
            put(self.colliders + 8, own)
            uc.mem_write(self.colliders + 0x18, bytes([is_now["solid"]]))
        elif what == "remembers":
            self.slot(0x108, seconds=given[0])
        elif what == "goes":
            put(self.scratch, *(word(its + 0x68 + 4 * i) for i in range(3)))
            self.slot(0x10C, self.scratch, seconds=given[0])
            says(f"to {floats(self.scratch, 3)}")
        elif what == "over":
            is_over = self.slot(0x12C, seconds=given[0]) & 0xFF
            says(f"over {is_over}")
            found[f"over {is_over}"] += 1
        elif what == "strikes":
            says(f"struck {self.slot(0xF8, own)}")
        elif what == "meets":
            put(self.touch, self.held_skin, 0, *given[:3], *[bits(5)] * 6)
            said = self.slot(0x11C, own if given[3] else self.inside, 0, 0, self.touch) & 0xFF
            found[f"meets {said}"] += 1
            says(f"ends {said} {word(its + 0x228):x} {floats(its + 0x22C, 6)} {word(its + 0x244):x} {word(its + 0x24C):x} {word(its + 0x254):x} touched {int(word(its + 0x224) == self.skin)}")
        self.tell()
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done


def requests(rng):
    a = rng.choice
    u = lambda low, high: bits(rng.uniform(low, high))  # noqa: E731
    place = lambda far: (u(-far, far), u(-far, far), u(-far, far))  # noqa: E731

    def hurts():
        return ("hurts", a((0xFFFFFFFF, 0, 1, 2)), u(0, 300), u(0, 300), int(rng.random() < 0.05), a((0, 1, 1, 2, 7)), rng.randrange(4), a((0, 1, 1, 1)), *(u(-1, 1) if i % 4 < 3 else u(-3000, 3000) for i in range(12)), a((0, 1)))

    def stands(x, y, power=0):
        near = a((-300, -900, -1400, rng.uniform(-1500, -10)))
        return ("stands", bits(x), bits(y), bits(0), bits(x + 1099.84 + near), u(11100, 11500), bits(0), 3 if rng.random() < 0.96 else a((0, 1)), a((0, 0, 0, 1)), bits(50), power, a((0, 1, 1)), bits(a((0, 0, 99))), a((0, 1, 1, 2)))

    for turn in range(700):
        kind = turn % 4
        yield ("numbers", 1, u(0.2, 3), u(100, 300), u(0.5, 4), u(0.05, 0.6), u(1, 5), u(1, 40))
        yield ("new",)
        x, y = rng.uniform(-1200, 0), rng.uniform(11000, 12000)
        yield stands(x, y)
        yield "abilities", 1, rng.randrange(4), bits(30), 7, 1
        yield ("pull",)
        yield "ends", 1
        yield "step", bits(1 / 30)
        yield ("takes",)
        yield hurts()
        yield "made", kind
        yield "hits", u(1, 90), a((0x10, 0x20))
        if kind < 2:
            waits, stays = rng.uniform(0.05, 0.9), rng.uniform(0.1, 0.9)
            yield "waits", bits(waits), bits(stays), u(300, 2500)
            for _ in range(rng.randrange(1, 4)):
                yield hurts()
                yield ("turned_on",)
                yield "laid", u(5, 60), u(5, 60)
            for i in range(rng.randrange(30, 80)):
                if rng.random() < 0.08:
                    yield stands(x, y, a((0, 0, 1)))
                if rng.random() < 0.05:
                    yield hurts()
                what = rng.random()
                if what < 0.03:
                    yield (a(("bombed", "power_bombed")),)
                elif what < 0.06:
                    yield (a(("takes", "takes", "lets", "renews", "turned_on")),)
                elif what < 0.09:
                    yield "harmed", u(0, 90)
                else:
                    yield "goes_off", a((bits(1 / 30), bits(1 / 30), u(0, 0.07)))
        else:
            for i in range(rng.randrange(20, 50)):
                if rng.random() < 0.2:
                    yield stands(x, y)
                if rng.random() < 0.2:
                    yield hurts()
                if i % 6 == 0:
                    far = a((90, 300, 1500))
                    at = (bits(x - 550 + rng.uniform(-far, far)), bits(y - 80 + rng.uniform(-far, far)), bits(-150 + rng.uniform(-far, far))) if rng.random() < 0.7 else place(9000)
                    yield ("wave", *at, *place(1), u(0, 1600), *place(1500), *place(a((0, 100))), 1 if kind == 3 else a((0, 1, 1, 1)), a((0, 0, 1)), a((0, 0, 1)), bits(a((-1, -1, -1, 0.05, 3))), a((0, 1, 2, 3)), a((0, 1, 1)))
                what = a(("remembers", "remembers", "goes", "goes", "over", "over", "strikes", "meets", "renews", "lets", "takes", "takes"))
                if what in ("remembers", "goes", "over"):
                    yield what, a((bits(1 / 30), u(0.001, 0.07)))
                elif what == "meets":
                    yield ("meets", *place(3000), a((0, 1, 1)))
                else:
                    yield (what,)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), []
    for what, *given in requests(random.Random("queen_inside")):
        line = " ".join([what, *(f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, *given)
        before = [*before[-3:], line]
        if said != wanted:
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}:\n" + "\n".join(f"  the original: {one}\n  ours:         {other}" for one, other in zip([*wanted, "-"], [*said, "-"]) if one != other))
        asked[what] += 1
        for each in said:
            if each.startswith("calls"):
                found[each.split("Launch")[1]] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    wanted = ("harms her", "flash", "shows", "no harm", "over 0", "over 1", "meets 0", "meets 1", "QueenSpitCutscene", "QueenSpitPowerBombCutscene")
    if rare := [each for each in wanted if found[each] < 20]:
        raise SystemExit(f"hardly any case of {rare}: {dict(found)}")
    print(", ".join(f"{n} {what}" for what, n in (asked + found).items()))


if __name__ == "__main__":
    main()
