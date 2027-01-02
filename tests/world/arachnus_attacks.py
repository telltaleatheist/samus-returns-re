#!/usr/bin/env python3
"""What Arachnus does on his feet, ours (src/game/world/arachnus_attacks.h, init_selector_attack.h, arachnus_shots.h) against the original's: the settings of his three attacks (0x41D714 with 0x41DAC8,
0x41DCB0, 0x43F164, 0x43F29C, 0x41E164, 0x412D8C, 0x412BBC), whether each may be chosen (0x5BFFC4, 0x5C002C, 0x5B8A0C, 0x5B6B88) and the action that it begins with (0x5C4F0C, 0x5C50D4, 0x5B8C28,
0x5B8D20), how the first two begin (0x3CCDC0, 0x3CD47C), the wave (0x3CCB14), the fire (0x3CCF64) and what comes after each ball of it (0x3CD328), and the shots themselves: the end of the wave
(0x3FC794), whom it hits (0x3FC6F8, 0x3FC8AC), and the fire on what it hits (0x354DE8, 0x354B78, 0x354F0C, 0x354A2C) and on the ground (0x354BE0). Places, sides, walls, the ends of his path and of
the arena are drawn. The jump that ends as a ball (0x37EF20) is seen in play alone.

Stood in for: classes (0x1EB828), who the target is (0x19E80C), what every attack is asked (0x5E19D4, which `attack_choice` has), walls (0x5DE3A4), the ends of his path (0x5A0714, 0x5A04F4, 0x5A16A0,
0x5A2B78), orders (0x1E2360), what plays (0x5B3498, 0x1E1FF8), the place of a joint (0x1BD000), what is made (0x1C8540) and what is in its way (0x36B2B0), a movement's own step (0x345E24), effects
(0x17FF4C), colliders (0x17F5A0), where she stands (0x19E79C) and who is near (0x1BD84C). Left out: what scripts are told. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import itertools
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import arachnus_ball  # noqa: E402
from arachnus_ball import S0, bits, byte, floats, guest, now, order, out, real, room, row, say, stand_in, uc, word  # noqa: E402

NAMES = {0x708354: b"FullBody", 0x7049F8: b"", 0x70815C: b"DC_Shot", 0x70891C: b"MOVEMENT", 0x751C98: b"wave"}
SHOOTER, READY, HURTS, SHOWS, MOVES, HER_LIFE = (guest.RETURN + 0x980 + 4 * i for i in range(6))
WALKS = ("walk", "walkinit", "walkend", "relax", "turn")
SELECTOR = {"ENERGYWAVE": 0x194, "FIRESPLASH": 0x250}
found, shot = collections.Counter(), {}
SP = guest.arm.UC_ARM_REG_SP


def wall():
    """The first that a line from one place to another meets."""
    start, end = (real(word(guest.arg(i))) for i in (2, 3))
    listener = word(uc.reg_read(SP))
    if now["wall"] is None or not min(start, end) <= now["wall"] <= max(start, end):
        return 0
    guest.put(listener + 8, bits(now["wall"]))
    return 1


def path_end(side):
    def its():
        if now["path"] is None:
            return 0
        guest.put(guest.arg(1), bits(now["path"][side]))
        return 1
    return its


def end_of_path(side):
    def its():
        uc.reg_write(S0, bits(now["path"][side]) if now["path"] else 0)
        return 0
    return its


def joint():
    if guest.said(guest.arg(1)) != "DC_Shot" or not now["joint"]:
        return 0
    guest.put(guest.arg(2), *now["joint"])
    return 1


def made():
    if byte(guest.arg(3)) != 0x1F:
        raise SystemExit("a shot is made otherwise")
    entity, moves = room(0x1C8), room(0x408)
    guest.put(moves, table := room(0x140), 0, entity)
    guest.put(table + 0xF0, SHOOTER, 0, 0, 0, 0, READY)
    shot.update(entity=entity, moves=moves, gone=0, asked=(), name=guest.said(guest.arg(2)))
    return entity


def part():
    if guest.arg(0) == shot.get("entity"):
        return shot["moves"]
    return now["her moves"] if guest.arg(0) == now["target"] and now["spins"] else 0


def in_the_way():
    shot["asked"] = (*guest.words(guest.arg(1), 3), *guest.words(guest.arg(2), 3))
    return now["inside"]


def foot():
    for i, each in enumerate(now["foot"]):
        uc.reg_write(S0 + i, each)
    return 0


def who_is_near():
    circle, touches = guest.arg(2), word(uc.reg_read(SP))
    x, y, radius = (real(each) for each in guest.words(circle + 0x44, 3))
    rows = [ref for ref, (at_x, at_y) in now["near"] if math.hypot(at_x - x, at_y - y) < radius + 5]
    guest.put(touches + 4, len(rows))
    for i, ref in enumerate(rows):
        guest.put(touches + 8 + 0x38 * i, ref)
        guest.put(ref + 4, 100)
    return int(bool(rows))


def shows():
    return say(f"shows '{guest.said(word(uc.reg_read(SP)))}' at {row(guest.words(guest.arg(1), 3))} turned {row(guest.words(guest.arg(2), 3))} by {row(guest.words(guest.arg(3), 3))}")


def hurts():
    return say(f"hurts {now['who'].get(guest.arg(1), '?')}")


def loses():
    left, by = real(word(guest.arg(0) + 0x38)), real(uc.reg_read(S0))
    if by > 0 and left > 0:
        guest.put(guest.arg(0) + 0x38, bits(max(left - by, 0)))
    return 0


def she_is_hit():
    hit = guest.arg(1)
    return say(f"a hit at {row(guest.words(hit + 0x28, 3))} toward {row(guest.words(hit + 0x34, 3))} says {word(hit + 0x50):x}", 1)


STANDS = {
    0x1EB828: lambda: int(bool(guest.arg(0))), 0x5E19D4: lambda: now["base"], 0x5DE3A4: wall, 0x5A0714: path_end(1), 0x5A04F4: path_end(0), 0x5A16A0: end_of_path(1), 0x5A2B78: end_of_path(0), 0x1BD000: joint,
    0x1C8540: made, 0x1E9878: part, 0x36B2B0: in_the_way, 0x345E24: lambda: 0, 0x17FF4C: lambda: say(f"'{guest.said(guest.arg(1))}' {guest.arg(2)}"), 0x17F5A0: lambda: say(f"colliders {guest.arg(1)}"),
    0x593180: lambda: say(f"goes in {uc.reg_read(S0):x}"), 0x1D71EC: lambda: shot.update(gone=1) or say("goes"), 0x19E79C: foot, 0x1BD84C: who_is_near, 0x5B6DCC: lambda: 0xFFFF, 0x1337E8: lambda: 0, 0x6A702C: lambda: 0,
    0x2551E0: lambda: uc.mem_write(guest.arg(0), bytes(uc.mem_read(guest.arg(1), 0x7C))) or guest.arg(0), 0x20EE90: lambda: 0, 0x5A9960: lambda: now["safe"], 0x2C0F78: loses, 0x36AA1C: lambda: 0, 0x36A724: lambda: 0, 0x36A7C0: lambda: 0,
    0x5B3498: lambda: guest.new_name(room(4), now["does"].encode()), 0x1E1FF8: lambda: say(f"he plays '{guest.said(guest.arg(1))}' {uc.reg_read(S0):x} {guest.arg(2)}"), 0x1E5460: lambda: 0,
    SHOOTER: lambda: guest.put(guest.arg(0) + 0x178, guest.arg(1)) or 0, READY: lambda: 0, HURTS: hurts, SHOWS: shows, HER_LIFE: she_is_hit, 0x3D2B60: lambda: guest.arg(0), 0x19E928: lambda: room(guest.arg(0)),
    0x1211C4: lambda: 1, 0x125E10: lambda: 1, 0x120904: lambda: 1, 0x1C68AC: lambda: 1, 0x1A9700: lambda: 1, 0x1E2360: order, 0x18F964: lambda: guest.ALLOCATOR, 0x41D88C: lambda: 0,
}


class Original:
    def __init__(self):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        for each in (0x43F164, 0x43F29C, 0x41E164):  # `arachnus` may stand in for them
            if each in guest.HOOKS:
                uc.hook_del(guest.HOOKS.pop(each))
        for at, its in {**arachnus_ball.STANDS, **STANDS}.items():
            stand_in(at, its)
        uc.mem_write(0x706AF0, b"\x1f")
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, scenario := room(0x54C))
        guest.put(scenario + 0x4D8, room(0x10))
        guest.put(0x76F260, room(0x70))
        guest.put(0x77C4A8, 0x390094)                # what makes a preset
        guest.put(0x7930C4, *[bits(1)] * 3)
        self.settings, self.ai, self.entity, self.her = room(0x3CC), room(0xAF8), room(0x1C8), room(0x1C8)
        guest.call(0x41E008, self.settings)
        guest.call(0x41D714, self.settings)
        self.moves, self.model, self.animation, self.walks = room(0x3F4), room(4), room(0x38), room(0x20)
        guest.put(self.ai, 0x6D4940, 0, self.entity)
        guest.put(self.ai + 0x28, self.settings)
        guest.put(self.ai + 0x814, self.settings)
        guest.put(self.moves, 0, 0, self.entity)
        guest.put(self.moves + 0x28, its := room(4))
        guest.put(its, table := room(0x20))
        guest.put(table + 0x1C, MOVES)
        stand_in(MOVES, lambda: self.walks)
        for offset, name in ((4, b"walk"), (0xC, b"walkinit"), (0x14, b"walkend")):
            guest.new_name(self.walks + offset, name)
        for at, its in ((0x16C, self.ai), (0x148, self.moves), (0x158, self.moves), (0x15C, self.animation), (0x19C, room(0x40))):
            guest.put(self.entity + at, its)
        now["her moves"] = room(0x400)
        self.attacks = []
        for table, take, offset in ((0x6D9CF0, 0x3CCEBC, 0x194), (0x6D9D3C, 0x3CD5A0, 0x250), (0x6D4B00, 0x37F3BC, 0x31C)):
            self.attacks.append(at := room(0x28))
            guest.put(at, table, 0, self.entity)
            guest.call(take, at, self.settings + offset)
        # The shots: his own functions of each, but for what hurts and what shows.
        self.shots, self.shot_entity, self.its = [], room(0x1C8), room(0x88)
        for table in (0x6DBF74, 0x6D2CF8):
            self.shots.append(at := room(0x408))
            guest.put(at, own := room(0x140))
            guest.put(own, *guest.words(table, 0x4C))
            guest.put(own + 0x124, SHOWS)
            guest.put(at + 8, self.shot_entity)
        guest.put(word(self.shots[1]) + 0xFC, HURTS)
        guest.put(self.shots[1] + 0x404, self.its)
        guest.put(self.shots[1] + 0x400, guest.name(b"floor"))
        guest.put(self.her + 0x12C, life := room(0x100))
        guest.put(life, table := room(0x100))
        guest.put(table + 0x8C, HER_LIFE)
        self.near = []
        for name in ("one", "two"):
            whose = room(0x1C8)
            guest.put(ref := room(0xC), 0, 100, collider := room(0x90))
            guest.put(collider + 8, component := room(0x10))
            guest.put(component + 8, whose)
            self.near.append((ref, whose, name))
        now.update(who={self.her: "her", **{whose: name for _, whose, name in self.near}}, target=0, base=1, wall=None, path=None, joint=None, inside=0, does="relax", spins=0, safe=0, near=[], foot=(0, 0, 0))

    def made(self):
        lines = []
        for offset, count in ((0x194, 0), (0x250, 1), (0x31C, 2)):
            its = self.settings + offset
            preset = word(word(its + 8))
            lines.append(f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} {word(its + 0x68):x} {word(its + 0xC)} of {row(guest.words(preset + 0x18, 2))} {row(guest.words(preset + 0x28, 6))} {byte(preset + 0xC)}")
            if count == 2:
                lines.append(" ".join(f"'{guest.said(its + at)}'" for at in (0x84, 0x88, 0x8C)) + f" {row(guest.words(its + 0x90, 2))}")
                continue
            lines.append(f"from {row(guest.words(its + 0x84, 2))} looks for {word(its + 0xA4):x}")
            node = word(its + 0x94)
            while node:
                lines.append(f"  '{guest.said(node)}' {row(guest.words(node + 4, 3))}")
                node = word(node + 0x10)
            if count:
                lines.append(f"{word(its + 0xAC):x} '{guest.said(its + 0xB0)}' {row(guest.words(its + 0xB4, 3))} '{guest.said(its + 0xC0)}' {word(its + 0xC8):x}")
            else:
                lines.append(f"'{guest.said(its + 0xAC)}' {row(guest.words(its + 0xB0, 3))}")
        guest.call(0x40F6E4)
        at = uc.reg_read(guest.R[0])
        lines.append(f"fire {word(at + 0x74):x} {byte(at + 0x78)} {row(guest.words(at + 0x7C, 3))}")
        return lines

    def place(self, whom, at, angle=0):
        for i, value in enumerate(at):
            guest.put(whom + 0x70 + 0x10 * i, value)
        guest.put(whom + 0xA4, 0, angle, 0)
        guest.put(whom + 0xBC, 1)

    def do(self, what, *given):
        ai, entity = self.ai, self.entity
        if what == "scene":
            how, does, made, turn, size, spin, look, *numbers = given
            x, y, z, her_x, her_y, her_z, wall_x, left, right, arena_left, arena_right = numbers[:11]
            self.place(entity, (x, y, z), turn)
            self.place(self.her, (her_x, her_y, her_z))
            guest.put(self.her + 0xC0, size)
            guest.put(self.moves + 0x48, look, 0, 0)
            guest.put(now["her moves"] + 0x2C8, spin)
            guest.put(ai + 0xAEC, made)
            uc.mem_write(ai + 0x928, bytes([how >> 4 & 1]))
            uc.mem_write(ai + 0x938, bytes([how >> 5 & 1]))
            guest.put(ai + 0x92C, arena_left, 0, 0)
            guest.put(ai + 0x93C, arena_right, 0, 0)
            guest.put(entity + 0x160, self.model if how & 64 else 0)
            now.update(target=self.her if how & 1 else 0, spins=how & 2, wall=real(wall_x) if how & 4 else None, path=(real(left), real(right)) if how & 8 else None,
                       joint=numbers[11:14] if how & 64 else None, does=WALKS[does], base=how >> 7 & 1)
        elif what == "may":
            asked = room(0x30)
            guest.call(0x2E3E90, asked, entity, 0)
            guest.put(asked + 4, *given)
            for attack, may in zip(self.attacks, (0x5BFFC4, 0x5C002C, 0x5B8A0C)):
                guest.call(may, attack, asked, 0)
                out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "action":
            for offset in SELECTOR.values():
                guest.call(0x5C4F0C, self.settings + offset, entity)
                out.append(f"'{guest.said(uc.reg_read(guest.R[0]))}'")
            guest.call(0x5B8C28, self.attacks[2], entity)
            out.append(f"'{guest.said(uc.reg_read(guest.R[0]))}'")
            guest.call(0x5B8D20, self.attacks[2], 0, at := room(8), at + 4)
            out.append(f"from {row(guest.words(at, 2))}")
        elif what == "begins":
            guest.put(self.attacks[1] + 0x24, 2)
            guest.call((0x3CCDC0, 0x3CD47C)[given[0]], self.attacks[given[0]])
            out.append(f"thrown {word(self.attacks[1] + 0x24)}")
        elif what == "ends":
            guest.put(self.attacks[1] + 0x24, given[0])
            guest.call(0x3CD328, self.attacks[1])
        elif what == "shoots":
            shot.clear()
            now["inside"] = given[1]
            guest.call((0x3CCB14, 0x3CCF64)[given[0]], self.attacks[given[0]])
            out.clear()
            if not shot:
                out.append("nothing")
            else:
                its, moves = shot["entity"], shot["moves"]
                out.append(f"{shot['name']} at {row(word(its + 0x70 + 0x10 * i) for i in range(3))} turned {row(guest.words(its + 0xA4, 3))} his {int(word(moves + 0x178) == entity)} gone {shot['gone']}")
                out.append(f"way {row(guest.words(moves + 0x30, 3))} speed {word(moves + 0x60):x} falls {word(moves + 0x2C8):x} ends {row(guest.words(moves + 0x348, 2)) if not given[0] else '-'}")
        elif what == "wave":
            x, fades, ends, left = given
            self.place(self.shot_entity, (x, 0, 0))
            guest.put(self.shot_entity + 0xF4, left)
            guest.put(self.shot_entity + 0x194, 1)
            guest.put(self.shot_entity + 0x1A0, 1)
            guest.put(self.shots[0] + 0x348, fades, ends)
            guest.call(0x3FC794, self.shots[0])
        elif what == "met":
            way, touch = given[:3], room(0x40)
            guest.put(self.shots[0] + 0x30, *way)
            guest.put(touch + 8, *given[3:6])
            # Whom it met is its third, and the touch its fifth.
            guest.put(guest.STACK_TOP - 64, touch)
            guest.call(0x3FC6F8, self.shots[0], self.her)
            out.append(f"goes on {1 - uc.reg_read(guest.R[0])}")
        elif what == "burns":
            delta, burnt, spread, takes, lasts, in_air, target = given[:7]
            fire = self.shots[1]
            guest.put(self.its + 0x7C, spread, takes, lasts)
            guest.put(fire + 0x348, burnt, *given[7:10])
            guest.put(self.her + 0x148, now["her moves"])
            uc.mem_write(now["her moves"] + 0x81, bytes([in_air]))
            now["target"], now["foot"] = self.her if target else 0, given[10:13]
            uc.reg_write(S0, delta)
            guest.call(0x354BE0, fire)
            out.append(f"burnt {word(fire + 0x348):x} at {row(word(self.shot_entity + 0x70 + 0x10 * i) for i in range(3))}")
        elif what == "lands":
            how, safe, spreads, radius, *numbers = given
            fire, touch = self.shots[1], room(0x40)
            guest.put(self.its + 0x74, radius)
            uc.mem_write(self.its + 0x78, bytes([spreads]))
            self.place(self.shot_entity, numbers[:3])
            guest.put(touch + 8, *numbers[3:6])
            guest.put(touch + 0x20, *numbers[6:9])
            guest.put(fire + 0x2D4, *numbers[9:12])
            guest.put(fire + 0x34C, 0, 0, 0)
            now["safe"], now["near"] = safe, [(ref, tuple(map(real, numbers[12 + 2 * i:14 + 2 * i]))) for i, (ref, _, _) in enumerate(self.near)]
            if how:
                guest.put(guest.STACK_TOP - 64, touch)
                guest.call((0, 0x354B78, 0x354EF4)[how], fire, self.her)
            else:
                guest.call(0x354DE8, fire, 0, 0, touch)
            out.append(f"over {uc.reg_read(guest.R[0]) & 0xFF} burns at {row(guest.words(fire + 0x34C, 3))}")
        elif what == "again":                            # as both are used once more
            wave, fire = self.shots
            uc.mem_write(wave + 0x33C, b"\1")
            guest.put(wave + 0x348, bits(5), bits(6))
            guest.put(fire + 0x348, bits(5))
            guest.put(fire + 0x38C, 2)
            for at, its in ((0x3FC664, wave), (0x3FC6D8, wave), (0x354B3C, fire)):
                guest.call(at, its)
            out.append(f"follows him {byte(wave + 0x33C)} ends {row(guest.words(wave + 0x348, 2))} burnt {word(fire + 0x348):x} burns {int(word(fire + 0x38C) != 1)}")
        elif what == "hit":                              # the life part asks it
            going, has_life, left, damage, flags, *numbers = given
            fire, hit, life = self.shots[1], room(0x80), room(0xC0)
            uc.mem_write(self.shot_entity + 0x40, bytes([going]))
            guest.put(self.shot_entity + 0x12C, life if has_life else 0)
            guest.put(life + 0x38, left)
            guest.put(hit + 4, damage)
            guest.put(hit + 0x28, *numbers)
            guest.put(hit + 0x50, flags)
            guest.call(0x3549CC, fire)
            rule = guest.words(life + 0xB8, 2)
            out.append(f"it decides {int(rule == (fire, 0x354A28))}")
            guest.call(0x354A28, fire, hit)
            out.append(f"breaks {int(uc.reg_read(guest.R[0]) & 0xFF == 1)} left {word(life + 0x38):x}")
            uc.mem_write(self.shot_entity + 0x40, b"\0")
            guest.put(self.shot_entity + 0x12C, 0)
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a, f = rng.choice, rng.uniform
    yield ("made",)
    for _ in range(3000):
        x, turn = f(-2900, -1100), a((1.5707964, -1.5707964))
        her_x = x + a((1, -1)) * a((f(0, 480), f(520, 590), f(590, 800), f(800, 1100), f(1100, 1500)))
        look = math.copysign(1, turn) if rng.random() < 0.95 else 0
        left, right = a(((-3000, -1000), (x - f(100, 1000), x + f(100, 1000))))
        how = 1 | 2 * (rng.random() < 0.8) | 4 * (rng.random() < 0.5) | 8 * (rng.random() < 0.8) | 16 * (rng.random() < 0.85) | 32 * (rng.random() < 0.85) | 64 * (rng.random() < 0.9) | 128 * (rng.random() < 0.9)
        her_y = f(-300, 300)
        yield ("scene", how, a((0, 1, 2, 3, 3, 4)), a((0, 1, 1, 2, 2, 3)), bits(turn), bits(a((0, 30, 80, f(0, 100)))), bits(a((0, 0.9, 1, 1.5))), bits(look),
               *(bits(each) for each in (x, f(-900, 900), f(-50, 50), her_x, her_y, 0, x + a((1, -1)) * f(20, 900), left, right, a((-3000, her_x + 5, her_x - 5)), a((-1000, her_x + 5, her_x - 5, her_x + 30)),
                                         x + f(-150, 150), f(-900, 900), f(-20, 20))))
        far = a((-1, abs(her_x - x), f(0, 1300)))
        yield "may", bits(far), bits(a((far, far, -1)))
        yield ("action",)
        yield "begins", rng.randrange(2)
        yield "ends", a((0, 1, 2, 3, 4))
        yield "shoots", 0, 0
        yield "shoots", 1, int(rng.random() < 0.3)
        side = a((1, -1))
        fades = f(-3000, -1000)
        yield ("wave", *(bits(each) for each in (fades + side * a((-100, 100, 374, 376, 500)), fades, fades + side * a((375, 375, 375, 0)), a((-1, -1, 0.2)))))
        yield ("met", *(bits(f(-1, 1)) for _ in range(3)), *(bits(f(-900, 900)) for _ in range(3)))
        spread, takes, lasts = f(30, 100), f(0.1, 0.4), f(0.2, 1)
        at_x, at_y = f(-900, 900), f(-900, 900)
        yield ("burns", bits(1 / 30), bits(a((0, f(0, takes), f(0, takes + lasts), takes + lasts))), bits(spread), bits(takes), bits(lasts), int(rng.random() < 0.15), int(rng.random() < 0.9),
               bits(at_x), bits(at_y), bits(0), bits(at_x + a((1, -1)) * f(0, 110)), bits(at_y + a((0, 0, 0, 49, 51, -49, -51, f(-60, 60)))), bits(0))
        radius = f(40, 80)
        beside = lambda: a((1, -1)) * a((f(0, radius - 5), radius + f(30, 90)))      # noqa: E731
        up = a((1, 1, 0.99, 0.97, 0, -1))
        yield ("lands", rng.randrange(2), int(rng.random() < 0.1), int(rng.random() < 0.85), bits(radius), *(bits(each) for each in (at_x, at_y, 0, at_x + 3, at_y - 9, 0, math.sqrt(1 - up * up), up, 0, f(-900, 900), f(-900, 900), 0,
                                                                                                                                  at_x + beside(), at_y, at_x, at_y + beside())))
    rng = random.Random("arachnus_attacks, his shots")
    a, f = rng.choice, rng.uniform
    nan = 0x7FC00000
    yield ("again",)
    for _ in range(600):
        yield ("lands", 2, 0, int(rng.random() < 0.8), bits(50), *(bits(f(-900, 900)) for _ in range(6)), *(bits(each) for each in (0, 1, 0)), *(bits(f(-900, 900)) for _ in range(3)), *(bits(each) for each in (0, 0, 9999, 0)))
        yield ("hit", int(rng.random() < 0.1), int(rng.random() < 0.9), a((bits(0), bits(10), bits(20), bits(20), nan)), a((bits(0), bits(-5), bits(5), bits(10), bits(20), nan)), a((0, 0x20, 0x20, 0xDF)),
               *(bits(f(-900, 900)) for _ in range(3)), *(bits(a((0, f(-1, 1)))) for _ in range(3)))


def main():
    rng = random.Random("arachnus_attacks")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    theirs, count = Original(), 0
    for line in requests(rng):
        wanted = theirs.made() if line[0] == "made" else theirs.do(*line)
        if line[0] == "shoots":                      # a wall in the middle of the way that the original asked for, or none
            asked = [real(each) for each in shot.get("asked", ())]
            line = (*line[:2], int(bool(line[2] and asked)), *(bits((asked[i] + asked[i + 3]) / 2 if asked else 0) for i in (0, 1)))
        got = send(*line)
        count += 1
        if line[0] in ("lands", "burns"):            # who is near comes in another order
            wanted, got = sorted(wanted), sorted(got)
        if wanted != got:
            differ = [(a, b) for a, b in itertools.zip_longest(wanted, got) if a != b]
            raise SystemExit(f"request {count}: {line}\n  original " + "\n           ".join(str(a) for a, _ in differ) + "\n  ours     " + "\n           ".join(str(b) for _, b in differ))
        for i, each in enumerate(wanted):
            words = each.split()
            found[f"{line[0]} {i} {each}" if line[0] in ("may", "action") else f"{line[0]} {words[0]}{' gone' if line[0] == 'shoots' and words[-2:] == ['gone', '1'] else ''}"] += 1
    cases = [*(f"may {i} may {yes}" for i in range(3) for yes in (0, 1)), *(f"action 0 'attackenergywave{each}'" for each in ("1", "jumpback1", "jumpback2", "jumpback3")),
             *(f"action 1 'attackfiresplash{each}'" for each in ("init", "jumpback1", "jumpback2", "jumpback3")), *(f"action 2 'attackstomp{each}'" for each in ("", "2", "run", "run2")), "begins order", "ends he",
             "shoots arachnusenergywave", "shoots arachnusfiresplash", "shoots arachnusfiresplash gone", "wave 'wave'", "wave goes", "wave colliders", "met a", "burns hurts", "burns goes", "lands hurts", "lands shows", "hit breaks"]
    for case in cases:
        if found[case] < 30:
            raise SystemExit(f"hardly any case of {case}: {found[case]}\n{found}")
    print(f"{count} requests alike; the wave may come {found['may 0 may 1']} times, the fire {found['may 1 may 1']}, the stomp {found['may 2 may 1']}; the burning ground hurt her {found['burns hurts']} times")


if __name__ == "__main__":
    main()
