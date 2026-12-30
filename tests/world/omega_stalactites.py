#!/usr/bin/env python3
"""The stalactites and the pool of an Omega Metroid, ours (src/game/world/omega_stalactites.h, src/game/world/omega_pool_light.h) against the original's: how either attack begins (0x3F6520, 0x3AC534), its event
(0x3F6350) and its steps (0x3F6390, 0x3ABF9C), with when it ends, where the pool's middle is, how far it has spread and whom it hurts by how much; one stalactite (0x5C2DF0): which place along the ceiling is chosen by
chance and which are left out (0x5AEBB0, 0x316C44, 0x317BB0), where it is put, how it lies and how fast it comes; what the fight's camera keeps in view meanwhile (0x5C2428); and the flames of the pool: how they are
made (0x318F28 and the end of 0x318FE8), where they burn (in 0x317BF0) and how they grow and die down (0x316C98).

Stood in for: as in `omega_attacks`, and what is made (0x1C8540) and put somewhere (0x1D73E0), who plays (0x1A5654), what a line comes to first (0x1BD84C: a box or nothing), the joint (0x19DFBC), a hit's effect
(her life part's vtable +0x8C), what a stalactite's effects are told (0x1C5C40, 0x17FF4C), what any boss's box is (0x5BAA4C: ours) and what gets the pictures (0x13E1FC). Which attack is chosen and its settings has
`omega_attacks`; how a stalactite moves and what it hits has `stalactites` (tests/world/shots.py).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

from unicorn import arm_const as arm

sys.path.insert(0, str(Path(__file__).resolve().parent))
import omega_attacks  # noqa: E402
from omega_attacks import ATTACKS, POOL, QUAKE, attack_choice, bits, byte, effects_noted, guest, now, omega_ai, out, real, room, uc, word  # noqa: E402

HURT, SHOOTER = 0x7480, 0x7484
FELL, WHERE, PLACES, FLAMES, GLOWS, COUNT = 0xAA0, 0x928, 0x277C, 0xB58, 0x196C, 0xB50
DAMAGES = 0x78E4AC
LAYERS = 1
found, given = collections.Counter(), {}
single = lambda value: real(bits(value))                                        # noqa: E731
hexes = lambda values: " ".join(f"{each:x}" for each in values)                  # noqa: E731


def plays():
    out.append(f"plays '{guest.said(guest.arg(1))}' {guest.arg(2):x} {guest.arg(3)}")
    return given["starts"]


def made():
    if guest.said(guest.arg(2)) != "omegastalactite" or byte(guest.arg(3)) != 0x1F:
        raise SystemExit("a stalactite is made otherwise")
    its, moves, effects = room(0x1C8), room(0x400), room(0x10)
    guest.put(moves, table := room(0x140))
    guest.put(table + 0xF0, SHOOTER)
    guest.put(its + 0x148, moves)
    guest.put(its + 0x194, effects)
    now["is"][moves] = Every()
    given.update(made=its, moves=moves, at=None, shooter=0)
    return its


class Every:
    def __contains__(self, _):
        return True


def is_put():
    given["at"] = guest.words(guest.arg(1), 3)
    return 0


def shoots():
    given["shooter"] = guest.arg(1)
    return 0


def told_effect():
    if guest.said(guest.arg(1)) != "Debris":
        raise SystemExit("another effect of a stalactite")
    return 0


def line():
    given["line"] = [real(each) for each in guest.words(guest.arg(1), 4)]
    return guest.arg(0)


def comes_to():
    """What a line up or down comes to first: the box, if there is one."""
    x, y, to_x, to_y = given["line"]
    if guest.arg(1) != (0x401 if to_y - y > 2000 else LAYERS):
        raise SystemExit(f"another layer is asked for: {guest.arg(1):x}")
    if not given["wall"][0] or abs(x - to_x) > 0:
        return 0
    side = given["wall"][2] + (-5 if to_y > y else 5)
    if abs(x - given["wall"][1]) > 5 or not min(y, to_y) < side < max(y, to_y):
        return 0
    along = single(to_y - y)
    guest.put(word(uc.reg_read(arm.UC_ARM_REG_SP)) + 0xC, bits(x), bits(single(y + single(along * single(single(side - y) * single(1 / along))))), 0)
    found["met a wall"] += 1
    return 1


def joint():
    if guest.said(guest.arg(1)) != "C01_Head_SKN":
        raise SystemExit("another joint is asked for")
    guest.put(guest.arg(2), *given["joint"])
    return 1


def hurts():
    hit = guest.arg(1)
    out.append(f"hurt {guest.said(hit + 0x68)} {word(hit + 4):x} {int(word(hit + 8) == now['own'].entity)}")
    return 1


def usual_box():
    guest.put(guest.arg(2), *given["box"])
    return 0


STANDS = {0x1E1FF8: plays, 0x1C8540: made, 0x1D73E0: is_put, SHOOTER: shoots, 0x1C5C40: told_effect, 0x17FF4C: told_effect, 0x170098: line, 0x1E545C: lambda: 0, 0x1BD84C: comes_to, 0x19DFBC: joint,
          0x1A5654: lambda: now["target"], 0x1BECA4: lambda: int(guest.said(guest.arg(1)) in given["action"]), HURT: hurts, 0x5BAA4C: usual_box, 0x13E1FC: lambda: 0,
          0x19E928: lambda: room(guest.arg(0))}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
if 0x316C98 in guest.HOOKS:                          # which `omega_ai` leaves out
    uc.hook_del(guest.HOOKS.pop(0x316C98))
effects_noted.listen()


class Original(omega_attacks.Original):
    def __init__(self, evolved, places, says):
        super().__init__()
        super().do("settings")                       # which fills them
        a, its = self.omega, self.settings
        for at, text in {0x707F64: "C01_Head_SKN", 0x708B0C: "Process Attack", 0x736774: "Debris", 0x736778: "jump", 0x7370E8: "actors/characters/omega/fx/plasmapoolend.bcptl"}.items():
            guest.new_name(at, text.encode())
        guest.new_name(its + 0x1A8, b"omegastalactite")
        uc.mem_write(0x706AF0, b"\x1f")
        guest.put(0x76F260, room(0x70))
        guest.put(0x73712C, bits(100), bits(50))     # as 0x00630478 makes it when the game starts
        uc.mem_write(its + 0x1AC, bytes([evolved]))
        for each in (39, places):                    # so many it has as it is renewed
            guest.call(0x5E5864, a, each)
        for offset, line_of in ((0x204, 0), (0x22C, 1)):
            guest.put(DAMAGES + offset, int(says[line_of].split()[1], 16))
        guest.put(0x77B080 + 0x54, int(says[2].split()[1], 16))
        guest.put(a + ATTACKS[QUAKE][0] + 0x34, its + ATTACKS[QUAKE][1])
        guest.put(a + ATTACKS[POOL][0] + 0x34, its + ATTACKS[POOL][1])
        guest.put(a + ATTACKS[POOL][0] + 0x4C, its + ATTACKS[POOL][1])
        guest.put(self.life_of_her, table := room(0x100))
        guest.put(table + 0x8C, HURT)
        guest.put(self.entity + 0x38, LAYERS)
        guest.put(guest.GAME + 0x318, scenario := room(0x600))
        guest.put(scenario + 0x4D8, room(0x10))
        guest.put(self.target + 0x148, self.samus)
        now["pool"], self.attack = 0, a + ATTACKS[QUAKE][0]

    def state(self):
        at = self.attack
        out.append(f"state {byte(at + 0x20)} {word(at + 0x24):x} {byte(at + 0x28)} {word(at + 0x2C):x} {word(at + 0x30):x}" + (" pool " + hexes((word(at + 0x38), *guest.words(at + 0x40, 3))) if now["pool"] else ""))

    def fallen(self):
        if its := given.pop("made", None):
            moves = given["moves"]
            out.append("falls omegastalactite " + hexes((*given["at"], *guest.words(its + 0xA4, 3), *guest.words(moves + 0x30, 3), word(moves + 0x60))) + f" {int(given['shooter'] == self.entity)} {word(its + 0x11C):x}")
        out.append("times " + hexes(guest.words(self.omega + FELL, 40)))

    def do(self, what, *its):
        a, entity = self.omega, self.entity
        if what == "stands":
            left, right, there, *numbers, look, in_air, is_there = its
            guest.put(a + WHERE + 4, left, 0, 0)
            guest.put(a + WHERE + 0x14, right, 0, 0)
            uc.mem_write(a + WHERE, bytes([there & 1]))
            uc.mem_write(a + WHERE + 0x10, bytes([there >> 1]))
            for who, at in ((entity, numbers[:3]), (self.target, numbers[3:])):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(who + offset, value)
                uc.mem_write(who + 0xBC, b"\5")
            guest.put(self.target + 0xA4, 0, look, 0)
            uc.mem_write(self.samus + 0x81, bytes([in_air]))
            guest.put(self.target + 0x12C, self.life_of_her)
            now["target"] = self.target if is_there else 0
        elif what == "begins":
            now["pool"], given["action"] = its[0], "attackearthquakejumpback1" if its[1] else "attackearthquakeinit"
            self.attack = a + ATTACKS[POOL if its[0] else QUAKE][0]
            guest.put(a + FELL, *[bits(1)] * 40)
            guest.call(0x3AC534 if its[0] else 0x3F6520, self.attack)
            self.state()
        elif what == "fell":
            guest.put(a + FELL, *its)
        elif what in ("drops", "step"):
            is_wall, x, y, *more = its
            given["wall"] = is_wall, real(x), real(y)
            if what == "drops":
                now["random"] = list(more)
                guest.call(0x3F6350, self.attack)
            else:
                delta, inside, processes, given["starts"] = more[:4]
                given["joint"], now["random"] = more[4:16], list(more[16:])
                uc.mem_write(a + 0x974, bytes([inside]))
                now["tags"][0].clear()
                now["tags"][0].update(("Process Attack",) if processes else ())
                uc.reg_write(attack_choice.S0, delta)
                guest.call(0x3ABF9C if now["pool"] else 0x3F6390, self.attack)
            now["random"] = []
            self.state()
            self.fallen()
        elif what == "box":
            guest.put(a + 0x3400, its[0])
            guest.call(0x5C2428, self.settings, entity, box := room(0x18))
            out.append("box " + hexes(guest.words(box, 6)))
        elif what == "light":
            now["random"] = list(its)
            for i in range(100):
                guest.call(0x318F28, a + PLACES + 0x20 * i)
            for register, value in ((arm.UC_ARM_REG_S16, 0), (arm.UC_ARM_REG_S17, bits(1)), (arm.UC_ARM_REG_R4, a), (arm.UC_ARM_REG_R6, 0), (arm.UC_ARM_REG_SP, guest.STACK_TOP - 256)):
                uc.reg_write(register, value)
            uc.emu_start(0x3194AC, 0x31953C)
            for i in range(100):
                place = guest.words(a + PLACES + 0x20 * i, 4)
                out.append(f"place {place[0]:x} {place[1]:x} {place[3]:x} {byte(a + FLAMES + 0x24 * i + 0x1D)} " + hexes(guest.words(a + GLOWS + 0x24 * i + 0xC, 4)))
            for offset in (0xB54, 0x1968):
                guest.put(a + offset, held := room(0x100))
                guest.put(held + 0xEC, room(0x10))
        elif what == "spreads":
            values = {arm.UC_ARM_REG_S16: its[0], arm.UC_ARM_REG_S21: its[1], arm.UC_ARM_REG_S20: its[2], arm.UC_ARM_REG_S23: its[3], arm.UC_ARM_REG_S24: its[4], arm.UC_ARM_REG_S22: 0, arm.UC_ARM_REG_R4: a, arm.UC_ARM_REG_R8: 0}
            for register, value in values.items():
                uc.reg_write(register, value)
            uc.emu_start(0x3182D8, 0x318368)
            count = word(a + COUNT)
            out.append(f"spread {count} " + hexes(each for i in range(count) for each in guest.words(a + PLACES + 0x20 * i + 0x14, 3)) if count else "spread 0")
        elif what == "burns":
            on, ends, speed = its
            count = word(a + COUNT)
            guest.put(entity + 0x11C, speed)
            guest.call(0x316C98, a, on, 0, ends)
            out.append(f"burns {word(a + COUNT)}")
            for i in range(count):
                for each in (a + FLAMES + 0x24 * i, a + GLOWS + 0x24 * i):
                    across, up, column, row = (byte(each + offset) for offset in (0x1E, 0x1F, 0x1C, 0x1D))
                    out.append(f"{across - 256 * (across > 127)} {up - 256 * (up > 127)} {column} {row} {hexes(guest.words(each, 3))} {word(each + 0x18):x}")
            out.extend(effects_noted.said())
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a, u = rng.choice, rng.uniform
    chance = lambda: rng.randrange(1 << 31)              # noqa: E731
    for _ in range(12):
        left = u(-3000, 0)
        right = left + a((3900, 3900, 4000, 1200))
        x, y, her_x = u(left, right), u(0, 500), a((u(left, right), u(left, right), left, right, left + 30))
        yield ("stands", bits(left), bits(right), a((3, 3, 3, 3, 1, 2)), bits(x), bits(y), bits(a((0, 5))), bits(her_x), bits(y + 20), 0, bits(a((-math.pi / 2, math.pi / 2, 0))), a((0, 0, 1)),
               int(rng.random() < 0.95))
        for falls in (0, 1):
            yield "box", falls
        for _ in range(6):
            is_pool = a((0, 1))
            yield "begins", is_pool, a((0, 1))
            yield "fell", *(bits(a((0, 0, 0, 0, u(-3, -0.9)))) for _ in range(40))      # so that some place is always free, as in play: else neither comes to an end
            wall = lambda at: (a((0, 1, 1)), bits(at), bits(y + a((1, 1, -1)) * u(100, 700)))     # noqa: E731
            yield "drops", *wall(x), *(chance() for _ in range(400))
            whole = rng.random() < 0.2                      # so its time is over to the point
            for _ in range(rng.randrange(2, 25)):
                turn = a((u(-3, 3), -math.pi / 2, math.pi / 2, None))
                along = (0, a((-1, 1, -0.5)), 0) if turn is None or abs(math.cos(turn)) < 0.1 else (math.cos(turn) * 0.9, math.sin(turn) * 0.9, 0.1)
                yield ("step", *wall(x), bits(3.0 if whole else a((1 / 60, 0.1, 0.3, 0.6, 1.1))), int(rng.random() < 0.97), a((0, 1, 1, 1)), a((0, 1)), bits(along[0]), 0, 0, bits(x), bits(along[1]), bits(1), 0, bits(y + 60), bits(along[2]), 0, bits(1),
                       bits(3), *(chance() for _ in range(400)))
    for _ in range(2):
        yield "light", *(chance() for _ in range(500))
        for _ in range(3):
            from_x, from_y, far = u(-3000, 0), u(-500, 500), a((0, 26, 700, 3900, 5100))
            yield "spreads", bits(from_x), bits(from_y), bits(a((0, 5, -5))), bits(from_x + far), bits(from_y + a((0, 0, 30)))
            for i in range(rng.randrange(3, 30)):
                yield "burns", 1, 0, bits(a((1, 0.5)))
            for i in range(a((9, 70))):
                yield "burns", 0, int(i == 0 and far > 0), bits(a((1, 0.5)))      # without any the original reads before them


def main():
    rng = random.Random("omega_stalactites")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n").rstrip())
        return said

    count = 0
    for evolved, places in ((0, 39), (1, 37), (1, 38), (0, 40), (1, 40), (0, 41)):
        theirs = Original(evolved, places, send("new", evolved, places))
        for line in requests(rng):
            got = send(*line)
            if line[0] == "box":                         # the first is that of any boss
                given["box"] = [int(each, 16) for each in got.pop(0).split()[1:]]
            wanted = [each.rstrip() for each in theirs.do(*line)]
            count += 1
            for each in wanted:
                found[" ".join(each.split()[:2]) if each[:5] in ("plays", "hurt ", "falls", "fired") else each.split()[0]] += 1
            if line[0] == "burns" and wanted[0] == "burns 0":
                found["all out"] += 1
            if wanted != got:
                where = next((i for i, (one, other) in enumerate(zip(wanted, got)) if one != other), min(len(wanted), len(got)))
                raise SystemExit(f"request {count}: {line[:20]}, line {where}\n  original " + "\n           ".join(wanted[where:where + 3]) + "\n  ours     " + "\n           ".join(got[where:where + 3]))
    for case, least in {"met a wall": 200, "plays 'attackearthquakeend'": 20, "plays 'attackplasmapoolspend'": 20, "hurt fDamageOmegaPlasmaPool": 20, "hurt fDamageOmegaEvolvedPlasmaPool": 20, "falls omegastalactite": 500,
                        "all out": 10, "fired actors/characters/omega/fx/plasmapoolend.bcptl": 10}.items():
        if found[case] < least:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike; {found['falls omegastalactite']} stalactites, {found['met a wall']} lines that came to a wall")


if __name__ == "__main__":
    main()
