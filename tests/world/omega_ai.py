#!/usr/bin/env python3
"""The AI of an Omega Metroid without its attacks, ours (src/game/world/omega_ai.h, src/game/behavior/omega_behaviors.h) against the original's: its settings (0x3EEE44) and what it is when it is new and
as it is renewed (0x318FE8, 0x316AB4); which hits it ignores (0x5C232C), what her armor answers (0x5C25A4) and what the others come to (0x31879C with 0x3175A0): how its shell is harmed and when it breaks, its mouth,
its stagger; what counts toward the shell's coming back (0x318768); by which hit it may be held (0x5AECD0, and a Zeta's 0x5ACC54); what an action's event does to its shell (0x316FE8); each step (0x317BF0 with
0x5AEBD8, 0x5A04F4, 0x5A0714): the shell's end and its return, and its jump back from her; how it turns round (0x5C2244); and the two nodes of its tree about a Power Bomb (0x29AF3C, 0x296824). Hits, places, paths,
times and what its action says are drawn; NaN are among them where a time or a place is compared.

Stood in for: as in `alpha_ai`, and an action's start (0x1E1FF8) and whether it may start (0x3512D0), what a boss does at each step, as it is renewed, hurt and told of an event (0x2E941C, 0x2E7284, 0x2E97EC, 0x258084).
Not run: what its pools light up (0x316C98), which ours leaves out, and where its plasma meets the level (in 0x317BF0 with a model), which `omega_plasma_in_play` looks at. The ribs that light up as its shell is hit are looked at in `omega_in_play`.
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
from alpha_ai import BOSS, MOVES, attack_choice, bits, byte, found, guest, now, out, room, uc, word  # noqa: E402

OMEGA, SAMUS, POWER_BOMB, ORDINARY, EVOLVED, STREAM = 0x7890CC, 0x791CE4, 0x793388, 0x788E40, 0x788F30, 0x6E6E84
NAMES = {0x7370A8: "chest", 0x7370AC: "chestgrab", 0x7370B0: "mouth", 0x7370B4: "Omega Cant Break Dermoskeleton", 0x7370B8: "Omega Mouth Opened", 0x7370BC: "Omega Ignore Impacts", 0x7370D0: "recovercore",
         0x7370E4: "breakcore", 0x7370EC: "abusejumpback", 0x7370F0: "ribsdamage", 0x7370E0: "plasmablasthit", 0x707FFC: "chest", 0x708004: "chestgrab", 0x70890C: "mouth", 0x708978: "neck", 0x7080C4: "core",
         0x707FA0: "Can Be Staggered", 0x708DC4: "stagger", 0x70852C: "Ignore Attack", 0x707E58: "Attack", 0x708364: "FX Control", 0x708ECC: "Turn", 0x707D50: "Active", 0x708A9C: "PLASMAARC", 0x708ED8: "turn180",
         0x707E88: "attackturn180", 0x736ECC: "fDamageOmegaPlasmaPool", 0x736ED0: "fDamageOmegaEvolvedPlasmaPool", 0x736ED4: "plasmastream", 0x736ED8: "plasma", 0x736CEC: "attackdodgepowerbomb3",
         0x736CF0: "attackdodgepowerbomb2", 0x736B18: "attackdodgepowerbomb3", 0x736B1C: "attackdodgepowerbomb2", 0x708D98: "Spin Jump", 0x708494: "Hang", 0x7049F8: ""}
TAGS = ("Omega Ignore Impacts", "Omega Cant Break Dermoskeleton", "Omega Mouth Opened", "Can Be Staggered", "Ignore Attack", "Attack", "Turn")
LEAPS = ("attackdodgepowerbomb2", "attackdodgepowerbomb3")
POOLS = ("-", "fDamageOmegaPlasmaPool", "fDamageOmegaEvolvedPlasmaPool", "fDamageOmegaPlasmaStream")


def start():
    out.append(f"plays {guest.said(guest.arg(1))} {guest.arg(2)}")
    return now["starts"]


def may_start():
    return int(guest.said(guest.arg(1)) in now["leaps"])


for each in (0x1D1240, 0x1D1230, 0x1C5428):          # numbers out of a stream: the original's own
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
STANDS = {0x1E1FF8: start, 0x3512D0: may_start, **{each: lambda: 0 for each in (0x2E941C, 0x2E7284, 0x2E97EC, 0x258084, 0x316C98)}}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(alpha_ai.Original):
    def __init__(self):
        super().__init__()
        for at, text in NAMES.items():
            guest.new_name(at, text.encode())
        for register, value in ((arm_const.UC_ARM_REG_S16, 0), (arm_const.UC_ARM_REG_S17, bits(1))):
            uc.reg_write(register, value)
        self.settings, self.omega, self.target = room(0x804), room(0x35CC), room(0x200)
        guest.call(0x3EEE44, self.settings)
        uc.reg_write(guest.R[0], self.omega)          # as far as its shell goes: what its attacks and its light are made of comes after that
        uc.reg_write(attack_choice.attack.SP, guest.STACK_TOP - 64)
        uc.emu_start(0x318FE8, 0x319034)
        for offset in (0x28, 0x814, 0xA80, 0x3444):
            guest.put(self.omega + offset, self.settings)
        self.its_moves = room(0x3E4)
        for its in (self.omega, self.its_moves):
            guest.put(its + 8, self.entity)
        self.bomb, self.bomb_moves, self.bomb_handle = room(0x200), room(0x2F4), room(0xC)
        guest.put(self.bomb + 0x148, self.bomb_moves)
        guest.put(self.bomb_handle + 8, self.bomb)
        now["is"] = {self.omega: (BOSS, OMEGA), self.its_moves: (MOVES,), self.bomb_moves: (POWER_BOMB,)}
        now.update(starts=1, target=self.target, leaps=())
        for offset, its in ((0x16C, self.omega), (0x148, self.its_moves), (0x15C, self.animations[0]), (0x180, self.part), (0x190, self.part), (0x160, 0), (0x194, 0)):
            guest.put(self.entity + offset, its)
        guest.put(self.target + 0x15C, self.animations[1])
        self.samus, self.ball, self.life_of_her, self.path = room(0x800), room(0x800), room(0x100), room(0x60)
        for its in (self.samus, self.ball):
            guest.put(its + 8, self.target)
        self.touched, self.done, self.node = room(0xC), room(0x18), room(0x28)
        guest.put(self.touched + 8, self.body)
        guest.put(self.node + 0xC, self.entity)
        guest.put(self.omega + 0x4C, self.path)
        guest.put(0x76F320, room(0xC80))             # the switch there that keeps her from harm is off

    def shell(self):
        a = self.omega
        return f"shell {byte(a + 0xA84)} {word(a + 0xA88):x} {word(a + 0xA8C):x} {byte(a + 0xA90)} {word(a + 0xA94)} {word(a + 0xA98):x} {byte(a + 0xA9C)} {word(a + 0xB44):x} {word(a + 0x810)}"

    def do(self, what, *given):
        a, its, entity = self.omega, self.settings, self.entity
        if what == "settings":
            out.append("numbers " + " ".join(f"{word(its + each):x}" for each in (0x194, 0x198, 0x19C)) + f" {byte(its + 0x1AC)}")
            guest.put(its + 0x194, *given[:3])
            uc.mem_write(its + 0x1AC, bytes([given[3]]))
            uc.mem_write(its + 0x99, bytes([given[4]]))
            guest.put(its + 0xCC, given[5])
        elif what == "place":
            uc.mem_write(entity + 0xBC, b"\4")
            guest.put(entity + 0x64, *given)
        elif what == "path":
            closed, count, *points = given
            guest.put(a + 0x50, count)
            uc.mem_write(a + 0x68, bytes([closed]))
            for i in range(count):
                guest.put(self.path + 12 * i, *points[2 * i:2 * i + 2], 0)
            guest.put(self.path + 12 * count, *(points[:2] or (0, 0)), 0)   # of a closed one the nodes read a point too many, which ours takes for the first
        elif what == "factors":
            guest.put(0x70EBF8, given[0])
            guest.put(ORDINARY + 0x38, *given[1:47])
            guest.put(EVOLVED + 0x38, *given[47:])
        elif what == "says":
            now["starts"] = given[0]
            now["tags"][0].clear()
            now["tags"][0].update(each for i, each in enumerate(TAGS) if given[1] >> i & 1)
        elif what == "shell":
            for offset, size, value in zip((0xA84, 0xA88, 0xA8C, 0xA90, 0xA94, 0xA98, 0xA9C, 0xB44, 0x810), (1, 4, 4, 1, 4, 4, 1, 4, 4), given, strict=True):
                uc.mem_write(a + offset, value.to_bytes(size, "little"))
        elif what == "hit":
            part, by, pool, kinds, touched, damage, held, sleeps = given
            guest.put(entity + 0x184, holds := room(0xFC) if held else 0)
            if held > 1:
                guest.put(holds + 0x38 + 4 * (held - 2), handle := room(0xC))
                guest.put(handle + 8, entity)
            guest.put(entity + 0x1A0, self.colliders if part != "-" else 0)
            guest.new_name(self.row + 4, part.encode())
            guest.put(self.row + 0x18, self.body if part != "other" else self.body + 4)
            uc.mem_write(a + 0xA5C, b"\1")
            guest.new_name(at := room(4), by.encode())
            guest.put(other := room(0x90), 0)
            guest.put(other + 0x24, guest.hash_of(by.encode()), word(at))
            hit = room(0x80)
            guest.put(hit + 4, damage)
            guest.put(hit + 0x20, self.body if touched else 0)
            guest.put(hit + 0x54, other if by != "-" else 0)
            guest.put(hit + 0x64, kinds)
            guest.new_name(hit + 0x68, b"" if pool == "-" else pool.encode())
            guest.call(0x5C232C, its, entity, hit)
            out.append(f"ignores {uc.reg_read(guest.R[0]) & 0xFF}")
            guest.call(0x5C25A4, its, hit)
            out.append(f"armor {uc.reg_read(guest.R[0])}")
            for name, address in (("held", 0x5AECD0), ("held zeta", 0x5ACC54)):
                guest.call(address, a, 0, 0, hit)
                out.append(f"{name} {uc.reg_read(guest.R[0])}")
            guest.call(0x31879C, a, hit)
            out.append(f"hit {uc.reg_read(guest.R[0])} {word(hit + 4):x}")
            guest.call(0x318768, a, hit)
            out.append(self.shell())
        elif what == "event":
            kind, how = given
            rows = [("Active", "b", bytes([how & 1]))] if how < 2 else [("Actively", "b", b"\1")] if how == 2 else [("Active", "i", struct.pack("<I", 1))]
            values, at, data = room(0x58), room(24), room(64)
            for name, letter, value in rows:
                uc.mem_write(data, value)
                guest.put(at, guest.hash_of(name.encode()), 0, ord(letter))
            guest.put(values, at, len(rows))
            guest.put(values + 0x30, STREAM)
            guest.put(values + 0x44, data, 64)
            guest.call(0x316FE8, a, kind, values)
            out.append(self.shell())
        elif what == "her":
            kind, in_air, jumps, spins, way, holds, toward, x, y, look, attacks, tags, life = given
            guest.put(self.target + 0x150, self.samus if kind == 1 else 0)
            guest.put(self.target + 0x154, self.ball if kind == 2 else 0)
            guest.put(self.target + 0x12C, self.life_of_her if life else 0)
            uc.mem_write(self.life_of_her + 0x48, bytes([life == 2]))
            guest.put(self.life_of_her + 0x4C, bits(1.0 if life == 3 else 0.0))
            now["target"] = self.target if kind else 0
            uc.mem_write(self.samus + 0x81, bytes([in_air]))
            guest.put(self.samus + 0x324, jumps)
            guest.put(self.samus + 0x2C8, spins)
            uc.mem_write(self.ball + 0x284, bytes([way]))
            guest.put(self.ball + 0x450, spins)
            guest.put(self.ball + 0xA0, self.touched if holds else 0)
            guest.put(self.ball + 0xB8, toward)
            for offset, value in ((0x70, x), (0x80, y), (0x90, 0)):
                guest.put(self.target + offset, value)
            guest.put(self.its_moves + 0x48, look, 0, 0)
            uc.mem_write(self.part + 0x2D, bytes([attacks]))
            now["tags"][1].clear()
            now["tags"][1].update(each for i, each in enumerate(("Spin Jump", "Hang")) if tags >> i & 1)
        elif what == "renew":
            guest.put(a + 0x810, 0)                  # as what all AIs do then has it
            guest.call(0x316AB4, a)
            for which in given:
                guest.call(0x5E5864, a, which)
            guest.call(0x5E5858, a)
            out.append(f"{self.shell()} stalactites {uc.reg_read(guest.R[0])}")
        elif what == "step":
            uc.reg_write(attack_choice.S0, given[0])
            guest.call(0x317BF0, a)
            out.append(self.shell())
        elif what == "turn":
            name, at, time = given
            guest.put(a + 0x1E4, self.done if name != "-" else 0)
            guest.put(self.done + 4, self.attacks[0], at)
            guest.new_name(self.their_settings[0] + 0x24, name.encode())
            guest.put(guest.GAME + 0x1860, time)
            guest.call(0x5C2244, its, entity)
            out.append(f"turns {guest.said(uc.reg_read(guest.R[0]))}")
        elif what == "bomb":
            there, waited, reach, leaps, x, y, z = given
            guest.put(guest.GAME + 0x17EC, self.bomb_handle if there else 0)
            guest.put(self.bomb_moves + 0x2CC, waited)
            guest.put(self.bomb_moves + 0x2EC, reach)
            for offset, value in ((0x70, x), (0x80, y), (0x90, z)):
                guest.put(self.bomb + offset, value)
            now["leaps"] = LEAPS[:leaps]
            guest.call(0x29AF3C, self.node)
            out.append(f"in danger {uc.reg_read(guest.R[0])}")
            guest.call(0x296824, self.node)
            out.append(f"leaps {uc.reg_read(guest.R[0])}")
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a = rng.choice
    nan = lambda *all: bits(a((*all, float("nan")) if rng.random() < 0.05 else all))                 # noqa: E731
    yield "settings", bits(a((30, 5))), bits(a((1000, 200))), bits(a((7000, 500))), a((0, 1)), a((1, 1, 1, 0, 2)), rng.randrange(5)
    yield ("renew",)
    yield "renew", rng.randrange(35, 43)
    for _ in range(10):
        turn = a((math.pi / 2, -math.pi / 2, math.pi / 2, -math.pi / 2, 0, rng.uniform(-3, 3)))
        x, y, cos, sin = rng.uniform(-900, 900), rng.uniform(100, 900), math.cos(turn), math.sin(turn)
        yield "place", *map(bits, (cos, 0, sin, x, 0, 1, 0, y, -sin, 0, cos, 0))
        points = sorted(rng.uniform(-2600, 2600) for _ in range(a((0, 1, 2, 2, 2, 3, 4))))
        yield "path", a((0, 0, 0, 1)), len(points), *(bits(each) for at in points for each in (at, y))
        yield "factors", bits(a((1, 1, 0.5))), *(bits(rng.uniform(0, 3)) for _ in range(92))
        for _ in range(12):
            if rng.random() < 0.6:
                yield ("shell", a((0, 1, 1)), nan(0, 4.99, 5, 29.99, 31), nan(0, 199, 200, 999, 1000, 1200), a((0, 0, 0, 1)), a((0, 0, 0, 1, 2)), nan(-3, 0, 0.5, 40, 100, 5000), a((0, 0, 1)), nan(-0.1, 0, 0.01, 0.1),
                       a((0, 1, 2, 3, 3)))
            yield "says", a((1, 1, 0)), a((0, 0, 1 << rng.randrange(7), 1 << rng.randrange(7) | 1 << rng.randrange(7)))
            kinds = a((1 << rng.randrange(25), 1 << rng.randrange(9) | 1 << rng.randrange(9), 2, 0x402, 4, 8, 0x10, 0x20, 0x1000001, 0x1000002, 0x200)) | a((0, 0, 0, 0x80, 0x400)) | a((0, 0x8000, 0x4000, 0x2000))
            yield ("hit", a(("chest", "chest", "chest", "chestgrab", "mouth", "mouth", "neck", "body", "core", "other", "-")), a(("-", "plasma", "plasmastream", "slap")), a(POOLS), kinds, a((0, 1, 1, 1, 1)), nan(rng.uniform(1, 200)),
                   a((0, 0, 1, 2, 3)), 0)
            if rng.random() < 0.3:
                yield "event", a((119, 119, 119, 120)), rng.randrange(4)
            yield ("her", a((0, 1, 1, 1, 2, 2, 2)), a((0, 1, 1, 1)), a((0, 1, 2, 2)), nan(0.5, 1, 1.01, 2, 2.01, 3, 3, 3), a((0, 1, 2, 2, 2, 2)), a((0, 1, 1, 1)), nan(-1, 0, 1, 1), nan(x, x + a((-1, 1)) * a((50, 199, 201, 299, 301, 398))),
                   nan(y - 100, y - 100, y, y + 100), nan(1, -1, 0), a((0, 0, 0, 0, 1)), a((1, 1, 1, 1, 0, 3)), a((0, 1, 1, 1, 1, 2, 3)))
            yield "step", bits(a((1 / 60, 1 / 60, 0.5)))
            time = rng.uniform(1, 100)
            yield "turn", a(("-", "PLASMAARC", "PLASMAARC", "SLAP")), bits(time - a((0.5, 0.99, 1.01, 3))), bits(time)
            far = rng.uniform(0, 1.4)
            yield "bomb", a((0, 1, 1, 1, 1)), nan(0, 0.49, 0.5, 1), nan(1500, 300), a((0, 1, 2, 2)), nan(x + a((-1, 1)) * 1500 * far), bits(y + rng.uniform(-100, 100)), bits(a((0, 0, 50)))
        if rng.random() < 0.3:
            yield ("renew",)


def main():
    rng = random.Random("omega_ai")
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
        last = []
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(each[:5] if each[:3] == "hit" else each for each in wanted if each[:5] not in ("shell", "numbe"))
            last = (last + [line])[-6:]
            if wanted != got:
                raise SystemExit(f"request {count}: {last}\n  original {wanted}\n  ours     {got}")
    for case in ("ignores 0", "ignores 1", "armor 5", "held 0", "held 1", "held zeta 1", "hit 0", "hit 1", "hit 2", "hit 7", "plays breakcore 1", "plays recovercore 0", "plays stagger 0", "plays abusejumpback 0", "turns turn180",
                 "turns attackturn180", "in danger 1", "in danger 0", "leaps 5", "leaps 6", "plays attackdodgepowerbomb2 0", "plays attackdodgepowerbomb3 0"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found[case]}")
    print(f"{count} requests alike, {found['plays breakcore 1']} shells break, {found['plays recovercore 0']} grow back, {found['plays stagger 0']} staggers, {found['plays abusejumpback 0']} jumps back")


if __name__ == "__main__":
    main()
