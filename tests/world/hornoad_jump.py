#!/usr/bin/env python3
"""A hornoad's jump, ours (src/game/world/hornoad_ai.h, finish_in_limits_attack.h) against the original's: the attack's settings (0x4126EC, 0x412B48, 0x41270C), that its AI has it (0x368978 with
0x3B7648, 0x396E14), whether it may jump (0x5BCED8 with 0x5BAD7C, 0x5BADA0, and all that 0x5E19D4 asks for by those settings, which `attack_choice` draws), which of the three jumps it is
(0x5C8D7C), how far that carries it (0x5BCF8C) and where it goes on to while it jumps (0x396CD4). Places, paths and lengths are drawn, NaN among them.

Stood in for: the target (0x19E80C), what a thing is (0x1EB828, 0x1D28A0), the order to its navigation (0x1E2360, which `ai` has), its action's tags (it has none), and for its AI's own part of
0x368978 what all AIs do (0x25C2B4). Not run, as ours leaves it out: how far the motion of another action would carry it (the rest of 0x5BCF8C, 0x5BAF10).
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
from gullugg_dive import NAN, PRESET, attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402
from attack_choice import S0, attack  # noqa: E402

NAMES = {0x708B48: b"RABIDJUMP", 0x730C50: b"attackcharge", 0x7308AC: b"attackchargesmall", 0x7308B0: b"attackchargemedium", 0x7308B4: b"attackcharge", 0x730510: b"attackchargesmall",
         0x730514: b"attackchargemedium", 0x708354: b"FullBody"}
MOVES, AI, SETTINGS, LIMITS = 0x799CD4, 0x786F50, 0x786C08, 0x77BC6C
found = collections.Counter()


class Original(attack_choice.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        guest.put(PRESET + 8, 0x390094)
        self.settings = its = room(0x1BC)
        uc.mem_write(its, bytes(uc.mem_read(self.ai_settings, 0x124)))
        guest.put(its, 0x6DCEB8)
        guest.call(0x432E90, its + 0x130)
        uc.mem_write(its + 0x99, b"\1")              # as 0x412B48 has it after that
        guest.call(0x4126EC, its)
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, its)
        guest.put(self.ai + 0x814, its)
        self.jump = self.ai + 0x8DC
        guest.call(0x3B7680, self.jump)
        guest.put(self.jump + 8, self.entity)
        self.navigation = room(0x100)
        now["is"] = {its + 0x130: (SETTINGS, LIMITS, attack_choice.SETTINGS), self.ai: (AI,), self.moves: (MOVES, 0x7915EC)}
        guest.call(0x41270C, its)
        guest.call(0x368978, self.ai)

    def begun(self):
        its, ai, jump = self.settings + 0x130, self.ai, self.jump
        preset = word(word(its + 8))
        now["is"][preset] = (PRESET,)
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)}",
                "numbers " + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x88)),
                "preset " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}",
                f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C) == jump)} {int(word(jump + 0xC) == its)} {int(word(jump + 0x10) == its)}",
                f"ai {byte(self.settings + 0x54)} {byte(self.settings + 0x11C)} {byte(self.settings + 0x99)}"]

    def do(self, what, *given):
        ai, jump, entity, moves, hers = self.ai, self.jump, self.entity, self.moves, self.hers
        if what == "around":
            how, *numbers = given
            here, there, angles, look, (reach, her_reach), lengths, points = numbers[:3], numbers[3:6], numbers[6:9], numbers[9:12], numbers[12:14], numbers[14:17], numbers[18:]
            for bit, offset, thing in ((1, 0x148, moves), (1, 0x158, moves), (2, 0x19C, self.navigation), (4, 0x15C, self.animations[0])):
                guest.put(entity + offset, thing if how & bit else 0)
            guest.put(entity + 0x16C, ai)
            guest.put(hers + 0x154, self.her_moves if how & 8 else 0)
            guest.put(moves + 0xA0, self.collider if how & 16 else 0)
            now["target"] = hers if how & 32 else 0
            uc.mem_write(ai + 0x2E, bytes([how >> 6 & 1]))
            guest.put(ai + 0x7F4, bits(5))               # it is on the screen for so long
            uc.mem_write(ai + 0x1A0, b"\1")
            for whose, radius, at in ((entity, reach, here), (hers, her_reach, there)):
                guest.put(whose + 0xC0, radius)
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 3)
            guest.put(entity + 0xA4, *angles)
            guest.put(moves + 0x48, *look)
            guest.put(self.settings + 0x124, *lengths)
            guest.put(ai + 0x4C, first := room(4 + 6 * len(points)), len(points) // 2)
            for i in range(len(points) // 2):
                guest.put(first + 12 * i, *points[2 * i:2 * i + 2], 1)
        elif what == "may":
            asked = room(0x30)
            guest.call(0x2E3E90, asked, entity, ai + 0x1DC)
            guest.put(asked + 4, given[0], given[0])
            uc.mem_write(asked + 0x11, bytes([given[1]]))
            guest.call(0x5BCED8, jump, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "action":
            guest.call(0x5E26D4, jump, entity)
            out.append(f"action '{guest.said(uc.reg_read(guest.R[0]))}'")
            guest.call(0x5BCF8C, jump)
            out.append(f"carries {uc.reg_read(S0):x}")
        elif what == "step":
            guest.call(0x396CD4, jump, entity)
        done = out[:]
        out.clear()
        return done


def main():
    rng = random.Random("hornoad_jump")
    a = rng.choice
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def requests():
        for _ in range(12):
            odd = rng.random() < 0.2
            f = lambda value: NAN if odd and rng.random() < 0.2 else bits(value)     # noqa: E731
            x, side = rng.uniform(-3000, 3000), a((-1, 1))
            here = [x, rng.uniform(-900, 900), a((0, 0, 7))]
            for _ in range(3):
                there = [x + side * a((1, 1, 1, -1)) * a((0, 60, 200, 300, 400, 500, 600, rng.uniform(0, 700))), here[1] + rng.uniform(-200, 200), 0]
                left, right = x - rng.uniform(0, 900), x + rng.uniform(0, 900)
                points = [] if rng.random() < 0.05 else [left, here[1], *((x, here[1] - 20) if rng.random() < 0.5 else ()), right, here[1]]
                turned = side * a((*(math.pi / 2,) * 9, math.pi / 2 + 0.0009, math.pi / 2 - 0.002, 1.2, 0))
                how = sum(bit if rng.random() < 0.96 else 0 for bit in (1, 2, 4, 16, 32, 64)) | a((0, 8))
                yield ("around", how, *map(f, here), *map(f, there), f(a((0, 0, 0, 0.3))), f(turned), f(a((0, 0, 0, -0.5))), f(math.sin(turned)), 0, 0, f(a((40, 60))), f(a((50, 33))),
                       *map(f, a(((255, 356, 509), (255, 356, 509), (100, 200, 300)))), len(points) // 2, *map(f, points))
                if how & 4:                            # 0x5E2D70 reads through null without one
                    yield "may", f(abs(there[0] - x)), a((1, 1, 0))
                yield ("action",)
                yield ("step",)

    count = 0
    for _ in range(150):
        theirs = Original()
        got, wanted = send("new"), theirs.begun()
        if got != wanted:
            raise SystemExit(f"the settings\n  original {wanted}\n  ours     {got}")
        for line in requests():
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0]] + [each[:9] if each[:5] == "order" else each for each in wanted])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("may 0", "may 1", "action 'attackcharge'", "action 'attackchargesmall'", "action 'attackchargemedium'", "carries bf800000", f"carries {bits(255):x}", f"carries {bits(356):x}",
                 f"carries {bits(509):x}", "order 1 a"):
        if found[case] < 25:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {found['may 1']} of {found['may']} may jump, {found['order 1 a']} times on its way")


if __name__ == "__main__":
    main()
