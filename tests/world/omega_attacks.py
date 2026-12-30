#!/usr/bin/env python3
"""What an Omega Metroid attacks with from near by, ours (src/game/world/omega_attacks.h, omega_ai.h, attack_settings.h) against the original's: the settings and presets of its claws, bite, leap, slap and tail
(in 0x3ECA98), whether each may begin (0x5AC234, 0x5AC1A0, 0x5BF8C8, 0x5E19D4, 0x5AC284, with a preset's 0x5B9784: the places short of which it has to stand, and for how long
a boss has been at the end of its arena), with which action a bite (0x5C0170) and a leap (0x5C97D0) begin, what is kept of an attack that began (0x316A64), what its claws and its tail listen to (0x2F526C, 0x2F5210,
0x2F580C, 0x2F5778) and which strike comes next (0x2F4D60, 0x2F55A8), and for how long it has been at an end (in 0x2E941C). Places, paths, how she moves and what she touches are drawn.

The same of its attacks with plasma (src/game/world/omega_plasma.h): the stream, the one along the front and the arc (0x3ED300, 0x3ECD8C, 0x3EC404; 0x5BF9B4, 0x5BD180, 0x5BB67C, with a preset's planes); from where
an arc comes (0x39B440, 0x39B108), what each does when she is behind it or has left its arena (0x39B2B4, 0x3B8A38, 0x3B85E4, 0x3C9B40), where its neck turns to (0x3C9BB4, 0x3C9724, 0x3C9898, 0x3C9AC4); in which
order all are tried, after its leap too (0x2584E4, 0x258794), and the arc that an action goes on with (0x316FE8). And of the last two (src/game/world/omega_stalactites.h) the settings (0x3EC7FC, in 0x3ECA98), whether they may begin (0x5C2DAC, 0x5BC47C) and the order; the rest of them has `omega_stalactites`.

Stood in for: as in `omega_ai`, and what plays (0x5B3498), who is told of an action's end (0x3519B4) and no longer (0x353148), the level's points by name (0x59D3D8), walls (0x5DE3A4: none), the place of its mouth (0x19DFBC: 0, 0, 0), an effect (0x1A058C), its neck's
turning on and off, the end and the start of an attack by its part (0x2E6820, 0x2E674C), who may attack (each attack's own answer) for the order, and random numbers (0x103580: ours).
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
import omega_ai  # noqa: E402
from omega_ai import OMEGA, SAMUS, attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402
from alpha_ai import BOSS, MOVES, real  # noqa: E402
import effects_noted  # noqa: E402

BALL, AI, PRESET = 0x791458, attack_choice.AI, attack_choice.PRESET
CLAW, BITE, LEAP, SLAP, TAIL, STREAM, FRONT, ARC, QUAKE, POOL = range(10)
# Their places in the AI and in the settings, and what says whether they may begin.
ATTACKS = (0x3448, 0x1B0, 0x5AC234), (0x346C, 0x234, 0x5AC1A0), (0x34A8, 0x384, 0x5BF8C8), (0x34BC, 0x418, 0x5E19D4), (0x3558, 0x6B8, 0x5AC284), (0x3480, 0x2D0, 0x5BF9B4), (0x34CC, 0x49C, 0x5BD180), (0x34EC, 0x548, 0x5BB67C), (0x3520, 0x5FC, 0x5C2DAC), (0x357C, 0x740, 0x5BC47C)
CLASSES = 0x788448, 0x7883BC, 0x7884D4, 0x77BAC8, 0x788790, 0x788678, 0x77BD84, 0x788560, 0x788704, 0x7885EC
NECK, NECK_ON, NECK_OFF, MAY, ENDS, STARTS, MAY_START = 0x77A2C0, *range(0x7400, 0x7418, 4)
BITES = ("-", "attackbiteinit", "attackbiteinitlonger", "attackbiteinitshorter")
NAMES = {0x735C88: "attackclaw1", 0x735C8C: "attackclaw1end", 0x735C90: "attackclaw2", 0x735C94: "attackclaw2fast", 0x735C98: "attackclaw2end", 0x735C9C: "attackclaw3", 0x735CA0: "attackclaw3fast",
         0x736948: "attacktail1", 0x73694C: "attacktail1end", 0x736950: "attacktail2", 0x708354: "FullBody"}
PLASMA_NAMES = {0x73603C: "attackplasmaarcturntail", 0x708B78: "relax", 0x708AA0: "PLASMAFRONT", 0x708210: "EARTHQUAKE", 0x708AA4: "PLASMAPOOL", 0x708E94: "Time", 0x708364: "FX Control", 0x70823C: "Enabled", 0x708EDC: "turntail", 0x70815C: "DC_Shot",
                0x73620C: "actors/characters/omega/fx/plasmablastend.bcptl", 0x708978: "neck", 0x707D40: "Action", 0x708B08: "Probability", 0x7370C8: "Check Player Min Distance", 0x7370CC: "Check NavPath Min Distance",
                0x70891C: "MOVEMENT"}
HER_TAGS = ("Crouch", "Hang")
PLACES = ("LM_SlapLeft", "LM_SlapRight", "LM_PlasmaArcLeft", "LM_PlasmaArcRight")
found = collections.Counter()


def plays():
    out.append(f"plays {guest.said(guest.arg(1))} {uc.reg_read(attack_choice.S0):x} {guest.arg(2):x} {guest.arg(3)}")
    return 1


def said_at(at):
    return bytes(uc.mem_read(at, 64)).split(b"\0")[0].decode()


def span():
    """What its action says of its plasma."""
    if guest.said(guest.arg(1)) != "FX Control":
        return attack_choice.tag()
    guest.put(guest.arg(2), now["fires"])
    return int(bool(now["fires"]))


def turned(on):
    def do():
        control = word(guest.arg(0) + 0x14)
        if bool(word(control + 4)) != on:
            guest.put(control + 4, bits(1.0 if on else 0.0))
            out.append(f"neck turned {'on' if on else 'off'}")
        return 0
    return do


def attacks():
    out.append(f"attacks {guest.said(guest.arg(1))} {uc.reg_read(attack_choice.S0):x} {guest.arg(2):x} {word(uc.reg_read(attack_choice.attack.SP))}")
    return 0


STANDS = {0x5DE3A4: lambda: 0, 0x1ED304: span, 0x19DFBC: lambda: 0, NECK_ON: turned(True), NECK_OFF: turned(False), MAY: lambda: int(guest.arg(0) in now["who"]), ENDS: lambda: out.append("ends") or 0, STARTS: attacks,
          MAY_START: lambda: 1, 0x1E1FF8: plays, 0x5B3498: lambda: now["own"].plays, 0x3519B4: lambda: out.append("listens") or 0, 0x353148: lambda: out.append("no longer") or 0,
          0x59D3D8: lambda: now["points"].get(said_at(guest.arg(1)), 0)}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


effects_noted.listen()


class Original(omega_ai.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        guest.put(0x77C4A0 + 8, 0x390094)            # what makes a preset
        guest.put(0x78896C, 0, bits(1), 0)           # upward
        guest.put(self.its_moves, 0x6CD730)          # what a creature on the ground moves with
        a, its = self.omega, self.settings
        self.plays, self.ended, self.other = room(4), room(8), room(0xF8)
        guest.put(self.ended, 1, self.other)
        now["is"].update({a: (BOSS, OMEGA, AI), self.samus: (MOVES, SAMUS), self.ball: (MOVES, BALL)})
        for (attack, at, _), kind in zip(ATTACKS, CLASSES):
            now["is"][its + at] = kind, CLASSES[SLAP]      # the slap has the plain one, which all derive from
            guest.put(a + attack + 8, self.entity, its + at, its + at)
        now["parts"] = {(self.entity, "AI"): a, (self.entity, "ATTACK"): self.part}
        now.update(own=self, points={}, random=[])
        guest.put(guest.GAME + 0x318, room(4))
        for at, text in PLASMA_NAMES.items():
            guest.new_name(at, text.encode())
        self.neck, self.control, self.asks = room(0x7C), room(0x58), room(0x60)
        guest.put(table := room(0x80), *[0] * 32)
        guest.put(table + 0x60, NECK_ON, NECK_OFF)
        guest.put(self.neck, table, 0, part := room(0x10))
        guest.new_name(part + 4, b"neck")
        guest.put(self.neck + 0x14, self.control)
        guest.put(self.neck + 0x74, bits(10), bits(10))
        guest.put(word(self.animations[0] + 0x30) + 0x9C, controls := room(4), 1)
        guest.put(controls, self.neck)
        now["is"][self.neck] = (NECK,)
        guest.put(self.entity + 0x160, room(0x2E4))
        guest.put(self.entity + 0x11C, bits(0.5))
        now.update(fires=0, who=())
        guest.put(self.asks, *[MAY] * 0x18)
        for (attack, at, _), table in zip(ATTACKS[STREAM:], (0x6D992C, 0x6D8514, 0x6D6218, 0x6DBBF0, 0x6D744C)):
            guest.put(a + attack, table)
            guest.put(a + attack + 0x1C, its + at)
        guest.put(a + ATTACKS[STREAM][0] + 0x24, its + ATTACKS[STREAM][1])
        guest.put(a + ATTACKS[ARC][0] + 0x20, its + ATTACKS[ARC][1])
        order = CLAW, BITE, STREAM, LEAP, SLAP, FRONT, ARC, QUAKE, TAIL, POOL
        guest.put(a + 0x818, len(order), *(a + ATTACKS[each][0] for each in order))
        guest.put(starts := room(0x100), *guest.words(word(self.part), 0x40))
        guest.put(starts + 0x80, STARTS, MAY_START, ENDS)
        guest.put(self.part, starts)
        guest.put(0x788B9C, 0, bits(1), 0)           # upward

    def do(self, what, *given):
        a, its, entity, moves = self.omega, self.settings, self.entity, self.its_moves
        if what == "settings":
            guest.put(its + 0x60, bits(300), bits(600))
            guest.call(0x3ECA98, its)
            for _, at, _ in ATTACKS:
                at += its
                out.append(f"'{guest.said(at + 0x24)}' '{guest.said(at + 0x20)}' " + " ".join(str(byte(at + each)) for each in (0x28, 0x29, 0x50, 0x51)) + "".join(
                    f" {word(at + each):x}" for each in (0x2C, 0x48, 0x4C, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x80)) + f" alike '{guest.said(at + 0x70)}'")
                for preset in guest.words(word(at + 8), word(at + 0xC)):
                    now["is"][preset] = (PRESET,)
                    places = []
                    for first, says in ((0x60, "past "), (0x78, "")):
                        node = word(preset + first)
                        while node:
                            places.append(says + said_at(word(node)))
                            node = word(node + 0x14)
                    out.append("preset " + " ".join(f"{word(preset + each):x}" for each in (*range(0x18, 0x40, 4), 0x44, 0x50, 0x54)) + "".join(f" {byte(preset + each)}" for each in (0xC, 0x40, 0x41, 0x4C)) + "".join(f" {each}" for each in places))
                if at >= its + ATTACKS[STREAM][1] and at in [its + ATTACKS[each][1] for each in (STREAM, FRONT, ARC, QUAKE, POOL)]:
                    out.append(f"near {word(at + 0x84):x} {word(at + 0x88):x} looks {word(at + 0xA4):x}")
                    node = word(at + 0x94)
                    while node:
                        out.append(f"choice '{guest.said(node)}' " + " ".join(f"{each:x}" for each in guest.words(node + 4, 3)))
                        node = word(node + 0x10)
            out.append(" ".join(f"'{guest.said(its + ATTACKS[BITE][1] + each)}'" for each in (0x94, 0x98)))
            leap = its + ATTACKS[LEAP][1]
            out.append(" ".join(f"'{guest.said(leap + each)}'" for each in (0x84, 0x88)) + f" {word(leap + 0x8C):x} {word(leap + 0x90):x}")
            arc, stream = its + ATTACKS[ARC][1], its + ATTACKS[STREAM][1]
            out.append(f"'{guest.said(arc + 0xAC)}' '{guest.said(arc + 0xB0)}' '{guest.said(stream + 0xB0)}' {word(stream + 0xAC):x}")
            for wave in (its + ATTACKS[each][1] for each in (QUAKE, POOL)):
                out.append(f"'{guest.said(wave + 0xAC)}' {word(wave + 0xB0):x} {word(wave + 0xB4):x}")
            out.append(f"{word(wave + 0xBC):x} {word(wave + 0xC0):x}")
        elif what == "stands":
            follows, *matrix = given[:13]
            guest.put(entity + 0x64, *matrix)
            uc.mem_write(entity + 0xBC, b"\4")
            uc.mem_write(its + 0x99, bytes([follows]))
            guest.put(moves + 0x48, given[13], 0, 0)
            return super().do("path", 0, len(given[14:]) // 2, *given[14:])
        elif what == "points":
            now["points"] = {}
            for i, name in enumerate(PLACES):
                there, x, angle, renamed = given[4 * i:4 * i + 4]
                guest.put(point := room(0x30), 0)
                guest.put(point + 0x14, x, 0, 0, 0, angle, 0)
                if there:
                    now["points"][name + ("_001" if renamed else "")] = point
                    if renamed:                      # elsewhere under the plain name
                        guest.put(wrong := room(0x30), 0)
                        guest.put(wrong + 0x14, bits(1e6), 0, 0)
                        now["points"][name] = wrong
            guest.put(a + 0x56C, 0)
            names = [name for i, name in enumerate(PLACES) if given[4 * i + 3]]
            guest.put(a + 0x56C, len(names))
            for i, name in enumerate(names):
                self.string(a + 0x570 + 0x28 * i, name)
                self.string(a + 0x584 + 0x28 * i, name + "_001")
        elif what == "her":
            kind, there, x, y, size, in_air, tags, way, touches, normal, life = given
            hers = self.ball if kind else self.samus
            for each in (0x148, 0x14C):
                guest.put(self.target + each, hers)
            guest.put(self.target + 0x150, 0 if kind else hers, hers if kind else 0)
            now["parts"][self.target, "MOVEMENT"] = hers
            guest.put(self.target + 0x12C, self.life_of_her if life else 0)
            uc.mem_write(self.life_of_her + 0x48, bytes([life == 2]))
            guest.put(self.life_of_her + 0x4C, bits(1.0 if life == 3 else 0.0))
            now["target"] = self.target if there else 0
            for offset, value in ((0x70, x), (0x80, y), (0x90, 0), (0xC0, size), (0xBC, 3)):
                guest.put(self.target + offset, value)
            uc.mem_write(hers + 0x81, bytes([in_air]))
            uc.mem_write(self.ball + 0x284, bytes([way]))
            guest.put(hers + 0xA0, self.touched if touches else 0)
            guest.put(hers + 0xC0, 0, normal, 0)
            now["tags"][1].clear()
            now["tags"][1].update(each for i, each in enumerate(HER_TAGS) if tags >> i & 1)
        elif what == "may":
            which, number, far, minds, shell, there, at_end, forced, held = given
            uc.mem_write(a + 0xA84, bytes([shell]))
            uc.mem_write(a + 0x38, bytes([there]))
            guest.put(a + 0x948, at_end)
            guest.new_name(a + 0x8B8, forced.strip("-").encode())
            guest.put(a + 0x8BC, 0)
            uc.mem_write(a + 0x1A0, b"\1")
            uc.mem_write(a + 0x2E, b"\1")
            guest.put(a + 0x198, bits(5))
            guest.put(a + 0x7F4, bits(5))
            guest.put(entity + 0x184, holds := room(0xFC))
            guest.put(holds + 0xD4, held)
            guest.call(0x2E3E90, asked := room(0x30), entity, a + 0x1DC)
            guest.put(asked + 4, far, far)
            uc.mem_write(asked + 0x11, bytes([minds]))
            heights = [(its + at + 0x74, word(its + at + 0x74)) for _, at, _ in ATTACKS]
            if not now["target"]:                    # the original reads through null for its height
                for at, _ in heights:
                    guest.put(at, bits(-1))
            guest.call(ATTACKS[which][2], a + ATTACKS[which][0], asked, number)
            out.append(f"may {which} {uc.reg_read(guest.R[0]) & 0xFF}")
            for at, height in heights:
                guest.put(at, height)
            guest.put(entity + 0x184, 0)
        elif what == "short":
            far, least, most = given
            guest.call(0x2E3E90, asked := room(0x30), entity, a + 0x1DC)
            guest.put(asked + 4, far, far)
            guest.put(a + 0x948, 0)
            at = its + ATTACKS[SLAP][1]
            kept = guest.words(at + 0x78, 2)
            guest.put(at + 0x78, least, most)
            guest.call(0x5B9784, guest.words(word(at + 8), 1)[0], asked, at)
            out.append(f"stands short {uc.reg_read(guest.R[0]) & 0xFF}")
            guest.put(at + 0x78, *kept)
        elif what == "bite":
            last, longer, shorter, now["random"] = *given[:3], [given[3]]
            at = its + ATTACKS[BITE][1]
            for each, name in ((a + 0xB40, last), (at + 0x94, longer), (at + 0x98, shorter)):
                guest.new_name(each, name.strip("-").encode())
            guest.call(0x5C0170, at, entity)
            out.append(f"begins with '{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "leap":
            guest.call(0x5C97D0, its + ATTACKS[LEAP][1], entity)
            out.append(f"leaps '{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "begun":
            which, last, name = given
            guest.new_name(a + 0xB40, last.strip("-").encode())
            guest.new_name(self.plays, name.encode())
            guest.call(0x316A64, a, a + ATTACKS[which][0])
            out.append(f"last '{guest.said(a + 0xB40)}'")
        elif what == "listens":
            which, used = given
            begins, ends = {CLAW: (0x2F526C, 0x2F5210), TAIL: (0x2F580C, 0x2F5778)}[which]
            uc.mem_write(a + 0x343C, bytes([used]))
            guest.call(begins, a + ATTACKS[which][0])
            guest.call(ends, a + ATTACKS[which][0])
            out.append(f"used {byte(a + 0x343C)}")
        elif what == "ended":
            which, name, used, now["random"] = *given[:3], [given[3]]
            guest.new_name(self.other + 0x20, name.encode())
            uc.mem_write(a + 0x343C, bytes([used]))
            guest.call({CLAW: 0x2F4D60, TAIL: 0x2F55A8}[which], a + ATTACKS[which][0], self.ended)
            out.append(f"stays {uc.reg_read(guest.R[0]) & 0xFF} drawn {1 - len(now['random'])}")
        elif what == "spins":
            guest.put(self.samus + 0x2C8, given[0])
        elif what == "arc":
            arc = a + ATTACKS[ARC][0]
            guest.call(0x39B440, arc)
            for each in given[1:]:
                now["random"] = [each]
                guest.call(0x39B108, arc)
                way = byte(arc + 0x24)
                out.append(f"from {way - 256 if way > 127 else way} " + f"{word(arc + 0x28):x} {word(arc + 0x2C)} {word(arc + 0x30)}")
            now["random"] = []
        elif what == "behind":
            which, inside, way, tag, *steps = given
            attack = a + ATTACKS[which][0]
            uc.mem_write(a + 0x974, bytes([inside]))
            now["fires"] = self.says(((), (("Enabled", "s", b"plasmablast\0"),), (("Enabled", "b", b"\1"),))[tag - 1]) if tag else 0
            guest.call({ARC: 0x39B440, FRONT: 0x3B8A38, STREAM: 0x3C9BB4}[which], attack)
            if which == ARC:
                uc.mem_write(attack + 0x24, bytes([(way - 1) & 0xFF]))
            for each in steps:
                uc.reg_write(attack_choice.S0, each)
                guest.call({ARC: 0x39B2B4, FRONT: 0x3B85E4, STREAM: 0x3C9B40}[which], attack)
                out.extend(effects_noted.said())
                out.append("step")
            out.append(f"behind for {word(attack + 0x28) if which == ARC else 0:x}")
            now["fires"] = 0
        elif what == "looks":
            stream, n = a + ATTACKS[STREAM][0], self.neck
            guest.call(0x3C9BB4, stream)
            guest.put(self.control + 4, 0)
            guest.put(self.ball + 0x90, given[0])
            for does, x in zip(given[1::2], given[2::2]):
                guest.put(self.target + 0x70, x)
                guest.call((0x3C9724, 0x3C9898, 0x3C9AC4)[does], stream)
                out.append(f"looks {byte(stream + 0x20)} neck " + " ".join(f"{each:x}" for each in (word(n + 0x28), word(n + 0x2C), *guest.words(n + 0x40, 3), *guest.words(n + 0x68, 3), word(n + 0x78), word(n + 0x58))))
        elif what == "goes on":
            how, action, *numbers, now["random"] = *given[:-1], [given[-1]]
            rows = [("Action", "s", action.encode() + b"\0")]
            for i, name in enumerate(("Probability", "Check Player Min Distance", "Check NavPath Min Distance")):
                if how >> i & 1:
                    whole = how >> (i + 4) & 1
                    rows.append((name, "i" if whole else "f", struct.pack("<I", int(real(numbers[i])) if whole else numbers[i])))
            guest.call(0x316FE8, a, 146, self.says(rows, spans=False))
            now["random"] = []
        elif what == "done":
            guest.put(guest.GAME + 0x1860, given[0])
            guest.call(0x25794C, a, a + ATTACKS[given[1]][0], 1)
        elif what == "order":
            distance, preset, who, by_distance, abused, *now["random"] = given
            guest.call(0x274AB8, word(attack_choice.TURNS), entity)
            node = word(word(attack_choice.TURNS) + 8)
            while node:
                guest.put(node + 4, distance)
                node = word(node + 0xC)
            their = {a + attack: i for i, (attack, _, _) in enumerate(ATTACKS)}
            now["who"] = [each for each, i in their.items() if who >> i & 1]
            tables = {each: word(each) for each in their}
            for each in their:
                guest.put(each, self.asks)
            guest.put(a + 0x1C0, preset)
            guest.call(0x2E3E90, asked := room(0x30), entity, a + 0x1DC)
            uc.mem_write(asked + 0x10, bytes([abused]))
            guest.call(0x256CC4, a, asked, by_distance)
            node, order = word(asked + 0x20), ""
            while node:
                order += str(their[word(node)])
                node = word(node + 4)
            for each, table in tables.items():
                guest.put(each, table)
            guest.put(a + 0x1C0, 0)
            out.append(f"order {order} drawn {len(given) - 5 - len(now['random'])}")
            now["random"] = []
        elif what == "at end":
            registers = omega_ai.arm_const
            margin, left, left_x, right, right_x, before, delta = given
            guest.put(a + 0x924, margin)
            for offset, there, x in ((0x928, left, left_x), (0x938, right, right_x)):
                uc.mem_write(a + offset, bytes([there]))
                guest.put(a + offset + 4, x, 0, 0)
            guest.put(a + 0x948, before)
            for register, value in ((registers.UC_ARM_REG_R5, a), (registers.UC_ARM_REG_R4, a + 0x800), (registers.UC_ARM_REG_R6, a + 0x900), (registers.UC_ARM_REG_S16, 0), (registers.UC_ARM_REG_S17, delta), (attack_choice.attack.SP, guest.STACK_TOP - 64)):
                uc.reg_write(register, value)
            uc.emu_start(0x2E9518, 0x2E95C4)
            uc.reg_write(registers.UC_ARM_REG_S17, bits(1))
            out.append(f"at end {word(a + 0x948):x}")
        done = out[:]
        out.clear()
        return done

    def says(self, rows, spans=True):
        """Named values as an action has them; and one of its spans with them."""
        values, table, data = room(0x58), room(12 * len(rows) + 4), room(256)
        offset = 0
        for i, (name, letter, value) in enumerate(rows):
            uc.mem_write(data + offset, value)
            guest.put(table + 12 * i, guest.hash_of(name.encode()), offset, ord(letter))
            offset += len(value) + 3 & ~3
        guest.put(values, table, len(rows))
        guest.put(values + 0x30, omega_ai.STREAM)
        guest.put(values + 0x44, data, 256)
        if not spans:
            return values
        guest.put(its := room(0x10), 0, 0, values)
        return its

    def string(self, at, text):
        """A String of the game's, as its own code makes one."""
        guest.put(name := room(64), *[0] * 16)
        uc.mem_write(name, text.encode())
        guest.call(0x1912A8, at, name)


