#!/usr/bin/env python3
"""The moto and the rock icicle, ours (src/game/world/moto_ai.h, charge_attack.h, rock_icicle.h) against the original's: the moto's settings (0x3A4854, 0x3D362C), its charge at each step (0x2A5D1C), when
that may begin (0x5A8564), as its movement is stopped (0x325560 with 0x2A64B4), what comes of a hit (0x2F49C4) and which way it stands (0x5A8F6C); the icicle as it comes into the level (0x3AF798), at each
step (0x3AF96C), as it meets something (0x3AF730), how it moves (0x5BCC84) and how far (0x36E01C), and what a blow is to the two (0x5C0114, 0x5C86F8). And what their trees ask that no other's does
(0x29B524, 0x27A388, 0x29C24C, 0x28FEF4, 0x29159C). And of the stronger moto the same as of the moto: its settings (0x41373C, 0x438AF0), its charge with two turns (0x370ED0 with 0x370BE0, 0x371484, 0x5B70B0,
0x3714E4) and a hit (0x3C93A4). Places, angles, paths, hits and what plays are drawn.

Stood in for: the target (0x19E80C), what a thing is (0x1EB828), what plays and starts (0x19E888, 0x1E1FF8, 0x1ED38C), turning round (0x2BC504), what is in the way (0x5DE638, 0x1BD84C, 0x20B438), whose answers
are drawn and whose questions are compared, what all AIs, attacks and movements do (0x25B630, 0x25BC1C, 0x258400, 0x5E19D4, 0x2BA748), and whether the target is in the shape of a spawn point (0x25B0FC).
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
import sounds_noted  # noqa: E402
import sub_areas as guest  # noqa: E402
from sub_areas import uc, word  # noqa: E402
import seen_near  # noqa: E402

bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]          # noqa: E731
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]          # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]                                        # noqa: E731
S0, SP = guest.arm.UC_ARM_REG_S0, guest.arm.UC_ARM_REG_SP
NAN = 0x7FC00000
found, out, now = collections.Counter(), [], {}
CHARGE = {"attackcharge": 0x84, "attackchargeend": 0x88, "attackchargehit": 0x8C, "attackchargesecondaryhit": 0x90, "attackchargewall": 0x98}
TRIPLE = CHARGE | {"attackchargeturn": 0x9C, "attackchargetowalk": 0xA0}
MOTO, ICICLE, BOSS, CHARACTER, ENEMY, CHARGE_ATTACK, CHARGE_SETTINGS = 0x788330, 0x78B4E4, 0x78101C, 0x7915EC, 0x799CD4, 0x77C040, 0x77BB54
TRIPLE_ATTACK, TRIPLE_SETTINGS = 0x77C644, 0x77BFB4
NAMES = {0x7080D4: b"Crazy", 0x708ECC: b"Turn", 0x73E3DC: b"in", 0x73E3D8: b"bodytop", 0x73E3D0: b"actors/rockicicle/rockicicle_in_01.wav", 0x73E3D4: b"actors/rockicicle/rockicicle_in_02.wav", 0x708230: b"", word(0x5B283C): b"Flying", 0x707DA8: b"Allow Crazy"}
SPACE = 0x4D8


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def starts():
    name = guest.said(guest.arg(1))
    out.append(f"starts '{name}' {uc.reg_read(S0):x} {guest.arg(2):x} {guest.arg(3)}")
    return int(name in now["can"])


def goes():
    at, way = guest.words(guest.arg(3), 12), word(uc.reg_read(SP))
    out.append(f"way {guest.arg(1):x} {at[3]:x} {at[7]:x} {at[11]:x} {word(way):x} {word(way + 4):x}")
    return now["touches"]


def shape():
    at = guest.arg(2)
    between = " ".join(f"{each:x}" for each in guest.words(at + 0x44, 4)) if at != now["front"] else "front"
    out.append(f"shape {guest.arg(1) & 0xFFFF:x} {between}")
    return now["touches"]


def line():
    out.append(f"line {guest.arg(1):x} " + " ".join(f"{each:x}" for each in guest.words(guest.arg(2), 6)))
    if now["touches"]:
        guest.put(guest.arg(3) + 0xC, *now["at"])
    return now["touches"]


def base_may_go():
    guest.put(guest.arg(3), *guest.words(guest.arg(2), 3))
    return 1


STANDS_IN = {0x19E80C: lambda: now["target"], 0x1EB828: lambda: int(guest.arg(1) in now["is"].get(guest.arg(0), ())), 0x1D28A0: lambda: 1, 0x19E888: lambda: int(guest.said(guest.arg(1)) in now["plays"]),
             0x1E1FF8: starts, 0x1ED38C: lambda: int(guest.said(guest.arg(1)).replace(" ", "_") in now["tags"]), 0x2BC504: lambda: out.append(f"turns {guest.arg(1)}") or 1, 0x5DE638: goes, 0x1BD84C: shape, 0x20B438: line,
             0x25B630: lambda: 0, 0x25BC1C: lambda: 0, 0x258400: lambda: 0, 0x5E19D4: lambda: now["may"], 0x2BA748: base_may_go, 0x25B0FC: lambda: guest.arg(2), 0x1EB9FC: lambda: guest.arg(0) and now["usual"],
             0x19DEA4: lambda: now["colliders"].get(guest.said(guest.arg(1)), 0), 0x1337E8: lambda: 0, 0x2C1148: lambda: 0, 0x19E928: lambda: guest.allocate(guest.arg(0)),
             0x170098: lambda: guest.put(guest.arg(0) + 0x44, *guest.words(guest.arg(1), 4)) or guest.arg(0), 0x1E545C: lambda: 0}
for each, its in STANDS_IN.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
sounds_noted.listen()


class Original:
    def __init__(self):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        guest.new_name(0x7049F8, b"")
        guest.put(0x77C4A0 + 8, 0x390094)
        self.settings, self.entity, self.hers, self.moves, self.her_moves = room(0x1D8), room(0x1C8), room(0x1C8), room(0x3F4), room(0x3F4)
        self.ai, self.attack, self.part, self.collision = room(0xA90), room(0x1C), room(0x1EC), room(0x94)
        self.animation, self.life, self.point, self.enemy_life = room(0x100), room(0x200), room(0x1C8), room(0x200)
        self.game, self.scenario, self.usual, self.top, self.front, self.move_settings, self.frozen = room(0x400), room(0x600), room(0x90), room(0x90), room(0x90), room(0x100), room(0x80)
        guest.put(0x76F314, self.game)
        guest.put(self.game + 0x318, self.scenario)
        guest.put(self.moves, 0x6CD730)
        guest.put(self.moves + 0x3E0, self.move_settings)
        guest.call(0x3A4854, self.settings + 0x128)
        guest.call(0x2A650C, self.attack)
        guest.put(self.attack + 8, self.entity)
        self.stronger, self.triple = room(0x1E4), room(0x20)
        guest.call(0x41373C, self.stronger + 0x128)
        guest.call(0x371530, self.triple)
        guest.put(self.triple + 8, self.entity)
        self.its_triple = self.stronger + 0x128
        for each in (self.usual, self.front):
            guest.put(each + 0x74, room(0x54))
        guest.put(self.life + 0x30, holder := room(0x10))
        guest.put(holder + 8, holder_of := room(0x10))
        guest.put(holder_of + 8, self.point)
        guest.put(self.animation + 0x30, 1)
        self.its, now["front"] = self.settings + 0x128, word(self.front + 0x74)

    def placed(self, whose, at, angles=(0, 0, 0)):
        for offset, value in zip((0x70, 0x80, 0x90), at):
            guest.put(whose + offset, value)
        guest.put(whose + 0xA4, *angles)
        guest.put(whose + 0xB0, *[bits(1)] * 3)
        guest.put(whose + 0xBC, 3)

    def do(self, what, *given):
        ai, entity, moves = self.ai, self.entity, self.moves
        if what == "new":
            guest.put(self.settings + 0x124, given[0])
            guest.call(0x3D362C, self.settings)
            preset = word(word(self.its + 8))
            out.append(f"'{guest.said(self.its + 0x24)}' '{guest.said(self.its + 0x20)}' " + " ".join(f"'{guest.said(self.its + at)}'" for at in CHARGE.values())
                       + f" {byte(self.its + 0x28)} {byte(self.its + 0x29)} {word(self.its + 0x30)} {byte(self.its + 0x50)} {byte(self.its + 0x51)} {byte(self.its + 0xA4)}")
            out.append("numbers " + " ".join(f"{word(self.its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x78, 0x7C, 0x9C, 0xA8, 0xAC)))
            out.append(f"preset {word(self.its + 0xC)} " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30)) + f" {byte(preset + 0x40)}")
            guest.put(self.attack + 0x10, self.its)
            its = self.its_triple
            guest.put(self.stronger + 0x124, given[0])
            guest.call(0x438AF0, self.stronger)
            preset = word(word(its + 8))
            out.append(f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' " + " ".join(f"'{guest.said(its + at)}'" for at in TRIPLE.values()) + f" {byte(its + 0x28)} {byte(its + 0xAC)} "
                       + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x78, 0x7C, 0xB0, 0xB4, 0xB8)))
            out.append(f"preset {word(its + 0xC)} " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30)) + f" {byte(preset + 0x40)}")
            guest.put(self.triple + 0x10, its)
        elif what == "around":
            how, frozen, *numbers = given[:-3]
            here, there, angles, (nx, ny, curve), (near, above, ahead), (walks_on,), ground, (half, point) = (numbers[a:b] for a, b in ((0, 3), (3, 6), (6, 9), (9, 12), (12, 15), (15, 16), (16, 19), (19, 21)))
            has = lambda bit: how >> bit & 1                                   # noqa: E731
            for key, text in zip(("tags", "plays", "can"), given[-3:]):
                now[key] = set(text.split(","))
            now["target"], now["may"], now["touches"], now["usual"] = self.hers if has(0) else 0, has(6), has(19), self.usual if has(4) else 0
            now["colliders"] = {"bodytop": self.top} | ({"bump": self.front} if has(5) else {})
            icicle, boss = has(24), has(25)
            now["is"] = {moves: (CHARACTER, ENEMY), ai: (BOSS,) if boss else (ICICLE,) if icicle else (MOTO,), self.attack: (CHARGE_ATTACK,), self.its: (CHARGE_SETTINGS,),
                         self.triple: (TRIPLE_ATTACK,), self.its_triple: (TRIPLE_SETTINGS,)}
            guest.put(self.scenario + SPACE, self.scenario if has(1) else 0)
            guest.put(entity + 0x148, moves if has(2) else 0)
            guest.put(entity + 0x158, moves if has(2) else 0)
            guest.put(entity + 0x15C, self.animation if has(3) else 0)
            guest.put(entity + 0x16C, ai)
            guest.put(entity + 0x190, self.part if has(8) else 0)
            guest.put(entity + 0x1A0, self.collision)
            guest.put(entity + 0x180, self.part)
            guest.put(entity + 0x138, self.enemy_life)
            guest.put(entity + 0x12C, self.life if has(16) else 0)
            guest.put(entity + 0x1B4, self.frozen)
            uc.mem_write(entity + 0x38, struct.pack("<I", 0x12345))
            uc.mem_write(self.frozen + 0x44, bytes([frozen]))
            uc.mem_write(self.enemy_life + 0xD4, b"\0")
            guest.put(self.hers + 0x148, self.her_moves)
            uc.mem_write(self.her_moves + 0x81, bytes([has(20)]))
            self.placed(entity, here, angles)
            self.placed(self.hers, there)
            seen_near.put(entity)
            guest.put(self.point + 0x80, point)
            uc.mem_write(self.move_settings + 0xDB, bytes([1, has(11)]))
            uc.mem_write(moves + 0x25C, bytes([has(13)]))
            uc.mem_write(moves + 0x2E8, bytes([has(14)]))
            uc.mem_write(moves + 0x278, bytes([has(12)]))
            guest.put(moves + 0x27C, curve)
            guest.put(moves + 0x2C0, nx, ny)
            guest.put(moves + 0x274, walks_on)
            guest.put(moves + 0x1C4, 0x10023)
            guest.put(self.its + 0x9C, near)
            uc.mem_write(self.its + 0xA4, bytes([has(9)]))
            guest.put(self.its + 0xA8, above, ahead)
            guest.new_name(self.its + 0x98, b"attackchargewall" if has(10) else b"")
            uc.mem_write(self.attack + 0x18, bytes([has(15)]))
            for each in (moves, self.animation, ai):
                guest.put(each + 8, entity)
            guest.put(self.part + 0xD0, self.attack)
            uc.mem_write(self.part + 0x2D, bytes([has(22)]))
            uc.mem_write(ai + 0x2E, bytes([has(7)]))
            uc.mem_write(ai + 0x8C0, bytes([has(21)]))
            if boss:
                uc.mem_write(ai + 0x974, bytes([has(21)]))
            else:
                guest.put(ai + 0x8D8, *ground, half)
                uc.mem_write(ai + 0x8EC, bytes([has(17)]))
            uc.mem_write(self.top + 0x8A, b"\0")
        elif what == "triple":
            how, turned, past = given
            its, has = self.its_triple, lambda bit: how >> bit & 1             # noqa: E731
            uc.mem_write(its + 0xAC, bytes([has(0)]))
            guest.new_name(its + 0x98, b"attackchargewall" if has(1) else b"")
            uc.mem_write(self.triple + 0x18, bytes([has(2)]))
            uc.mem_write(self.part + 0x1C0, bytes([has(3)]))
            guest.put(self.triple + 0x1C, turned)
            guest.put(its + 0xB8, past)
            guest.call(0x370ED0, self.triple)
            out.append(f"triple ends {byte(self.triple + 0x18)} {word(self.triple + 0x1C)}")
            guest.put(self.part + 0xD0, self.triple)
            guest.call(0x325560, self.part, 6 if has(4) else 1)
            guest.put(self.part + 0xD0, self.attack)
            out.append(f"triple ends {byte(self.triple + 0x18)} {word(self.triple + 0x1C)}")
            guest.call(0x371484, self.triple)
            out.append(f"triple ends {byte(self.triple + 0x18)} {word(self.triple + 0x1C)}")
            guest.put(asked := room(0x30), ai)
            uc.mem_write(asked + 0x11, bytes([has(5)]))
            guest.call(0x5B70B0, self.triple, asked, 0)
            out.append(f"triple may {uc.reg_read(guest.R[0]) & 1}")
        elif what == "path":
            closed, count, *points = given
            guest.put(ai + 0x4C, first := room(4 + 12 * count), count)
            uc.mem_write(ai + 0x68, bytes([closed]))
            for i in range(count):
                guest.put(first + 12 * i, *points[2 * i:2 * i + 2], 1)
        elif what == "step":
            guest.call(0x2A5D1C, self.attack)
            out.append(f"ends {byte(self.attack + 0x18)}")
        elif what == "stopped":
            guest.call(0x325560, self.part, given[0])
            out.append(f"ends {byte(self.attack + 0x18)}")
        elif what == "begins":
            guest.call(0x2A6458, self.attack)
            out.append(f"ends {byte(self.attack + 0x18)}")
        elif what == "choose":
            guest.put(asked := room(0x30), ai)
            uc.mem_write(asked + 0x11, bytes([given[0]]))
            guest.call(0x5A8564, self.attack, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 1}")
        elif what == "hit":
            kinds, says, *numbers = given
            hit, by = room(0x80), room(0x1C8)
            guest.put(hit + 0x64, kinds)
            guest.put(hit + 0x50, says)
            guest.put(hit + 0x28, *numbers[:3])
            guest.put(hit + 0x40, *numbers[3:6])
            guest.put(hit + 8, by)
            guest.put(by + 0x70, numbers[6])
            guest.call(0x2F49C4, ai, hit)
            out.append(f"answer {uc.reg_read(guest.R[0])}")
            guest.call(0x3C93A4, ai, hit)
            out.append(f"stronger's answer {uc.reg_read(guest.R[0])}")
        elif what == "struck":
            guest.put(self.settings + 0xC0, 3)
            guest.call(0x5C0114, self.settings, entity)
            answer = uc.reg_read(guest.R[0])
            guest.call(0x5C86F8, self.settings, entity)
            out.append(f"struck {answer} {uc.reg_read(guest.R[0])} {byte(self.enemy_life + 0xD4)}")
        elif what == "stands":
            guest.call(0x5A8F6C, moves)
            out.append(f"stands {uc.reg_read(S0):x} {uc.reg_read(S0 + 1):x}")
        elif what == "enters":
            now["at"], (low, high) = given[:3], given[3:]
            guest.put(self.usual + 0x78, 0, low, 0, high)
            uc.mem_write(self.usual + 0x8E, b"\0")
            guest.call(0x3AF798, ai, self.scenario)
            out.append("ground " + " ".join(f"{each:x}" for each in guest.words(ai + 0x8D8, 4)) + f" {byte(ai + 0x8EC)}")
        elif what == "falls":
            guest.call(0x101000 | 1, given[0])
            guest.call(0x3AF96C, ai)
            heard = sounds_noted.said()
            out.extend(heard)
            found.update(each.split()[1] for each in heard)
            found["lands"] += len(heard)
            guest.call(0x103580 | 1)
            out.append(f"lands {byte(ai + 0x8EC)} {byte(self.top + 0x8A)} {uc.reg_read(guest.R[0]):x}")
        elif what == "meets":
            guest.call(0x3AF730, ai, 0)
            guest.call(0x5BCC84, ai)
            out.append(f"by its speed {uc.reg_read(guest.R[0])}")
        elif what == "goes":
            guest.put(place := room(0x24), *given, 0, 0, 0)
            guest.call(0x36E01C, moves, place, place + 12, place + 24)
            out.append(f"goes {uc.reg_read(guest.R[0])} " + " ".join(f"{each:x}" for each in guest.words(place + 24, 3)))
        elif what == "asks":
            guest.put((node := room(0x1C)) + 0xC, entity)
            answers = []
            for each in (0x29B524, 0x27A388, 0x29C24C, 0x28FEF4) + ((0x29159C,) if word(self.scenario + SPACE) else ()):
                guest.call(each, node)
                answers.append(uc.reg_read(guest.R[0]) & 0xFF)
            out.append("asks " + " ".join(map(str, answers)))
        done = out[:]
        out.clear()
        return done


def main(dry=False):
    rng = random.Random("motos")
    a = rng.choice
    ours = None if dry else subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def requests():
        yield "new", bits(a((100.0, 350.0)))
        half = math.pi / 2
        for _ in range(8):
            count = a((1, 2, 2, 3, 4))
            points = [(200.0 * i + a((0, 7.5)), a((0.0, 0.0, 40.0))) for i in range(count)]
            closed = count > 2 and rng.random() < 0.2
            yield "path", int(closed), count, *(bits(each) for at in points for each in at)
            for _ in range(5):
                odd = lambda value: NAN if rng.random() < 0.02 else bits(value)     # noqa: E731
                icicle = rng.random() < 0.4
                end = a((points[0], points[-1]))
                here = (end[0] + a((0, 60, -60, 100, 128, 129, rng.uniform(-300, 300))), end[1] + a((0, 50, -50, 90)), a((0, 0, 0, 30)))
                there = (here[0] + a((0, 60, -60, 149, 151, 249, -249, 251, -251, 600, -600)), here[1] + a((0, 50)), 0)
                side = a((half, half, half, -half, -half, -half, 1.2, -1.2, 1.3, -1.3, 1.9, -1.9, 0, 1.49, -1.49, 1.51))
                lines = len(points) if closed else count - 1
                chance = lambda *all: sum((rng.random() < share) << bit for bit, share in all)     # noqa: E731
                how = chance((0, .92), (1, .9), (2, .95), (3, .95), (4, .9), (5, .9), (6, .8), (7, .7), (8, .97), (9, .7), (10, .7), (11, .3), (12, .3), (13, .5), (14, .2), (15, .3), (16, .8), (17, .4), (19, .5), (20, .5),
                             (21, .5), (22, .5), (25, .1)) | icicle << 24
                ground = (here[0] + a((0, 0, 100, -100)), here[1] - a((0, 0, 3, 40, 45, 300)), 0)
                pick = lambda share, *names: ",".join(each for each in names if rng.random() < share) or "-"     # noqa: E731
                yield ("around", how, a((0, 0, 0, 0, 2)), *(odd(each) for each in (*here, *there)), *map(bits, (a((0, 0, 0.3)), side, 0)), *map(bits, (a((0.0, 0.6)), a((1.0, 0.8)), a((0.4, 1.6, 2.5)))),
                       *map(bits, (a((150.0, 250.0)), a((60.0, 0.0)), a((100.0, 30.0)))), a((0, max(lines - 1, 0), max(lines - 1, 0), min(1, max(lines - 1, 0)))), *map(bits, ground), bits(a((0.0, 40.0))),
                       bits(here[1] + a((0, 74, 75, 76, 300))), pick(.2, "Crazy", "Turn", "Flying", "Allow_Crazy"), pick(.6, "attackcharge", "in"), pick(.75, *TRIPLE, "in"))
                for turned in range(4):
                    yield "triple", chance((0, .7), (1, .7), (2, .1), (3, .1), (4, .8), (5, .7)), turned, bits(a((1.5, 1.5, 250.0)))
                yield ("step",)
                yield "stopped", a((6, 6, 1, 2))
                yield ("step",)
                yield ("begins",)
                yield "choose", a((0, 1, 1))
                yield ("struck",)
                if how & 4:
                    yield ("stands",)
                for _ in range(3):
                    kinds = a((1, 1, 0x400, 0x400, 0x401, 1 << rng.randrange(16), 1 << rng.randrange(16), 0x2000))
                    normal = a(((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0.999, 0, 0.049), (-0.051, 0.998, 0), (-0.049, 0.998, 0), (0.049, 0.998, 0), (0.051, 0.998, 0)))
                    yield "hit", kinds, a((0, 8, 8, 0x10, 0x18, 0x18, 0x18)), *map(odd, (here[0] + a((0, 40, -40)), here[1], 0)), *map(odd, normal), odd(here[0] + a((0, 100, -100)))
                if how >> 25 & 1 == 0:
                    if icicle and how & 6 == 6:
                        yield "goes", *(odd(each) for each in (*here, here[0] + a((0, 0, 50, -50, 150)), here[1] - a((0, 5, 41, 310)), 0))
                    yield "falls", rng.randrange(1, 1 << 31)
                    yield ("meets",)
                    if how & 2:
                        yield "enters", *map(bits, (*ground, a((-20.0, 0.0)), a((30.0, 60.0))))
                yield ("asks",)

    count = 0
    for _ in range(40):
        theirs = Original()
        for line in requests():
            wanted = theirs.do(*line)
            count += 1
            found.update([line[0], *(each if each[:3] not in ("way", "sha", "lin") else each.split()[0] for each in wanted)])
            if not dry and wanted != (got := send(*line)):
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    ends = {f"starts '{each}' bf800000 0 0": 30 for each in TRIPLE if each != "attackcharge"}
    ends |= {"triple may 1": 300, "triple ends 1 3": 20, "triple ends 0 2": 20, "stronger's answer 0": 500, "stronger's answer 2": 150}
    for case, least in {**ends, "turns 0": 20, "way": 60, "shape": 100, "answer 0": 500, "answer 2": 150, "may 1": 150, "may 0": 300, "lands": 60, "starts 'in' bf800000 0 0": 200, "line": 300}.items():
        if found[case] < least:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike: {found['way']} looks for room, {found['turns 0']} turns at a wall, {found['answer 2']} of {found['hit']} hits kept off, {found['lands']} icicles land")


if __name__ == "__main__":
    main()
