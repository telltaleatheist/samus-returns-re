#!/usr/bin/env python3
"""A gullugg's dive, ours (src/game/world/gullugg_ai.h) against the original's: the attack's settings (0x412364), that its AI has it (0x3685E8) and whether it is on its path (0x3685A4, 0x3A1800),
whether it may dive (0x5B0408, with 0x5E19D4, which `attack_choice` has), the action it shows (0x5B05E4), its begin, steps and end (0x330B9C, 0x330914, 0x33079C), and that something stopped it
(0x330520, 0x330604; 0x330544). Places, sizes and the actions at play are drawn; NaN are among them, but not where the level's walls are looked for.

Stood in for: the target (0x19E80C), what a thing is (0x1EB828, 0x1D28A0), which action plays (0x1BECA4, 0x5B3498) and the start of one (0x1E1FF8), the order to its navigation (0x1E2360, which `ai`
has), who hears of the movement's steps (0x2BA5B8, 0x2B90FC, which `enemy_movement` has), the way through the level's walls (0x5DE638, which `way_tests` and `spaces` have: here one round wall, by
the test's own reckoning), and for its AI's own part of 0x3685A4 and 0x3685E8 what all AIs do (0x25B630, 0x25C2B4).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import attack_choice  # noqa: E402
from attack_choice import NAN, bits, byte, guest, now, out, room, uc, word  # noqa: E402
from attack import real, signed  # noqa: E402

NAMES = {0x72EEEC: b"attackleftinit", 0x72EEF0: b"attackrightinit", 0x72EEF4: b"attacktopinit", 0x72EEF8: b"attackdowninit", 0x72EEFC: b"attackleftend", 0x72EF00: b"attackrightend",
         0x72EF04: b"attacktopend", 0x72EF08: b"attackdownend", 0x70861C: b"init", 0x707E54: b"attack", 0x7087C4: b"left", 0x708BB4: b"right", 0x707E74: b"attackleft", 0x707E78: b"attackright",
         0x707E84: b"attacktop", 0x707E64: b"attackdown", 0x708B78: b"relax", 0x708354: b"FullBody"}
MOVES, GULLUGG_MOVES, AI, SETTINGS, PRESET = 0x799CD4, 0x786688, 0x7865FC, 0x786458, 0x77C4A0
SPACE, STEP = 0x7000, 0x330520
found = collections.Counter()


def order():
    at = guest.arg(1)
    w = lambda *offsets: " ".join(f"{word(at + offset):x}" for offset in offsets)   # noqa: E731
    out.append(f"order {word(at + 0x28)} all {guest.arg(2)} look {w(4, 8, 0xC) if byte(at + 0x10) else '-'} much {w(0x14) if byte(at + 0x18) else '-'} place {w(0x2C, 0x30, 0x34) if byte(at + 0x38) else '-'}")
    return 0


def hears(joins):
    def its():
        now["hears"] = [each for each in now["hears"] if each != guest.arg(1)] + [guest.arg(1)] * joins
        return 0
    return its


def goes_through():
    """Whether a circle that is moved along a way comes to touch the wall."""
    space, layers, shape, place = (guest.arg(i) for i in range(4))
    way, listener = guest.words(uc.reg_read(attack_choice.attack.SP), 2)
    if space != SPACE or layers != 3 or listener or guest.words(shape + 0x44, 2) != (0, 0):
        raise SystemExit("the way through the level is asked for otherwise")
    x, y, along, up, radius = (real(word(at)) for at in (place + 0xC, place + 0x1C, way, way + 4, shape + 0x4C))
    if word(place + 0x2C):
        raise SystemExit("not in the plane")
    wall_x, wall_y, wall = now["wall"]
    # Where on the way it comes to touch it first; one that touches it from the start goes on.
    to_x, to_y, length, reach = x - wall_x, y - wall_y, math.hypot(along, up), wall + radius
    if length < 1e-6:
        return 0
    before = -(to_x * along + to_y * up) / length
    aside = to_x * to_x + to_y * to_y - before * before
    comes = before - math.sqrt(max(reach * reach - aside, 0))
    now["close"] = min(abs(reach * reach - aside) / reach, abs(comes), abs(comes - length)) < 0.05
    return int(aside < reach * reach and 0 <= comes <= length)


STANDS = {0x1BECA4: lambda: int(now["plays"] != "" and guest.said(guest.arg(1)) in now["plays"]), 0x5B3498: lambda: now["name"], 0x1E2360: order, 0x2BA5B8: hears(0), 0x2B90FC: hears(1),
          0x5DE638: goes_through, 0x1EB828: lambda: int(guest.arg(1) in now["is"].get(guest.arg(0), ())), 0x1D28A0: lambda: 1, 0x25B630: lambda: 0, 0x25C2B4: lambda: 1}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(attack_choice.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        guest.put(0x786504, 0, 0, 0)
        guest.put(PRESET + 8, 0x390094)
        guest.call(0x2EC3FC, self.ai_settings + 0x124)
        guest.put(self.ai_settings + 0x124, 0x6DC1F4)
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, self.ai_settings)
        self.dive = self.ai + 0x8D8
        guest.call(0x330F18, self.dive)
        guest.put(self.dive + 8, self.entity)
        self.ice = room(0xA0)
        self.navigation, self.mode, self.level = room(0x100), room(0x100), room(0x500)
        guest.put(self.entity + 0x19C, self.navigation)
        now["is"] = {self.ai_settings + 0x124: (SETTINGS,), self.ai: (AI,)}
        now["hears"] = []

    def do(self, what, *given):
        ai, dive, entity, moves = self.ai, self.dive, self.entity, self.moves
        if what == "settings":
            guest.call(0x412364, self.ai_settings)
            guest.call(0x3685E8, ai)
            its = self.ai_settings + 0x124
            out.append(f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)}")
            out.append("numbers " + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C)))
            preset = word(word(its + 8))
            out.append("preset " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C)) + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}")
            out.append(f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C) == dive)} {int(word(dive + 0xC) == its)} {int(word(dive + 0x10) == its)}")
        elif what == "around":
            how, plays, reach, her_reach, *places, speed = given
            here, there, wall = places[:3], places[3:6], places[6:]
            now["target"] = self.hers if how & 1 else 0
            guest.put(entity + 0x148, moves)
            now["is"][moves] = () if not how & 2 else (MOVES, GULLUGG_MOVES) if how & 4 else (MOVES,)
            uc.mem_write(moves + 0x81, bytes([how >> 3 & 1]))
            guest.put(moves + 0x128, speed, speed, speed)
            guest.put(moves + 0x90, speed, speed, speed, speed)
            uc.mem_write(ai + 0x920, bytes([how >> 4 & 1]))
            guest.put(guest.GAME + 0x318, self.level if how & 32 else 0)
            guest.put(self.level + 0x4D8, SPACE)
            guest.put(dive + 0x10, self.ai_settings + 0x124 if how & 64 else 0)
            uc.mem_write(ai + 0x8C1, bytes([how >> 7 & 1]))
            uc.mem_write(ai + 0x1A0, b"\1")
            guest.put(ai + 0x7F4, bits(5))               # it is on the screen for so long
            guest.put(entity + 0x16C, ai)
            guest.put(entity + 0x15C, self.animations[0])
            uc.mem_write(entity + 0x108, b"\0")
            now["plays"] = plays.strip("-")
            now["name"] = guest.new_name(room(4), now["plays"].encode())
            now["wall"] = [real(each) for each in wall]
            for whose, radius, at in ((entity, reach, here), (self.hers, her_reach, there)):
                guest.put(whose + 0xC0, radius)
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 3)
        elif what == "may":
            its = room(0x84)                         # that all attacks ask for is asked in vain
            guest.call(0x2EC3FC, its)
            guest.put(dive + 0xC, its)
            asked = room(0x30)
            guest.call(0x2E3E90, asked, entity, ai + 0x1DC)
            now["close"] = False
            guest.call(0x5B0408, dive, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "action":
            guest.put(entity + 0x15C, self.animations[0] if given[0] else 0)
            guest.call(0x5B05E4, dive, entity)
            out.append(f"action '{guest.said(uc.reg_read(guest.R[0]))}'")
            guest.put(entity + 0x15C, self.animations[0])
        elif what == "stepped":
            guest.call(STEP, dive, given[0])
        elif what == "ai":
            there, kind, at = given
            guest.put(self.navigation + 0x60, self.mode if there & 2 else 0)
            guest.put(self.mode + 8, kind)
            guest.put(self.mode + 0x64, at)
            guest.put(entity + 0x19C, self.navigation if there & 1 else 0)
            guest.call(0x3685A4, ai)
            out.append(f"on its path {byte(ai + 0x920)}")
            guest.put(entity + 0x19C, self.navigation)
        else:
            guest.put(entity + 0x1B4, self.ice if what == "ends" and given[0] else 0)
            uc.mem_write(self.ice + 0x44, bytes([5 if what == "ends" and given[0] == 2 else 0]))
            guest.call({"begins": 0x330B9C, "step": 0x330914, "ends": 0x33079C, "met": 0x330544}[what], dive, entity)
        if what in ("begins", "step", "ends", "met", "stepped"):
            w = lambda at, *offsets: " ".join(f"{word(at + offset):x}" for offset in offsets)   # noqa: E731
            if any(each != dive + 0x34 for each in now["hears"]):
                raise SystemExit("another hears of the steps")
            out.append(f"phase {word(dive + 0x30)} from {w(dive, 0x18, 0x1C, 0x20)} to {w(dive, 0x24, 0x28, 0x2C)} hears {len(now['hears'])}")
            angles = w(entity, 0xA4, 0xA8, 0xAC) if byte(entity + 0x108) else "-"
            out.append(f"turned {angles} along {byte(moves + 0x3F4)} speed {w(moves, 0x128, 0x12C, 0x130)} real {w(moves, 0x90, 0x94, 0x98, 0x9C)} air {byte(moves + 0x81)}")
        done = out[:]
        out.clear()
        return done


def main():
    rng = random.Random("gullugg_dive")
    a = rng.choice
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    ACTIONS = ("-", "relax", "attack", *(f"attack{way}{end}" for way in ("left", "right", "top", "down") for end in ("init", "", "", "end")))

    def requests():
        yield ("settings",)
        for _ in range(12):
            odd = rng.random() < 0.15
            f = lambda value: NAN if odd and rng.random() < 0.3 else bits(value)     # noqa: E731
            near = rng.random() < 0.3
            here = [rng.uniform(-3000, 3000), rng.uniform(-3000, 3000), a((0, 0, 7))]
            way, far = rng.uniform(-math.pi, math.pi), a((0, 5, 30, 100, 300, 550))
            way = a((way, way, 0, math.pi / 2, -math.pi / 2, math.pi, math.asin(0.4), -math.asin(0.9)))
            there = [here[0] + math.cos(way) * far, here[1] + math.sin(way) * far, a((0, 0, 9))]
            wall = [here[0] + (there[0] - here[0]) * rng.random() + rng.uniform(-60, 60), here[1] + (there[1] - here[1]) * rng.random() + rng.uniform(-60, 60), rng.uniform(1, 30)]
            most = lambda bit: bit if rng.random() < 0.9 else 0                      # noqa: E731
            how = lambda: sum(map(most, (1, 2, 4, 16, 32, 64))) | a((0, 8)) | (128 - most(128))   # noqa: E731
            around = lambda plays: ("around", how(), plays, f(a((0, 40, 25.5))), f(a((0, 50, 33))), *map(f, here), *map(f, there), *map(bits, wall), bits(a((0, 5, 300))))   # noqa: E731
            for plays in (a(ACTIONS), a(ACTIONS)):
                yield around(plays)
                if not odd:
                    yield ("may",)
                yield "action", a((1, 1, 1, 0))
                yield ("begins",)
                for plays in (a(ACTIONS), a(ACTIONS), a(ACTIONS)):
                    here = [here[0] + rng.uniform(-9, 9), here[1] + rng.uniform(-9, 9), here[2]] if not near else [there[0] + rng.uniform(-9, 9), there[1] + rng.uniform(-9, 9), 0]
                    yield around(plays)
                    for _ in range(2):
                        yield a((("step",), ("step",), ("step",), ("met",), ("stepped", a((1, 2, 3, 6, 6)))))
                yield "ends", a((0, 1, 2, 2))
            yield "ai", a((3, 3, 3, 1, 0)), a((2, 2, 1)), a((0, 1, 5, 0xFFFFFFFF, 0x80000001))

    count = left_out = 0
    for _ in range(120):
        theirs = Original()
        send("new")
        for line in requests():
            wanted = theirs.do(*line)
            got = send(*line)
            count += 1
            found.update([line[0]] + [" ".join(each.split()[:2]) for each in wanted] + [each[:11] + str("look -" in each) for each in wanted if each[:5] == "order"])
            if line[0] == "may" and now["close"]:
                left_out += 1                        # it nearly touches the wall, which the test's own reckoning can't tell
                continue
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("may 0", "may 1", "on its", "phase 0", "phase 1", "plays 'relax'", "order 1 allTrue", "order 1 allFalse", *(f"action 'attack{way}init'" for way in ("left", "right", "top", "down")),
                 *(f"plays 'attack{way}end'" for way in ("left", "right", "top", "down"))):
        if found[case] < 25:
            raise SystemExit(f"hardly any case of {case}: {found}")
    if left_out > 10:
        raise SystemExit(f"{left_out} left out")
    print(f"{count} requests alike, {found['may 1']} of {found['may']} may dive, {found['begins']} begun; {left_out} left out")


if __name__ == "__main__":
    main()