def requests(rng):
    a, u = rng.choice, rng.uniform
    yield ("settings",)
    for _ in range(50):
        x, y, side = u(-900, 900), u(100, 900), a((1, -1))
        turn = side * a((math.pi / 2,) * 6 + (0.3, 0, -math.pi / 2))
        cos, sin = math.cos(turn), math.sin(turn)
        ends = sorted(x + a((-1, 1)) * a((30, 49.9, 50.1, 100, 600, 1500, 2500)) for _ in range(a((0, 2, 2, 2, 3))))
        yield ("stands", a((1, 1, 1, 1, 0)), *map(bits, (cos, 0, sin, x, 0, 1, 0, y, -sin, 0, cos, 0)), bits(a((side,) * 6 + (0, -side))), *(bits(each) for at in ends for each in (at, y)))
        yield ("points", *(each for _ in PLACES for each in (a((1, 1, 1, 0)), bits(x + a((-1, 1)) * u(0, 900)), bits(a((math.pi / 2, -math.pi / 2, 0, u(-3, 3)))), a((0, 0, 1)))))
        for _ in range(8):
            ball = int(rng.random() < 0.35)
            far = a((u(0, 1900), u(310, 420), u(310, 420), u(550, 1650), 800, 801, 200, 199, 1000, 1001, 850, 851, 1250, 1251))
            normal = a((1, 1, 1, 0.11, 0.1, 0.09, 0, -1, float("nan")))
            there = int(rng.random() < 0.95)
            yield ("her", ball, there, bits(x + a((side,) * 6 + (-side,)) * far), bits(y + a((0, 0, 0, 199, 201, 590, 610, -50))), bits(a((0, 50))), a((0, 0, 0, 0, 1)), a((0, 0, 0, 0, 1, 2)), a((1, 2, 2, 2, 4)),
                   a((0, 1, 1, 1)), bits(normal), a((0, 1, 1, 1, 1, 2, 2, 3)))
            yield "spins", bits(a((0, 0.9, 1, 1.5)))
            for which in range(10) if there else (CLAW, BITE, LEAP, TAIL):   # without a target the original reads through null for the slap's places
                yield ("may", which, a((0, 1, 1, 2)), bits(far), a((0, 1, 1, 1)), a((0, 0, 1)), a((0, 1, 1, 1, 1)), bits(a((0, 0, 0, 0, 1.9, 2, 2.1))), a(("-", "-", "-", "-", ("CLAW", "BITE", "CRUSHINGJUMP", "SLAP", "TAIL", "PLASMASTREAM", "PLASMAFRONT", "PLASMAARC", "EARTHQUAKE", "PLASMAPOOL")[which], "SLAP")),
                       bits(a((60,) * 8 + (10,))))
            if there:
                for _ in range(3):
                    yield "short", bits(far), bits(a((-1, 100, 300, 700))), bits(a((-1, 200, 450, 450, 900)))
            yield "bite", a(BITES), a((BITES[2], BITES[2], BITES[2], "-")), a((BITES[3], BITES[3], BITES[3], "-")), rng.randrange(1 << 31)
            yield ("leap",)
            yield "begun", a((BITE, BITE, CLAW, TAIL)), a(BITES), a((*BITES[1:], "attackslap"))
            yield "listens", a((CLAW, TAIL)), a((0, 1))
            for _ in range(2):
                yield "ended", CLAW, a(("attackclaw1", "attackclaw1", "attackclaw2", "attackclaw2fast", "attackclaw3", "attackclaw1end", "attacktail1")), 0, 0
                yield "ended", TAIL, a(("attacktail1", "attacktail1", "attacktail1", "attacktail2", "attackclaw1")), a((0, 1, 1)), rng.randrange(1 << 31)
            chance = lambda: rng.randrange(1 << 31)  # noqa: E731
            yield "arc", (times := a((1, 5, 9))), *(chance() for _ in range(times))
            for which in (STREAM, FRONT, ARC) if there else (FRONT, ARC):
                yield "behind", which, a((0, 1, 1)), rng.randrange(3), rng.randrange(4), *(bits(each) for each in a(((0.1, 0.1, 0.1), (0.5, 0.5, 0.01), (0.9, 0.2), (1 / 60, 2, 0.1))))
            yield "looks", bits(a((0, 5, -5, 300, -300))), *(each for _ in range(a((1, 3, 5))) for each in (a((0, 1, 1, 2)), bits(x + u(-900, 900))))
            for _ in range(3):
                room_to_end = min((abs(each - x) for each in ends), default=100)
                yield "goes~on", a((7, 7, 7, 3, 1, 5, 6)) | a((0, 0, 0, 0x70, 0x20)), a(("attackplasmaarcinit", "attackother")), bits(a((1, 1, 1, 0.5, 0))), bits(a((0, 0, int(far) - 1.0, int(far) + 1.0, 500))), bits(a((0, 0, room_to_end - 1, room_to_end + 1, 400))), chance()
            for _ in range(3):
                yield "done", bits(u(0, 100)), a((LEAP, LEAP, *range(10)))
                yield "order", bits(a((100, 450, 900))), a((0, 1, 1)), a((1023, 1023, rng.randrange(1, 1024), 0b1111100100, 0b1111100000, 0b1100000100)), a((0, 1)), a((0, 0, 1)), *(chance() for _ in range(48))
            margin = a((0, 300, 300))
            near = lambda: bits(x + a((-1, 1)) * a((u(0, 900), 299, 300, 301)))     # noqa: E731
            yield "at~end", bits(margin), a((0, 1, 1, 1)), near(), a((0, 1, 1, 1)), near(), bits(a((0, 1.5))), bits(a((1 / 60, 0.5)))


