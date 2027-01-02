#!/usr/bin/env python3
"""The attacks of a moheek, ours (src/game/world/moheek_ai.h) against the original's: the settings (0x3FF15C, 0x35E108), that its AI has them (0x337620 with 0x24AE74 and 0x3960E8), whether it may
electrify its ground (0x5BACF0: not while another is at it), whether it may ram (0x59F5C0 with 0x5E19D4, which `attack_choice` draws, and the way along its path, 0x5A23B8, which `crawl` does), and where it goes on to while it does (0x24ACBC). Places, paths with corners of all kinds, and the settings are drawn, NaN among them.

Stood in for: what `hornoad_jump` names, how far the action carries it (0x59FA60: a drawn number, until that is compared by itself at the end, where the action's movement, 0x5B3938, is given), and whether it sees its target (0x5A39D4), which `crawl` does.
Not in it: what the electric attack does, which `electric_ground` has, and whether one that is seen from the side may ram: that one looks along its path in a way of its own (0x5B30E8), which `side_steps` has.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hornoad_jump  # noqa: E402
from hornoad_jump import NAN, PRESET, S0, attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402

CARRIES = 0x59FA60
NAMES = {0x7082D8: b"fDirX", 0x708A64: b"Params", 0x708354: b"FullBody"}
MOVES, SIDE, AI, RAM, ELECTRIC, SHARED = 0x799CD4, 0x791754, 0x787FE8, 0x77BE10, 0x77BBE0, 0x76F218
found = collections.Counter()


def carries():
    uc.reg_write(S0, now["carries"])
    return 0


def finds():
    if guest.said(guest.arg(1)) != "FullBody" or guest.said(guest.arg(2)) != guest.said(now["ram"] + 0x20) or guest.arg(3):
        raise SystemExit(f"it looks for '{guest.said(guest.arg(2))}' of '{guest.said(guest.arg(1))}'")
    guest.put(its := room(0x40), *[bits(1)] * 16)
    return its


def motion():
    x, y, z = now["moves"]
    guest.put(word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4), bits(1), 0, 0, x, 0, bits(1), 0, y, 0, 0, bits(1), z, 0, 0, 0, bits(1))
    return 0


for each, its in {CARRIES: carries, 0x5A39D4: lambda: now["sees"]}.items():
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(attack_choice.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        guest.put(PRESET + 8, 0x390094)
        self.settings = its = room(0x264)
        uc.mem_write(its, bytes(uc.mem_read(self.ai_settings, 0x124)))
        guest.put(its, 0x6DC378)
        guest.call(0x2EC3FC, its + 0x124)
        guest.call(0x35E108, its + 0x1B8)
        uc.mem_write(its + 0x99, b"\2")                # as 0x3FF364 has it after that
        guest.put(self.ai + 0x818, 0)
        guest.put(self.ai + 0x28, its)
        guest.put(self.ai + 0x814, its)
        self.ram = self.ai + 0x8F0
        self.electric = self.ai + 0x8DC
        guest.put(self.electric, 0x6D611C)
        guest.put(self.electric + 8, self.entity)
        guest.put(SHARED, room(0x71F4))
        guest.call(0x24AEAC, self.ram)
        guest.put(self.ram + 8, self.entity)
        self.navigation = room(0x100)
        now["is"] = {its + 0x124: (ELECTRIC, attack_choice.SETTINGS), its + 0x1B8: (RAM, attack_choice.SETTINGS), self.ai: (AI, 0x79A674), self.moves: (MOVES, 0x7915EC)}
        guest.call(0x3FF15C, its)
        guest.call(0x337620, self.ai)
        self.usual = guest.words(its + 0x250, 5)

    def begun(self):
        its, ai, ram = self.settings + 0x1B8, self.ai, self.ram
        return [*self.said(its), *self.said(self.settings + 0x124),
                f"{word(its + 0xC)} {int(word(ai + 0x81C) == ram)} {int(word(ram + 0xC) == its)} {int(word(ram + 0x10) == its)} follows {byte(self.settings + 0x99)}",
                f"{word(self.settings + 0x130)} {word(ai + 0x818)} {int(word(ai + 0x820) == self.electric)} {int(word(self.electric + 0xC) == self.settings + 0x124)} {int(word(self.electric + 0x10) == self.settings + 0x124)}"]

    def said(self, its):
        preset = word(word(its + 8))
        now["is"][preset] = (PRESET,)
        rams = its == self.settings + 0x1B8
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)} {word(its + 0x30)}",
                "numbers " + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, *((0x9C, 0xA0, 0xA8) if rams else ()))) + (f" {byte(its + 0x98)} {byte(its + 0xA4)} {byte(its + 0xA5)}" if rams else ""),
                "preset " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}"]

    def do(self, what, *given):
        ai, ram, entity, moves, hers = self.ai, self.ram, self.entity, self.moves, self.hers
        if what == "around":
            how, *numbers = given
            here, there, angles, look, (carried, reached_for), limits, (line, count), points = numbers[:3], numbers[3:6], numbers[6:9], numbers[9:12], numbers[12:14], numbers[14:17], numbers[17:19], numbers[19:]
            now["carries"], now["sees"] = carried, how >> 1 & 1
            for offset, thing in ((0x148, moves), (0x158, moves), (0x16C, ai), (0x19C, self.navigation), (0x15C, self.animations[0])):
                guest.put(entity + offset, thing if how & 4 or thing != self.navigation else 0)
            guest.put(moves, 0x6D2968 if how & 1 else 0x6CD730)
            now["is"][moves] = (MOVES, 0x7915EC) + ((SIDE,) if how & 1 else ())
            guest.put(moves + 0x28, self.walks if hasattr(self, "walks") else self.new_walks())
            guest.put(moves + 0x3E0, self.walks)
            uc.mem_write(moves + 0x25C, bytes([how >> 3 & 1]))
            uc.mem_write(moves + 0x2E8, bytes([how >> 4 & 1]))
            uc.mem_write(ai + 0x2E, bytes([how >> 5 & 1]))
            now["target"] = hers
            guest.put(ai + 0x30, reached_for)
            guest.put(ai + 0x7F4, bits(5))               # it is on the screen for so long
            uc.mem_write(ai + 0x1A0, b"\1")
            guest.put(ai + 0x198, bits(2))
            ram_settings = self.settings + 0x1B8
            uc.mem_write(ram_settings + 0x98, bytes([how >> 6 & 1]))
            uc.mem_write(ram_settings + 0xA4, bytes([how >> 7 & 1, how >> 8 & 1]))
            guest.put(ram_settings + 0x9C, *limits[:2])
            guest.put(ram_settings + 0xA8, limits[2])
            for whose, at in ((entity, here), (hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 7)                 # its angles and how it stands are both known
            guest.put(entity + 0xA4, *angles)
            guest.put(moves + 0x48, *look)
            for row, value in enumerate(look):           # and it stands so
                guest.put(entity + 0x64 + 0x10 * row + 8, value)
            guest.put(moves + 0x274, line)
            guest.put(ai + 0x4C, first := room(4 + 12 * count), count)
            uc.mem_write(ai + 0x68, bytes([how >> 9 & 1]))
            lengths = []
            for i in range(count):
                guest.put(first + 12 * i, *points[2 * i:2 * i + 2], 1)
            lengths = points[2 * count + 1:]
            guest.put(ai + 0x7C, at := room(4 * len(lengths) + 4), len(lengths))
            guest.put(at, *lengths)
        elif what == "may":
            asked = room(0x30)
            guest.call(0x2E3E90, asked, entity, ai + 0x1DC)
            guest.put(asked + 4, given[0], given[0])
            uc.mem_write(asked + 0x11, bytes([given[1]]))
            guest.call(0x59F5C0, ram, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "electrifies":
            asked = room(0x30)
            guest.call(0x2E3E90, asked, entity, ai + 0x1DC)
            guest.put(asked + 4, given[0], given[0])
            uc.mem_write(asked + 0x11, bytes([given[1]]))
            uc.mem_write(word(SHARED) + 0x164, bytes([given[2]]))
            guest.call(0x5BACF0, self.electric, asked, 0)
            out.append(f"electrifies {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "carries":
            plays, *angles = given
            guest.put(entity + 0xA4, *angles)
            guest.put(entity + 0xBC, 7)
            guest.put(entity + 0x15C, self.animations[0] if plays else 0)
            now["ram"] = self.settings + 0x1B8
            guest.call(CARRIES, ram)
            out.append(f"carries {uc.reg_read(S0):x}")
        elif what == "step":
            guest.call(0x24ACBC, ram, entity)
        done = out[:]
        out.clear()
        return done

    def new_walks(self):
        self.walks = room(0xEC)
        uc.mem_write(self.walks + 0xDB, b"\1")
        return self.walks


def main():
    rng = random.Random("moheek_ram")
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
            odd = rng.random() < 0.15
            f = lambda value: NAN if odd and rng.random() < 0.2 else bits(value)     # noqa: E731
            points, at, way = [], [0.0, 0.0], a((0, 1, 2, 3))
            for _ in range(a((1, 2, 3, 3, 4, 5))):
                points.append(tuple(at))
                angle, far = way * math.pi / 2 + a((0, 0, 0.3, 0.9, 1.0)), a((30, 100, 200))
                at = [at[0] + far * math.cos(angle), at[1] + far * math.sin(angle)]
                way += a((0, 1, -1))
            lines = len(points) - 1
            closed = len(points) > 2 and rng.random() < 0.2
            count = len(points) if closed else lines
            lengths = [math.dist(points[i], points[(i + 1) % len(points)]) for i in range(count)]
            for _ in range(3):
                def beside():
                    if not lines:
                        return 0.0, 0.0
                    i = rng.randrange(lines)
                    share = a((0.0, 1.0, rng.uniform(0, 1), rng.uniform(0, 1), min(1, 36 / lengths[i]), min(1, 38 / lengths[i])))
                    (x, y), (to_x, to_y) = points[i], points[i + 1]
                    return x + share * (to_x - x), y + share * (to_y - y)
                here, there = beside(), beside()
                look = a(((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0)))
                how = a((0, 1)) | 2 * (rng.random() < 0.9) | 4 * (rng.random() < 0.95) | 8 * a((0, 1)) | 16 * (rng.random() < 0.2) | 32 * (rng.random() < 0.93) | 64 * a((1, 1, 0)) | 128 * a((0, 1)) | 256 * a((0, 1)) | 512 * closed
                yield ("around", how, *(bits(each) for each in here), 0, *(bits(each) for each in there), 0, 0, bits(a((math.pi / 2, -math.pi / 2, 0.5))), 0, *map(bits, look), f(a((0, 150, 400))), f(a((0, 1, 5))),
                       f(a((-1, -1, 0, 100))), f(a((-1, -1, 0, 150))), f(a((-1, -1, 0.5))), rng.randrange(lines) if lines else 0, len(points), *(bits(each) for at in points for each in at), count, *map(bits, lengths))
                if not how & 1:
                    yield "may", bits(math.dist(here, there)), a((1, 1, 0))
                if rng.random() < 0.5:
                    yield "electrifies", bits(a((math.dist(here, there), 100, 599, 601))), a((1, 1, 0)), int(rng.random() < 0.3)
                yield ("step",)

    count = 0
    for _ in range(80):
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
    uc.hook_del(guest.HOOKS.pop(CARRIES))
    for at, its in {0x1BBCD4: finds, 0x5B3938: motion}.items():
        if at in guest.HOOKS:
            uc.hook_del(guest.HOOKS.pop(at))
        guest.CALLED[at] = its
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
    rng = random.Random("how far it carries")
    for _ in range(400):
        now["moves"] = [int(each, 16) for each in send("moves", *(bits(rng.choice((0.0, 0.0, rng.uniform(-400, 400)))) for _ in range(3)))[0].split()]
        line = "carries", int(rng.random() < 0.9), *(bits(rng.choice((0.0, math.pi / 2, -math.pi / 2, rng.uniform(-3, 3)))) for _ in range(3))
        wanted, got = theirs.do(*line), send(*line)
        found["carried"] += wanted not in (["carries 0"], ["carries bf800000"])
        found["it plays nothing"] += wanted == ["carries bf800000"]
        if wanted != got:
            raise SystemExit(f"{line}, moves {now['moves']}\n  original {wanted}\n  ours     {got}")
    for case in ("carried", "it plays nothing"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found}")
    for case in ("may 0", "may 1", "order 1 a", "electrifies 0", "electrifies 1"):
        if found[case] < 100:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {found['may 1']} of {found['may']} may ram, {found['order 1 a']} times on its way, {found['electrifies 1']} of {found['electrifies']} may electrify; {found['carried']} ways of its action alike")


if __name__ == "__main__":
    main()
