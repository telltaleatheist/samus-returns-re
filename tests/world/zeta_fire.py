#!/usr/bin/env python3
"""The attacks with fire of a Zeta Metroid, ours (src/game/world/zeta_fire.h, zeta_ai.h) against the original's: their settings and presets (0x3D4D9C, 0x3D4E84, 0x3D5144, 0x3D4AFC, 0x3D4F6C), whether
each may begin (0x5B9328 with 0x5A014C; 0x5A00B0; 0x5C376C with 0x5ACB14; 0x5B32C0; 0x5BD824), what is counted of one that began (0x2FBB8C). The burst: how it watches her (0x42DA0C), where it aims
(0x5C7D14), its first action (0x5C7CCC) and what comes after each (0x42D3E0 with 0x5DEB20, 0x5A9F00), its balls (0x42D64C). The arc: which way it goes (0x34FB64, 0x34F670, 0x5B3394, 0x34F9B4), how it aims
(0x34F25C, 0x34F6F4) and its balls (0x34F3EC). Those that bounce: how they leave (0x3BDBB4 with 0x2FCBD4), its exhaustion (0x3BDB04, 0x3BDE90, 0x3BDDD4, 0x2FEC2C, 0x2FEC4C, 0x2FE878), and how one bounces
(0x3A0FCC) and what a hit does to it (0x3A0D90), and which shots go through it (0x2C12F4). Places, how it stands, how she moves, walls and times are drawn.

Stood in for: as in `zeta_attacks`, and what is made (0x1C8540) and what is in its way (0x36B2B0), the place of a joint (0x19DFBC), who is told of a hit's effect (vtable +0x124), that a thing goes
(0x1D71EC) and its effects (0x26A488). Asked of ours, as other tests compare it: what a line meets (0x5DE3A4) and a shape on its way (0x5DE638), the ground (0x1F923C), and a joint in an action
(0x212C5C). Not run: whom a ball that bounces hurts (0x3A0ECC), which is seen in play.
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
import zeta_attacks  # noqa: E402
from zeta_attacks import Every, attack_choice, bits, guest, now, out, room, uc, word  # noqa: E402
from alpha_ai import byte  # noqa: E402

S0, SP = attack_choice.S0, attack_choice.attack.SP
NAMES = ("CLOSEFIRE", "FIREBURST", "GROUNDFIREBURST", "FIREARC", "BOUNCINGFIRE")
# Their places in the AI and in the settings, what makes the settings, and what asks whether it may.
ATTACKS = (0xBF8, 0x1AC, 0x3D4D9C, 0x5B9328), (0xC38, 0x414, 0x3D4E84, 0x5A00B0), (0xF30, 0x364, 0x3D5144, 0x5C376C), (0x1234, 0x4A4, 0x3D4AFC, 0x5B32C0), (0x12D4, 0x534, 0x3D4F6C, 0x5BD824)
ARC, BOUNCING = ATTACKS[3][0], ATTACKS[4][0]
BURSTS = {1: 0xC38 + 0x18, 2: 0xF30 + 0x20}
KINDS = ("fireball", "arcfireball", "bouncingfireball")
ACTIONS = [f"attackfireburst{where}{how}" for where, hows in (("ground", ("", "up")), ("wall", ("", "up", "down")), ("ceiling", ("", "up", "down"))) for each in hows for how in (each, each + "2charge", each + "end")]
ACTIONS += [f"attackfireburst{where}{how}" for where in ("ground", "wall", "ceiling") for how in ("init", "charge")]
ARCS = ("attackfirearcleftrightinit", "attackfirearcrightleftinit", "attackfirearcleftrightend", "attackfirearcrightleftend")
SHOOTER, READY, SHOWS = (guest.RETURN + 0x980 + 4 * i for i in range(3))
found, shot, asked = collections.Counter(), {}, {}


def row(values):
    return " ".join(f"{each:x}" for each in values)


def say(text, value=0):
    out.append(text)
    return value


def ask(*what):
    return [int(each, 16) for each in asked["ours"](*what)[0].split()]


def made():
    if byte(guest.arg(3)) != 0x1F:
        raise SystemExit("a shot is made otherwise")
    entity, moves = room(0x1C8), room(0x408)
    guest.put(moves, table := room(0x140), 0, entity)
    guest.put(table, *[READY] * 0x50)               # but for this it is only told things
    guest.put(table + 0xF0, SHOOTER)
    guest.put(entity + 0x148, moves)
    guest.put(entity + 0xF4, bits(-1))
    now["is"][moves] = Every()
    shot.update(entity=entity, moves=moves, gone=0, name=guest.said(guest.arg(2)))
    return entity


def joint():
    if guest.said(guest.arg(1)) != "DC_Shot" or not now["joint"]:
        return 0
    guest.put(guest.arg(2), *now["joint"], 0, 0, 0, bits(1))
    return 1


def joint_in():
    there, *place = ask("sweeps", uc.reg_read(S0), guest.arg(1) == now["own"].actions["attackfirearcleftright"])
    if there:
        guest.put(guest.arg(3), *place)
    return there


def in_the_way():
    shot["asked"] = (*guest.words(guest.arg(1), 3), *guest.words(guest.arg(2), 3))
    return now["inside"]


def line():
    hit, x = ask("line", *guest.words(guest.arg(2), 2), *guest.words(guest.arg(3), 2))
    if hit:
        guest.put(word(uc.reg_read(SP)) + 8, x)
    return hit


def way_is_free():
    place, way = guest.arg(3), word(uc.reg_read(SP))
    return ask("way", word(place + 0xC), word(place + 0x1C), *guest.words(way, 2))[0]


def ground():
    for i, each in enumerate(ask("ground")):
        uc.reg_write(S0 + i, each)
    return 0


def loses():
    guest.put(guest.arg(0) + 0x38, bits(max(attack_choice.attack.real(word(guest.arg(0) + 0x38)) - attack_choice.attack.real(uc.reg_read(S0)), 0)))
    return 0


def bounced():
    return say(f"tells '{guest.text_at(guest.arg(0)).decode()}' {struct.pack('>d', *struct.unpack('<d', struct.pack('<2I', guest.arg(2), guest.arg(3)))).hex()}")


def goes():
    whom = guest.arg(0)
    if whom in now["balls"]:
        return say(f"ball {now['balls'].index(whom)} goes")
    shot["gone"] = 1
    return 0


class AllBut(Every):
    def __init__(self, one):
        self.one = one

    def __contains__(self, its):
        return its != self.one


STANDS = {
    0x1C8540: made, 0x36B2B0: in_the_way, 0x19DFBC: joint, 0x212C5C: joint_in, 0x5DE3A4: line, 0x5DE638: way_is_free, 0x1F923C: ground, 0x1BBCD4: lambda: now["own"].actions[guest.said(guest.arg(2))],
    0x1E9878: lambda: word(guest.arg(0) + 0x148), 0x1D71EC: goes, 0x26A488: lambda: 0, 0x353148: lambda: 0, 0x2C0F78: loses, 0x18406C: bounced, 0x5A0714: lambda: 0, 0x5A04F4: lambda: 0,
    SHOOTER: lambda: guest.put(guest.arg(0) + 0x178, guest.arg(1)) or 0, READY: lambda: 0,
    SHOWS: lambda: say(f"shows '{guest.said(word(uc.reg_read(SP)))}' at {row(guest.words(guest.arg(1), 3))} turned {row(guest.words(guest.arg(2), 3))} by {row(guest.words(guest.arg(3), 3))}"),
}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
uc.hook_del(guest.HOOKS.pop(0x2FE878))               # the balls' end is the original's here
guest.CALLED.pop(0x2FE878)


class Original(zeta_attacks.Original):
    def __init__(self):
        super().__init__()
        everything = Every()
        shot.clear()
        now.update(balls=[], inside=0, joint=None, plays_on="")
        self.actions = {name: room(0xF8) for name in ("attackfirearcleftright", "attackfirearcrightleft")}
        guest.put(0x76F260, room(0x70))
        guest.put(guest.GAME + 0x318, level := room(0x54C))
        guest.put(level + 0x4D8, room(0x10))
        guest.put(self.entity + 0x60, level)
        uc.mem_write(0x706AF0, b"")              # how a shot is made
        for each in (0x62B15C, 0x63C0B0, 0x653CE0, 0x6624AC, 0x68A740):   # tables and names that the program makes as it starts
            guest.call(each)
        for at, text in ((0x70815C, "DC_Shot"), (0x708418, "Grapple"), (0x708354, "FullBody"), (0x70891C, "MOVEMENT"), (0x743F0C, "fireball"), (0x743F60, "GROUNDFIREBURST"), (0x7049F8, "")):
            guest.new_name(at, text.encode())
        guest.put(0x78D348 + 0x38, bits(900), bits(450))
        for i, at in enumerate((0x1A0, 0x1A4, 0x19C)):
            guest.new_name(self.settings + at, KINDS[i].encode())
        for attack, at, *_ in ATTACKS:
            now["is"][self.settings + at] = everything
        now["is"][self.settings] = everything
        now["is"][self.ball] = AllBut(zeta_attacks.zeta_ai.SAMUS)
        now["is"][self.settings + ATTACKS[2][1]] = AllBut(0x78C548)   # the one that isn't CCharClassZetaAttack
        self.speeds = 0

    def burst(self, which):
        return self.zeta + BURSTS[which]

    def aimed(self, at):
        return f"there {row(guest.words(at + 4, 6))}" if byte(at) else "not there"

    def its_shot(self, more):
        out.clear()                                  # that it is turned is heard as well
        if not shot:
            return ["nothing"]
        its, moves = shot["entity"], shot["moves"]
        said = [f"{shot['name']} at {'-' if shot['gone'] else row(word(its + 0x70 + 0x10 * i) for i in range(3))} turned {row(guest.words(its + 0xA4, 3))} his {int(word(moves + 0x178) == self.entity)} gone {shot['gone']}",
                f"way {row(guest.words(moves + 0x30, 3))} speed {word(moves + 0x60):x} falls {word(moves + 0x2C8):x} {more}"]
        now["is"].pop(moves)
        shot.clear()
        return said

    def tired(self):
        a = self.zeta
        return f"tired {byte(a + 0xBB0)} {word(a + 0xBB4):x} left {word(a + BOUNCING + 0x28):x} balls {word(a + 0xBB8)}"

    def do(self, what, *given):
        a, its, entity, moves = self.zeta, self.settings, self.entity, self.its_moves
        if what in ("stands", "her"):
            return super().do(what, *given)
        if what == "settings":
            guest.put(its + 0x60, bits(300), bits(600))
            for name, (_, at, make, _) in zip(NAMES, ATTACKS):
                guest.call(make, its)
                at += its
                numbers = (0x2C, 0x48, 0x4C, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, 0x80)
                more = f" {word(at + 0xAC):x}" if name == "GROUNDFIREBURST" else f" {word(at + 0x84):x} {word(at + 0x88):x} {byte(at + 0x8C)} {byte(at + 0x8D)} {byte(at + 0x8E)}"
                out.append(f"'{guest.said(at + 0x24)}' '{guest.said(at + 0x20)}' " + " ".join(str(byte(at + each)) for each in (0x28, 0x29, 0x50, 0x51)) + "".join(f" {word(at + each):x}" for each in numbers) + more)
                for preset in guest.words(word(at + 8), word(at + 0xC)):
                    out.append("preset " + " ".join(f"{word(preset + each):x}" for each in (*range(0x18, 0x40, 4), 0x44)) + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {byte(preset + 0x41)}")
            for attack, take, at in ((ATTACKS[2][0], 0x3FC0E0, ATTACKS[2][1]), (ARC, 0x34FB64, ATTACKS[3][1])):
                now["random"] = [given[0]]
                guest.put(a + attack + 8, entity)
                guest.call(take, a + attack, its + at)
            for attack, at in ((ATTACKS[i][0], ATTACKS[i][1]) for i in (0, 1, 4)):
                guest.put(a + attack + 8, entity, its + at, its + at, its + at)
            for attack in (ATTACKS[2][0], ARC):
                guest.put(a + attack + 8, entity)
            for which, at in BURSTS.items():
                guest.put(a + at, a + ATTACKS[which][0])
            now["random"] = []
        elif what == "joint":
            now["joint"] = given[1:13] if given[0] else None
        elif what == "level":
            pass                                     # ours has it
        elif what == "may":
            evolved, near, fires, bursts, fired, since, seconds, on_screen, tags = given
            uc.mem_write(its + 0x1A8, bytes([evolved]))
            for each in (0x1A0, 0x2E):
                uc.mem_write(a + each, b"\1")
            now["target"] = self.target
            guest.put(a + 0x7F4, on_screen)
            guest.put(self.samus + 0x2C8, seconds)
            guest.put(a + 0xACC, fires, bursts)
            guest.put(a + 0xAD8, fired)
            guest.put(moves + 0x3F0, *[guest.call(0x5A8AFC, moves) or uc.reg_read(guest.R[0])] * 2)
            guest.put(a + 0xAC4, word(moves + 0x3F0))
            done, item, record = room(0xC), room(0x14), a + ATTACKS[2][0]
            guest.put(guest.GAME + 0x1860, bits(100))
            if since != 0xFFFFFFFF:
                guest.put(item + 4, record, since)
                guest.put(done + 4, 1, item)
            for name, (attack, _, _, may) in zip(NAMES, ATTACKS):
                guest.call(0x2E3E90, question := room(0x30), entity, a + 0x1DC)
                guest.put(question + 4, near, near)
                if since != 0xFFFFFFFF and name == "GROUNDFIREBURST":
                    guest.put(question + 0x14, done)
                guest.call(may, a + attack, question, 0)
                out.append(f"may {name} {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "begun":
            which, fires, bursts, fired = given
            guest.put(a + 0xACC, fires, bursts)
            guest.put(a + 0xAD8, fired)
            guest.new_name(self.plays, b"relax")
            guest.put(moves + 0x3F0, 3, 3)
            guest.put(a + 0xAC4, 3)
            guest.call(0x2FBB8C, a, a + ATTACKS[which][0])
            out.append(f"counts {word(a + 0xACC)} {word(a + 0xAD0)} {word(a + 0xAD8)}")
        elif what == "burst":
            now["target"] = self.target if given[1] else 0
            guest.call(0x42DBF8, burst := self.burst(given[0]), entity)
            out.append(f"{self.aimed(burst + 0xC)} left {word(burst + 8)}")
            guest.put(burst + 0x2DC, 0)
        elif what == "watches":
            which, x, y, z = given
            hers = word(self.target + 0x148)
            guest.put(hers + 0x90, x, y, z)
            guest.call(0x42DA0C, self.burst(which), entity)
        elif what == "aims":
            which, gravity, touches, toward, at = given
            guest.put(self.ball + 0x124, gravity)
            guest.call(0x5C7D14, aim := room(0x1C), self.burst(which), entity)
            out.append(self.aimed(aim))
        elif what == "first":
            for which in BURSTS:
                guest.call(0x5C7CCC, a + ATTACKS[which][0], entity)
                out.append(f"begins with '{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "ended":
            which, name, left = given
            burst = self.burst(which)
            guest.new_name(self.other + 0x20, name.encode())
            guest.put(burst + 8, left)
            guest.call(0x42D3E0, burst, self.ended)
            out.append(f"{self.aimed(burst + 0xC)} stays {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "shoots":
            which, now["inside"] = given
            guest.call(0x42D64C, burst := self.burst(which), entity)
            out.extend(self.its_shot(f"left {word(burst + 8)}"))
        elif what == "arc":
            plan, now["random"] = given[0], [given[1]]
            guest.put(a + ARC + 0x18, plan)
            guest.call(0x5B3394, a + ARC, entity)
            out.append(f"begins with '{guest.said(uc.reg_read(guest.R[0]))}'")
            guest.call(0x34F670, a + ARC)
            out.append(f"next {word(a + ARC + 0x18)}")
        elif what == "sweeps":
            name, plan, goes_, back, seconds, there = given
            guest.new_name(self.other + 0x20, name.encode())
            now["target"] = self.target
            guest.put(a + ARC + 0x18, plan, goes_)
            guest.put(a + ARC + 0x78, back)
            for action in self.actions.values():
                guest.put(action + 0x10, seconds)
            guest.call(0x34F25C, a + ARC, self.ended)
            at = a + ARC
            out.append(f"stays {uc.reg_read(guest.R[0]) & 0xFF} goes {word(at + 0x1C)} back {word(at + 0x78)}")
            if name.endswith("init"):
                out.append(f"from {row(guest.words(at + 0x24, 3 * word(at + 0x20)))}")
                out.append(f"first {row(guest.words(at + 0x80, 3))} next {word(at + 0x7C)}")
        elif what == "arcs":
            now["inside"] = given[0]
            guest.call(0x34F3EC, a + ARC)
            out.extend(self.its_shot(f"next {word(a + ARC + 0x7C)}"))
        elif what == "bounces":
            guest.put(a + BOUNCING + 0x2C, given[0])
            guest.put(a + 0xBB8, 0)
            guest.call(0x3BDBB4, a + BOUNCING)
            out.extend(self.its_shot(f"next {word(a + BOUNCING + 0x2C)} balls {word(a + 0xBB8)}"))
        elif what == "tired":
            how, one, grapple, exhausted, for_, left, *lives = given
            now["balls"] = []
            for i, seconds in enumerate(lives):
                guest.put(ball := room(0x1C8), 0)
                guest.put(ball + 0xF4, seconds)
                guest.put(handle := room(0xC), 0, 100, ball)
                guest.put(a + 0xBBC + 4 * i, handle)
                now["balls"].append(ball)
            guest.put(a + 0xBB8, len(lives))
            guest.put(a + 0xA8C, state := room(0xC))
            guest.put(state + 8, grapple)
            guest.put(a + 0xAB8, 5)                  # none that comes next
            uc.mem_write(a + 0xBB0, bytes([exhausted]))
            guest.put(a + 0xBB4, for_)
            guest.put(a + BOUNCING + 0x28, left)
            uc.reg_write(S0, one if how != "ended" else 0)
            if how == "ended":
                guest.new_name(self.other + 0x20, (b"attackbouncingfire", b"attackbouncingfireend")[one])
                guest.call(0x3BDB04, a + BOUNCING, self.ended)
            elif how == "steps":
                guest.call(0x3BDE90, a + BOUNCING)
            elif how == "ends":
                guest.call(0x3BDDD4, a + BOUNCING)
            elif how == "begins":
                guest.call(0x2FEC2C, a)
            for i, (ball, seconds) in enumerate(zip(now["balls"], lives)):
                if word(ball + 0xF4) != seconds:
                    out.append(f"ball {i} goes in {word(ball + 0xF4):x}")
            out.append(self.tired())
            guest.put(a + 0xBB8, 0)
        elif what == "wall":
            kind, going, left, says, *numbers = given
            ball, flies = room(0x1C8), room(0x408)
            guest.put(flies + 8, ball)
            guest.put(flies + 0x28, its_ := room(0x80))
            guest.put(its_ + 0x74, kind)
            uc.mem_write(ball + 0x40, bytes([going]))
            guest.put(ball + 0xF4, left)
            guest.put(origin := room(0x18), *numbers[:6])
            guest.put(flies + 0x2D4, *numbers[6:9])
            guest.put(touch := room(0x40), 0)
            guest.put(touch + 0x20, *numbers[9:12])
            guest.put(touch + 0x2C, numbers[12], says)
            guest.call(0x3A0FCC, flies, origin, origin + 12, touch)
            out.append(f"ends {uc.reg_read(guest.R[0]) & 0xFF} at {row(word(ball + 0x70 + 0x10 * i) for i in range(3))} flies {row(guest.words(flies + 0x2D4, 3))}")
        elif what == "breaks":
            going, has_life, life, damage, again, says, *numbers = given
            ball, flies, its_life, hit = room(0x1C8), room(0x408), room(0x100), room(0x80)
            guest.put(flies, table := room(0x140), 0, ball)
            guest.put(table + 0x124, SHOWS)
            uc.mem_write(ball + 0x40, bytes([going]))
            guest.put(ball + 0x12C, its_life if has_life else 0)
            guest.put(its_life + 0x38, life)
            guest.put(flies + 0x348, again)
            guest.put(hit + 4, damage)
            guest.put(hit + 0x28, *numbers)
            guest.put(hit + 0x50, says)
            guest.call(0x3A0D90, flies, hit)
            out.append(f"breaks {int(uc.reg_read(guest.R[0]) == 1)} again {word(flies + 0x348):x}")
        elif what == "through":
            how, kinds = given
            ball, life, flies = room(0x1C8), room(0x100), room(0x408)
            guest.put(life + 8, ball)
            guest.put(ball + 0x148, flies if how else 0)
            now["is"][flies] = Every() if how == 2 else ()
            guest.call(0x2C12F4, life, 0, kinds)
            out.append(f"through {uc.reg_read(guest.R[0])}")
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a, u = rng.choice, rng.uniform
    yield "settings", rng.randrange(1 << 31)
    for case in range(110):
        left, bottom = u(-3000, 1000), u(-1000, 1000)
        arena = left, bottom, left + 2600, bottom + 900
        side, turn = a((1, -1)), a((0, 0, math.pi, math.pi, math.pi / 2, -math.pi / 2)) + a((0, 0, 0, u(-0.3, 0.3)))
        cos, sin = math.cos(turn), math.sin(turn)
        rows = [0, 0, side], [0, cos, 0], [-side, 0, 0]
        if abs(sin) > 0.5:                           # along a wall
            rows = [0, side * cos, 0], [side, 0, sin], [0, sin, 0]
        elif cos < 0:
            rows = [0, sin, side], [0, cos, 0], [side, 0, 0]
        here = [each for each in ACTIONS if ("wall" if abs(sin) > 0.5 else "ceiling" if cos < 0 else "ground") in each]
        x, y = u(left + 300, arena[2] - 300), a((bottom, bottom + 450, arena[3]))
        body = u(100, 300)
        yield ("stands", *(bits(each) for its, place in zip(rows, (x, y, 0)) for each in (*its, place)), *map(bits, arena), *map(bits, (side, 0, 0)), bits(x - body), bits(x + body), 1)
        wall = a((0, 1, 1))
        yield "level", wall, bits(x + a((side, -side)) * u(300, 1500)), bits(bottom - 500), bits(arena[3] + 500)
        angle = u(-math.pi, math.pi)
        c, s = math.cos(angle), math.sin(angle)
        yield ("joint", int(rng.random() < 0.9), *map(bits, (c, -s, 0, x + u(-200, 200), s, c, 0, y + u(-100, 200), 0, 0, 1, u(-20, 20))))
        yield ("first",)
        for _ in range(3):
            far = a((u(0, 700), u(0, 1100), u(300, 600), u(0, 150)))
            hers, height = x + a((side, side, side, -side)) * far, a((0, 0, 100, u(0, 800), u(500, 900)))
            is_ball, tags, touches = int(rng.random() < 0.3), a((0, 0, 0, 0, 1, 1, 2)), a((0, 0, 1))
            yield ("her", is_ball, bits(hers), bits(bottom + height), bits(a((0, u(-400, 400)))), bits(u(-400, 400)), a((0, 1, 1)), bits(a((0, u(0, 2), u(0, 2), 3.1))), a((0, 1, 1)), tags, touches, bits(a((-1, -1, 0.5))),
                   bits(bottom + a((0, 0, 499, 501, 700))))
            for _ in range(3):
                yield ("may", a((0, 1)), bits(a((400, 200, 700, far))), a((0, 0, 0, 1)), a((0, 1, 2, 3)), a((0, 1, 1, 2, 3)), a((0xFFFFFFFF, 0xFFFFFFFF, bits(99.4), bits(99.5), bits(99.6))), bits(a((0, 0.9, 1.1, 5))),
                       bits(a((5, 5, 5, 0.1))), tags)
            for which in (1, 2):
                yield "burst", which, int(rng.random() < 0.95)
                speed = u(-400, 400), a((0, u(-600, 600)))
                yield from (("watches", which, bits(speed[0] + u(-30, 30)), bits(speed[1] + u(-30, 30)), 0) for _ in range(a((0, 5, 19, 20, 20, 23))))
                yield "aims", which, bits(a((1300, 900))), 0, 0, 0
                for _ in range(3):
                    yield "ended", which, a(here if rng.random() < 0.9 else ACTIONS), a((0, 1, 2, 3))
                    yield "shoots", which, int(rng.random() < 0.1)
            yield "arc", rng.randrange(5), rng.randrange(1 << 31)
            for _ in range(2):
                yield "sweeps", (name := a((*ARCS, *ARCS[:2]))), rng.randrange(5), a((1, 2)), a((0, 0, 1)), bits(u(0.5, 3)), 1
                if name.endswith("init"):
                    yield from (("arcs", int(rng.random() < 0.05)) for _ in range(a((2, 7, 7))))
            yield "bounces", rng.randrange(6)
        yield "begun", rng.randrange(5), rng.randrange(3), rng.randrange(3), rng.randrange(3)
        for how in ("ended", "steps", "ends", "begins"):
            one = a((0, 0, 1)) if how == "ended" else bits(a((0.03, 0.5, 1e-8, 10)))
            yield "tired", how, one, a((1, 1, 2, 2) if how == "ends" else (1,)), a((0, 1)), bits(a((-1, 0, 5))), bits(a((-1, 0, 0.03, 0.4, 5))), *(bits(a((-1, -1, 0, 0.3, 2))) for _ in range(rng.randrange(6)))
        for _ in range(12):
            angle, toward = u(-math.pi, math.pi), a((0, math.pi / 2, math.pi, -math.pi / 2, u(-math.pi, math.pi)))
            speed = a((0, 300, 500, 1e-5))
            yield ("wall", a((2, 2, 2, 2, 0)), int(rng.random() < 0.1), bits(a((-1, -1, -1, 0.5))), a((0x210, 0x210, 0x210, 0x10, 0x200, 0x230)),
                   *map(bits, (x, y, 0, u(-50, 50), u(-50, 50), 0, speed * math.cos(angle), speed * math.sin(angle), 0, math.cos(toward), math.sin(toward), 0, u(0, 1))))
        yield "through", a((0, 1, 2, 2)), 1 << rng.randrange(20) | a((0, 0, 0x80, 0x2000))
        for _ in range(3):
            yield ("breaks", int(rng.random() < 0.1), int(rng.random() < 0.9), bits(a((1, 20, 100))), bits(a((0, 20, 60))), bits(a((0, 0, -0.01, 0.1))), a((0x20, 0x20, 0)), *(bits(u(-900, 900)) for _ in range(3)),
                   *(bits(u(-1, 1)) for _ in range(3)))


def main():
    rng = random.Random("zeta_fire")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    asked["ours"] = lambda what, *more: send(f"ask_{what}", *more)
    count = 0
    for _ in range(6):
        theirs, last = Original(), {}
        send("new")
        for line in requests(rng):
            got = send(*line)                        # first, as it has the level that the original asks about
            wanted = theirs.do(*line)
            count += 1
            last[line[0]] = line
            found.update({line[0]} | {" ".join(each.split()[:3]) if each[:3] == "may" else " ".join(each.split()[:2]) if each[:5] == "plays" or each[:7] == "through" else each.split()[0] for each in wanted})
            if wanted != got:
                raise SystemExit(f"request {count}: {last.get('stands')} {last.get('her')} {line}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
    for case in (*(f"may {name} {may}" for name in NAMES for may in (0, 1)), *(f"plays {each}" for each in ACTIONS if not each.endswith(("init", "charge")) or "2charge" in each), "plays exhausted", "plays attackbouncingfireend", "there", "not",
                 *KINDS, "tells", "shows", "ball", "through 0", "through 1"):
        if found[case] < 4:
            raise SystemExit(f"hardly any case of {case}: {found[case]}; {found}")
    print(f"{count} requests alike; " + ", ".join(f"{name} may {found[f'may {name} 1']}" for name in NAMES))


if __name__ == "__main__":
    main()
