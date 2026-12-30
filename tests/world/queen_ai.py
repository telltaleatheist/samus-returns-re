#!/usr/bin/env python3
"""What hurts the Metroid Queen, her staggers and her stages, ours (src/game/world/queen_ai.h) against the original's: what a hit does (0x31E0C8, 0x31BA20) and what comes of it (0x31B3C8 with 0x31B444), that she comes
to another stage (0x2E8CCC, 0x2E6A78, 0x5AED9C, 0x5AEE28, 0x31B904), what her actions tell her (0x31B5D8), that Samus countered her (0x3198BC) and was hurt (0x31A56C, 0x31D518), the share of her life that is gone (0x31D754), the end
of being stunned (0x31A6F8, only as it comes in these), what her attack part makes of a touch and of its hit (0x39C810, 0x39C760), and when the roar ends (0x2F601C).

Stood in for: as in `queen_attacks`, what the parents of her AI and of her attack part do at each of these, what an action has (0x1ED38C, 0x5B33F8: drawn), what begins an action (0x1E1FF8: drawn whether it may), the kind of
a collider (0x5B4BCC), and whether nothing can hurt Samus (0x5A9960). What she adds up with the ball inside her: tests/world/queen_inside.py.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import subprocess

import queen_attacks
from queen_attacks import KINDS, ROAR, TUNABLE
from queen_combos import PLACES, bits, byte, call, host, name_at, now, put, stand_in, text_in, uc, word

TAGS = ("Stagger", "Can Be Staggered", "Stunned", "Can Be Staggered By Spider Impulse", "Queen Ignore Mouth Damage", "Queen Roar Attack", "Queen Ignore Plasma Arc Damage", "Ignore Air Movement")
NAMES_THERE = {0x707FA0: b"Can Be Staggered", 0x707F14: b"body", 0x707D2C: b"ABILITY", 0x70824C: b"EnergyShield", 0x73A064: b"fDamageQueenPlasmaArc", 0x73A068: b"plasmaarc", 0x707CFC: b"CAMERA"}
MORE_KINDS = (*KINDS, "body")
SPEED = 0x70EBF8
ACTIVE, READY = 6, 4
found = collections.Counter()


def has():
    name = name_at(host.arg(1))
    if name not in TAGS:
        raise SystemExit(f"the original asks for the tag '{name}', which isn't drawn")
    return now["tags"] >> TAGS.index(name) & 1


def plays():
    host.out.append(f"plays {name_at(host.arg(1))} {host.arg(2):x} {uc.reg_read(host.S0):x}\n")
    found[name_at(host.arg(1))] += 1
    return now["starts"]


def base_hurts():
    hit = host.arg(2)
    host.out.append(f"hurts {word(hit + 0x64):x} {word(hit + 4):x} '{name_at(hit + 0x68)}' turns {int(word(hit + 0x18) == 0x39C73C)}\n")
    return 1


def base_touches():
    host.out.append(f"throws {word(uc.reg_read(host.SP)) & 0xFF}\n")
    return 1


host.CALLED[0x1ED38C] = has
host.CALLED[0x1E1FF8] = plays
for nothing in (0x2E98E0, 0x2E97EC, 0x258084, 0x5B33F8, 0x1802CC):
    stand_in(nothing, lambda: 0)
stand_in(0x326564, base_hurts)
stand_in(0x3265F4, base_touches)
stand_in(0x5A9960, lambda: now["guarded"])
stand_in(0x2711DC, lambda: now["armor"])
stand_in(0x1E9878, lambda: now["abilities"])
stand_in(0x1C84BC, lambda: now["armor"])
stand_in(0x5AB1C0, lambda: now["tags"] >> 7 & 1)     # she can't be steered; its own number is 0 here
for at, name in NAMES_THERE.items():
    if not word(at):
        call(0x1B2D94, at, text_in(host.SCRATCH, name))
host.START = host.keep()


class Original(queen_attacks.Original):
    def __init__(self):
        super().__init__()
        make = lambda size: (at := host.allocate(size), uc.mem_write(at, bytes(size)))[0]  # noqa: E731
        self.life, self.enemy, self.state, self.input, self.hit, self.part, self.which, self.touch = (make(size) for size in (0x100, 0x100, 0x10, 0xD00, 0x100, 0x200, 0x20, 0x40))
        self.abilities, self.armor, self.tables, self.samus_life = make(0x100), make(0x200), make(0x40), make(0x100)
        self.steers = make(0x200)                    # a table of functions
        put(self.steers + 0x160, 0x5AB1C0)
        put(self.moves, self.steers)
        put(self.tables + 8, 0x1A7AE4)               # which class each of the two is
        put(self.tables + 0x28, 0x1211A0)
        put(self.abilities, self.tables)
        put(self.armor, self.tables + 0x20)
        put(self.part + 8, self.entity)
        put(self.touch, self.which)
        put(self.which + 8, self.which)
        self.kinds = make(4 * len(MORE_KINDS))
        for i, each in enumerate(MORE_KINDS):
            call(0x1B2D94, self.kinds + 4 * i, text_in(host.SCRATCH, each.encode()))
        put(self.ai + 0xAC0, self.settings)
        put(self.ai + 0xA80, self.settings)
        uc.mem_write(self.settings + 0x178, b"\1")
        put(TUNABLE + 0x90, bits(0.85), bits(0.5))
        put(self.settings + 0x30, 0)
        call(0x3EF81C, self.settings)
        call(0x3EEFD4, self.settings)
        put(self.entity + 0x12C, self.life)
        put(self.entity + 0x138, self.enemy)
        put(self.samus + 0x12C, self.samus_life)
        put(self.samus + 0x13C, self.input)

    def tell(self):
        ai, own = self.ai, self.entity
        host.out.append("is" + "".join(f" {word(own + at):x}" for at in (0x70, 0x80, 0x90)) + f" {byte(own + 0xF8)} ahead {word(ai + 0x16BC)} last {byte(ai + 0x178C)} {word(ai + 0x1790)} fails {word(ai + 0x16D8):x}"
                        f" angry {host.signed(word(ai + 0x984))} state {1 if word(ai + 0xAB8) == 1 else word(self.state + 8)} combo {int(word(ai + 0x16A8) != 0)}{int(word(ai + 0x16AC) != 0)}{int(word(ai + 0x16B4) != 0)}"
                        f" {byte(ai + 0x16C0)} {byte(ai + 0x16C1)} {word(ai + 0x16C4):x} {word(ai + 0x1A4):x}\n")

    def do(self, what, *given):
        ai, its, own, hit = self.ai, self.settings, self.entity, self.hit
        host.out.clear()
        if what == "numbers":
            put(TUNABLE + 0x38, *given[:22])
            uc.mem_write(TUNABLE + 0x9C, bytes([given[22]]))
            put(its + 0x10B8, given[23])
            put(its + 0x10EC, *given[24:26])
            return []
        elif what == "stands":
            for at, value in zip((0x70, 0x80, 0x90), given[:3]):
                put(own + at, value)
            uc.mem_write(own + 0xF8, b"\0")
            put(ai + 0x16C8, *given[3:6])
            for at, value in zip((0x70, 0x80, 0x90), given[6:9]):
                put(self.samus + at, value)
            has_place, ahead, last, bites, fails, angry, state, aborts, since, stage, most, left, being_hit, now["tags"], now["starts"], there = given[9:]
            uc.mem_write(ai + 0x16D4, bytes([has_place]))
            put(ai + 0x16BC, ahead)
            uc.mem_write(ai + 0x178C, bytes([last]))
            put(ai + 0x1790, bites)
            put(ai + 0x16D8, fails)
            put(ai + 0x984, angry)
            put(self.state + 8, state)
            put(ai + 0xA8C, self.state)
            put(ai + 0xAB8, 0)
            uc.mem_write(ai + 0xABD, b"\1")          # so that its machine only takes down what is asked for
            put(self.combo + 0x24, self.combo)
            uc.mem_write(self.combo + 0x1C, bytes([aborts]))
            put(ai + 0x16A8, self.combo, self.combo)
            put(ai + 0x16B4, 0)
            uc.mem_write(ai + 0x16C0, b"\0\0")
            put(ai + 0x16C4, since)
            put(ai + 0x1A4, bits(1))
            put(ai + 0x1C0, stage)
            put(self.life + 0x34, most, left)
            uc.mem_write(self.enemy + 0xEC, bytes([being_hit]))
            now["samus"] = self.samus if there & 1 else 0
            put(self.samus + 0x150, self.moves if there & 4 else 0, self.ball if there & 2 else 0)
        elif what in ("met", "hurt"):
            kinds, damage, touched, colliders, now["kind"], speed = *given[:4], self.kinds + 4 * given[4], given[5]
            uc.mem_write(hit, bytes(0x100))
            put(hit + 4, damage)
            put(hit + 0x20, self.touched if touched else 0)
            put(hit + 0x64, kinds)
            put(own + 0x1A0, self.touched if colliders else 0)
            put(SPEED, speed)
            if what == "met":
                answer = call(0x31E0C8, ai, hit)
                found[f"met {answer}"] += 1
                host.out.append(f"met {answer} {word(hit + 4):x}\n")
            else:
                call(0x31B3C8, ai, hit)
        elif what == "changes":
            call(0x2E8CCC, ai)
        elif what == "tells":
            call(0x31B5D8, ai, given[0], 0)
        elif what == "countered":
            call(0x3198BC, ai, self.samus)
        elif what == "gone":
            call(0x31D754, ai)
            host.out.append(f"gone {uc.reg_read(host.S0):x}\n")
        elif what in ("took", "arc", "touches", "strikes"):
            much, kind, colliders, armor, guarded, right, left, kinds = given
            now["kind"], now["guarded"] = self.kinds + 4 * kind, guarded
            now["abilities"], now["armor"] = self.abilities if armor else 0, self.armor if armor else 0
            put(self.armor + 0x3C, ACTIVE if armor == 2 else READY)
            put(own + 0x1A0, self.touched if colliders else 0)
            uc.mem_write(self.input + 0xC30, bytes([left, right]))
            uc.mem_write(hit, bytes(0x100))
            put(hit + 4, much)
            put(hit + 0x54, self.touched)
            put(hit + 0x64, kinds)
            put(hit + 0x68, word(0x7049F8))          # no name
            if what == "took":
                call(0x31A56C, ai, self.samus, hit, floats=(much,))
            elif what == "arc":
                call(0x31D518, ai, self.samus, floats=(much,))
            elif what == "touches":
                call(0x39C810, self.part, self.samus, self.touch, self.touched, 0)
            else:
                call(0x39C760, self.part, self.samus, hit, self.touched)
        elif what == "roars":
            seconds, there, since, before, delta = given
            roar = ai + PLACES[ROAR]
            put(self.combo + 0x10, seconds)
            put(ai + 0x16AC, self.combo if there else 0)
            put(ai + 0x16C4, since)
            put(roar + 0x18, before)
            call(0x2F601C, roar, floats=(delta,))
            host.out.append(f"roared {word(roar + 0x18):x}\n")
        self.tell()
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done


def requests(rng):
    a = rng.choice
    u = lambda low, high: bits(rng.uniform(low, high))  # noqa: E731
    for _ in range(12000):
        if rng.random() < 0.05 or not _:
            yield "numbers", *(u(0, 3) for _ in range(20)), u(0, 900), a((1, 3, 10)), a((0, 1, 1, 1)), u(0, 20), bits(a((0, rng.uniform(0, 1500)))), bits(a((0, rng.uniform(0, 1))))
        x, y = rng.uniform(-900, 900), rng.uniform(-500, 500)
        ahead = a((0, 0, 0.05, 0.1, 0.11, 300, 299.99, 350, 650, 649, 700, 700.05, 700.2, -30, rng.uniform(-100, 1000)))
        most = rng.uniform(1000, 9000)
        yield ("stands", bits(x + ahead), bits(y + a((0, 0, 0, 0.05, 1))), bits(0), bits(x), bits(y), bits(a((0, 0, 0, 20))), bits(x + ahead + a((0, 1575, 1576, -1, rng.uniform(-200, 2000)))), bits(y + a((0, 0, -200, 30))), bits(0),
               a((0, 1, 1, 1)), a((0, 0, 1, 1, 2)), a((0, 0, 1)), a((1, 2, 3, 10)), bits(a((0, 0, rng.uniform(0, 5)))), a((0xFFFFFFFF, 0xFFFFFFFF, 1, 2)), a((1, 1, 2, 3)), a((0, 1)), bits(a((0, 0.5, 0.51, rng.uniform(0, 2)))),
               a((0, 1, 1, 2)), bits(most), bits(most * a((0.02, 0.05, rng.random(), rng.random()))), a((0, 1)), rng.randrange(256) & rng.randrange(256) if rng.random() < 0.6 else rng.randrange(256), a((0, 1, 1, 1)), a((0, 1, 1, 1, 1)) and 1 | a((0, 2, 4, 6)))
        kinds = a((2, 0x402, 4, 8, 0x80, 0x10, 0x20, 0x1000, 0x1000000, 0x1000002, 0x1000004, 1, rng.randrange(1 << 32) & rng.randrange(1 << 32)))
        touch = lambda: (rng.randrange(len(MORE_KINDS)), a((0, 1, 1, 1, 1)), a((0, 0, 1, 2)), a((0, 1)), a((0, 0, 1)), a((0, 0, 1)), kinds)  # noqa: E731
        what = a(("met", "met", "met", "hurt", "changes", "tells", "tells", "countered", "gone", "took", "arc", "touches", "strikes", "roars"))
        if what in ("met", "hurt"):
            yield what, kinds, u(0, 500), a((0, 1, 1, 1, 1)), a((0, 1, 1, 1, 1)), rng.randrange(len(MORE_KINDS)), bits(a((1, 1, 0.3)))
        elif what == "tells":
            yield what, a((16, 17, 34, 61, 73))
        elif what in ("took", "arc", "touches", "strikes"):
            arc = MORE_KINDS.index("body" if what == "touches" else "plasmaarc")
            given = touch()
            yield what, bits(a((0, -1, rng.uniform(0, 99), rng.uniform(0, 99)))), a((arc, arc, arc, given[0])), *given[1:]
        elif what == "roars":
            yield what, bits(a((0, rng.uniform(0, 3)))), a((0, 1, 1)), bits(a((0, 0.5, 0.51, rng.uniform(0, 1)))), u(0, 3), bits(a((0.5, 1, 1 / 30)))
        else:
            yield (what,)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), []
    for what, *given in requests(random.Random("queen_ai")):
        line = " ".join([what, *(f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, *given)
        before = [*before[-2:], line]
        if said != wanted:
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}:\n  the original: {wanted}\n  ours:         {said}")
        asked[what] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    wanted = ("staggerinit", "staggermidinit", "staggernoimpactinit", "staggerspiderimpulse", "staggergiantbite", "staggergiantbitetostagger", "attacksynchrofailend", "stunend", "attackroarend", "met 0", "met 1", "met 2", "met 7", "met 10")
    if rare := [each for each in wanted if found[each] < 20]:
        raise SystemExit(f"hardly any case of {rare}")
    print(", ".join(f"{n} {what}" for what, n in asked.items()))


if __name__ == "__main__":
    main()
