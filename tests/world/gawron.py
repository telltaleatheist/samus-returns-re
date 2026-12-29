#!/usr/bin/env python3
"""A gawron, ours (src/game/world/gawron_ai.h) against the original's: the settings of its ram (0x3FD448 with 0x4463D4, 0x3FD428), that its AI has it (0x33024C), what a blow does to it (0x5C3990), whether it goes
by its settings' speed (0x5B0358), and the ram: its begin, steps and end (0x402524, 0x402344, 0x402328), that it takes its way (0x402264), the orders for its navigation (0x40258C, 0x401E48), its explosion with all
that it strikes and how (0x402068, 0x401F30, by the event 32: 0x330190), and what comes of meeting something or hurting someone (0x3301C4, 0x3302B0, 0x3302C8). Places, times and settings are drawn, NaN among them.

Stood in for: what `attack_choice` and `gullugg_dive` name, the order to its navigation (0x1E2360, which `ai` has), the start of an action (0x1E1FF8), whether one plays (0x19E888), what all AIs do then (0x258084,
0x258400, 0x256BA8), the hits (each one's own +0x8C, which `life` and `player_life` have), its own collider for them (0x5B51F8), and what is near it (0x1BD84C, which `spaces` has: here small round things by the
test's own reckoning).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gullugg_dive  # noqa: E402
from gullugg_dive import NAN, PRESET, attack_choice, bits, byte, guest, now, out, real, room, uc, word  # noqa: E402

AI, RAM, PART = 0x785B90, 0x7859EC, 0x790778
HIT, SPACE, OWN = guest.RETURN + 0xB00, 0x7000, 0x7100
OTHERS, SMALL, NINE = 3, 2.0, bits(9)
found = collections.Counter()
row = lambda all_of_them: " ".join(f"{each:x}" for each in all_of_them)          # noqa: E731


def order():
    """All of it, or what it says over the one before, which is nines."""
    at, whole = guest.arg(1), guest.arg(2)
    given = [(guest.words(at + offset, count) if byte(at + says) else () if whole else (NINE,) * count) for offset, count, says in ((4, 3, 0x10), (0x14, 1, 0x18), (0x2C, 3, 0x38))]
    if word(at + 0x28) != 1 or word(at + 0x1C) or byte(at + 0x24):
        raise SystemExit("another order")
    out.append("order " + " / ".join(row(each) or "-" for each in given))
    return 0


def plays():
    if uc.reg_read(attack_choice.attack.S0) != 0xBF800000 or guest.arg(2) or guest.arg(3) or word(uc.reg_read(attack_choice.attack.SP)):
        raise SystemExit("an action begins otherwise")
    out.append(f"plays {guest.said(guest.arg(1))}")
    return 1


def struck():
    at = guest.arg(1)
    if word(at + 0x20) != OWN or word(at + 8) != now["own"]:
        raise SystemExit("the hit is another's")
    out.append(f"hits {now['lives'][guest.arg(0)]} {word(at + 4):x} {word(at + 0x24):x} at {row(guest.words(at + 0x28, 9))} {word(at + 0x4C):x} {word(at + 0x50):x} effect {word(at + 0x60)} kinds {word(at + 0x64):x}")
    return 1


def circle():
    now["circle"] = [real(each) for each in guest.words(guest.arg(1), 3)]
    return guest.arg(0)


def near():
    listener, given = guest.words(uc.reg_read(attack_choice.attack.SP), 2)
    if guest.arg(0) != SPACE or guest.arg(1) != 0x20 or given or guest.words(guest.arg(3), 12) != (bits(1), 0, 0, 0, 0, bits(1), 0, 0, 0, 0, bits(1), 0):
        raise SystemExit("what is near is asked for otherwise")
    x, y, radius = now["circle"]
    met = [each for each, (its_x, its_y, layer) in enumerate(now["there"]) if layer == 0x20 and math.hypot(its_x - x, its_y - y) < radius + SMALL]
    for i, each in enumerate(met):
        guest.put(listener + 8 + 0x38 * i, now["colliders"][each])
        guest.put(now["colliders"][each] + 4, 100)      # held often enough
    guest.put(listener + 4, len(met))
    return int(bool(met))


for each, its in {0x1A5654: lambda: now["target"], 0x1E2360: order, 0x1E1FF8: plays, 0x19E888: lambda: int(now["flies"] and guest.said(guest.arg(1)) == "attackkamikaze" and not guest.arg(2)), 0x258084: lambda: 0,
                  0x258400: lambda: 0, 0x256BA8: lambda: 0, HIT: struck, 0x5B51F8: lambda: OWN if guest.arg(1) == 0x80 else 0, 0x1D1A80: circle, 0x1BD84C: near, 0x5426F8: lambda: 0, 0x1337E8: lambda: guest.arg(0),
                  0x19E928: lambda: room(guest.arg(0))}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(attack_choice.Original):
    def __init__(self, given):
        super().__init__()
        for at, text in {**gullugg_dive.NAMES, 0x707E70: b"attackkamikazeinit", 0x707E6C: b"attackkamikaze", 0x72D1D0: b"deathbutnotdrop", 0x708270: b"explode"}.items():
            guest.new_name(at, text)
        guest.put(PRESET + 8, 0x390094)
        guest.call(0x3FD774, 0)
        self.settings = its = uc.reg_read(guest.R[0])
        guest.put(its + 0x260, *given)
        self.ram = self.ai + 0x8DC
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, its)
        guest.put(self.ai + 0x814, its)
        guest.put(self.ram, 0x6DC5A4, 0, self.entity)
        guest.put(self.entity + 0x138, life := room(0x100))
        self.enemy_life = life
        guest.put(table := room(0x100) + 0x8C, HIT)
        now["lives"], self.others, now["colliders"], parts = {}, [], [], []
        for i in range(OTHERS + 1):
            whose = self.entity if i == OTHERS else room(0x1C8)
            guest.put(whose + 0x12C, its_life := room(0x100))
            guest.put(its_life, table - 0x8C)
            now["lives"][its_life] = i
            if i == OTHERS:
                break
            self.others.append(whose)
            part, collider, between = room(0x100), room(0x100), room(0x20)
            guest.put(collider + 8, between)
            guest.put(between + 8, part)
            guest.put(part + 8, whose)
            now["colliders"].append(collider)
            parts.append(part)
        now["own"] = self.entity
        guest.put(self.entity + 0x1A0, room(0x100))
        guest.put(self.entity + 0x158, self.moves)
        guest.put(guest.GAME + 0x318, level := room(0x500))
        guest.put(level + 0x4D8, SPACE)
        now["is"] = {its + 0x124: (RAM, attack_choice.SETTINGS), self.ai: (AI, 0x79A674), self.moves: (0x7915EC,), self.her_moves: (attack_choice.SAMUS, 0x7915EC), **{each: (PART, 0x79A8C8) for each in parts}}
        guest.call(0x3FD448, its)
        guest.call(0x33024C, self.ai, its, 0)
        guest.put(self.ai + 8, self.entity)

    def begun(self):
        its, ai, ram = self.settings + 0x124, self.ai, self.ram
        preset = word(word(its + 8))
        now["is"][preset] = (PRESET,)
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)} {word(its + 0x30)}",
                "numbers " + row(word(its + at) for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C)),
                "preset " + row(word(preset + at) for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}",
                f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C) == ram)} {int(word(ram + 0xC) == its)} {int(word(ram + 0x10) == its)} ai {byte(self.settings + 0x99)} {byte(self.settings + 0x54)} {byte(self.settings + 0x8C)}",
                f"ram '{guest.said(its + 0x84)}' {row(word(its + at) for at in (0x8C, 0x90, 0x94, 0xA0, 0xA8, 0xB0, 0xC4))} effect {word(its + 0x120)} kinds {word(its + 0x124):x}"]

    def do(self, what, *given):
        ai, ram, entity, moves = self.ai, self.ram, self.entity, self.moves
        if what == "around":
            how, frozen, struck_frozen, *numbers = given
            here, there = numbers[:3], numbers[3:6]
            now["tags"][0].clear()
            now["tags"][0].update(["Flying"] * (how & 1))
            now["target"], now["flies"] = self.hers, how >> 1 & 1
            for offset_of, thing in ((0x148, moves), (0x158, moves), (0x16C, ai), (0x15C, self.animations[0]), (0x160, room(0x100)), (0x19C, room(0x100))):
                guest.put(entity + offset_of, thing)
            guest.put(entity + 0x1B4, part := room(0x80))
            uc.mem_write(part + 0x44, bytes([frozen]))
            uc.mem_write(entity + 0x1C7, b"\0")
            uc.mem_write(self.enemy_life + 0xD4, b"\0")
            guest.put(self.settings + 0xC0, struck_frozen)
            now["there"] = []
            for i, whose in enumerate(self.others):
                x, y, layer = numbers[6 + 3 * i:9 + 3 * i]
                now["there"].append((real(x), real(y), layer))
                guest.put(whose + 0x70, x), guest.put(whose + 0x80, y), guest.put(whose + 0x90, 0)
            for whose, at in ((entity, here), (self.hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 7)
            return []
        if what == "asks":
            guest.call(0x5C3990, self.settings, entity)
            out.append(f"struck {uc.reg_read(guest.R[0])} specially {byte(self.enemy_life + 0xD4)}")
            guest.call(0x5B0358, ai)
            out.append(f"goes {uc.reg_read(guest.R[0])}")
        elif what == "step":
            uc.reg_write(attack_choice.attack.S0, given[0])
            guest.call(0x402344, ram)
        else:
            guest.call(*{"begins": (0x402524, ram), "ends": (0x402328, ram), "event": (0x402264, ram), "explodes": (0x330190, ai, 32, 0), "other": (0x330190, ai, 31, 0), "met": (0x3301C4, ai, room(0x40)),
                         "hurt": (0x3302B0, ai, self.hers, room(0x80))}[what])
            out[:] = sorted(out) if what == "explodes" else out
        out.append(f"ram {row(guest.words(ram + 0x14, 2))} {byte(ram + 0x1C)} {row(guest.words(ram + 0x20, 3))} looks {row(guest.words(moves + 0x48, 3))} always {byte(entity + 0x1C7)}")
        done = out[:]
        out.clear()
        return done


def main():
    rng = random.Random("gawron")
    a, u = rng.choice, rng.uniform
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def around(radius):
        here = u(-500, 500), u(-500, 500)
        there = here[0] + u(-600, 600), here[1] + u(-600, 600)
        its = [bits(each) for each in (*here, a((0, 0, 3)), *there, 0)]
        if rng.random() < 0.04:
            its[a((3, 4))] = NAN
        for _ in range(OTHERS):
            far, angle = radius + SMALL + a((-1, -1, 1)) * u(5, radius * 0.9), u(0, 6.28)   # not on the edge, where the space tells of a touch twice
            its += bits(here[0] + far * math.cos(angle)), bits(here[1] + far * math.sin(angle)), a((0x20, 0x20, 0x20, 0x80))
        return "around", a((0, 1, 2, 3)), a((0, 0, 1, 2)), a((0, 1, 2)), *its

    def requests(radius):
        yield around(radius)
        yield ("begins",)
        for _ in range(60):
            what = a(("around", "asks", "step", "step", "step", "step", "step", "step", "begins", "ends", "event", "explodes", "other", "met", "hurt"))
            yield around(radius) if what == "around" else (what, a((*map(bits, (0.05, 0.05, 1 / 30, 0.4, 1)), NAN if rng.random() < 0.1 else 0))) if what == "step" else (what,)

    count = 0
    for _ in range(50):
        radius = u(50, 200)
        given = [bits(each) for each in (u(0.3, 1.5), u(0, 1), u(0.3, 2), u(10, 200), radius, u(100, 5000), u(10, 50), u(0.1, 1), u(100, 2000))]
        theirs = Original(given)
        got, wanted = send("new", *given), theirs.begun()
        if got != wanted:
            raise SystemExit(f"the settings\n  original {wanted}\n  ours     {got}")
        for line in requests(radius):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0], *(" ".join(each.split()[:2]) for each in wanted if each[:4] in ("play", "hits", "stru", "goes")), *(each.split()[0] for each in wanted), *(["always"] if wanted and wanted[-1][-1] == "1" else [])])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("plays explode", "plays deathbutnotdrop", "order", "hits 0", "hits 3", "struck 0", "struck 1", "struck 2", "goes 0", "goes 1", "always"):
        if found[case] < 15:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, with {found['order']} orders, {found['hits']} hits and {found['plays explode']} rams that ended by themselves")


if __name__ == "__main__":
    main()
