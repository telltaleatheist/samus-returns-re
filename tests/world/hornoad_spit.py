#!/usr/bin/env python3
"""The spit of a stronger hornoad, ours (src/game/world/hornoad_stronger_ai.h) against the original's: the attack's settings (0x446854, 0x4464EC), that its AI has it after the jump (0x402714 with
0x3348D8, 0x3348A0), whether it may spit (0x5B1060 with 0x5E19D4), what it sees along the line or a curve in pieces, with places beside the two (0x5A39D4), how high it aims (0x5B150C) and which action that
is (0x5B138C), how the spit flies (0x334408), and whether its jump or its spit comes first (0x3686D8 with 0x5A1DA8). Places, angles, grounds and lines are drawn, NaN among the places where it aims.

Stood in for: what `attack_choice` and `drivel_bomb` name, and what a line comes to in the level (0x20B438), which is worked out here; ours asks its own space. Not in it: that the way of
some spits is its mouth's (the joint's turn, 0x19DFBC: here without a model), and the sight from its front and back, which `crawl` has.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import drivel_bomb  # noqa: E402
from drivel_bomb import NAN, PRESET, attack_choice, bits, byte, drop, guest, now, out, real, room, uc, word  # noqa: E402

SPIT, STRONGER, WEAKER = 0x786C94, 0x786FDC, 0x786F50
JUMP_ACTIONS = {0x730C50: b"attackcharge", 0x7308AC: b"attackchargesmall", 0x7308B0: b"attackchargemedium", 0x7308B4: b"attackcharge", 0x730510: b"attackchargesmall", 0x730514: b"attackchargemedium"}
JUMPS = {0x708B48: b"RABIDJUMP", 0x708D40: b"SMALLRABIDJUMP", 0x70888C: b"MEDIUMRABIDJUMP"}
found = collections.Counter()
drivel_bomb.SPAT["name"] = "hornoadspit"


def crosses():
    """Whether the line comes to the wall, a box, if there is one."""
    if guest.arg(1) & 0xFFFF != 3 or guest.arg(3):
        raise SystemExit("a line is asked for in another way")
    is_wall, at_x, at_y = now["wall"]
    if not is_wall:
        return 0
    x, y, to_x, to_y = struct.unpack("<4f", uc.mem_read(guest.arg(2), 16))
    now["close"] |= abs(x - at_x) <= 5.01 and abs(y - at_y) <= 5.01     # ours asks for lines that go into it, and this one begins there
    first, last = 0.0, 1.0
    for at, to, middle in ((x, to_x, at_x), (y, to_y, at_y)):
        if at == to:
            if not middle - 5 <= at <= middle + 5:
                return 0
            continue
        a, b = sorted(((middle - 5 - at) / (to - at), (middle + 5 - at) / (to - at)))
        first, last = max(first, a), min(last, b)
    now["close"] |= abs(first - last) * math.hypot(to_x - x, to_y - y) < 0.05
    return int(first <= last)


for each, its in {0x20B438: crosses, 0x25C2B4: lambda: 1}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(attack_choice.Original):
    def __init__(self):
        super().__init__()
        for at, text in {**drivel_bomb.gullugg_dive.NAMES, **JUMPS, **JUMP_ACTIONS, 0x70815C: b"DC_Shot", 0x708F44: b"Use DC_Shot Orientation", 0x70891C: b"MOVEMENT"}.items():
            guest.new_name(at, text)
        uc.mem_write(0x706AF0, b"\x1f")
        guest.put(0x76F260, room(0x70))
        guest.put(PRESET + 8, 0x390094)
        guest.call(0x446854, 0)
        self.settings = its = uc.reg_read(guest.R[0])
        self.jump, self.spit = self.ai + 0x8DC, self.ai + 0x8F8
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, its)
        guest.put(self.ai + 0x814, its)
        guest.call(0x3B7680, self.jump)
        guest.call(0x3348D8, self.spit)
        for each in (self.jump, self.spit):
            guest.put(each + 8, self.entity)
        now["is"] = {its + 0x1BC: (SPIT, attack_choice.SETTINGS), its + 0x130: (0x786C08, 0x77BC6C, attack_choice.SETTINGS), self.ai: (STRONGER, WEAKER, 0x79A674), self.moves: (0x799CD4, 0x7915EC),
                     self.her_moves: (attack_choice.SAMUS, 0x7915EC)}
        guest.call(0x4464EC, its)
        guest.put(its + 0x60, bits(300), bits(600))
        guest.call(0x402714, self.ai, its, 0)
        for at in (its + 0x130, its + 0x1BC):
            now["is"][word(word(at + 8))] = (PRESET,)
        guest.put(self.moves + 0x1C4, 3)
        guest.put(self.entity + 0x60, scene := room(0x4E0))
        guest.put(scene + 0x4D8, room(4))
        self.grounds = []                               # two of polygons, and one that is none
        for table in (0x6E7610, 0x6E7610, 0x6E74B8):
            guest.put(handle := room(12), 0, 1000, collider := room(0x90))
            guest.put(collider + 0x74, shape := room(0x90))
            guest.put(shape, table)
            if table == 0x6E7610:
                guest.put(shape + 0x44, room(0x90), 3)
            self.grounds.append(handle)

    def begun(self):
        its, ai, spit = self.settings + 0x1BC, self.ai, self.spit
        preset = word(word(its + 8))
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)} {word(its + 0x30)}",
                "numbers " + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x38, 0x3C, 0x40, 0x44, *range(0x9C, 0xB8, 4)))
                + f" {word(its + 0x34)} " + " ".join(f"'{guest.said(its + at)}'" for at in (0x8C, 0x90, 0x94, 0x98)),
                "preset " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}",
                f"{word(its + 0xC)} {word(ai + 0x818)} {int(word(ai + 0x81C) == self.jump)} {int(word(ai + 0x820) == spit)} {int(word(spit + 0xC) == its)} {int(word(spit + 0x10) == its)}"
                f" ai {byte(self.settings + 0x99)} {byte(self.settings + 0x54)} {byte(self.settings + 0x11C)}"]

    def do(self, what, *given):
        ai, entity, moves, hers, spit = self.ai, self.entity, self.moves, self.hers, self.spit
        now["close"] = False
        if what in ("sees", "may"):
            now["wall"] = (given[-3], real(given[-2]), real(given[-1]))
        if what == "around":
            how, *numbers = given
            here, there, angles, joint_at, toward = (numbers[i:i + 3] for i in range(0, 15, 3))
            now["tags"][0].clear()
            now["target"], now["on_screen"] = hers, how & 1
            now["joint"] = joint_at if how & 4 else ()
            for offset, thing in ((0x148, moves), (0x158, moves), (0x16C, ai), (0x15C, self.animations[0]), (0x160, room(0x100))):
                guest.put(entity + offset, thing)
            guest.put(hers + 0x148, self.her_moves, self.her_moves)
            guest.put(moves + 0xB4, *toward)
            guest.put(moves + 0xD0, 0x20 if how & 2 else 0)
            guest.put(hers + 0xC0, numbers[15])
            guest.put(self.settings + 0x1BC + 0xAC, *numbers[16:19])
            guest.put(ai + 0x7F4, bits(5))                  # it is on the screen for so long
            guest.put(ai + 0x2C8, bits(10 if how & 8 else 1))
            uc.mem_write(ai + 0x1A0, b"\1")
            guest.put(ai + 0x198, bits(1))
            guest.put(ai + 0x1C4, spit if how & 16 else 0)
            uc.mem_write(moves + 0x21C, bytes([6 if how & 32 else 0]))
            for whose, at in ((entity, here), (hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 7)
            guest.put(entity + 0xA4, *angles)
            guest.put(moves + 0x48, *numbers[19:22])
        elif what == "sees":
            how, pieces, *line = given[:-3]
            guest.put(at := room(0x10), *line)
            guest.put(guest.STACK_TOP - 64, pieces)
            guest.call(0x5A39D4, ai, how, at, at + 8)
            out.append(f"sees {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "may":
            guest.call(0x2E3E90, asked := room(0x30), entity, ai + 0x1DC)
            guest.put(asked + 4, given[0], given[0])
            guest.call(0x5B1060, spit, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "action":
            guest.call(0x5B138C, spit, entity)
            out.append(f"action '{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "spits":
            now["inside"] = given[0]
            drop.clear()
            guest.call(0x334408, spit)
            out.clear()
            if drop:
                x = lambda all_of_them: " ".join(f"{each:x}" for each in all_of_them)                        # noqa: E731
                out.append(f"drop {x(drop['at'])} angles {x(drop['angles'])} way {x(guest.words(drop['moves'] + 0x30, 3))} its {int(drop['shooter'][0] == word(entity))} gone {drop['gone']}")
            else:
                out.append("nothing")
        elif what == "made":
            guest.call(0x25794C, ai, spit if given[0] else self.jump, 1)
        elif what == "order":
            which, jumps_name, on, edge, her_on, her_edge, number = given
            guest.new_name(self.settings + 0x130 + 0x24, (*JUMPS.values(), b"OTHER")[jumps_name])
            for each, ground, its_edge in ((moves, on, edge), (self.her_moves, her_on, her_edge)):
                guest.put(each + 0xA0, self.grounds[ground - 1] if ground else 0, its_edge)
            now["random"] = [number]
            both = [self.jump, self.spit][::-1 if which & 4 else 1]
            may = [each for i, each in enumerate(both) if which >> i & 1]
            at = [room(8) for _ in may]
            for i, each in enumerate(may):
                guest.put(at[i], each, at[i + 1] if i + 1 < len(at) else 0)
            guest.call(0x2E3E90, asked := room(0x30), entity, ai + 0x1DC)
            guest.put(asked + 0x1C, len(at), at[0], at[-1])
            guest.call(0x3686D8, ai, asked, 0, 0)
            node, order = word(asked + 0x20), ""
            while node:
                order += str(int(word(node) == spit))
                node = word(node + 4)
            out.append(f"order {order} drawn {1 - len(now['random'])}")
            guest.new_name(self.settings + 0x130 + 0x24, b"RABIDJUMP")
        done = out[:]
        out.clear()
        return done


def main():
    rng = random.Random("hornoad_spit")
    a, u = rng.choice, rng.uniform
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def requests():
        for _ in range(30):
            side, turned = a((-1, 1)), a((1, 1, 1, 1, -1))
            here = [u(-3000, 3000), u(-900, 900)]
            there = [here[0] + side * a((u(0, 900), u(300, 850), u(300, 850), 0, 390)), here[1] + a((0, 0, u(-300, 300), u(-50, 500), u(300, 900)))]
            slope = a((0, 0, 0, u(-0.6, 0.6)))
            joint = [here[0] + side * 40, here[1] + u(0, 80)]
            how = sum(1 << i for i, chance in enumerate((0.9, 0.8, 0.8, 0.9, 0.3, 0.3)) if rng.random() < chance)
            angle = side * turned * a((*(math.pi / 2,) * 4, u(0, 3)))
            places = [*here, 0, *there, 0, slope, angle, 0, *joint, a((0, 7)), math.sin(slope), -math.cos(slope), 0, a((0, 40)), *(a((0, 0, 0, u(-30, 30))) for _ in range(3)), math.sin(angle), 0, 0]
            its = [bits(each) for each in places]
            is_odd = rng.random() < 0.05
            if is_odd:
                its[a((0, 1, 3, 4))] = NAN
            yield ("around", how, *its)
            x, y = there[0] - here[0], there[1] - here[1]

            def wall():
                along = u(0.1, 0.9)
                return int(rng.random() < 0.6), bits(here[0] + x * along + u(-20, 20)), bits(here[1] + y * along + 55 + a((0, 350 * along * (1 - along) * 2, u(-100, 200))) + u(-20, 20))
            if not is_odd:
                for _ in range(2):
                    yield ("sees", a((1, 3, 3)), a((3, 3, 1, 2, 5, 8)), *map(bits, (a((0, -5, u(-60, 60))), a((0, 55, u(-20, 80))), a((0, u(-50, 50))), a((0, 350, u(-100, 400))))), *wall())
                yield ("may", bits(a((abs(x), 500, 300, 900))), *wall())
            if rng.random() < 0.9:
                yield ("action",)
            if not is_odd:
                yield ("spits",)
            else:
                yield ("action",)
            if rng.random() < 0.4:
                yield "made", a((0, 1))
            yield ("order", a((3, 7, 3, 7, 1, 2)), a((0, 0, 0, 1, 2, 3)), a((1, 1, 1, 0, 2, 3)), a((0, 1, 2, 0x10000, 0x10003, 0x20000, 0x30000, 0x80000001, 0xFFFFFFFF)), a((1, 1, 1, 0, 2, 3)), a((0, 1, 0x10000, 0x20000, 0xFFFFFFFF)),
                   rng.randrange(1 << 31))

    count = close = 0
    for _ in range(120):
        theirs = Original()
        got, wanted = send("new"), theirs.begun()
        if got != wanted:
            raise SystemExit(f"the settings\n  original {wanted}\n  ours     {got}")
        for line in requests():
            if line[0] == "spits":
                line = (*line, inside := int(rng.random() < 0.3))
            wanted = theirs.do(*line)
            if line[0] == "spits":                          # a wall in the middle of the way that the original asked for, or none
                asked = [real(each) for each in drop.get("asked", ())]
                if inside and any(each != each for each in asked):   # straight above or below its mouth no number comes of it, and then nothing is in the way
                    continue
                line = (*line[:1], inside, *(bits((asked[i] + asked[i + 3]) / 2 if asked else 0) for i in (0, 1)))
            got = send(*line)
            if now["close"]:                                # two ways to reckon may differ there
                close += 1
                continue
            count += 1
            found.update([line[0], *wanted, *(each.split()[0] + " gone " + each.split()[-1] for each in wanted if each[:4] == "drop")])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("may 0", "may 1", "sees 0", "sees 1", "action 'attackspitup'", "action 'attackspitfrontup'", "action 'attackspitfront'", "nothing", "drop gone 0", "drop gone 1", "order 01 drawn 1", "order 10 drawn 1",
                 "order 0 drawn 0", "order 1 drawn 0"):
        if found[case] < 30:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike and {close} by a wall's edge or in it, {found['may 1']} of {found['may']} may spit; of {found['spits']} times {found['drop gone 0']} flew and {found['drop gone 1']} were gone at once")


if __name__ == "__main__":
    main()
