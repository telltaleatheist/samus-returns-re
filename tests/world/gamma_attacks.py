#!/usr/bin/env python3
"""The attacks of a Gamma Metroid, ours (src/game/world/gamma_attacks.h, gamma_ai.h) against the original's: the settings of all that are ported, and their presets (0x3E90C4), which one comes first of those
that may begin (0x312BE8 with 0x5A1DA8, and with it the order of the attacks of Arachnus, 0x37DA10, 0x3C33C0, and of an Alpha, 0x30B7FC, after 0x25794C has kept the last ones), whether it may attack at all while its core is protected (0x311020), whether its ram, its two stings, its electric floor, its discharges, its pulses, its mines and its giant mine may begin (0x5C0934, 0x5AEA8C,
0x5A48A0, 0x5BB040, 0x5C8F78, 0x5CAE74, 0x5C60B4, 0x5C0B18, 0x5C09D4, 0x5C6110), with which action a
sting begins (0x5C2074) and what is kept of it (0x310C78), and what the electric floor does in a step (0x3970E0, 0x396FDC). States, numbers and places are drawn.

Stood in for: as in `gamma_ai`; whether the way of its ram is free (0x5B7A10: yes; `alpha_ram` has it), and whether her collider touches the electric floor (0x1FBB34: drawn), and what plays (0x5B3498).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gamma_ai  # noqa: E402
from gamma_ai import attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402

S0, PRESET, FREE, TOUCH, ALL = attack_choice.S0, 0x77C4A0, 0x5B7A10, 0x1FBB34, 0x3E90C4
# Each attack's place in the AI and in the settings, in their order there.
ATTACKS = ((0xE30, 0x31C), (0xFA8, 0x408), (0xFC0, 0x494), (0xFE4, 0x530), (0xFFC, 0x5C8), (0x1014, 0x654), (0x1034, 0x6EC), (0x1058, 0x788), (0x1078, 0x828), (0x108C, 0x8BC), (0x10A0, 0x950),
           (0x10D8, 0xA84), (0x10F0, 0xB10), (0x110C, 0xBAC), (0x10BC, 0x9E8))
RAM, AIR, AIMED_AIR, STING, UNBLOCKABLE, DISCHARGE, AIMED, ELECTRIFY, PULSE, PULSE_AIR, MINES, CLIMB, LANDING, TAKEOFF, GIANT = range(15)
MAY = (0x5C0934, 0x5C8F78, 0x5CAE74, 0x5AEA8C, 0x5A48A0, 0x5C60B4, 0x5CAE74, 0x5BB040, 0x5C0B18, 0x5C0B18, 0x5C09D4, None, None, None, 0x5C6110)
TRIED = (*range(11), GIANT)
FLIERS = (RAM, AIR, AIMED_AIR, PULSE_AIR, MINES, GIANT)
HER_TAGS = ("Spin Jump", "Grapple", "Hang")
GIVEN = (0x210, 0x214, 0x218, 0x21C, 0x224, 0x228, 0x22C, 0x230, 0x234, 0x238)
STINGS = ("-", "attackstinginit", "attackstinginitlonger", "attackstinginitshorter")
found = collections.Counter()


class Every:
    def __contains__(self, _):
        return True


def stand_in(at, its):
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def touches():
    guest.put(guest.arg(0), int(now["touches"]))
    return guest.arg(0)


class Original(gamma_ai.Original):
    def __init__(self):
        super().__init__()
        stand_in(FREE, lambda: 1)
        stand_in(TOUCH, touches)
        self.plays = room(4)
        stand_in(0x5B3498, lambda: self.plays)
        guest.put(0x76F218, room(0x200))             # what all share for the electric ground: nobody is at it
        self.hers_moves, self.hers_shape = room(0x500), room(0x90)
        guest.put(self.hers_moves + 0x240, self.hers_shape)
        for each in (0x148, 0x14C):
            guest.put(self.target + each, self.hers_moves)
        guest.put(self.hers_moves + 8, self.target)
        guest.put(self.target + 0x15C, self.animations[1])
        self.hers_model, self.ball, self.holds = room(0x2E4), room(0x400), room(0xC)
        guest.put(self.holds + 8, 1)
        self.navigation, self.mode, self.box, self.pulse = room(0x100), room(0x200), room(0x6C), room(0xC)
        guest.put(self.pulse + 8, 1)
        guest.put(self.mode + 8, 2)
        guest.put(self.box, 0x6E7490)
        guest.put(self.body + 0x74, self.box)
        guest.put(0x784C00, 0, 0, bits(1))
        guest.put(0x784E00, 0, bits(1), 0)
        guest.put(self.gamma + 0x198, bits(100))
        for at, text in ((0x708218, b"electrify"), (0x72A24C, b"electricdischarge"), (0x707D94, b"AINAVIGATION"), (0x708418, b"Grapple"), (0x708494, b"Hang"), (0x708D98, b"Spin Jump")):
            guest.new_name(at, text)
        guest.put(self.its_moves + 0x28, room(0x200))
        guest.put(self.its_moves, 0x6CD91C)          # its own, where `gamma_ai` has a made up one
        everything = Every()
        now["is"].update({self.navigation: everything, self.hers_moves: everything, self.gamma: everything, self.its_moves: everything, **{self.settings + at: everything for _, at in ATTACKS}})
        for offset, _ in ATTACKS:
            guest.put(self.gamma + offset + 8, self.entity)

    def do(self, what, *given):
        a, its, entity, moves = self.gamma, self.settings, self.entity, self.its_moves
        if what == "settings":
            uc.mem_write(its + 0x1C0, bytes([given[0]]))
            for offset, value in zip(GIVEN, given[1:], strict=True):
                guest.put(its + offset, value)
            guest.put(its + 0x60, bits(300), bits(600))       # what is near and what is far: without them nothing has a chance
            uc.hook_del(guest.HOOKS.pop(ALL))
            guest.put(PRESET + 8, 0x390094)          # what makes a preset
            guest.call(ALL, its)
            stand_in(ALL, guest.CALLED[ALL])
            for i, (attack, at) in enumerate(ATTACKS):
                at += its
                guest.put(a + attack + 0xC, at)
                if i == GIANT:
                    guest.put(a + attack + 0x14, at, at)
                elif i != RAM:
                    guest.put(a + attack + 0x10, *[at] * (1 if i in (PULSE, PULSE_AIR) else 2))
                else:
                    guest.put(a + attack + 0x174, at)
                out.append(f"'{guest.said(at + 0x24)}' '{guest.said(at + 0x20)}' '{guest.said(at + 0x70)}' " + " ".join(str(byte(at + each)) for each in (0x28, 0x29, 0x50, 0x51)) + "".join(
                    f" {word(at + each):x}" for each in (0x2C, 0x48, 0x4C, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x68, 0x6C, 0x74, 0x78, 0x7C, 0x80)))
                for preset in guest.words(word(at + 8), word(at + 0xC)):
                    out.append("preset " + " ".join(f"{word(preset + each):x}" for each in (0x18, 0x1C, 0x20, 0x24, *range(0x28, 0x40, 4), 0x44)) + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)}")
                if i not in (RAM, ELECTRIFY, PULSE, PULSE_AIR, MINES, GIANT):
                    out.append("minds " + " ".join(str(byte(at + each)) for each in range(0x84, 0x89)))
            text = lambda which, *offsets: " ".join(f"'{guest.said(its + ATTACKS[which][1] + each)}'" for each in offsets)          # noqa: E731
            number = lambda which, *offsets: " ".join(f"{word(its + ATTACKS[which][1] + each):x}" for each in offsets)              # noqa: E731
            out.append(f"ram {text(RAM, 0x84, 0x88, 0x8C, 0xA4, 0xE0, 0xE4)} {number(RAM, *range(0x90, 0xA4, 4), *range(0xA8, 0xB4, 4), *range(0xB8, 0xE0, 4), 0xE8)}")
            out.append(f"sting {number(STING, 0x8C)} {text(STING, 0x90, 0x94)}")
            out.append(f"electrify {number(ELECTRIFY, 0x84, 0x88, 0x8C, 0x90, 0x98, 0x9C)} {text(ELECTRIFY, 0x94)}")
            out.append(f"landing {number(LANDING, 0x8C, 0x90)} {text(LANDING, 0x94, 0x98)}")
            out.append(f"discharges {number(DISCHARGE, 0x90, 0x94)} {text(DISCHARGE, 0x8C)} {number(AIMED, 0x90, 0x98)} {text(AIMED, 0x8C)} {number(AIMED_AIR, 0x90, 0x98)} {text(AIMED_AIR, 0x8C)}")
            for which in (PULSE, PULSE_AIR):
                out.append(f"pulse {number(which, 0x84, 0x88, 0x8C)} {byte(its + ATTACKS[which][1] + 0x90)}")
            out.append(f"mines {number(MINES, *range(0x84, 0x98, 4))}")
            out.append(f"giant {text(GIANT, 0x84)} {number(GIANT, 0x88, 0x8C, 0x90)}")
        elif what == "chances":
            for i, (_, at) in enumerate(ATTACKS):
                guest.new_name(its + at + 0x70, given[i].strip("-").encode())
                preset = word(word(its + at + 8))
                guest.put(preset + 0x28, *[given[len(ATTACKS) + i]] * 3)
        elif what == "left":
            guest.put(its + ATTACKS[given[0]][1] + 0x6C, given[1])
        elif what == "made":
            guest.call(0x25794C, a, a + ATTACKS[given[0]][0], 1)
        elif what == "order":
            mask, now["random"] = given[0], [given[1]]
            guest.call(0x2E3E90, asked := room(0x30), entity, a + 0x1DC)
            nodes = [i for i in range(len(ATTACKS)) if mask >> i & 1]
            at = [room(8) for _ in nodes]
            for i, (node, which) in enumerate(zip(at, nodes)):
                guest.put(node, a + ATTACKS[which][0], at[i + 1] if i + 1 < len(at) else 0)
            guest.put(asked + 0x1C, len(at), at[0] if at else 0, at[-1] if at else 0)
            guest.call((0x312BE8, 0x37DA10, 0x3C33C0, 0x30B7FC)[given[2]], a, asked, given[3])
            node, order, places = word(asked + 0x20), "", [a + attack for attack, _ in ATTACKS]
            while node:
                order += f"{places.index(word(node)):x}"
                node = word(node + 4)
            out.append(f"order {order or '-'} of {word(asked + 0x1C)} drawn {1 - len(now['random'])}")
        elif what == "allowed":
            uc.mem_write(a + 0x1A0, bytes([given[0]]))
            uc.mem_write(a + 0xD8C, bytes([given[1]]))
            guest.put(a + 0xD88, given[2])
            guest.call(0x311020, a)
            out.append(f"allowed {uc.reg_read(guest.R[0])}")
        elif what == "begun":
            guest.new_name(a + 0xE18, given[1].strip("-").encode())
            guest.new_name(self.plays, given[2].encode())
            guest.put(entity + 0x15C, self.animations[0])
            guest.call(0x310C78, a, a + ATTACKS[given[0]][0])
            out.append(f"last '{guest.said(a + 0xE18)}'")
        elif what == "sting":
            last, longer, shorter, now["random"] = given[0], given[1], given[2], [given[3]]
            at = its + ATTACKS[STING][1]
            guest.new_name(a + 0xE18, last.strip("-").encode())
            guest.new_name(at + 0x90, longer.strip("-").encode())
            guest.new_name(at + 0x94, shorter.strip("-").encode())
            guest.call(0x5C2074, at, entity)
            out.append(f"begins with '{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "her":
            kind, tags, jumps, spins_for, in_air, speed, up_speed, way, normal, touches_it, floor = given
            now["tags"][1].clear()
            now["tags"][1].update(each for i, each in enumerate(HER_TAGS) if tags >> i & 1)
            guest.put(self.target + 0x150, *((self.hers_moves, 0) if kind == 0 else (0, self.ball) if kind == 1 else (0, 0)))
            for moves in (self.hers_moves, self.ball):
                uc.mem_write(moves + 0x81, bytes([in_air]))
            guest.put(self.hers_moves + 0x94, up_speed, 0, speed)
            guest.put(self.hers_moves + 0x2CC, spins_for)
            guest.put(self.hers_moves + 0x324, jumps)
            uc.mem_write(self.ball + 0x284, bytes([way]))
            guest.put(self.ball + 0xA0, self.holds if touches_it else 0)
            guest.put(self.ball + 0xC0, 0, normal, 0)
            guest.put(self.target + 0x160, self.hers_model if floor else 0)
            guest.put(self.hers_model + 0x38, floor)
        elif what == "it":
            climb, out_now, since, there, path, angle, evolved, early, spins, cone, hanging, not_before, reach, width, height = given
            guest.put(a + 0xD30, climb)
            guest.put(a + 0xD80, self.pulse if out_now else 0)
            guest.put(a + 0xA58, since)
            uc.mem_write(a + 0x38, bytes([there]))
            now["parts"] = {(entity, "AINAVIGATION"): self.navigation} if path else {}
            guest.put(self.navigation + 0x60, self.mode if path > 1 else 0)
            guest.put(self.mode + 0x64, {2: 0xFFFFFFFE, 3: 1}.get(path, 0))
            guest.put(entity + 0xA8, angle)
            guest.put(entity + 0xBC, 3)
            uc.mem_write(its + 0x1C0, bytes([evolved]))
            guest.put(its + 0x314, early, spins)
            guest.put(its + 0x2F8, cone)
            for which in (AIMED, AIMED_AIR):
                guest.put(its + ATTACKS[which][1] + 0x98, hanging)
            guest.put(its + ATTACKS[DISCHARGE][1] + 0x94, not_before)
            for which in (PULSE, PULSE_AIR):
                guest.put(its + ATTACKS[which][1] + 0x88, reach)
            guest.put(self.box + 0x5C, width, height)
        elif what == "may":
            which, flags, held, free_for, not_flying, hold, look, x, her_x, her_y = given
            flag = lambda i: flags >> i & 1          # noqa: E731
            for i, (at, size) in enumerate(((a + 0xCCC, 1), (a + 0xCEC, 1), (a + 0xCED, 1), (a + 0xCEE, 1), (a + 0x1A0, 1), (a + 0x2E, 1), (moves + 0x81, 1))):
                uc.mem_write(at, bytes([flag(i)]))
            now["tags"][0].clear()
            now["tags"][0].update({"Flying"} if flag(7) else ())
            guest.new_name(a + 0x8B8, guest.said(its + ATTACKS[which][1] + 0x24).encode() if flag(8) else b"")
            guest.put(a + 0xDA8, 0 if flag(9) else 0xFFFFFFFF)
            guest.put(a + 0xDA4, 0xFFFFFFFF if flag(13) else flag(12))
            uc.mem_write(a + 0xD20, bytes([flag(9)]))
            guest.put(a + 0x1A4, 0)
            guest.put(a + 0x7F4, bits(5))
            guest.put(a + 0x1C4, 0)
            now["target"], now["touches"] = self.target, flag(11)
            guest.put(entity + 0x184, holds := room(0xFC) if held else 0)
            if held:
                guest.put(holds + 0xD4, free_for)
                if held > 1:
                    guest.put(holds + 0x38, handle := room(0xC))
                    guest.put(handle + 8, entity)
            guest.put(its + ATTACKS[STING][1] + 0x8C, hold)
            guest.put(moves + 0x358, not_flying)
            guest.put(moves + 0x48, look, 0, 0)
            for whom, places in ((entity, (x, 0)), (self.target, (her_x, her_y))):
                guest.put(whom + 0x70, places[0])
                guest.put(whom + 0x80, places[1])
                guest.put(whom + 0x90, 0)
            guest.put(entity + 0x1A0, self.colliders)
            guest.new_name(self.row, b"electrify")
            guest.new_name(self.row + 4, b"electricdischarge")
            guest.put(self.row + 0x18, self.body)
            guest.call(0x2E3E90, asked := room(0x30), entity, a + 0x1DC)
            uc.mem_write(asked + 0x11, bytes([flag(10)]))
            now["random"] = [0] * 4
            guest.call(MAY[which], a + ATTACKS[which][0], asked, 0)
            out.append(f"may {which} {uc.reg_read(guest.R[0]) & 0xFF}")
            guest.put(entity + 0x184, 0)
        elif what == "electric":
            begins, frozen, on, since, lasts, delta = given
            at = a + ATTACKS[ELECTRIFY][0]
            uc.mem_write(a + 0xCCC, bytes([frozen]))
            uc.mem_write(at + 0x18, bytes([on]))
            guest.put(at + 0x1C, since)
            guest.put(its + ATTACKS[ELECTRIFY][1] + 0x98, lasts)
            if begins:
                guest.call(0x3970E0, at)
            uc.reg_write(S0, delta)
            guest.call(0x396FDC, at)
            out.append(f"on {byte(at + 0x18)} for {word(at + 0x1C):x} taken {byte(word(0x76F218) + 0x164)}")
            uc.mem_write(word(0x76F218) + 0x164, b"\0")
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a = rng.choice
    yield "settings", a((0, 1)), *(bits(rng.uniform(0, 9)) for _ in GIVEN)
    is_so = lambda bit, chance: int(rng.random() < chance) << bit                                    # noqa: E731
    for _ in range(12):
        yield "chances", *(a(("-", "-", "-", "one", "two")) for _ in ATTACKS), *(bits(a((1, 1, 1, 2, 0.5, 0, -1))) for _ in ATTACKS)
        for _ in range(12):
            yield "allowed", a((0, 1, 1, 1)), a((0, 0, 1)), a((0, 0, 0x80000000, 1, bits(1), bits(-1), bits(rng.uniform(-2, 2)), 0x7FC00000, 0xFFC00000))
        for _ in range(a((0, 2, 4))):
            yield "left", rng.randrange(len(ATTACKS)), a((0, 1, 2, 3, 7))
        for _ in range(8):
            if rng.random() < 0.6:
                yield from [("made", rng.randrange(len(ATTACKS)))] * a((1, 1, 2, 3))
            yield "order", rng.randrange(1 << len(ATTACKS)) & a((0x7FFF, 0x4FFF, 0xFFF, 0xFBB, 0x4FBB)), rng.randrange(1 << 31), a((0, 0, 1, 2, 3, 3)), a((0, 0, 1, 2))
        for _ in range(8):
            yield "begun", a((STING, STING, STING, UNBLOCKABLE, RAM)), a(STINGS), a(STINGS[1:])
            yield "sting", a(STINGS), a((STINGS[2], STINGS[2], STINGS[2], "-")), a((STINGS[3], STINGS[3], STINGS[3], "-")), rng.randrange(1 << 31)
        for which in (RAM, STING, UNBLOCKABLE, ELECTRIFY) * 6 + (AIR, AIMED_AIR, DISCHARGE, AIMED, PULSE, PULSE_AIR, MINES, GIANT) * 10:
            is_new = which not in (RAM, STING, UNBLOCKABLE, ELECTRIFY)
            kind = a((0, 0, 0, 1, 2)) if which not in (AIMED, AIMED_AIR) else a((0,) * 9 + (1,))
            yield ("her", kind, is_so(0, 0.6) | is_so(1, 0.4) | is_so(2, 0.3), a((0, 1, 1, 2)), bits(a((0, 1, 5, 6, 9))), int(rng.random() < 0.3), bits(a((0, 0, 0, 0.0009, 0.002, 300))), bits(a((0, 100, -100))),
                   a((2, 2, 2, 1)), bits(a((0, 0.05, 0.0999, 0.1, -0.1, 0.9, -0.05))), int(rng.random() < 0.9), a((0, bits(60), bits(60))))
            path = a((0, 1, 2, 3, 3, 3))
            angle = rng.uniform(0.3, 2.8) * a((1, -1))
            yield ("it", a((0, 0, 3, 6, 7)) if which == PULSE else 0, is_so(0, 0.1), bits(a((1, 5, 5.1, 9))), int(rng.random() < 0.8), path, bits(angle), is_so(0, 0.9 if which == GIANT else 0.15), bits(5), bits(5), bits(rng.uniform(20, 70)),
                   bits(a((800, 300, -1))), bits(a((0, 4))), bits(a((800, 500, 0))), bits(rng.uniform(100, 300)), bits(rng.uniform(300, 700)))
            flags = (is_so(0, 0.15) | is_so(1, 0.1) | is_so(2, 0.1) | is_so(3, 0.1) | is_so(4, 0.95) | is_so(5, 0.9) | is_so(6, 0.1) | is_so(7, 0.95 if which in FLIERS else 0.05) | is_so(8, 0.3) | is_so(9, 0.8)
                     | is_so(10, 0.8) | is_so(11, 0.5 if which == GIANT else 0.9) | is_so(12, 0.5) | is_so(13, 0.3))
            x = rng.uniform(-500, 500)
            side = a((1, 1, -1))
            if is_new:
                her_x, her_y = x + rng.uniform(-900, 900), rng.uniform(-900, 900)
                if which == AIR:
                    turn = rng.uniform(-1.3, 0.1)
                    her_x, her_y = x + (1 if angle > 0 else -1) * (50 + 200 * math.cos(turn)), 200 * math.sin(turn)
                elif which == PULSE:
                    her_x, her_y = x + a((1, 1, 1, -1)) * rng.uniform(10, 700), a((0, 330, 400, 429, 440, 449, 460, -100))
                yield "may", which, flags & ~a((1, 1, 1, 0)), 0, 0, bits(a((3.9, 4.1, 9))), 0, bits(a((1, 1, -1)) * (1 if her_x > x else -1)), bits(x), bits(her_x), bits(her_y)
                continue
            yield ("may", which, flags, a((0, 0, 1, 2)), bits(a((0, 10, 60))), bits(a((3.9, 4, 4.1, 9, 9))), bits(a((50, 50, 0))), bits(side), bits(x), bits(x + a((1, 1, 1, -1, 0)) * side * a((100, 250, 319, 330))),
                   bits(rng.uniform(-60, 60)))
        for _ in range(6):
            yield "electric", int(rng.random() < 0.3), int(rng.random() < 0.2), int(rng.random() < 0.8), bits(rng.uniform(0, 3)), bits(rng.uniform(0, 3)), bits(a((1 / 30, 1 / 60)))


def main():
    rng = random.Random("gamma_attacks")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(60):
        theirs = Original()
        send("new")
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if line[0] != "settings":
                found.update(f"order {each.split()[1][0]} of {'more' if each.split()[3] > '1' else 'one'}" if each[:5] == "order" else each[:4] if each[:3] == "on " else each for each in wanted)
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    for case in (*(f"may {which} {may}" for which in TRIED for may in (0, 1)), *(f"order {which:x} of more" for which in (0, 1, 3, 4, 5, 7, 8, 9, 10, 11, 14)), *(f"order {which:x} of one" for which in (2, 6, 12, 13)), *(f"begins with '{each}'" for each in STINGS[1:]),
                 "on 0", "on 1", "plays attackelectrifyend 0"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike; each may " + ", ".join(str(found[f'may {which} 1']) for which in TRIED) + " times")


if __name__ == "__main__":
    main()
