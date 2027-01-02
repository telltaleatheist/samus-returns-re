#!/usr/bin/env python3
"""The AI of a Zeta Metroid without its attacks, and how it moves, ours (src/game/world/zeta_ai.h, zeta_movement.h) against the original's: what it is on and how it stands on a wall (0x5A8AFC,
0x5A8AB4), which way is down for it (0x5A8A7C), the names of its actions as it walks (0x5BBD28) and turns round (0x5C0370), for how long it is off the floor (0x2B2848), its gravity (0x2B25E8), the
angles with which it looks some way (0x2B2930), its place on its arena's floor or ceiling (0x2B23FC) and what it plays as it comes down (0x2B2890); which hits it ignores (0x5C03C4) and what
the others come to (0x2FF808 with 0x2FC21C), what her armor answers (0x5C05E4), what its camera has to show (0x5C0480); what it means to do and the numbers for its tree (0x2FF088 with 0x2FBF44,
0x2FE554 and 0x2FCF5C; 0x2FBDFC, 0x2FE12C, 0x2FFFE8, 0x2FBA60), and when it jumps back from her. Places, times, hits and what its action says are drawn; NaN are among them where a place or a time is compared.

Stood in for: as in `alpha_ai`, and what an action says (0x5B33F8), whether it is over (0x5B37F8) and its start (0x1E1FF8), what a boss does at each step and as it is renewed (0x2E941C, 0x2E7284),
and the writing of a number for the tree (0x1DB444, 0x1BF92C). Not run: the Grapple Beam's hold (0x6A69D0, 0x6A68DC), which is in `zeta_behaviors`; and, as ours leaves it out, its balls of fire (0x2FE878).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

from unicorn import arm_const

sys.path.insert(0, str(Path(__file__).resolve().parent))
import alpha_ai  # noqa: E402
from alpha_ai import BOSS, MOVES, attack_choice, bits, found, guest, now, out, room, uc, word  # noqa: E402

ZETA, ZETA_MOVES, SAMUS, ORDINARY, EVOLVED, STREAM = 0x78D328, 0x78D474, 0x791CE4, 0x78D058, 0x78D108, 0x6E6E84
NAMES = {0x7080C4: b"core", 0x7080C8: b"left_core_grapple", 0x7080CC: b"right_core_grapple", 0x70890C: b"mouth", 0x743B4C: b"AttackCloseFire", 0x743B48: b"turnceiling", 0x708ED8: b"turn180", 0x708230: b"",
         0x744164: b"Zeta Surface Type", 0x744168: b"SurfaceType", 0x74416C: b"TransitionToSurfaceType", 0x744184: b"SnapToSurface", 0x744170: b"yankfallend", 0x744174: b"yankfallendleft",
         0x744178: b"yankfallendright", 0x74417C: b"deathfallend", 0x744180: b"death", 0x708F00: b"Tweak Gravity", 0x70847C: b"Gravity", 0x708EFC: b"Tweak Fall End Action", 0x707D40: b"Action",
         0x7082CC: b"fallend", 0x708824: b"Maintain Frame", 0x708494: b"Hang", 0x708D98: b"Spin Jump", 0x708304: b"Flying", 0x708570: b"Ignore Gravity", 0x7085A0: b"Ignore Rail",
         **{0x743EF8 + 4 * i: name for i, name in enumerate((b"core", b"left_core_grapple", b"right_core_grapple", b"mouth"))},
         **{0x78D2F0 + 4 * i: b"" for i in range(7)}, **{0x78D30C + 4 * i: name for i, name in enumerate((b"relaxceilingright", b"runceiling", b"backceiling", b"", b"", b"", b""))}}
VALUES = ("fGroundToCeilProb", "fCeilToGroundProb", "fFloorWallCeilProb", "fCeilWallCeilProb", "iGroundMinAttacks", "iGroundMaxAttacks", "fGroundKeepAttackingProb", "iWallMinAttacks", "iWallMaxAttacks",
          "fWallKeepAttackingProb", "iCeilMinAttacks", "iCeilMaxAttacks", "fCeilKeepAttackingProb")
NAMES.update({0x743F64 + 4 * i: name.encode() for i, name in enumerate(VALUES[:4])})
NAMES.update({0x743F74 + 4 * i: name.encode() for i, name in enumerate(VALUES[4:])})
SPIN = ("Spin Jump", "Hang")


def says():
    its = now["says"].get(guest.said(guest.arg(1)))
    if its is None:
        return 0
    values, rows, data = room(0x58), room(12 * len(its) + 12), room(64)
    at = 0
    for i, (name, kind, value) in enumerate(its):
        uc.mem_write(data + at, value)
        guest.put(rows + 12 * i, guest.hash_of(name.encode()), at, ord(kind))
        at += len(value) + 3 & ~3
    guest.put(values, rows, len(its))
    guest.put(values + 0x30, STREAM)
    guest.put(values + 0x44, data, 64)
    return values


def writes():
    if guest.arg(1) != attack_choice.SECTION_NUMBER or guest.arg(0) != now["values_of"]:
        raise SystemExit("a number is written elsewhere")
    now["values"][guest.said(guest.arg(2))] = word(guest.arg(3))
    return 0


def start():
    out.append(f"plays {guest.said(guest.arg(1))} {guest.arg(2)}")
    return now["starts"]


for each in (0x1D1240, 0x1D1318, 0x1C5428):          # numbers out of a stream: the original's own
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
STANDS = {0x5B33F8: says, 0x5B37F8: lambda: now["over"], 0x1E1FF8: start, 0x2E941C: lambda: 0, 0x2E7284: lambda: 0, 0x6A68DC: lambda: 0, 0x2FE878: lambda: 0, 0x6A69D0: lambda: 0, 0x1DB444: writes, 0x1BF92C: writes}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(alpha_ai.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        for register, value in ((arm_const.UC_ARM_REG_S16, 0), (arm_const.UC_ARM_REG_S17, bits(1))):
            uc.reg_write(register, value)
        for first, last in ((0x62B420, 0x62B4A4), (0x61611C, 0x616190)):     # its numbers and its ways, as the program makes them when it starts
            uc.emu_start(first, last)
        guest.call(0x3D4798, 0)
        self.settings = uc.reg_read(guest.R[0])
        self.zeta, self.target = room(0x130C), room(0x200)
        guest.call(0x300018, self.zeta)
        guest.call(0x2B2768, 0)
        self.its_moves = uc.reg_read(guest.R[0])
        for offset in (0x28, 0x814, 0xA80, 0xAC0):
            guest.put(self.zeta + offset, self.settings)
        for i in range(7):
            guest.new_name(self.settings + 0x48 + 4 * i, b"walk%d" % i)
        for its in (self.zeta, self.its_moves):
            guest.put(its + 8, self.entity)
        now["is"] = {self.zeta: (BOSS, ZETA), self.its_moves: (MOVES, ZETA_MOVES)}
        now.update(values={}, values_of=self.zeta + 0x238, says={}, over=0, starts=1, target=self.target)
        for offset, its in ((0x16C, self.zeta), (0x148, self.its_moves), (0x158, self.its_moves), (0x15C, self.animations[0]), (0x180, self.part), (0x190, self.part)):
            guest.put(self.entity + offset, its)
        guest.put(self.target + 0x15C, self.animations[1])
        uc.mem_write(self.its_moves + 0x214, b"\0")  # the ground's own height, which all creatures have, isn't asked for
        self.samus, self.ball = room(0x800), room(0x800)
        for its in (self.samus, self.ball):
            guest.put(its + 8, self.target)
        self.touched = room(0xC)
        guest.put(self.touched + 8, self.body)

    def state(self):
        a, m = self.zeta, self.its_moves
        w = lambda whose, *all: " ".join(f"{word(whose + each):x}" for each in all)          # noqa: E731
        return [f"on {w(m, 0x3F0, 0x3F4, 0x3F8)} {w(a, 0xAC4, 0xAC8, 0xAD4, 0x810)}", f"means {w(a, 0xAF4, 0xAF8)}", "values " + " ".join(f"{now['values'].get(each, 0):x}" for each in VALUES)]

    def do(self, what, *given):
        a, its, entity, moves = self.zeta, self.settings, self.entity, self.its_moves
        if what == "place":
            matrix, arena = given[:12], given[12:]
            guest.put(entity + 0x64, *matrix)
            uc.mem_write(entity + 0xBC, b"\4")
            guest.put(a + 0xAE0, *arena)
        elif what == "says":
            surface, over_to, snaps, gravity, fall, over, tags = given
            now["over"] = over
            now["tags"][0].clear()
            now["tags"][0].update(each for i, each in enumerate(("Flying", "Ignore Gravity", "Ignore Attack")) if tags >> i & 1)
            now["says"] = {}
            if tags & 8:
                rows = [("SurfaceType", surface), ("TransitionToSurfaceType", over_to)]
                now["says"]["Zeta Surface Type"] = [(name, "i", struct.pack("<I", value)) for name, value in rows if value != 9] + ([("SnapToSurface", "b", bytes([snaps]))] if snaps < 2 else [])
            if tags & 16:
                now["says"]["Tweak Gravity"] = [("Gravity", "i" if tags & 32 else "f", struct.pack("<I", gravity))]
            if fall != "-":
                now["says"]["Tweak Fall End Action"] = [("Action", "s", fall.encode() + b"\0")]
        elif what == "moves":
            look, angles, gravity, delta = given[:3], given[3:6], given[6], given[7]
            for each in (0x5A8AFC, 0x5A8AB4):
                guest.call(each, moves)
                out.append(f"stands {uc.reg_read(guest.R[0])}")
            guest.call(0x5A8A7C, moves)
            out.append("down " + " ".join(f"{uc.reg_read(attack_choice.S0 + i):x}" for i in range(3)))
            guest.call(0x5C0370, its, entity)
            out.append(f"turns '{guest.said(uc.reg_read(guest.R[0]))}'")
            guest.call(0x5A8AFC, moves)
            if uc.reg_read(guest.R[0]):              # for nothing the original reads before its table
                guest.call(0x5BBD28, its, entity)
                names = uc.reg_read(guest.R[0])
                out.append("walks " + " ".join(f"'{guest.said(names + 4 * i)}'" for i in range(7)))
            guest.put(moves + 0x48, *look)
            guest.put(moves + 0x124, gravity)
            guest.put(moves + 0x150, 0, bits(3), 0)
            guest.call(0x2B25E8, moves)
            out.append("added " + " ".join(f"{word(moves + 0x150 + 4 * i):x}" for i in range(3)))
            guest.put(at := room(12), *angles)
            guest.call(0x2B2930, moves, at)
            out.append("angles " + " ".join(f"{uc.reg_read(attack_choice.S0 + i):x}" for i in range(3)))
            guest.put(at := room(12), *given[8:11])
            guest.call(0x2B23FC, moves, at)
            out.append("place " + " ".join(f"{each:x}" for each in guest.words(at, 3)))
            guest.call(0x2B2890, asked := room(0x20), moves)
            out.append(f"falls '{guest.said(asked)}' {word(asked + 0xC)}")
            uc.reg_write(attack_choice.S0, delta)
            guest.call(0x2B2848, moves)
            out.extend(self.state()[:1])
        elif what == "factors":
            guest.put(0x70EBF8, given[1])
            uc.mem_write(its + 0x1A8, bytes([given[0]]))
            for whole, first in ((ORDINARY, 2), (EVOLVED, 32)):
                guest.put(whole + 0x38, *given[first:first + 30])
        elif what == "hit":
            part, by, kinds, touched, damage, held, reaction = given
            guest.put(entity + 0x184, holds := room(0xFC) if held else 0)
            if held > 1:
                guest.put(holds + 0x38 + 4 * (held - 2), handle := room(0xC))
                guest.put(handle + 8, entity)
            guest.put(entity + 0x1A0, self.colliders if part != "-" else 0)
            guest.new_name(self.row + 4, part.encode())
            guest.put(self.row + 0x18, self.body if part != "other" else self.body + 4)
            uc.mem_write(a + 0xA5C, b"\1")
            guest.put(its + 0xCC, reaction)
            guest.new_name(at := room(4), by.encode())
            guest.put(other := room(0x90), 0)
            guest.put(other + 0x24, guest.hash_of(by.encode()))
            guest.put(other + 0x28, word(at))
            hit = room(0x80)
            guest.put(hit + 4, damage)
            guest.put(hit + 0x20, self.body if touched else 0)
            guest.put(hit + 0x54, other if by != "-" else 0)
            guest.put(hit + 0x64, kinds)
            guest.call(0x5C03C4, its, entity, hit)
            out.append(f"ignores {uc.reg_read(guest.R[0]) & 0xFF}")
            guest.call(0x5C05E4, its, hit)
            out.append(f"armor {uc.reg_read(guest.R[0])}")
            guest.call(0x2FF808, a, hit)
            out.append(f"hit {uc.reg_read(guest.R[0])} {word(hit + 4):x}")
        elif what == "box":
            guest.put(entity + 0xCC, *given)
            guest.call(0x5C0480, its, entity, at := room(0x18))
            out.append("box " + " ".join(f"{each:x}" for each in guest.words(at, 6)))
        elif what == "her":
            kind, in_air, jumps, spins, way, holds, toward, turned, x, look, attacks, starts, tags = given
            guest.put(self.target + 0x150, self.samus if kind == 1 else 0)
            guest.put(self.target + 0x154, self.ball if kind == 2 else 0)
            now["target"] = self.target if kind else 0
            uc.mem_write(self.samus + 0x81, bytes([in_air]))
            guest.put(self.samus + 0x324, jumps)
            guest.put(self.samus + 0x2C8, spins)
            uc.mem_write(self.ball + 0x284, bytes([way]))
            guest.put(self.ball + 0x450, spins)
            guest.put(self.ball + 0xA0, self.touched if holds else 0)
            guest.put(self.ball + 0xB8, toward)
            guest.put(a + 0x810, turned)
            guest.put(self.target + 0x70, x)
            guest.put(moves + 0x48, look, 0, 0)
            uc.mem_write(self.part + 0x2D, bytes([attacks]))
            now["starts"] = starts
            now["tags"][1].clear()
            now["tags"][1].update(each for i, each in enumerate(SPIN) if tags >> i & 1)
        elif what == "is":
            ignored, placeholder, attacks_here, off_floor, means_for = given
            uc.mem_write(a + 0x21D, bytes([ignored]))
            uc.mem_write(a + 0x2D, bytes([placeholder]))
            guest.put(a + 0xAC8, attacks_here)
            guest.put(moves + 0x3F8, off_floor)
            guest.put(a + 0xAF8, means_for)
        elif what in ("renew", "preset", "held", "ends"):
            if what == "renew":                      # what all AIs do then has them forgotten
                now["values"].clear()
                guest.put(a + 0x810, 0)
            guest.call({"renew": 0x2FBDFC, "preset": 0x2FE12C, "held": 0x2FFFE8, "ends": 0x2FBA60}[what], a)
            out[:] = self.state() + [f"tells {uc.mem_read(a + 0x224, 1)[0]}"]     # its place of its death, as it is made
        elif what == "step":
            for part, whom in ((0x2B2848, moves), (0x2FF088, a)):
                uc.reg_write(attack_choice.S0, given[0])
                guest.call(part, whom)
            out.extend(self.state())
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a = rng.choice
    yield ("renew",)
    yield ("preset",)
    after = "renew"
    for _ in range(12):
        turn, tilt, pose = a((0, math.pi, rng.uniform(-3, 3))), a((0, math.pi, math.pi / 2, -math.pi / 2, rng.uniform(-3, 3))), a((-1, 1)) * math.pi / 2
        turn, tilt = a(((0, turn), (turn, tilt), (tilt, 0)))
        cos, sin = math.cos, math.sin
        first = ((cos(pose), 0, sin(pose)), (0, 1, 0), (-sin(pose), 0, cos(pose)))
        second = ((cos(tilt), -sin(tilt), 0), (sin(tilt), cos(tilt), 0), (0, 0, 1))
        third = ((1, 0, 0), (0, cos(turn), -sin(turn)), (0, sin(turn), cos(turn)))
        times = lambda one, two: [[sum(one[r][k] * two[k][c] for k in range(3)) for c in range(3)] for r in range(3)]          # noqa: E731
        rows, x, y = times(second, times(third, first)), rng.uniform(-900, 900), rng.uniform(100, 900)
        left, bottom = x - rng.uniform(50, 900), y - rng.uniform(50, 500)
        arena = a(((left, bottom, x + rng.uniform(50, 900), y + rng.uniform(50, 500)), (left, bottom, x + rng.uniform(50, 900), y + rng.uniform(50, 500)), (3e38, 3e38, -3e38, -3e38), (left, bottom, left, bottom)))
        yield "place", *(bits(each) for row, at in zip(rows, (x, y, 0)) for each in (*row, at)), *map(bits, arena)
        for _ in range(3):
            surface = lambda: a((0, 1, 2, 2, 9, 0xFFFFFFFF))                                          # noqa: E731
            yield ("says", surface(), surface(), a((0, 1, 1, 2)), (gravity := a((0, 1, 1))) and 1500 or 0, a(("-", "yankfallend", "deathfallend", "land")), a((0, 1)),
                   a((0, 0, 0, 1, 2)) | a((0, 8, 8)) | a((0, 16 | 32)))
            looks = a(((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (cos(turn), sin(turn), 0)))
            yield "moves", *map(bits, looks), *(bits(a((0, math.pi / 2, -math.pi / 2, math.pi, rng.uniform(-3, 3)))) for _ in range(3)), bits(rng.uniform(0, 3000)), bits(1 / 60), *(bits(rng.uniform(-900, 900)) for _ in range(3))
        yield "factors", a((0, 1)), bits(a((1, 1, 0.5))), *(bits(rng.uniform(0, 3)) for _ in range(60))
        for _ in range(8):
            kinds = a((1 << rng.randrange(25), 1 << rng.randrange(9) | 1 << rng.randrange(9), 2, 0x402, 4, 8, 0x10, 0x1000001, 0x1000002, 0x200)) | a((0, 0, 0, 0x80, 0x8080, 0x4080, 0x2080))
            yield ("hit", a(("core", "core", "left_core_grapple", "right_core_grapple", "mouth", "head", "other", "-")), a(("-", "AttackCloseFire", "AttackJump")), kinds, a((0, 1, 1, 1)), bits(rng.uniform(1, 200)),
                   a((0, 1, 2, 3)), rng.randrange(5))
        yield "box", *(bits(rng.uniform(-300, 300)) for _ in range(4))
        nan = lambda *all: bits(a((*all, float("nan")) if rng.random() < 0.1 else all))              # noqa: E731
        for _ in range(8):
            if rng.random() < 0.7 or after == "renew":
                yield "is", a((0, 0, 0, 1)), a((0, 0, 0, 1)), rng.randrange(5), nan(0, 29.99, 30, 40), bits(a((-1, -1, 0, 0.01, 0.5)))
            floor = 8 | a((0, 0, 0, 0, 4))
            yield "says", a((0, 0, 0, 1, 2)), a((0, 0, 0, 1, 2)), 2, 0, "-", a((0, 1)), floor
            yield ("her", a((0, 1, 1, 1, 2, 2, 2)), a((0, 1, 1, 1)), a((0, 1, 2, 2)), nan(0.5, 1, 1.01, 2, 2.01, 3, 3, 3, 3), a((0, 1, 2, 2, 2, 2)), a((0, 1, 1, 1)), nan(-1, 0, 1, 1), a((0, 1, 2, 3, 3)),
                   nan(x - 100, x + 100, x), nan(1, -1, 0), a((0, 0, 0, 0, 1)), a((0, 1, 1)), a((1, 1, 1, 1, 0, 3)))
            yield "step", bits(a((1 / 60, 1 / 60, 0.5)))
            if rng.random() < 0.3:
                yield ((after := a(("renew", "preset", "held", "held", "ends"))),)
            else:
                after = ""


def flat(line):
    return [each for some in line for each in (some if isinstance(some, tuple) else (some,))]


def main():
    rng = random.Random("zeta_ai")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in flat(line)), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(60):
        theirs = Original()
        send("new")
        last = []
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(each[:5] if each[:3] == "hit" else each[:7] if each[:5] == "means" else each for each in wanted if each.split()[0] in ("stands", "turns", "falls", "ignores", "armor", "hit", "means", "plays"))
            last = (last + [line])[-6:]
            if wanted != got:
                raise SystemExit(f"request {count}: {last}\n  original {wanted}\n  ours     {got}")
    for case in ("stands 0", "stands 1", "stands 2", "stands 3", "turns ''", "turns 'turn180'", "turns 'turnceiling'", "falls 'yankfallendleft' 0", "falls 'yankfallendright' 0", "falls 'death' 11", "falls 'land' 0",
                 "falls 'fallend' 0", "ignores 0", "ignores 1", "armor 5", "hit 0", "hit 1", "means 1", "means 2", "means 3", "plays abusejumpback 0"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike, {found['hit 0']} hits that may hurt, {found['hit 1']} by spinning, {found['plays abusejumpback 0']} jumps back")


if __name__ == "__main__":
    main()
