#!/usr/bin/env python3
"""The drops of acid that a drivel lets fall, ours (src/game/world/drivel_ai.h) against the original's: the settings (0x3FD3A0 with 0x42C578, 0x3FD08C, 0x3FD0AC), that its AI has the attack (0x32FF18 with 0x395DC4),
whether it may let one fall (0x5BAC58 with 0x5E19D4, which `attack_choice` draws), what a blow does to it (0x5C3960), whether it goes by its settings' speed (0x5B0320), and the drop: where it begins, how it lies and moves and who shot it, and that one which begins inside
something is gone (0x395AC4 with 0x1EF544). Places, the joint, settings and tags are drawn, NaN among them.

Stood in for: what `attack_choice` and `gullugg_dive` name, whether the drivel is on the screen (0x1BE718), where its joint is (0x1BD000), the drop that is made (0x1C8540) with its movement (0x1E9878), and what is in its way
(0x36B2B0, which `missiles_among_shapes` has): ours has a wall there where the original asked. Not in it: a drop that falls the way that the joint points (0x19DFBC), as there is no model here.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gullugg_dive  # noqa: E402
from gullugg_dive import NAN, PRESET, attack_choice, bits, byte, guest, now, out, real, room, uc, word  # noqa: E402

AI, BOMB = 0x783D3C, 0x783B98
DROP, SHOOTER = guest.RETURN + 0xB00, guest.RETURN + 0xB04
found = collections.Counter()
drop, SPAT = {}, {"name": "drivelacidbomb"}


def made():
    if guest.said(guest.arg(2)) != SPAT["name"] or byte(guest.arg(3)) != 0x1F:
        raise SystemExit("a drop is made otherwise")
    entity, moves = room(0x1C8), room(0x400)
    guest.put(moves, table := room(0x140))
    guest.put(table + 0xF0, SHOOTER, 0, 0, 0, 0, DROP)
    drop.update(entity=entity, moves=moves, gone=0, asked=())
    now["is"][moves] = Everything()
    return entity


class Everything:
    def __contains__(self, _):
        return True


def keep(name, count=3):
    def its():
        drop[name] = guest.words(guest.arg(1), count)
        return 0
    return its


def in_the_way():
    if guest.arg(3) or word(uc.reg_read(attack_choice.attack.SP)) != 1:
        raise SystemExit("what is in the way is asked for otherwise")
    drop["asked"] = (*guest.words(guest.arg(1), 3), *guest.words(guest.arg(2), 3))
    return now["inside"]


def gone():
    drop["gone"] = 1
    return 0


def joint():
    if not now["joint"]:
        return 0
    guest.put(guest.arg(2), *now["joint"])
    return 1


for each, its in {0x1BE718: lambda: now["on_screen"], 0x1A5654: lambda: now["target"], 0x1BD000: joint, 0x1C8540: made, 0x1E9878: lambda: drop["moves"], SHOOTER: keep("shooter", 1), DROP: lambda: 0, 0x1D73E0: keep("at"), 0x1D7200: keep("angles"),
                  0x36B2B0: in_the_way, 0x1D71EC: gone, 0x19DFBC: lambda: 0, 0x1337E8: lambda: 0, 0x19E928: lambda: room(guest.arg(0))}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(attack_choice.Original):
    def __init__(self):
        super().__init__()
        for at, text in {**gullugg_dive.NAMES, 0x70815C: b"DC_Shot", 0x708F44: b"Use DC_Shot Orientation", 0x70891C: b"MOVEMENT"}.items():
            guest.new_name(at, text)
        uc.mem_write(0x706AF0, b"\x1f")
        guest.put(0x76F260, room(0x70))
        guest.put(PRESET + 8, 0x390094)
        guest.call(0x3FD3A0, 0)
        self.settings = its = uc.reg_read(guest.R[0])
        guest.call(0x3FD08C, its)
        self.bomb = self.ai + 0x8DC
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, its)
        guest.put(self.ai + 0x814, its)
        guest.put(self.bomb, 0x6D5D28, 0, self.entity)
        now["is"] = {its + 0x124: (BOMB, attack_choice.SETTINGS), self.ai: (AI, 0x79A674), self.moves: (0x7915EC,), self.her_moves: (attack_choice.SAMUS, 0x7915EC)}
        guest.call(0x3FD0AC, its)
        guest.call(0x32FF18, self.ai, its, 0)

    def begun(self):
        its, ai, bomb = self.settings + 0x124, self.ai, self.bomb
        preset = word(word(its + 8))
        now["is"][preset] = (PRESET,)
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)} {word(its + 0x30)}",
                "numbers " + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C)),
                "preset " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}",
                f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C) == bomb)} {int(word(bomb + 0xC) == its)} {int(word(bomb + 0x10) == its)} ai {byte(self.settings + 0x99)} {byte(self.settings + 0x54)} {byte(self.settings + 0x8C)}",
                f"bomb {word(its + 0x84):x} '{guest.said(its + 0x88)}' " + " ".join(f"{each:x}" for each in guest.words(its + 0x8C, 3))]

    def do(self, what, *given):
        ai, entity, moves, hers = self.ai, self.entity, self.moves, self.hers
        if what == "around":
            how, frozen, struck, within, *numbers = given
            here, there, offset, joint_at = (numbers[i:i + 3] for i in (0, 3, 6, 9))
            now["tags"][0].clear()
            now["tags"][0].update(["Flying"] * (how & 1))
            now["target"], now["on_screen"], now["inside"] = hers, how >> 1 & 1, how >> 2 & 1
            now["joint"] = joint_at if how & 8 else ()
            for offset_of, thing in ((0x148, moves), (0x158, moves), (0x16C, ai), (0x15C, self.animations[0]), (0x160, room(0x100))):
                guest.put(entity + offset_of, thing)
            guest.put(entity + 0x1B4, part := room(0x80))
            uc.mem_write(part + 0x44, bytes([frozen]))
            guest.put(self.settings + 0xC0, struck)
            guest.put(self.settings + 0x124 + 0x84, within)
            guest.put(self.settings + 0x124 + 0x8C, *offset)
            guest.put(ai + 0x7F4, bits(5))                  # it is on the screen for so long
            uc.mem_write(ai + 0x2E, bytes([how >> 4 & 1]))
            guest.put(ai + 0x2C8, bits(10 if how & 32 else 1))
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
            guest.call(0x5BAC58, self.bomb, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
            guest.call(0x5C3960, self.settings, entity)
            out.append(f"struck {uc.reg_read(guest.R[0])}")
            guest.call(0x5B0320, ai)
            out.append(f"goes {uc.reg_read(guest.R[0])}")
        elif what == "falls":
            drop.clear()
            guest.call(0x395AC4, self.bomb)
            out.clear()                                     # what `attack` says of a turn
            if drop:
                x = lambda all_of_them: " ".join(f"{each:x}" for each in all_of_them)                        # noqa: E731
                out.append(f"drop {x(drop['at'])} angles {x(drop['angles'])} way {x(guest.words(drop['moves'] + 0x30, 3))} its {int(drop['shooter'][0] == word(entity))} gone {drop['gone']}")
            else:
                out.append("nothing")
        done = out[:]
        out.clear()
        return done


def main():
    rng = random.Random("drivel_bomb")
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
            here, within = (u(-200, 200), u(-50, 50)), a((100, 100, 40, 0))
            there = here[0] + a((within, -within, 0, u(-150, 150), u(-150, 150))), here[1] + a((0, -200, -200, -200, 50))
            how = (rng.random() < 0.9) | 2 * (rng.random() < 0.9) | 4 * (rng.random() < 0.3) | 8 * (rng.random() < 0.8) | 16 * (rng.random() < 0.9) | 32 * (rng.random() < 0.9)
            its = [bits(each) for each in (*here, 0, *there, 0, *(a((0, 0, u(-30, 30))) for _ in range(3)), here[0] + u(-40, 40), here[1] + u(-40, 40), a((0, 5)))]
            if rng.random() < 0.05:
                its[a((0, 1, 3, 4))] = NAN
            yield ("around", how, a((0, 0, 0, 1, 2)), a((0, 1, 2)), bits(within), *its)
            yield "may", bits(a((200, 999, 1001)))
            if NAN not in its:
                yield ("falls",)

    count = 0
    for _ in range(60):
        theirs = Original()
        got, wanted = send("new"), theirs.begun()
        if got != wanted:
            raise SystemExit(f"the settings\n  original {wanted}\n  ours     {got}")
        for line in requests():
            wanted = theirs.do(*line)
            if line[0] == "falls":                          # a wall in the middle of the way that the original asked for, or none
                asked = [real(each) for each in drop.get("asked", ())]
                line = (*line, now["inside"], *(bits((asked[i] + asked[i + 3]) / 2 if asked else 0) for i in (0, 1)))
            got = send(*line)
            count += 1
            found.update([line[0], *wanted, *(each.split()[0] + " gone " + each.split()[-1] for each in wanted if each[:4] == "drop")])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("may 0", "may 1", "struck 0", "struck 1", "struck 2", "goes 0", "goes 1", "nothing", "drop gone 0", "drop gone 1"):
        if found[case] < 100:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {found['may 1']} of {found['may']} may let a drop fall; of {found['falls']} times {found['drop gone 0']} fell and {found['drop gone 1']} were gone at once")


if __name__ == "__main__":
    main()
