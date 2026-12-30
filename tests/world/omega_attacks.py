#!/usr/bin/env python3
"""What an Omega Metroid attacks with from near by, ours (src/game/world/omega_attacks.h, omega_ai.h, attack_settings.h) against the original's: the settings and presets of its claws, bite, leap, slap and tail
(0x3EBCEC, 0x3EBB18, 0x3ED074, 0x3EBFA4, 0x3EBE30), whether each may begin (0x5AC234, 0x5AC1A0, 0x5BF8C8, 0x5E19D4, 0x5AC284, with a preset's 0x5B9784: the places short of which it has to stand, and for how long
a boss has been at the end of its arena), with which action a bite (0x5C0170) and a leap (0x5C97D0) begin, what is kept of an attack that began (0x316A64), what its claws and its tail listen to (0x2F526C, 0x2F5210,
0x2F580C, 0x2F5778) and which strike comes next (0x2F4D60, 0x2F55A8), and for how long it has been at an end (in 0x2E941C). Places, paths, how she moves and what she touches are drawn.

Stood in for: as in `omega_ai`, and what plays (0x5B3498), who is told of an action's end (0x3519B4) and no longer (0x353148), the level's points by name (0x59D3D8), and random numbers (0x103580: ours).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import omega_ai  # noqa: E402
from omega_ai import OMEGA, SAMUS, attack_choice, bits, byte, guest, now, out, room, uc, word  # noqa: E402
from alpha_ai import BOSS, MOVES  # noqa: E402

BALL, AI, PRESET = 0x791458, attack_choice.AI, attack_choice.PRESET
CLAW, BITE, LEAP, SLAP, TAIL = range(5)
# Their places in the AI and in the settings, and what says whether they may begin.
ATTACKS = (0x3448, 0x1B0, 0x5AC234), (0x346C, 0x234, 0x5AC1A0), (0x34A8, 0x384, 0x5BF8C8), (0x34BC, 0x418, 0x5E19D4), (0x3558, 0x6B8, 0x5AC284)
CLASSES = 0x788448, 0x7883BC, 0x7884D4, 0x77BAC8, 0x788790
BITES = ("-", "attackbiteinit", "attackbiteinitlonger", "attackbiteinitshorter")
NAMES = {0x735C88: "attackclaw1", 0x735C8C: "attackclaw1end", 0x735C90: "attackclaw2", 0x735C94: "attackclaw2fast", 0x735C98: "attackclaw2end", 0x735C9C: "attackclaw3", 0x735CA0: "attackclaw3fast",
         0x736948: "attacktail1", 0x73694C: "attacktail1end", 0x736950: "attacktail2", 0x708354: "FullBody"}
HER_TAGS = ("Crouch", "Hang")
PLACES = ("LM_SlapLeft", "LM_SlapRight")
found = collections.Counter()


def plays():
    out.append(f"plays {guest.said(guest.arg(1))} {uc.reg_read(attack_choice.S0):x} {guest.arg(2):x} {guest.arg(3)}")
    return 1


def said_at(at):
    return bytes(uc.mem_read(at, 64)).split(b"\0")[0].decode()


STANDS = {0x1E1FF8: plays, 0x5B3498: lambda: now["own"].plays, 0x3519B4: lambda: out.append("listens") or 0, 0x353148: lambda: out.append("no longer") or 0,
          0x59D3D8: lambda: now["points"].get(said_at(guest.arg(1)), 0)}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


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
            now["is"][its + at] = (kind,)
            guest.put(a + attack + 8, self.entity, its + at, its + at)
        now["parts"] = {(self.entity, "AI"): a, (self.entity, "ATTACK"): self.part}
        now.update(own=self, points={}, random=[])
        guest.put(guest.GAME + 0x318, room(4))

    def do(self, what, *given):
        a, its, entity, moves = self.omega, self.settings, self.entity, self.its_moves
        if what == "settings":
            guest.put(its + 0x60, bits(300), bits(600))
            for make, (_, at, _) in zip((0x3EBCEC, 0x3EBB18, 0x3ED074, 0x3EBFA4, 0x3EBE30), ATTACKS):
                guest.call(make, its)
                at += its
                out.append(f"'{guest.said(at + 0x24)}' '{guest.said(at + 0x20)}' " + " ".join(str(byte(at + each)) for each in (0x28, 0x29, 0x50, 0x51)) + "".join(
                    f" {word(at + each):x}" for each in (0x2C, 0x48, 0x4C, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x80)))
                for preset in guest.words(word(at + 8), word(at + 0xC)):
                    now["is"][preset] = (PRESET,)
                    node, places = word(preset + 0x78), []
                    while node:
                        places.append(said_at(word(node)))
                        node = word(node + 0x14)
                    out.append("preset " + " ".join(f"{word(preset + each):x}" for each in (*range(0x18, 0x40, 4), 0x44, 0x50, 0x54)) + "".join(f" {byte(preset + each)}" for each in (0xC, 0x40, 0x41, 0x4C)) + "".join(f" {each}" for each in places))
            out.append(" ".join(f"'{guest.said(its + ATTACKS[BITE][1] + each)}'" for each in (0x94, 0x98)))
            leap = its + ATTACKS[LEAP][1]
            out.append(" ".join(f"'{guest.said(leap + each)}'" for each in (0x84, 0x88)) + f" {word(leap + 0x8C):x} {word(leap + 0x90):x}")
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
                there, x, renamed = given[3 * i:3 * i + 3]
                guest.put(point := room(0x30), 0)
                guest.put(point + 0x14, x, 0, 0)
                if there:
                    now["points"][name + ("_001" if renamed else "")] = point
                    if renamed:                      # elsewhere under the plain name
                        guest.put(wrong := room(0x30), 0)
                        guest.put(wrong + 0x14, bits(1e6), 0, 0)
                        now["points"][name] = wrong
            guest.put(a + 0x56C, 0)
            names = [name for i, name in enumerate(PLACES) if given[3 * i + 2]]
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
        yield ("points", *(each for _ in PLACES for each in (a((1, 1, 1, 0)), bits(x + a((-1, 1)) * u(0, 900)), a((0, 0, 1)))))
        for _ in range(8):
            ball = int(rng.random() < 0.35)
            far = a((u(0, 1900), u(310, 420), u(310, 420), u(550, 1650), 800, 801, 200, 199, 1000, 1001, 850, 851, 1250, 1251))
            normal = a((1, 1, 1, 0.11, 0.1, 0.09, 0, -1, float("nan")))
            there = int(rng.random() < 0.95)
            yield ("her", ball, there, bits(x + a((side,) * 6 + (-side,)) * far), bits(y + a((0, 0, 0, 199, 201, 590, 610, -50))), bits(a((0, 50))), a((0, 0, 0, 0, 1)), a((0, 0, 0, 0, 1, 2)), a((1, 2, 2, 2, 4)),
                   a((0, 1, 1, 1)), bits(normal), a((0, 1, 1, 1, 1, 2, 2, 3)))
            for which in range(5) if there else (CLAW, BITE, LEAP, TAIL):   # without a target the original reads through null for the slap's places
                yield ("may", which, a((0, 1, 1, 2)), bits(far), a((0, 1, 1, 1)), a((0, 0, 1)), a((0, 1, 1, 1, 1)), bits(a((0, 0, 0, 0, 1.9, 2, 2.1))), a(("-", "-", "-", "-", ("CLAW", "BITE", "CRUSHINGJUMP", "SLAP", "TAIL")[which], "SLAP")),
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
            found.update(" ".join(each.split()[:3]) if each[:3] == "may" else " ".join(each.split()[:2]) if each[:5] == "plays" else each for each in wanted)
            if line[0] == "at~end":
                found["nearer to an end" if wanted[0] != "at end 0" else "not near it"] += 1
            last[line[0]] = line
            if wanted != got:
                raise SystemExit(f"request {count}: {last.get('stands')} {last.get('points')} {last.get('her')} {line}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    for case in (*(f"may {which} {may}" for which in range(5) for may in (0, 1)), *(f"begins with '{each}'" for each in BITES[1:]), *(f"leaps 'attackcrushingjump{each}'" for each in ("", "shorter", "shortest")),
                 *(f"plays {each}" for each in NAMES.values() if each not in ("attackclaw1", "attacktail1", "FullBody")), "stands short 0", "stands short 1", "listens", "no longer", "nearer to an end", "not near it"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike; may begin: " + ", ".join(f"{name} {found[f'may {which} 1']}" for which, name in enumerate(("claws", "bite", "leap", "slap", "tail"))))


if __name__ == "__main__":
    main()
