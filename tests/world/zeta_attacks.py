#!/usr/bin/env python3
"""The bite and the leap of a Zeta Metroid, ours (src/game/world/zeta_attacks.h, zeta_ai.h) against the original's: their settings and presets (0x3D48A0, 0x3D4A14), whether each may begin (0x5AB4DC with
0x5A0280, 0x5ACBF8; 0x5AB528; both with 0x5A00B0), with which action a bite begins (0x5BF2C0), what is kept of an attack that began (0x2FBB8C), and the leap's begin and end (0x2E3B98; 0x2E38D4 with
0x2FCDF4, 0x2FEF2C). Places, how it stands, how she moves and what she touches are drawn.

Stood in for: as in `zeta_ai`, and an action's start (0x1E1FF8), what plays (0x5B3498), the order to its navigation (0x1E2360), who is told of an action's end (0x3519B4), its collider (0x1EB9FC), and
random numbers (0x103580: ours). Not compared, as ours leaves it out: how many attacks with fire were counted.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import zeta_ai  # noqa: E402
from zeta_ai import attack_choice, bits, guest, now, out, room, uc, word  # noqa: E402
from alpha_ai import byte  # noqa: E402

BITE, JUMP = (0xBE0, 0x23C), (0xC10, 0x2D4)         # their places in the AI and in the settings
ATTACKS = BITE, JUMP
MAY, BEGINS = (0x5AB4DC, 0x5AB528), (None, 0x2E3B98)
HER_TAGS = ("Spin Jump", "Hang")
BITES = ("-", "attackbiteinit", "attackbiteinitlonger", "attackbiteinitshorter")
found = collections.Counter()


class Every:
    def __contains__(self, _):
        return True


def plays():
    out.append(f"plays {guest.said(guest.arg(1))} {uc.reg_read(attack_choice.S0):x} {guest.arg(2):x} {guest.arg(3)}")
    return 1


def order():
    at = guest.arg(1)
    if guest.arg(2) != 1 or word(at + 0x28) != 1 or not byte(at + 0x10) or not byte(at + 0x18) or byte(at + 0x38) or byte(at + 0x24):
        raise SystemExit("its navigation is told otherwise")
    out.append("goes " + " ".join(f"{each:x}" for each in (*guest.words(at + 4, 3), word(at + 0x14))))
    return 0


STANDS = {0x1E1FF8: plays, 0x5B3498: lambda: now["own"].plays, 0x1E2360: order, 0x3519B4: lambda: out.append("listens") or 0, 0x1EB9FC: lambda: now["own"].collider if now["has_collider"] else 0}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(zeta_ai.Original):
    def __init__(self):
        super().__init__()
        for at, text in ((0x74291C, b"jump"), (0x742920, b"jump2run"), (0x742924, b"jumpturn"), (0x743F60, b"GROUNDFIREBURST")):
            guest.new_name(at, text)
        guest.put(0x77C4A0 + 8, 0x390094)            # what makes a preset
        guest.put(0x78CB28, 0, 0, bits(1))         # ahead
        self.collider, self.plays, self.navigation, self.ended, self.other = room(0x90), room(4), room(0x40), room(8), room(0xF8)
        guest.put(self.ended, 1, self.other)
        guest.put(self.entity + 0x19C, self.navigation)
        everything = Every()
        now["is"].update({each: everything for each in (self.zeta, self.its_moves, *(self.settings + at for _, at in ATTACKS))})
        now["is"][self.samus] = everything
        now["is"][self.ball] = (zeta_ai.MOVES,)
        now.update(own=self, has_collider=1)
        for attack, at in ATTACKS:
            guest.put(self.zeta + attack + 8, self.entity, self.settings + at, self.settings + at, self.settings + at)

    def do(self, what, *given):
        a, its, entity, moves = self.zeta, self.settings, self.entity, self.its_moves
        if what == "settings":
            guest.put(its + 0x60, bits(300), bits(600))
            for make, (_, at) in zip((0x3D48A0, 0x3D4A14), ATTACKS):
                guest.call(make, its)
                at += its
                out.append(f"'{guest.said(at + 0x24)}' '{guest.said(at + 0x20)}' " + " ".join(str(byte(at + each)) for each in (0x28, 0x29, 0x50, 0x51, 0x8C, 0x8D, 0x8E)) + "".join(
                    f" {word(at + each):x}" for each in (0x2C, 0x48, 0x4C, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x80, 0x84, 0x88)))
                for preset in guest.words(word(at + 8), word(at + 0xC)):
                    out.append("preset " + " ".join(f"{word(preset + each):x}" for each in (*range(0x18, 0x40, 4), 0x44)) + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)}")
            out.append(" ".join(f"'{guest.said(its + BITE[1] + each)}'" for each in (0x90, 0x94)))
        elif what == "stands":
            matrix, arena, look, left, right, has = given[:12], given[12:16], given[16:19], *given[19:22]
            guest.put(entity + 0x64, *matrix)
            uc.mem_write(entity + 0xBC, b"\4")
            guest.put(a + 0xAE0, *arena)
            guest.put(moves + 0x48, *look)
            guest.put(self.collider + 0x40, matrix[3])
            guest.put(self.collider + 0x50, matrix[7])
            guest.put(self.collider + 0x78, left, 0, right, 0)
            now["has_collider"] = has
        elif what == "her":
            kind, x, y, speed, up_speed, in_air, air_for, jumps, tags, touches, toward, at = given
            hers = self.ball if kind else self.samus
            for each in (0x148, 0x14C):
                guest.put(self.target + each, hers)
            guest.put(self.target + 0x150, 0 if kind else hers, hers if kind else 0)
            guest.put(self.target + 0x70, x)
            guest.put(self.target + 0x80, y)
            guest.put(self.target + 0xBC, 3)
            guest.put(hers + 0x90, speed, up_speed, 0)
            uc.mem_write(hers + 0x81, bytes([in_air]))
            guest.put(hers + 0x148, air_for)
            guest.put(self.samus + 0x324, jumps)
            guest.put(hers + 0xA0, self.touched if touches else 0)
            guest.put(hers + 0xAC, at)
            guest.put(hers + 0xB8, toward)
            now["tags"][1].clear()
            now["tags"][1].update(each for i, each in enumerate(HER_TAGS) if tags >> i & 1)
        elif what == "may":
            which, surfaces, on_wall, near, far, most, held = given
            attack, at = ATTACKS[which]
            guest.put(its + at + 0x84, surfaces, on_wall)
            guest.put(its + at + 0x7C, most)
            uc.mem_write(a + 0x1A0, b"\1")
            uc.mem_write(a + 0x2E, b"\1")
            guest.put(a + 0x7F4, bits(5))
            now["target"] = self.target
            guest.put(entity + 0x184, holds := room(0xFC))
            guest.put(holds + 0xD4, held)
            guest.call(0x2E3E90, asked := room(0x30), entity, a + 0x1DC)
            guest.put(asked + 4, far, near)
            guest.call(MAY[which], a + attack, asked, 0)
            out.append(f"may {which} {uc.reg_read(guest.R[0]) & 0xFF}")
            guest.put(entity + 0x184, 0)
        elif what == "bite":
            last, longer, shorter, now["random"] = *given[:3], [given[3]]
            for at, name in ((a + 0xBDC, last), (its + BITE[1] + 0x90, longer), (its + BITE[1] + 0x94, shorter)):
                guest.new_name(at, name.strip("-").encode())
            guest.call(0x5BF2C0, its + BITE[1], entity)
            out.append(f"begins with '{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "begun":
            which, last, name, surface, attacks_here, counts = given
            guest.new_name(a + 0xBDC, last.strip("-").encode())
            guest.new_name(self.plays, name.encode())
            guest.put(moves + 0x3F0, surface, surface)
            guest.put(a + 0xAC8, attacks_here)
            uc.mem_write(its + ATTACKS[which][1] + 0x8C, bytes([counts]))
            guest.call(0x2FBB8C, a, a + ATTACKS[which][0])
            out.append(f"last '{guest.said(a + 0xBDC)}' {word(a + 0xAC4)} {word(a + 0xAC8)}")
        elif what == "leaps":
            guest.new_name(its + JUMP[1] + 0x20, given[0].encode())
            guest.call(0x2E3B98, a + JUMP[0])
            guest.put(a + JUMP[0] + 0x24, 0)
        elif what == "ended":
            name, surface, attacks_here, there, now["random"] = *given[:4], [given[4]]
            guest.new_name(self.other + 0x20, name.encode())
            guest.put(moves + 0x3F0, surface, surface)
            guest.put(a + 0xAC8, attacks_here)
            now["target"] = self.target if there else 0
            guest.call(0x2E38D4, a + JUMP[0], self.ended)
            out.append(f"stays {uc.reg_read(guest.R[0]) & 0xFF} {word(a + 0xAC4)} {word(a + 0xAC8)} drawn {1 - len(now['random'])}")
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a, u = rng.choice, rng.uniform
    yield ("settings",)
    for _ in range(60):
        left, bottom = u(-3000, 1000), u(-1000, 1000)
        arena = left, bottom, left + a((4500, 4500, 2600, 1500)), bottom + 900
        its = a((0,) * 20 + (math.pi, math.pi / 2, -math.pi / 2)) + a((0, 0, u(-0.3, 0.3)))
        side, cos, sin = a((1, -1)), math.cos(its), math.sin(its)
        rows = [0, 0, side], [0, cos, 0], [-side, 0, 0]
        if abs(sin) > 0.5:                           # along a wall
            rows = [0, side * cos, 0], [side, 0, sin], [0, sin, 0]
        elif cos < 0:
            rows = [0, sin, side], [0, cos, 0], [side, 0, 0]
        x, half = a((u(left + 200, arena[2] - 200), (left + arena[2]) / 2)), u(100, 300)
        yield ("stands", *(bits(each) for row, place in zip(rows, (x, bottom, 0)) for each in (*row, place)), *map(bits, arena), *map(bits, a(((side, 0, 0), (side, 0, 0), (-side, 0, 0), (0.6 * side, 0.8, 0)))),
               bits(x - half), bits(x + half), int(rng.random() < 0.95))
        for _ in range(8):
            far = u(0, 1100)
            her = x + a((side,) * 6 + (-side,)) * far
            toward = a((-1, -1, -1, -0.99, -0.989, -0.5, 1, float("nan")))
            yield ("her", int(rng.random() < 0.2), bits(her), bits(bottom + a((0, 0, 100, 600))), bits(a((0, 0, 0, 300, -300, -300, float("nan")))), bits(a((0, 100))), int(rng.random() < 0.1), bits(a((0, 0, 0, 2.9, 3, 3.1))),
                   a((0, 1)), a((0, 0, 0, 0, 0, 1, 2, 3)), a((0, 1, 1, 1)), bits(toward), bits(bottom + a((0, 0, 0, 499, 499.9, 500, 501, -50))))
            for which in (0, 1):
                near = a((far, 650, 650, 650, 300)) if which else a((far, 300, 300))
                yield "may", which, a((2, 2, 2, 2, 6, 14, 4, 8)), a((7, 7, 1, 2, 4)), bits(near), bits(near), bits(a((700, 700, 1200)) if which else 400), bits(a((60,) * 8 + (10,)))
            for _ in range(2):
                yield "bite", a(BITES), a((BITES[2], BITES[2], BITES[2], "-")), a((BITES[3], BITES[3], BITES[3], "-")), rng.randrange(1 << 31)
                yield "begun", a((0, 0, 1)), a(BITES), a((*BITES[1:], "jump")), a((1, 1, 2, 3)), rng.randrange(4), a((0, 1, 1))
            yield "leaps", a(("jump", "jump", "attackbiteinit"))
            yield "ended", a(("jump", "jump", "jump", "jump", "jumpturn")), a((1, 1, 2, 3)), rng.randrange(4), int(rng.random() < 0.85), rng.randrange(1 << 31)


def main():
    rng = random.Random("zeta_attacks")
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
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(" ".join(each.split()[:3]) if each[:3] == "may" else " ".join(each.split()[:2]) if each[:5] == "plays" else each for each in wanted)
            last = {**last, line[0]: line} if line[0] != "settings" else {}
            if wanted != got:
                raise SystemExit(f"request {count}: {last.get('stands')} {last.get('her')} {line}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    for case in (*(f"may {which} {may}" for which in (0, 1) for may in (0, 1)), *(f"begins with '{each}'" for each in BITES[1:]), "plays jump2run", "plays jumpturn", "listens"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike; it may bite {found['may 0 1']} times and leap {found['may 1 1']} times")


if __name__ == "__main__":
    main()
