#!/usr/bin/env python3
"""A gravitt's claws and its shell, ours (src/game/world/gravitt_ai.h) against the original's: the settings (0x41200C, 0x411F48, 0x4120BC), that its AI has the attack (0x36845C with 0x330450),
whether it may use its claws (0x5B0390 with 0x5E19D4, which `attack_choice` draws, and how one that is seen from the side looks along its path, 0x5B30E8), what comes of a hit (0x368310), and of the adamant one (0x3F3654), which is made and set as the other (0x4442FC, 0x444234, 0x444254). Places, the line of its path, tags, and hits are drawn, NaN among them.

Stood in for: what `attack_choice` and `gullugg_dive` name, the start of an action (0x1E1FF8), and whether it sees its target (0x5A39D4), which `crawl` has.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gullugg_dive  # noqa: E402
from gullugg_dive import NAN, PRESET, attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402

MOVES, SIDE, AI, CLAWS = 0x799CD4, 0x791754, 0x7863CC, 0x786228
NAMES = {0x708ECC: b"Turn", 0x707F50: b"Buried", 0x707EFC: b"Block", 0x707F00: b"block", 0x7082BC: b"fall"}
found = collections.Counter()


def plays():
    out.append(f"plays {guest.said(guest.arg(1))} {guest.arg(2):x} {guest.arg(3)}")
    return int("Refused" not in now["tags"][0])


for each, its in {0x1E1FF8: plays, 0x5A39D4: lambda: now["sees"], 0x1337E8: lambda: 0}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(attack_choice.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        guest.put(PRESET + 8, 0x390094)
        self.settings = its = room(0x1B0)
        uc.mem_write(its, bytes(uc.mem_read(self.ai_settings, 0x124)))
        guest.put(its, 0x6DCDF8)
        guest.call(0x2EC3FC, its + 0x128)
        uc.mem_write(its + 0x99, b"\1")                # as 0x41200C has it after that
        guest.call(0x411F48, its)
        guest.put(its + 0x124, bits(280))
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, its)
        guest.put(self.ai + 0x814, its)
        self.claws = self.ai + 0x8DC
        guest.put(self.claws, 0x6D1AAC, 0, self.entity)
        guest.put(self.moves, 0x6D2968)
        now["is"] = {its + 0x128: (CLAWS, attack_choice.SETTINGS), self.ai: (AI, 0x79A674), self.moves: (MOVES, 0x7915EC, SIDE), self.her_moves: (attack_choice.SAMUS, 0x7915EC)}
        guest.call(0x4120BC, its)
        guest.call(0x36845C, self.ai)
        guest.put(self.moves + 0x3E0, room(0xEC))
        guest.call(0x4442FC, 0)
        self.adamant = uc.reg_read(guest.R[0])
        now["is"][self.adamant + 0x128] = (CLAWS, attack_choice.SETTINGS)
        guest.call(0x444234, self.adamant)
        guest.put(self.adamant + 0x124, bits(280))
        guest.call(0x444254, self.adamant)

    def begun(self):
        its, ai, claws = self.settings + 0x128, self.ai, self.claws
        preset = word(word(its + 8))
        now["is"][preset] = (PRESET,)
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)} {word(its + 0x30)}",
                "numbers " + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C)),
                "preset " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}",
                f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C) == claws)} {int(word(claws + 0xC) == its)} ai {byte(self.settings + 0x99)} {byte(self.settings + 0x54)} {byte(self.settings + 0x8C)}",
                f"adamant {byte(self.adamant + 0x99)} {byte(self.adamant + 0x54)} {byte(self.adamant + 0x8C)} '{guest.said(self.adamant + 0x128 + 0x24)}' {word(self.adamant + 0x128 + 0x7C):x} {word(self.adamant + 0x128 + 0xC)}"]

    def do(self, what, *given):
        ai, entity, moves, hers = self.ai, self.entity, self.moves, self.hers
        if what == "around":
            how, frozen, side, *numbers = given[:-1]
            here, there, line, up = numbers[:3], numbers[3:6], numbers[6:10], numbers[10]
            now["tags"][0].clear()
            now["tags"][0].update(each.replace("_", " ") for each in given[-1].split(",") if each != "-")
            now["sees"], now["target"] = how >> 1 & 1, hers
            for offset, thing in ((0x148, moves), (0x158, moves), (0x16C, ai), (0x15C, self.animations[0] if how & 1 else 0)):
                guest.put(entity + offset, thing)
            guest.put(entity + 0x1B4, part := room(0x80))
            uc.mem_write(part + 0x44, bytes([frozen]))
            guest.put(self.animations[0] + 0x128, side)
            uc.mem_write(moves + 0x278, b"\0")
            guest.put(moves + 0x288, *line)
            guest.put(hers + 0x14C, self.her_moves)
            uc.mem_write(self.her_moves + 0x81, bytes([how >> 2 & 1]))
            guest.put(self.her_moves + 0xA0, self.collider if how & 8 else 0)
            guest.put(self.her_moves + 0xC0, 0, up, 0)
            uc.mem_write(ai + 0x2E, bytes([how >> 4 & 1]))
            guest.put(ai + 0x7F4, bits(5))                  # it is on the screen for so long
            uc.mem_write(ai + 0x1A0, b"\1")
            guest.put(ai + 0x198, bits(1))
            for whose, at in ((entity, here), (hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 7)
        elif what == "may":
            asked = room(0x30)
            guest.call(0x2E3E90, asked, entity, ai + 0x1DC)
            guest.put(asked + 4, given[0], given[0])
            uc.mem_write(asked + 0x11, bytes([given[1]]))
            guest.call(0x5B0390, self.claws, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "hit":
            kinds, toward, normal, sleeps = given
            hit = room(0x80)
            guest.put(hit + 0x64, kinds)
            guest.put(hit + 0x38, toward)
            guest.put(hit + 0x44, normal)
            guest.call(0x368310, ai, hit)
            out.append(f"answer {uc.reg_read(guest.R[0])}")
            uc.mem_write(entity + 0x1C5, bytes([sleeps]))
            uc.mem_write(ai + 0x21C, bytes([sleeps]))
            uc.mem_write(ai + 0x48, b"\0")
            guest.call(0x3F3654, ai, hit)
            out.append(f"adamant {uc.reg_read(guest.R[0])} without turn {byte(hit + 0xF)} sleeps {byte(entity + 0x1C5)} {byte(ai + 0x21C)} noted {byte(ai + 0x48)}")
        done = out[:]
        out.clear()
        return done


def main():
    rng = random.Random("gravitt_claws")
    a, u = rng.choice, rng.uniform
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def requests():
        for _ in range(40):
            here, far = (u(-200, 200), u(-50, 50)), a((-300, -150, 150, 300, 50, 0))
            there = here[0] + far, here[1] + u(-40, 40)
            along = a(((100, 0), (60, 30), (0, 80), (0, 0), (-100, 0)))
            tags = ",".join(each for each, often in (("Turn", 0.12), ("Buried", 0.2), ("Block", 0.3), ("Refused", 0.2), ("Flying", 0.05)) if rng.random() < often) or "-"
            how = (rng.random() < 0.95) | 2 * (rng.random() < 0.9) | 4 * (rng.random() < 0.15) | 8 * (rng.random() < 0.9) | 16 * (rng.random() < 0.9)
            yield ("around", how, a((0, 0, 0, 0, 1, 2)), a((1, 1, 2, 2, 0, 5, 6)), *map(bits, (*here, 0, *there, 0, 10, 20, 10 + along[0], 20 + along[1])), a((bits(1), bits(1), bits(-1), 0)), tags)
            yield "may", bits(abs(far)), a((1, 1, 1, 0))
            for _ in range(3):
                kinds = a((0, 1, 1 << rng.randrange(27), 1 << rng.randrange(27), 0x2000, 0x2000, 0x2000, 0x2001, 0x2002, 0x2004))
                yield "hit", kinds, a((0, bits(0.5), bits(-0.5), bits(-0.0), NAN)), a((bits(-1), bits(-1), bits(-0.41), 0xBED1EB84, 0xBED1EB86, bits(-0.2), 0, bits(1), NAN)), a((0, 1))

    count = 0
    for _ in range(120):
        theirs = Original()
        got, wanted = send("new"), theirs.begun()
        if got != wanted:
            raise SystemExit(f"the settings\n  original {wanted}\n  ours     {got}")
        for line in requests():
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0], *wanted])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("may 0", "may 1", "answer 0", "answer 1", "answer 2", "plays block 0 0", *(f"adamant {answer} without turn 1 sleeps 0 0 noted 0" for answer in (0, 2))):
        if found[case] < 100:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {found['may 1']} of {found['may']} may claw; of {found['hit']} hits {found['answer 0']} go in, {found['answer 1']} hurt it buried and {found['answer 2']} do no harm")


if __name__ == "__main__":
    main()
