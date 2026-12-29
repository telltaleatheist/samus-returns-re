#!/usr/bin/env python3
"""A tsumuri without its trail, ours (src/game/world/tsumuri_ai.h, trail_attack.h) against the original's: the settings of its attacks (0x413D20 with 0x413C20, 0x4330F8, 0x39598C) and what a blow does to it
(0x5C545C), how far off its target is along its path (0x5B7170), whether it sees that and for how long (0x371684), what comes of a hit on it (0x3717A8), and what its ram would play once it has hurt
someone (0x324910), and how its action turns it to its other side (0x351C7C with number 147, 0x354200, 0x1D7200) or plays another, by chance (number 20, 0x352508). Paths, places, angles, hits and tags are drawn. The hits have a NaN at times;
a place is none, as the original then never ends.

Stood in for: what `attack_choice` and `gullugg_dive` name, whether it sees its target (0x5A39D4, which `crawl` has), the start of an action (0x1E1FF8), and whether one is at play (0x19E888).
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
from attack_choice import S0  # noqa: E402

MOVES, AI, TRAIL, DROOL = 0x799CD4, 0x78BA58, 0x77BF28, 0x78B688
NAMES = {0x707F14: b"body", 0x7080D4: b"Crazy", 0x7081F4: b"DROOL", 0x708B30: b"protection", 0x73ED00: b"attackramrecoil"}
found = collections.Counter()


def says_yes():                                      # a flag of an action's arguments
    if guest.arg(1) == 0x708B58:
        uc.mem_write(guest.arg(2), bytes([now["raw"]]))
    if guest.arg(1) in (0x70831C, 0x70868C):
        uc.mem_write(guest.arg(2), bytes([now["another"][guest.arg(1) == 0x70868C]]))
    return 1


def says_number():                                   # "Frame" and "Probability"
    guest.put(guest.arg(2), now["another"][2 + (guest.arg(1) == 0x708B08)])
    return 1


def attacks():
    out.append(f"attacks {guest.said(guest.arg(1))} {guest.arg(2):x} {guest.arg(3)}")
    return 1


def plays():
    out.append(f"plays {guest.said(guest.arg(1))} {guest.arg(2):x} {guest.arg(3)}")
    return 1


for each, its in {0x1E1FF8: plays, 0x5A39D4: lambda: now["sees"], 0x1337E8: lambda: 0, 0x1BE080: says_yes, 0x5E0238: says_number, 0x1D988C: says_number, 0x2E45B0: attacks, 0x163DE0: lambda: 0, 0x19E888: lambda: int("Plays" in now["tags"][0])}.items():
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
        table, old = word(self.ai), self.ai
        self.ai = ai = room(0x9E4)
        guest.call(0x25C504, ai)
        guest.put(ai, table)
        guest.put(ai + 8, self.entity)
        self.settings = its = room(0x274)
        uc.mem_write(its, bytes(uc.mem_read(self.ai_settings, 0x124)))
        guest.put(its, 0x6DD03C)
        guest.call(0x4330F8, its + 0x13C)
        guest.call(0x4330F8, its + 0x1D8)
        uc.mem_write(its + 0x99, b"\2")                # as 0x413960 has it after that
        guest.put(its + 0xC0, 3)                       # as an AI's settings begin (0x4386B4), and the next
        uc.mem_write(its + 0x98, b"\1")
        guest.put(ai + 0x28, its)
        guest.put(ai + 0x814, its)
        self.ram = ai + 0x8F4
        guest.call(0x324978, self.ram)
        guest.put(self.ram + 8, self.entity)
        now["is"] = {its + 0x13C: (DROOL, TRAIL, attack_choice.SETTINGS), its + 0x1D8: (DROOL, TRAIL, attack_choice.SETTINGS), ai: (AI, 0x79A674), self.moves: (MOVES, 0x7915EC), self.her_moves: (attack_choice.SAMUS, 0x7915EC)}
        now["is"].pop(old, None)
        self.collision = room(0x100)
        guest.put(self.entity + 0x1A0, self.collision)
        rows = room(0x1C * 3)
        guest.put(self.collision + 0x30, rows, 3)
        self.touched = [room(0x90) for _ in range(3)]
        for i, (at, name) in enumerate(zip(self.touched, (b"body", b"protection", b"other"))):
            guest.new_name(rows + 0x1C * i + 4, name)
            guest.put(rows + 0x1C * i + 0x18, at)
        self.hittable = room(0x90)

    def attacks_begun(self, its):
        preset = word(word(its + 8))
        now["is"][preset] = (PRESET,)
        return [f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {byte(its + 0x29)} {byte(its + 0x50)} {byte(its + 0x51)} {word(its + 0x4C)} {word(its + 0x30)} '{guest.said(its + 0x84)}' '{guest.said(its + 0x88)}'",
                "numbers " + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x8C, 0x90, 0x94, 0x98)),
                f"preset {word(its + 0xC)} " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
                + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)} {word(preset + 0x44)} {byte(preset + 0x4C)}"]

    def do(self, what, *given):
        ai, entity, moves, hers = self.ai, self.entity, self.moves, self.hers
        if what == "new":
            guest.put(self.settings + 0x124, given[0], bits(50), *given[1:3], 0, 0)
            guest.call(0x413D20, self.settings)
            out.extend(self.attacks_begun(self.settings + 0x13C) + self.attacks_begun(self.settings + 0x1D8))
        elif what == "around":
            how, frozen, *numbers = given[:-1]
            here, there, angles, touches_at, box, (high, low) = numbers[:3], numbers[3:6], numbers[6:9], numbers[9:12], numbers[12:14], numbers[14:16]
            now["tags"][0].clear()
            now["tags"][0].update(given[-1].split(","))
            now["target"], now["sees"] = hers if how & 1 else 0, how >> 1 & how & 1
            guest.put(entity + 0x16C, ai)
            guest.put(entity + 0x148, moves if how & 4 else 0)
            guest.put(entity + 0x15C, self.animations[0] if how & 8 else 0)
            guest.put(entity + 0x1B4, part := room(0x80))
            uc.mem_write(part + 0x44, bytes([frozen]))
            guest.put(moves + 0x1BC, usual := room(0x90), by := room(0x90) if how & 16 else 0)
            for at in (usual, by):
                if at:
                    guest.put(at + 0x74, 1 if how & 32 else 0)
            guest.put(hers + 0x148, self.her_moves if how & 64 else 0)
            guest.put(hers + 0x14C, self.her_moves if how & 64 else 0)
            guest.put(self.her_moves + 0xA0, self.collider if how & 128 else 0)
            guest.put(self.her_moves + 0xA8, *touches_at)
            guest.put(self.her_moves + 0x240, self.hittable if how & 256 else 0)
            guest.put(self.hittable + 0x78, 0, box[0], 0, box[1])
            uc.mem_write(self.hittable + 0x8E, b"\0")
            uc.mem_write(ai + 0x2E, bytes([how >> 9 & 1]))
            guest.put(hers + 0xD0, high)
            guest.put(entity + 0xD8, low)
            for whose, at in ((entity, here), (hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 7)
            guest.put(entity + 0xA4, *angles)
        elif what == "path":
            closed, count, *points = given
            guest.put(ai + 0x4C, first := room(4 + 12 * count), count)
            uc.mem_write(ai + 0x68, bytes([closed]))
            for i in range(count):
                guest.put(first + 12 * i, *points[2 * i:2 * i + 2], 1)
            lengths = points[2 * count:]
            guest.put(ai + 0x7C, at := room(4 * len(lengths) + 4), len(lengths))
            guest.put(at, *lengths)
        elif what == "far":
            guest.call(0x5B7170, ai, *given)
            out.append(f"far {uc.reg_read(S0):x}")
        elif what == "step":
            uc.reg_write(S0, given[0])
            guest.call(0x371684, ai)
            out.append(f"sees {byte(ai + 0x8E9)} {word(ai + 0x8EC):x}")
        elif what == "hit":
            kinds, touched, says, *normal = given
            hit = room(0x80)
            guest.put(hit + 0x64, kinds)
            guest.put(hit + 0x20, 0 if touched == 3 else self.touched[touched])
            guest.put(hit + 0x40, *normal)
            guest.put(hit + 0x50, says)
            guest.call(0x3717A8, ai, hit)
            out.append(f"answer {uc.reg_read(guest.R[0])}")
        elif what == "struck":
            guest.call(0x5C545C, self.settings, entity)
            out.append(f"struck {uc.reg_read(guest.R[0])}")
        elif what == "mirrored":
            now["raw"], angles = given[0], given[1:]
            guest.put(entity + 0xA4, *angles)
            guest.put(moves + 0x48, 0)
            guest.put(self.animations[0] + 8, entity)
            guest.call(0x351C7C, self.animations[0], 147, 0)
            out.clear()                              # that all its parts know shows in where it looks
            out.append("turned " + " ".join(f"{each:x}" for each in (*guest.words(entity + 0xA4, 3), word(moves + 0x48))))
        elif what == "along":
            now["raw"], angles, look = given[0], given[1:4], given[4:]
            guest.put(entity + 0xA4, *angles)
            guest.put(moves + 0x48, *look)
            guest.put(self.animations[0] + 8, entity)
            guest.call(0x351C7C, self.animations[0], 66, 0)
            out.clear()
            out.append("along " + " ".join(f"{each:x}" for each in (*guest.words(entity + 0xA4, 3), *guest.words(moves + 0x48, 3))))
        elif what == "another":
            name, attacks, now["another"], now["random"] = given[0], given[1], given[2:6], [given[6]]
            guest.put(entity + 0x180, self.moves if attacks else 0)
            guest.put(rows := room(0x60), row := room(12), 1)
            guest.put(row, word(word(guest.new_name(0x707D40, b"Action")) + 0x10), 0, ord("s"))
            guest.put(rows + 0x44, text := room(0x20))
            uc.mem_write(text, name.strip("-").encode() + b"\0")
            guest.put(self.animations[0] + 8, entity)
            guest.call(0x351C7C, self.animations[0], 20, rows)
            guest.put(entity + 0x180, 0)
            out.append(f"left {len(now['random'])}")
        elif what == "hurts":
            guest.call(0x324910, self.ram, 0, 0, 0)
        done = out[:]
        out.clear()
        return done


def main():
    rng = random.Random("tsumuri")
    a = rng.choice
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def requests():
        yield "new", *(bits(a((5000.0, 200.0, 3.0, 0.5, 100.0))) for _ in range(3))
        for _ in range(12):
            points, at, way = [], [0.0, 0.0], a((0, 1, 2, 3))
            for _ in range(a((1, 2, 3, 3, 4, 5))):
                points.append(tuple(at))
                angle, far = way * math.pi / 2 + a((0, 0, 0.3, 0.9)), a((30, 100, 200))
                at = [at[0] + far * math.cos(angle), at[1] + far * math.sin(angle)]
                way += a((0, 1, -1))
            lines = len(points) - 1
            closed = len(points) > 2 and rng.random() < 0.3
            count = len(points) if closed else lines
            yield "path", int(closed), len(points), *(bits(each) for at in points for each in at), *(bits(math.dist(points[i], points[(i + 1) % len(points)])) for i in range(count))
            for _ in range(4):
                def beside():
                    i = rng.randrange(max(lines, 1))
                    share = a((0.0, 1.0, rng.uniform(0, 1), rng.uniform(0, 1)))
                    (x, y), (to_x, to_y) = points[i], points[min(i + 1, lines)]
                    return x + share * (to_x - x) + a((0, 0, 20, -20)), y + share * (to_y - y) + a((0, 0, 20, -20))
                odd = lambda value: NAN if rng.random() < 0.02 else bits(value)     # noqa: E731
                here, there, touches_at = beside(), beside(), beside()
                how = (rng.random() < 0.95) | 2 * (rng.random() < 0.7) | 4 * (rng.random() < 0.95) | 8 * (rng.random() < 0.95) | 16 * a((0, 1)) | 32 * (rng.random() < 0.8) | 64 * (rng.random() < 0.9) \
                    | 128 * a((0, 1)) | 256 * a((0, 1, 1)) | 512 * (rng.random() < 0.8)
                angles = a(((0, math.pi / 2, 0), (0, -math.pi / 2, 0), (math.pi / 2, math.pi / 2, 0), (-math.pi / 2, math.pi / 2, 0), (math.pi, -math.pi / 2, 0), (0.3, 1.2, 0.1), tuple(rng.uniform(-3, 3) for _ in range(3))))
                tags = ",".join(each for each in ("Crazy", "Plays") if rng.random() < 0.3) or "-"
                yield ("around", how, a((0, 0, 0, 0, 1, 2)), *map(bits, (*here, 0, *there, 0, *angles, *touches_at, 0)), bits(a((0.0, 10.0))), bits(a((140.0, 60.0))), bits(a((140.0, 60.0))), bits(a((0.0, -25.0))), tags)
                for _ in range(2):
                    yield "far", a((0, 0, 1)), a((0, 0, 1))
                yield "step", bits(a((1 / 60, 0.5)))
                yield ("struck",)
                yield ("hurts",)
                if how & 12 == 12:
                    yield "mirrored", a((0, 1)), *(bits(a((math.pi / 2, -math.pi / 2, 0.0, 1.2, -0.3))) for _ in range(3))
                if how & 8:
                    yield "along", a((0, 1)), *(bits(a((math.pi / 2, 0.0, 1.2))) for _ in range(3)), *(bits(a((1.0, -1.0, 0.0, -0.0, 0.6, rng.uniform(-1, 1)))) for _ in range(3))
                    yield "another", a(("ram", "relax", "-")), a((0, 1)), a((0, 1)), a((0, 1)), a((0, 12)), bits(a((1.0, 0.5, 0.0, 2.0, rng.random()))), rng.randrange(1 << 31)
                for _ in range(4):
                    kinds = a((1, 0x1000, 0x1001, 0x400, 0x400, 0x2000, 1 << rng.randrange(32), 1 << rng.randrange(32), 0x401))
                    normal = a(((0, 1, 0), (0, -1, 0), (1, 0, 0), (-1, 0, 0), (0.95, -0.31, 0), (0.95, -0.3, 0), (0, 0, 1)))
                    yield "hit", kinds, a((0, 1, 1, 1, 1, 2, 3)), a((0x10, 0x10, 0x10, 0x18, 0, 8)), *map(odd, normal)

    count = 0
    for _ in range(60):
        theirs = Original()
        for line in requests():
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0], *wanted])
            if line[0] == "far":
                far = attack_choice.attack.real(int(wanted[0].split()[1], 16))
                found["nowhere" if far > 1e9 else "behind" if far < 0 else "ahead" if far > 0 else "there"] += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case, least in {"answer 0": 1000, "answer 2": 500, "ahead": 300, "behind": 300, "nowhere": 300, "struck 1": 300, "struck 3": 100, "plays attackramrecoil 8 0": 300}.items():
        if found[case] < least:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike: its target is {found['ahead']} times ahead, {found['behind']} behind and {found['nowhere']} not to be reached; of {found['hit']} hits {found['answer 2']} do no harm")


if __name__ == "__main__":
    main()
