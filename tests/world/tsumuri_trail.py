#!/usr/bin/env python3
"""A tsumuri's trail, ours (src/game/world/trail_collision.h, tsumuri_trail.h) against the original's: how its line grows and gets shorter (0x2E0830, 0x2E0590) and goes with time (0x2E1004, 0x5AB490),
whether the tsumuri's path goes on for as long as the trail gets (0x5BD758, 0x5E27FC, 0x5E293C), whether it may leave one (0x5BD59C), when it turns first and when it begins (0x3BC684), what it draws and keeps as the attack begins and ends (0x3BCD88 with 0x275540 and 0x3BC640, 0x3BCD38 with 0x2752C8, 0x5BD7CC), how it goes on with it (0x27533C), how often the trail hurts and when it goes (0x3BD50C, 0x3BD3FC), what the scripts hear of it
(0x3BD0D0, 0x3BCF58, with 0x5E30C4 and 0x5E3000), and that a creature looks away from its target (in 0x5B9784). Lines, paths, places and seconds are drawn, without a NaN but where the last three compare: none comes about in play. Each condition of the last
three has to go either way often enough (branches.py).

Stood in for: what `tsumuri` names, whether any attack may begin (0x5E19D4, which `attack_choice` has), the step of all that touch (0x14B344), the shape that the line is put into (0x1E5338, 0x1E5358, 0x1ED028), how far off the target is along the path (`tsumuri`
has it), which way the creature goes (0x5A9018, which `crawl` has), what comes of a hit, the scripts (0x18406C), who plays (0x1A5654, 0x1D8124), what she carries (0x1C895C), what is deleted
(0x1D71EC), and where an interpolation shows someone (0x5E2F40: where they are). Of the sounds, none is heard before (0x2D2150), so that the alarm begins anew each time; what
it does to one that is heard already isn't compared.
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
import tsumuri  # noqa: E402
from branches import Branches  # noqa: E402
from tsumuri import S0, attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402

HIT, FAR, KIND = attack_choice.attack.HIT, guest.RETURN + 0x9A0, guest.RETURN + 0x9B0
SIDEWAYS, ATTACK_TABLE = 0x791754, 0x6D8BD8
HEAT, LAVA = 1 << 18, 1 << 21
NAMES = {0x7086CC: b"ITEM_GRAVITY_SUIT", 0x708708: b"ITEM_VARIA_SUIT", 0x73F4A8: b"actors/samus/damage_alarm.wav", 0x708230: b"", 0x708170: b"DEFAULT"}
MAY, STEP, BEGIN = 0x5BD59C, 0x27533C, 0x3BC684
BEGINS, ENDS = 0x3BCD88, 0x3BCD38
OVER, EXTEND, MAKE, TURN, END_EFFECT = (guest.RETURN + at for at in (0x9C0, 0x9D0, 0x9E0, 0x9F0, 0xA00))
NEVER = {0x5BD5E8: "the creature was read before", 0x5BD5EC: "and so this asks nothing itself", 0x5BD660: "as before", 0x5BD6F0: "it is a tsumuri, or the first question had said no",
         0x275418: "the angles out of a matrix, which others compare", 0x2754F0: "they are there since the step's beginning",
         0x3BC6BC: "its actions have a tree", 0x3BCCBC: "as before", 0x3BC6D8: "the creature was read before", 0x3BC6DC: "and so this asks nothing itself", 0x3BC728: "as before", 0x3BC770: "its AI is there, or it wouldn't turn",
         0x3BC774: "as before", (0x3BC7C0, 0x3BC7FC): "the blackboard's search for a number, which others compare", (0x3BC844, 0x3BCC68): "how it keeps one, the same",
         (0x3BCCD8, 0x3BCCE8): "its model, which has none here"}
found = collections.Counter()


near = lambda value, by: real(bits(value) + by)                                  # noqa: E731
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]            # noqa: E731


def floats(*values):
    for i, value in enumerate(values):
        uc.reg_write(S0 + i, value)
    return 0


def hit():
    out.append(f"hit {word(guest.arg(1) + 4):x}")
    return now["comes"]


def deleted():
    now["deleted"] = 1
    return 0


def extends():
    at, creature = guest.arg(1), guest.arg(3)
    out.append("extend " + " ".join(f"{each:x}" for each in guest.words(at, 3)) + f" {guest.arg(2)} {int(creature == now['leaves'])}")
    return 0


def makes():
    out.append("trail " + " ".join(f"{each:x}" for each in guest.words(guest.arg(1), 3)) + f" {int(bool(guest.arg(2) or guest.arg(3)))}")
    return 0


def turns():
    out.append(f"turns round {guest.arg(1)}")
    return now["turned"]


def value():
    guest.put(guest.arg(1), now["side"])
    return 1


def keeps():
    now["side"] = word(guest.arg(1))
    return 1


def hears(joins):
    def its():
        now["hears"] = [each for each in now["hears"] if each != guest.arg(1)] + [guest.arg(1)] * joins
        return 0
    return its


for each, its in {END_EFFECT: lambda: out.append("ends effect") or 0, 0x2BA5B8: hears(0), 0x2B90FC: hears(1), MAKE: makes, TURN: turns, 0x1D1240: lambda: 0, 0x1D1230: value, 0x1D1378: keeps, 0x1C5428: lambda: now["section"], 0x19E888: lambda: int(now["playing"] == guest.said(guest.arg(1))), OVER: lambda: out.append("over") or 0, EXTEND: extends, 0x5E19D4: lambda: now["base"], 0x1ED38C: lambda: int(now["turns"] and guest.said(guest.arg(1)) == "Turn"), HIT: hit, FAR: lambda: floats(now["far"]), KIND: lambda: 0x10, 0x5A9018: lambda: now["onward"], 0x5AFD78: lambda: 0, 0x14B344: lambda: 0, 0x1E5338: lambda: 0, 0x1E5358: lambda: 0,
                  0x1ED028: lambda: 0, 0x1D71EC: deleted, 0x18406C: lambda: out.append("script " + guest.text_at(guest.arg(0)).decode().split(".")[1]) or 0, 0x1A5654: lambda: now["player"], 0x1D8124: lambda: 1,
                  0x1C895C: lambda: floats(now["items"].get(guest.said(guest.arg(1)), 0)), 0x2D2150: lambda: guest.put(guest.arg(0), 0, 0) or guest.arg(0), 0x19BB40: lambda: 0,
                  0x5E2F40: lambda: floats(*guest.words(guest.arg(0) + 0xA4, 3)), 0x35EF70: lambda: 0}.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
uc.hook_del(guest.HOOKS.pop(0x103580))           # here the random numbers are the original's own
sounds_noted.listen()


class Original(tsumuri.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        now.update(comes=0, far=0, onward=0, player=0, items={}, deleted=0, base=1, turns=0, leaves=self.entity, section=0, playing="", turned=0, side=0)
        guest.new_name(0x73EB30, b"scared")
        guest.new_name(0x73EB2C, b"attackaciddrool")
        guest.new_name(0x73EB28, b"turntoacid")
        guest.new_name(0x7082D8, b"fDirX")
        guest.new_name(0x708A64, b"section")
        its = self.settings
        guest.put(its + 0x124, bits(200), bits(50), bits(3), bits(100), 0, 0)
        guest.call(0x413D20, its)
        self.drool = its + 0x13C
        self.preset = word(word(self.drool + 8))
        now["is"][self.preset] = (tsumuri.PRESET,)
        guest.put(word(self.ai) + 0xC8, FAR)
        self.leaves = room(0x64)
        guest.put(self.leaves + 8, self.entity)
        guest.put(self.leaves + 0x5C, self.drool)
        self.shape, self.held = room(0x20), room(0x90)
        guest.put(self.shape, room(0x20))
        guest.put(word(self.shape) + 8, KIND)
        guest.put(self.held + 0x74, self.shape)
        self.trail = self.hurts = 0
        now["hears"] = []
        self.begun = room(0x64)
        guest.put(self.begun, table := room(0x60))
        guest.put(table + 0x50, END_EFFECT, 0x3BC640)
        guest.put(self.begun + 8, self.entity)
        self.going = room(0x5C)
        guest.put(self.going, table := room(0x60))
        guest.put(table + 0x44, OVER)
        guest.put(table + 0x4C, EXTEND)
        guest.put(self.going + 8, self.entity)
        guest.put(self.going + 0x10, self.drool)

    def line(self, answer=None):
        trail, speeds = self.trail, []
        node = word(trail + 0x9C)
        while node:
            speeds.append(word(node))
            node = word(node + 4)
        corners = [guest.words(word(trail + 0xB0) + 12 * i, 2) for i in range(word(trail + 0xB4))]
        out.append(" ".join(["line", *(f"{each:x}" for corner in corners for each in corner), "speeds", *(f"{each:x}" for each in speeds), "age", f"{word(trail + 0xE0):x}", "gone", str(now["deleted"])]
                            + ([] if answer is None else ["left", str(answer)])))

    def do(self, what, *given):
        ai, entity, moves, hers = self.ai, self.entity, self.moves, self.hers
        if what == "path":
            super().do("path", *given, 0)          # the lengths of its lines, which none of this reads
        elif what == "room":
            how, now["onward"], now["far"], length, x, y = given
            guest.put(entity + 0x16C, ai if how & 1 else 0)
            guest.put(entity + 0x148, moves if how & 2 else 0)
            guest.put(moves + 0xA0, self.collider if how & 4 else 0)
            uc.mem_write(ai + 0x2C0, bytes([how >> 3 & 1]))
            guest.put(self.drool + 0x8C, length)
            for offset, value in zip((0x70, 0x80, 0x90), (x, y, 0)):
                guest.put(entity + offset, value)
            guest.call(0x5BD758, self.leaves)
            out.append(f"room {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "may":
            uc.mem_write(ai + 0x8E8, bytes([given[0]]))
            uc.mem_write(ai + 0x2E, bytes([given[2]]))
            now["turns"], now["base"] = given[1], given[3]
            guest.put(ai + 0x30, given[4])
            guest.put(self.drool + 0x98, given[5])
            guest.put(ai + 0x8EC, given[6])
            guest.put(self.leaves + 0x60, given[7])
            guest.put(entity + 0x15C, 0 if given[1] == 2 else self.animations[0])     # 2: no actions, so that none turns it
            guest.call(MAY, self.leaves, room(0x30), 0)
            out.append(f"may begin {uc.reg_read(guest.R[0]) & 0xFF}")
            now["turns"] = 0
        elif what == "event":
            how, now["playing"], now["far"], now["side"] = given
            guest.put(self.leaves, table := room(0x60))
            guest.put(table + 0x48, MAKE)
            old = word(moves)
            guest.put(moves, table := room(0x120))
            guest.put(table + 0x118, TURN)
            for at, part, bit in ((0x15C, self.animations[0], 1), (0x16C, ai, 2), (0x148, moves, 4), (0x160, 0, 0)):
                guest.put(entity + at, part if how & bit else 0)
            now["turned"], now["section"] = how >> 3 & 1, 0
            if how & 16:                             # a section that has the value, and its name
                now["section"] = section = room(0x5C)
                guest.put(rows := room(0x10), word(word(0x7082D8) + 0x10), 0, ord("f"))
                guest.put(names := room(8), word(0x7082D8))
                guest.put(section + 4, rows, 1)
                guest.put(section + 0x1C, names, 1)
            guest.call(BEGIN, self.leaves)
            guest.put(moves, old)
            if how & 16:
                out.append(f"side {now['side']:x}")
            now["playing"] = ""
        elif what == "drool":
            begins, how, turned, seed = given
            its = self.begun
            guest.put(entity + 0x16C, ai if how & 1 else 0)
            guest.put(entity + 0x158, moves if how & 2 else 0)
            guest.put(entity + 0x15C, self.animations[0] if how & 4 else 0)
            guest.put(handle := room(12), 0, 5, entity if how & 8 else 0)
            guest.put(its + 0x38, handle if how & 16 else 0)
            uc.mem_write(its + 0x3C, b"\1\1")
            guest.put(its + 0x40, *[bits(1)] * 3)
            now["turns"] = turned
            guest.call(0x101001, seed)
            guest.call(BEGINS if begins else ENDS, its)
            out.append(f"drool {byte(its + 0x3C)} {byte(its + 0x3D)} " + " ".join(f"{each:x}" for each in guest.words(its + 0x40, 3)) + f" waits {word(its + 0x60):x} trail {byte(ai + 0x8E8)}"
                       + f" {int(bool(word(its + 0x38) and word(word(its + 0x38) + 8)))} hears {int(now['hears'] == [its + 0x4C])}")
            guest.call(0x5BD7CC, its)
            out.append(f"is turned {uc.reg_read(guest.R[0]) & 0xFF}")
            guest.call(0x103581)
            out.append(f"random {uc.reg_read(guest.R[0]):x}")
            now["turns"] = 0
        elif what == "leaves":
            its = self.going
            if given[0]:
                uc.mem_write(its + 0x14, bytes(0x24))
                uc.mem_write(its + 0x40, bytes(12))
            uc.mem_write(its + 0x3C, bytes([given[2], given[1]]))
            guest.put(self.drool + 0x8C, given[3])
            for offset, value in zip((0x70, 0x80, 0x90), given[4:7]):
                guest.put(entity + offset, value)
            guest.put(entity + 0xA4, *given[7:10])
            uc.mem_write(entity + 0xBC, b"\7")
            guest.call(STEP, its)
            out.append("leaves " + " ".join(f"{each:x}" for each in (*guest.words(its + 0x20, 3), word(its + 0x34), *guest.words(its + 0x40, 3))))
        elif what == "trail":
            self.trail = trail = room(0x114)
            guest.put(trail, table := room(0x90))
            guest.put(table + 0x80, 0x5AB490)
            guest.put(trail + 8, room(0x1C8))
            guest.put(trail + 0xA4, 0x10, guest.ALLOCATOR, self.held)
            guest.put(trail + 0xB0, 0, 0, 0, 4, 0x0701, guest.ALLOCATOR)
            guest.put(trail + 0xE4, *given[:2])
            uc.mem_write(trail + 0x108, bytes([given[2]]))
            now["deleted"] = 0
            guest.call(0x2E0830, trail, room(12), 1)     # what 0x2E09AC begins with: two corners and one line
            guest.call(0x6B7B68, trail + 0xB0, room(12))
            self.line()
        elif what == "extend":
            guest.put(at := room(12), *given[:2])
            guest.call(0x2E0830, self.trail, at, given[2])
            self.line()
        elif what == "shorten":
            uc.reg_write(S0, given[0])
            guest.call(0x2E0590, self.trail)
            self.line(uc.reg_read(guest.R[0]) & 0xFF)
        elif what == "goes_on":
            uc.reg_write(S0, given[0])
            guest.call(0x2E1004, self.trail)
            self.line()
        elif what == "acid":
            self.hurts, self.acid_settings, self.acid = room(0x210), room(0xC8), room(0x1C8)
            guest.call(0x3267E4, self.hurts)
            guest.call(0x3D22BC, self.acid_settings)
            self.text(self.acid_settings + 0x30, given[0])
            uc.mem_write(self.acid_settings + 0x64, bytes([given[1]]))
            guest.put(self.acid_settings + 0xB8, *given[2:4])
            guest.call(0x2E6808, self.hurts, self.acid_settings, 0)
            guest.put(self.hurts, ATTACK_TABLE)
            guest.put(self.hurts + 8, self.acid)
            guest.put(self.hurts + 0x208, self.acid_settings)
            guest.put(self.hurts + 0x1F4, given[3], given[4])
            now["deleted"] = 0
        elif what == "around_her":
            now["items"] = {"ITEM_GRAVITY_SUIT": given[0], "ITEM_VARIA_SUIT": given[1]}
            first = 0
            for kinds in given[:1:-1]:
                guest.put(part := room(0x194), 0)
                guest.put(part + 0x190, kinds)
                guest.put(thing := room(0x1C8), 0)
                guest.put(thing + 0x144, part)
                guest.put(node := room(12), thing, first, 0)
                first = node
            guest.put(hers + 0x10, first)
            guest.put(hers + 0x18C, room(4))
        elif what in ("touches", "beat"):
            if what == "touches":
                now["comes"], now["player"] = given[0], hers
                guest.put(hers + 0x12C, self.life)
                uc.mem_write(self.life + 0x51, b"\1")
                guest.put(guest.STACK_TOP - 64, 0)
                guest.call(0x3BD50C, self.hurts, hers, room(0x80), 0)
                out.append(f"answer {uc.reg_read(guest.R[0])}")
            else:
                now["player"] = hers
                uc.reg_write(S0, given[0])
                guest.call(0x3BD3FC, self.hurts)
            its = self.hurts
            out.append(f"acid {byte(its + 0x1EC)} {word(its + 0x1F0):x} {word(its + 0x1F4):x} {word(its + 0x1F8):x} {byte(its + 0x204)} gone {now['deleted']}")
        elif what == "looks":
            how, look, angle, x, there = given
            now["target"] = hers if how & 1 else 0
            now["is"][moves] = (tsumuri.MOVES, 0x7915EC) + ((SIDEWAYS,) if how & 2 else ())
            guest.put(entity + 0x16C, ai)
            guest.put(entity + 0x148, moves if how & 4 else 0)
            guest.put(moves + 0x48, look)
            guest.put(entity + 0xA4, 0, angle, 0)
            for whose, at in ((entity, x), (hers, there)):
                for offset, value in zip((0x70, 0x80, 0x90), (at, 0, 0)):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 7)
            preset, asked = self.preset, room(0x30)
            guest.put(preset + 0x20, bits(-1))
            uc.mem_write(preset + 0xC, b"\1")
            uc.mem_write(preset + 0x40, bytes([0, how >> 3 & 1]))
            guest.put(preset + 0x44, 0)
            uc.mem_write(preset + 0x4C, b"\0")
            guest.call(0x2E3E90, asked, entity, ai + 0x1DC)
            uc.mem_write(asked + 0x11, bytes([how >> 4 & 1]))
            guest.call(0x5B9784, preset, asked, self.drool)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
        done = out + sounds_noted.said()
        out.clear()
        return done


def main():
    rng = random.Random("tsumuri_trail")
    a = rng.choice
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    def most(*of):
        return sum(bit for bit in of if rng.random() < 0.95)

    def requests():
        for _ in range(4):
            points, at, way = [], [0.0, 0.0], a((0, 1, 2, 3))
            for _ in range(a((2, 3, 3, 4, 5))):
                points.append(tuple(at))
                angle, far = way * math.pi / 2 + a((0, 0, 0.3, 0.9)), a((30, 100, 200))
                at = [at[0] + far * math.cos(angle), at[1] + far * math.sin(angle)]
                way += a((0, 1, -1))
            yield "path", int(len(points) > 2 and rng.random() < 0.15), len(points), *(bits(each) for at in points for each in at)
            for _ in range(6):
                (x, y), (to_x, to_y) = points[i := rng.randrange(len(points) - 1)], points[i + 1]
                share = rng.random()
                yield ("room", most(1, 2, 4, 8), a((0, 1)), *map(bits, (a((-50.0, 0.0, 70.0, 3.4e38)), a((400.0, 100.0, 60.0, 20.0)), x + share * (to_x - x) + a((0, 0, 9)), y + share * (to_y - y) + a((0, 0, 9)))))
                for _ in range(3):
                    often = lambda chance: int(rng.random() < chance)            # noqa: E731
                    yield ("may", often(0.1), a((0, 0, 0, 0, 0, 0, 0, 0, 1, 2)), often(0.8), often(0.9), *map(bits, (a((0.0, 1.0, 2.0, math.nan)), a((-1.0, 0.0, 1.0, 1.0, near(1.0, 1), math.nan)), a((1.0, near(1.0, -1), 0.5, 4.0)), a((0.0, 1.0, 1.0)))))
            for _ in range(6):
                yield "event", sum(bit for bit in (1, 2, 4, 8, 16) if rng.random() < 0.85), a(("scared", "scared", "scared", "attackaciddrool", "walk")), *map(bits, (a((50.0, 0.0, 300.0, -1.0, math.nan)), a((1.0, -1.0, 0.5, 0.0, 5e-8))))
            for _ in range(8):
                yield "drool", a((0, 1)), sum(bit for bit in (1, 2, 4, 8, 16) if rng.random() < 0.75), a((0, 1)), rng.getrandbits(32)
            at, angles = [0.0, 0.0, 0.0], [0.0, 0.0, 0.0]
            for first in (1, 0, 0, 0, 0, 0):
                if rng.random() < 0.8:
                    i = a((0, 0, 1, 2))
                    at[i] += a((30.0, 100.0, -40.0))
                if rng.random() < 0.5:
                    i = a((0, 1, 2))
                    angles[i] += a((0.5, -0.5, 0.001, -0.001, near(0.001, 1), 0.0005, -0.002))
                yield "leaves", first, int(rng.random() < 0.9), int(rng.random() < 0.2), *map(bits, (a((100.0, 30.0, 200.0, 0.0, -1.0)), *at, *(math.nan if rng.random() < 0.02 else each for each in angles)))
        for _ in range(3):
            yield "trail", bits(a((3.0, 0.2, 0.2, 0.0))), bits(a((100.0, 100.0, 300.0, 0.0))), a((0, 1, 1))
            x = y = 0.0
            for _ in range(rng.randrange(8)):
                x, y = x + rng.uniform(-60, 60), y + rng.uniform(-60, 60)
                yield "extend", bits(x), bits(y), a((0, 1))
            for _ in range(4):
                yield "shorten", bits(a((0.0, 5.0, 40.0, 100.0, 100.0, -1.0) if rng.random() < 0.3 else (0.0, 5.0, 20.0)))
            for _ in range(a((3, 25))):
                yield "goes_on", bits(a((1 / 30, 1 / 60, 0.1)))
        for _ in range(3):
            yield "acid", a(("fDamageAutoadDefault", "fDamageAutoadShockwave", "fNoSuch")), a((0, 1, 1, 1)), bits(a((0.5, 1.0, 0.0))), bits(a((-1.0, -1.0, 0.3))), bits(a((-1.0, -1.0, 0.4, 0.05)))
            for _ in range(25):
                if rng.random() < 0.3:
                    yield "around_her", bits(a((0.0, 1.0))), bits(a((0.0, 1.0))), *(a((HEAT, LAVA, HEAT | 1, 1 << 16, 0)) for _ in range(rng.randrange(3)))
                if rng.random() < 0.6:
                    yield "touches", a((1, 1, 1, 7, 0))
                yield "beat", bits(a((1 / 30, 1 / 30, 0.1, 0.2)))
        for _ in range(20):
            x = rng.uniform(-900, 900)
            yield ("looks", most(1, 4, 16) | a((0, 2)) | (8 if rng.random() < 0.9 else 0), *map(bits, (a((1.0, -1.0, 0.0, 0.7)), a((math.pi / 2, -math.pi / 2, 0.0, 1.5, -1.5, 1.49, 2.4)), x, x + a((0, 60, -60, 5, -5)))))

    ways = Branches(uc, (MAY, MAY + 384), (STEP, STEP + 508), (BEGIN, BEGIN + 1708), (BEGINS, BEGINS + 68), (ENDS, ENDS + 80))
    count = 0
    for _ in range(40):
        theirs = Original()
        send("new")
        for line in requests():
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update([line[0]] + [each for each in wanted if each[:4] in ("room", "may ", "scri", "answ")] + [each.split()[0] for each in wanted if each[:4] in ("soun", "stop")] + [each[each.index("left"):] for each in wanted if "left" in each] + [each[-6:] for each in wanted if "gone" in each])
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case, least in {"room 0": 100, "room 1": 100, "left 0": 20, "left 1": 100, "gone 1": 30, "gone 0": 500, "answer 1": 100, "answer 7": 100, "script OnPlayerContinuousDamageStart": 50,
                        "script OnPlayerContinuousDamageEnd": 20, "may 0": 100, "may 1": 100, "sound": 50, "stops": 50}.items():
        if found[case] < least:
            raise SystemExit(f"hardly any case of {case}: {found}")
    conditions = ways.check(20, NEVER)
    print(f"{count} requests alike, each of {conditions} conditions both ways: {found['room 1']} of {found['room']} times there is room, {found['shorten'] + found['goes_on']} times the line may get shorter, "
          f"{found['answer 1']} of {found['touches']} touches hurt, {found['may 1']} of {found['looks']} times it looks as the attack wants it")


if __name__ == "__main__":
    main()
