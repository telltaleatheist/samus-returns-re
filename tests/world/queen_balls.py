#!/usr/bin/env python3
"""The Metroid Queen's balls of plasma, ours (src/game/world/queen_plasma_balls.h, queen_attacks.h) against the original's: that her attack makes them where she is and tells them whose they are and for how long
(0x3BA0A8, 0x31FE1C), that she knows them (0x31FF18, 0x31FC78), that one out of the store has forgotten that (0x31FC28), that their attack part tells them of hits (0x31FBFC) until they go and what the script is told then (0x31FB30), and when they go and what of them is off then (0x31FD10).

Stood in for: that the actor is made and put there (0x1C8540, 0x1D73E0, 0x1D7200) and its model takes its first step (0x1D42CC), its part of that name (0x1E9878), and that its colliders and its effects are off (0x17F5A0, 0x17FF4C).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import subprocess

import queen_ai
from queen_ai import bits, call, host, name_at, now, put, stand_in, text_in, uc, word
from queen_combos import PLACES, text_at

BALLS, TABLE, DRIFT = 7, 0x6D0AF4, 0x77B080 + 0x5C
found = collections.Counter()
three = lambda at: "".join(f" {word(at + 4 * i):x}" for i in range(3))                    # noqa: E731


def noted(text, answer=0):
    host.out.append(text + "\n")
    return answer


def makes():
    noted(f"makes {text_at(word(host.arg(1)))}")
    found["made" if now["there"] else "not made"] += 1
    return now["there"] and now["balls"]


def off():
    if host.arg(2) or host.arg(3):
        raise SystemExit("the original turns an effect on")
    found["off"] += 1
    return noted(f"off {name_at(host.arg(1))}")


call(0x63162C)                                       # the class of the balls, and the names of their effects
call(0x13CACC, 0x793F48)
for at, does in {0x1C8540: makes, 0x1D73E0: lambda: noted("at" + three(host.arg(1))), 0x1D7200: lambda: noted("turned" + three(host.arg(1))), 0x1D42CC: lambda: 0, 0x1E9878: lambda: now["part"],
                 0x17F5A0: lambda: noted(f"touches {host.arg(1) & 0xFF}"), 0x17FF4C: off}.items():
    stand_in(at, does)
for at, name in {0x738DB0: b"queenplasmaballs", 0x7088D4: b"PLASMABALLS"}.items():
    if not word(at):
        call(0x1B2D94, at, text_in(host.SCRATCH, name))
host.START = host.keep()


def room(size):
    uc.mem_write(at := host.allocate(size), bytes(size))
    return at

def script():
    stack = uc.reg_read(host.arm.UC_ARM_REG_SP)
    found["heard"] += 1
    places = [host.arg(2), host.arg(3), *(word(stack + 4 * i) for i in range(4))]
    return noted(f"script {text_at(host.arg(0))} " + " ".join(f"{at:x}" for at in places))


stand_in(0x18406C, script)


class Original:
    def __init__(self):
        self.queen = queen_ai.Original()
        self.ai, self.entity, self.combo = self.queen.ai, self.queen.entity, self.queen.combo
        self.balls, self.part, settings = room(0x200), room(0x4C), room(0x44)
        put(self.part, TABLE)
        put(self.part + 8, self.balls)
        put(self.part + 0x28, settings)
        put(self.part + 0x34, 0, bits(-1), 0xFFFFFFFF)
        put(self.part + 0x44, self.part, 0x31FB30)
        for way in (0x180, 0x194, 0x1A0):
            put(self.balls + way, room(0x100))
        now["balls"] = self.balls
        put(self.ai + 0x1514, 0)

    def do(self, what, *given):
        host.out.clear()
        ai, part, own = self.ai, self.part, self.entity
        if what == "queen":
            combo, number, attack, seconds = given
            put(ai + 0x16A8, self.combo if combo else 0)
            put(ai + 0x16AC, self.combo if attack else 0)
            put(ai + 0x16B0, number)
            put(self.combo + 8, ai + PLACES[BALLS if attack == 1 else 0])
            put(self.combo + 0x10, seconds)
        elif what == "event":
            now["there"], has_part, *place, angle, drift = given
            now["part"] = part if has_part else 0
            for at, value in zip((0x70, 0x80, 0x90), place):
                put(own + at, value)
            put(own + 0xA4, 0, angle, 0)
            put(own + 0xBC, 1)
            put(DRIFT, drift)
            put(self.balls + 0x11C, 0)
            call(0x3BA0A8, ai + PLACES[BALLS])
            if now["there"]:
                host.out.append(f"drifts {word(self.balls + 0x11C):x}\n")
        elif what == "owner":
            call(0x31FE1C, part, own if given[0] else 0)
        elif what == "prepares":
            call(0x31FBFC, part)
        elif what == "hurts":                        # as the end of the attack part's hit, 0x2E63D0
            for at, value in zip((0x70, 0x80, 0x90), given):
                put(self.balls + at, value)
            attack = word(self.balls + 0x180)
            if word(attack + 0x98):
                call(word(attack + 0x98), word(attack + 0x94), own, 0, floats=(bits(1),))
        elif what == "begins":
            call(0x31FF18, part)
        elif what == "renews":
            call(0x31FC28, part)
        elif what == "away":
            call(0x31FC78, part)
        elif what == "steps":
            put(self.balls + 0xF4, given[1])
            call(0x31FD10, part, floats=(given[0],))
            host.out.append(f"goes in {word(self.balls + 0xF4):x}\n")
            found["stays" if word(self.balls + 0xF4) == given[1] and len(host.out) == 1 else "goes"] += 1
        known = word(ai + 0x1514)
        host.out.append(f"lived {word(part + 0x34):x} for {word(part + 0x38):x} combo {host.signed(word(part + 0x3C))} hers {int(word(part + 0x40) != 0)} known {int(known != 0 and word(known + 8) == self.balls)}\n")
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done


def requests(rng):
    a, u = rng.choice, rng.uniform
    for _ in range(700):
        if rng.random() < 0.8:
            yield ("renews",)
        number = a((0, 1, 2, 7))
        seconds = bits(a((0, 0, -1.0, 0.2, 1.0, u(0, 3))))
        yield "queen", int(rng.random() < 0.9), number, a((0, 1, 1, 1, 1, 2)), seconds
        yield ("event", int(rng.random() < 0.95), int(rng.random() < 0.95), bits(u(-2000, 2000)), bits(u(-2000, 2000)), bits(a((0, u(-50, 50)))), bits(a((0, u(-3.1, 3.1)))), bits(u(0, 1)))
        if rng.random() < 0.15:
            yield "owner", rng.randrange(2)
        if rng.random() < 0.8:
            yield ("prepares",)
        yield "hurts", *(bits(u(-2000, 2000)) for _ in range(3))
        if rng.random() < 0.95:
            yield ("begins",)
        for _ in range(a((3, 10, 30))):
            if rng.random() < 0.08:
                yield "queen", int(rng.random() < 0.8), a((number, number, number + 1)), a((0, 1, 2)), bits(u(0, 3))
            yield "steps", bits(a((1 / 30, 1 / 30, 0.1, 0.2, 1.0))), bits(a((-1.0, -1.0, 0.25, 0)))
        if rng.random() < 0.7:
            yield ("away",)
        yield "hurts", *(bits(u(-2000, 2000)) for _ in range(3))


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), []
    for what, *given in requests(random.Random("queen_balls")):
        line = " ".join([what, *(f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, *given)
        before = [*before[-5:], line]
        if said != wanted:
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}:\n  the original: {wanted}\n  ours:         {said}")
        asked[what] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    if rare := [each for each in ("made", "not made", "off", "stays", "goes", "heard") if found[each] < 20]:
        raise SystemExit(f"hardly any case of {rare}: {found}")
    print(", ".join(f"{n} {what}" for what, n in (*asked.items(), *found.items())))


if __name__ == "__main__":
    main()