def main():
    rng = random.Random("omega_attacks")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(12):
        theirs = Original()
        send("new")
        last = {}
        for line in requests(rng):
            wanted, got = theirs.do(line[0].replace("~", " "), *line[1:]), send(*line)
            count += 1
            found.update(" ".join(each.split()[:3]) if each[:3] == "may" else " ".join(each.split()[:2]) if each[:5] == "plays" else each.split()[0] if each[:5] in ("fired", "attac") else each for each in wanted)
            if line[0] == "order" and last["done"][2] == LEAP:
                found["a leap was the last"] += 1
            if line[0] == "at~end":
                found["nearer to an end" if wanted[0] != "at end 0" else "not near it"] += 1
            last[line[0]] = line
            if wanted != got:
                raise SystemExit(f"request {count}: {last.get('stands')} {last.get('points')} {last.get('her')} {line}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    for case in (*(f"may {which} {may}" for which in range(10) for may in (0, 1)), *(f"begins with '{each}'" for each in BITES[1:]), *(f"leaps 'attackcrushingjump{each}'" for each in ("", "shorter", "shortest")),
                 *(f"plays {each}" for each in NAMES.values() if each not in ("attackclaw1", "attacktail1", "FullBody")), "stands short 0", "stands short 1", "listens", "no longer", "nearer to an end", "not near it", "plays attackplasmaarcup2down", "plays attackplasmaarcdown2up", "plays attackplasmaarcturntail",
                 "plays turntail", "plays relax", "plays attackplasmastreamend", "fired", "neck turned on", "neck turned off", "ends", "attacks", "a leap was the last"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike; may begin: " + ", ".join(f"{name} {found[f'may {which} 1']}" for which, name in enumerate(("claws", "bite", "leap", "slap", "tail", "stream", "front", "arc", "stalactites", "pool"))))


if __name__ == "__main__":
    main()
