#!/usr/bin/env python3
"""What the Metroid Queen attacks with and when each may come, ours (src/game/world/queen_attacks.h, queen_ai.h) against the original's: the list of her 25 attacks with their presets (0x3EEFD4; 0x31E474),
whether each may be chosen by where the two are and what Samus does (0x5B8FE8, 0x5BB714, 0x5BD200, 0x5BD27C, 0x5BFAF8, 0x5B90E8, 0x5BB908, 0x5AC2EC, 0x5A49C8), how far off for the crushing one (0x5C5CF0, 0x5C5CA0), whether
she stands ahead after one began (0x3CB56C, 0x385FFC, 0x39DE94), the one that does nothing (0x36CDE0, 0x36CD1C), the box of the fight's camera (0x5C2700), what she ignores (0x5C2644), her stages (0x3EF81C),
the cameras of her death (0x3EFAD4 with 0x3F0618) and the seconds until an attack fails (0x5E7658, 0x5E766C).

Stood in for: as in `queen_combos`, what the parents of her attacks ask (0x5E19D4: yes), whether Samus spins (0x1FAA48), what begins an action (0x1E1FF8) and the kind of the part that was hit (0x5B4BCC).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import subprocess

import queen_combos
from queen_combos import NOTHING, PLACES, bits, byte, call, host, name_at, now, put, stand_in, text_in, uc, word

KINDS = ("mouth", "mouthup", "mouthdown", "head", "core", "plasmaarc", "")
WALK_BACK, WALK_FRONT, SHORT_ASSAULT, SHORT_ASSAULT_ABUSE = 13, 12, 11, 20
TUNABLE, SETTINGS_OF = 0x789D08, (0x194, 0x21C, 0x2C4, 0x36C, 0x414, 0x4BC, 0x564, 0x60C, 0x694, 0x724, 0x7B4, 0x840, 0x8C8, 0x950, 0x9D8, 0xA60, 0xB08, 0xBB0, 0xC58, 0xD00, 0xDA8, 0xE30, 0xEB8, 0xF60, 0x1008)
ARCS, ROAR, JUMPS = (1, 2, 3, 4, 5, 6, 15, 16, 17, 18, 19, 22, 23, 24), 10, (8, 9)
NAMES_THERE = {0x70890C: b"mouth", 0x708914: b"mouthup", 0x708910: b"mouthdown", 0x708918: b"head", 0x708B78: b"relax"}
found = collections.Counter()


def plays():
    host.out.append(f"plays {name_at(host.arg(1))} {host.arg(2):x}\n")
    return 1


stand_in(0x2E9B34, lambda: 0)
stand_in(0x5E19D4, lambda: 1)
stand_in(0x1FAA48, lambda: now["spins"])
stand_in(0x1E1FF8, plays)
stand_in(0x5B4BCC, lambda: now["kind"])
# The classes of her settings, their parents', those of the presets, and of the attacks, whose initializers make names too.
for initializer in (0x63E914, 0x64D0AC, 0x693744, 0x66AFC8, 0x672C68, 0x62142C, 0x64DA78, 0x683B98, 0x67E4A4, 0x64DCC8, 0x688D6C, 0x690040, 0x66BEC0, 0x69029C, 0x6943D4, 0x683E24, 0x688FC4, 0x6025E8, 0x64C2B0, 0x5FC63C,
                    0x5E9870, 0x5FF240, 0x64906C, 0x642FE8, 0x6009A4, 0x6520D4, 0x660034, 0x6294FC, 0x6602E4, 0x667F48, 0x6492F0, 0x6523B0):
    call(initializer)
for record in (0x79C224, 0x783484, 0x783638, 0x7836C4, 0x789CE8, 0x77C414, 0x77C4A0, 0x783DC8):
    call(0x13CACC, record)
for at, name in NAMES_THERE.items():
    if not word(at):
        call(0x1B2D94, at, text_in(host.SCRATCH, name))
host.START = host.keep()


class Original(queen_combos.Original):
    def __init__(self):
        self.new()
        self.settings, self.ball, self.moves, self.touched, self.link, self.combo = call(0x3EF860, 6), *(host.allocate(size) for size in (0x300, 0x200, 0x10, 0x10, 0x100))
        for at, size in ((self.ball, 0x300), (self.moves, 0x200), (self.combo, 0x100)):
            uc.mem_write(at, bytes(size))
        put(self.link, 0, 9, self.combo)             # what a pointer to an object points to
        self.kinds = host.allocate(4 * len(KINDS))
        for i, each in enumerate(KINDS):
            call(0x1B2D94, self.kinds + 4 * i, text_in(host.SCRATCH, each.encode()))
        put(self.ai + 0x28, self.settings)
        call(0x31E474, self.ai, self.settings, 0)
        if [word(self.ai + 0x81C + 4 * i) - self.ai for i in range(word(self.ai + 0x818))] != PLACES:
            raise SystemExit("her attacks stand in another order in the original's list")
        for i, at in enumerate(PLACES):
            put(self.ai + at + 8, self.entity)
            if word(self.ai + at + 0xC) != self.settings + SETTINGS_OF[i]:
                raise SystemExit(f"attack {i} has other settings in the original")
        put(self.entity + 0x16C, self.ai)

    def show(self, i):
        at, said = self.settings + SETTINGS_OF[i], host.out
        said.append(f"'{name_at(at + 0x24)}' '{name_at(at + 0x20)}' {byte(at + 0x28)} {byte(at + 0x29)} {byte(at + 0x50)} {byte(at + 0x51)}"
                    + "".join(f" {word(at + each):x}" for each in (0x2C, 0x48, 0x4C, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x80)) + "\n")
        if i in ARCS:
            said.append(f"arc '{name_at(at + 0x84)}' '{name_at(at + 0x88)}' {word(at + 0x8C):x} {word(at + 0x90):x} {word(at + 0x94):x} {word(at + 0x98):x} goes {byte(at + 0x9C)} '{name_at(at + 0xA0)}' {byte(at + 0xA4)} {byte(at + 0xA5)}\n")
        else:
            said.append(f"from {word(at + 0x84)}\n")
        if i == ROAR:
            said.append(f"ends '{name_at(at + 0x88)}'\n")
        if i in JUMPS:
            said.append(f"jumps {word(at + 0x88):x} {byte(at + 0x8C)}\n")
        for preset in (word(word(at + 8) + 4 * each) for each in range(word(at + 0xC))):
            said.append("preset" + "".join(f" {word(preset + each):x}" for each in (*range(0x18, 0x40, 4), 0x44, 0x50, 0x54)) + "".join(f" {byte(preset + each)}" for each in (0xC, 0x40, 0x41, 0x4C)) + "\n")

    def do(self, what, *given):
        ai, its, own = self.ai, self.settings, self.entity
        host.out.clear()
        if what == "attacks":
            put(its + 0x30, given[0])
            put(its + 0x10B0, *given[1:])
            call(0x3EEFD4, its)
            for i in range(len(PLACES)):
                self.show(i)
        elif what == "stands":
            for of, at in ((own, given[:3]), (self.samus, given[3:6])):
                for place, value in zip((0x70, 0x80, 0x90), at):
                    put(of + place, value)
            there, way, *normals, seconds = given[6:]
            now["samus"], now["spins"] = self.samus if there & 1 else 0, there >> 3 & 1
            put(self.samus + 0x150, self.moves if there & 4 else 0, self.ball if there & 2 else 0)
            uc.mem_write(self.ball + 0x284, bytes([way]))
            put(self.ball + 0xC0, *normals[:2])
            put(self.ball + 0xF8, *normals[2:])
            put(self.moves + 0x148, seconds)
        elif what == "queen":
            ahead, arcs, balls, last = given
            put(ai + 0x16BC, ahead)
            put(ai + 0x14D8, arcs)
            put(ai + 0x1514, self.link if balls else 0)
            self.forget()
            if last < len(PLACES):
                call(0x25794C, ai, ai + PLACES[last], 1)
        elif what == "may":
            call(0x2E3E90, asked := host.allocate(0x30), own, ai + 0x1DC)
            may = "".join(str(call(word(word(ai + at) + 0x24), ai + at, asked, 0) & 0xFF) for at in PLACES)
            for i, each in enumerate(may):
                found[f"{i} {each}"] += 1
            crushing, far = its + SETTINGS_OF[0], []
            for at in (0x5C5CF0, 0x5C5CA0):
                call(at, crushing, own)
                far.append(uc.reg_read(host.S0))
            host.out.append(f"may {may} least {far[0]:x} most {far[1]:x}\n")
        elif what == "begins":
            attack = ai + PLACES[given[0]]
            call(word(word(attack) + 0x18), attack)
            host.out.append(f"ahead {word(ai + 0x16BC)}\n")
        elif what == "nothing":
            which, seconds, there, since, left, delta = given
            nothing = ai + PLACES[NOTHING]
            put(self.combo + 8, ai + PLACES[which])
            put(self.combo + 0x10, seconds)
            put(ai + 0x16AC, self.combo if there else 0)
            put(ai + 0x16C4, since)
            put(nothing + 0x18, left)
            call(0x36CDE0, nothing)
            host.out.append(f"left {word(nothing + 0x18):x}\n")
            call(0x36CD1C, nothing, floats=(delta,))
            host.out.append(f"left {word(nothing + 0x18):x}\n")
            put(ai + 0x16AC, 0)
        elif what == "box":
            put(own + 0xD8, given[0])
            put(ai + 0x1774, given[1])
            call(0x5C2700, its, own, box := host.allocate(0x18))
            host.out.append("box" + "".join(f" {word(box + each):x}" for each in range(0, 0x18, 4)) + "\n")
        elif what == "hit":
            kinds, touched, colliders, now["kind"] = *given[:3], self.kinds + 4 * given[3]
            hit = host.allocate(0x80)
            uc.mem_write(hit, bytes(0x80))
            put(hit + 0x20, self.touched if touched else 0)
            put(hit + 0x64, kinds)
            put(own + 0x1A0, self.touched if colliders else 0)
            host.out.append(f"ignores {call(0x5C2644, its, own, hit) & 0xFF}\n")
        elif what == "cameras":
            put(its + 0x16C, *given)
            call(0x3EFAD4, its)
            at = its + 0x124
            host.out.append(f"cameras {byte(at)} {byte(at + 1)} {byte(at + 2)} {word(at + 4):x}" + "".join(f" | {word(each)} {byte(each + 4)} {word(each + 8):x} {word(each + 0xC):x} '{name_at(each + 0x10)}'" for each in (at + 8, at + 0x1C))
                            + f" chooses ahead {byte(its + 0x11C)}\n")
        elif what == "stages":
            put(TUNABLE + 0x90, *given)
            put(its + 0x30, 0)
            call(0x3EF81C, its)
            host.out.append(f"stages {word(its + 0x30)}" + "".join(f" {word(word(its + 0x34 + 4 * i) + 0xC):x}" for i in range(1, word(its + 0x30))) + "\n")
        elif what == "fails":
            call(0x5E766C, its, given[0])
            host.out.append(f"fails after {word(its + 0x10B8):x} {host.signed(call(0x5E7658, its))}\n")
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done


def requests(rng):
    a = rng.choice
    yield "attacks", 3, bits(rng.uniform(1, 30)), bits(rng.uniform(100, 900))
    around = lambda *of: a(of) + a((0, 0, 0.01, -0.01, rng.uniform(-300, 300)))  # noqa: E731
    for _ in range(4000):
        x, y = rng.uniform(-900, 900), rng.uniform(-500, 500)
        if rng.random() < 0.3:
            x, y = 0, 0
        normal = lambda: (bits(rng.uniform(-1, 1)), bits(a((1, 1, 0.95, 0.9500001, 0.9499999, -1, 0, float("nan"), rng.uniform(-1, 1)))))  # noqa: E731
        there = 1 | a((0, 2, 2, 2, 4, 4, 6)) | a((0, 8))
        yield ("stands", bits(x), bits(y), bits(rng.uniform(-90, 90)), bits(x + around(0, 1900, 2100, 2150, 2500, 1000)), bits(y + around(0, -225, 50, 430, -400, 200, -100)), bits(rng.uniform(-90, 90)), there, a((0, 1, 2, 2, 2, 2)),
               *normal(), *normal(), bits(a((0, 1, 1.0000001, 2, rng.uniform(0, 2)))))
        yield "queen", a((0, 0, 0, 1, 1, 2)), a((0, 1)), a((0, 0, 1)), a((WALK_BACK, WALK_BACK, 99, rng.randrange(25)))
        yield ("may",)
        if rng.random() < 0.3:
            yield "begins", a((WALK_BACK, WALK_FRONT, SHORT_ASSAULT, SHORT_ASSAULT_ABUSE))
            yield "nothing", a((NOTHING, NOTHING, 3)), bits(rng.uniform(0, 3)), a((0, 1, 1)), bits(a((0, 0.3, 0.3000001, rng.uniform(0, 1)))), bits(rng.uniform(0, 1)), bits(a((0.5, 1, 1 / 30)))
            yield "box", bits(rng.uniform(-300, 800)), bits(rng.uniform(-3000, 3000))
        yield "hit", a((0, 2, 4, 8, 0x80, 0x1000, 0x1000000, 0x1000002, 1 << rng.randrange(32), rng.randrange(1 << 32))), a((0, 1, 1, 1)), a((0, 1, 1, 1)), rng.randrange(len(KINDS))
    for _ in range(20):
        yield "cameras", rng.randrange(100), bits(rng.uniform(0, 3)), bits(rng.uniform(0, 3))
        yield "stages", bits(rng.uniform(0, 1)), bits(rng.uniform(0, 1))
        yield "fails", a((0, 6, 0xFFFFFFFF, rng.randrange(1 << 32)))


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), []
    for what, *given in requests(random.Random("queen_attacks")):
        line = " ".join([what, *(f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, *given)
        before = [*before[-3:], line]
        if said != wanted:
            at = next((i for i, (one, other) in enumerate(zip(wanted, said)) if one != other), min(len(wanted), len(said)))
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}, line {at}:\n  the original: {wanted[at:at + 1]}\n  ours:         {said[at:at + 1]} (of {len(wanted)} and {len(said)} lines)")
        asked[what] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    rare = [f"{i} {each}" for i in range(len(PLACES)) for each in (0, 1) if found[f"{i} {each}"] < 40]
    if rare != [f"{NOTHING} 0"]:                     # what does nothing may always come
        raise SystemExit(f"hardly any case of {rare}")
    print(", ".join(f"{n} {what}" for what, n in asked.items()))


if __name__ == "__main__":
    main()
