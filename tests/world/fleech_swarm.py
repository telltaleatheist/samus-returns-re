#!/usr/bin/env python3
"""The fleech swarm, ours (src/game/world/fleech_swarm.h, src/game/behavior/swarm_behaviors.h) against the original's: how it is moved (0x3813C0, 0x381460, 0x3814A0, 0x3815D8) and finds its way
(0x4306D8), what it sounds like (0x3B7188) and that a hit does nothing (0x3B73FC); Samus's part for the leeches at her (0x414E88, 0x415638, 0x415104, 0x414CD4, 0x4150C0, 0x414E50), which hurts her until she is in
water; when the nest makes one (0x430C14, 0x430D90); and the nodes of its tree (0x290E68, 0x290D00, 0x290DF8, 0x290158, 0x28FFB0, 0x280D64, 0x27E0E0, 0x282FCC). Drawn courses, water, times, sounds that end, and
parts that are missing. After each request what was asked for, all states and the mists are compared.

Stood in for: sounds (0x592A38, 0x593378, 0x5933E0), effects (0x1C5C40, 0x2675EC, 0x17FF4C, 0x267330, 0x26A488, 0x1F1EE0, 0x577320, 0x1B7394, 0x1B6054, 0x5E06AC, 0x2657FC, 0x1E0858, 0x2661AC and what an
effect's table has), her items, the action's tags, the hit and the death (vtable +0x8C, +0x88), the tunable numbers, the modes of the way (only their step), what an AI's step does for every creature (0x25B630),
whether she is in the swarm's area (0x25B574), whether a place is in view (0x1BE718), what a spawn point asks of itself for every creature (0x389D90) and what a movement's step does (0x345E24). Not in it: how the
nest looks. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life  # noqa: E402
from life import S0, bits, byte, guest, out, room, say, uc, word  # noqa: E402

NAMES = {0x7049F8: b"", 0x708E28: b"swarm", 0x708E2C: b"swarmdeath", 0x717FDC: b"swarm", 0x7082F0: b"FLEECHSWARMEFFECTS", 0x708230: b"DEFAULT", 0x70804C: b"", 0x72804C: b"actors/characters/fleechswarm/fx/swarmdeath.bcptl",
         0x728050: b"actors/samus/damage_alarm.wav", 0x728044: b"fDamageFleechSwarmDefault", 0x728048: b"fDamageFleechSwarmRate", 0x7086CC: b"ITEM_GRAVITY_SUIT", 0x748994: b"spawnpointflechswarm",
         0x748998: b"spawnpointflechswarmb", 0x708520: b"Ignore AI Navigation"}
FILES = {0x783FC4: b"relax", 0x783FD8: b"pursuit", 0x7840D0: b"death_1", 0x7840E4: b"death_2", 0x78410C: b"tear", 0x784120: b"of_her"}
SLOTS = {name: guest.RETURN + 0x910 + 16 * i for i, name in enumerate(("hit", "dies", "placed", "lives", "restarts", "mode", "released"))}
found, now = collections.Counter(), {}
real_of = lambda number: struct.unpack("<f", struct.pack("<I", number))[0]   # noqa: E731
signed = lambda number: number - (1 << 32) if number >> 31 else number       # noqa: E731
floats = lambda count: [uc.reg_read(S0 + i) for i in range(count)]           # noqa: E731
hexes = lambda numbers: " ".join(f"{each:x}" for each in numbers)            # noqa: E731
on_stack = lambda count: guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), count)   # noqa: E731
three = lambda at: guest.words(at, 3)                                        # noqa: E731


class Mist:
    def __init__(self, kind=6):
        self.on, self.emits, self.ending, self.restarts, self.lives, self.place = 0, 1, 0, 0, 1, (0, 0, 0)
        self.at, table, self.system = room(0x1D8), room(0x100), room(0x50)
        for offset, name in ((8, "placed"), (0x40, "lives"), (0x84, "restarts")):
            guest.put(table + offset, SLOTS[name])
        guest.put(self.at, table, 0, kind << 24)
        self.emitter = room(8)
        guest.put(self.at + 0x114, self.system)
        guest.put(self.system + 0x44, self.emitter)
        guest.put(self.system + 0x40, self.at)
        self.kept = room(0xC)
        guest.put(self.kept, self.at)

    def turn(self, on):
        if self.on != on:
            self.on, self.ending = on, 0

    def say(self, name):
        again, self.restarts = int(self.restarts > 0), 0   # twice at once is as good as once
        return f"{name} {self.on} {self.emits} {self.ending} {again}"


def mist(at=None):
    at = guest.arg(0) if at is None else at
    return next(each for each in now["world"].mists() if at in (each.at, each.at + 0x14, each.kept, each.emitter))


def named(answer):
    """The mist that a part for effects keeps by a name."""
    its = now["world"].kept.get((guest.arg(0), guest.said(guest.arg(1))))
    return answer(its) if its else 0


def switch(its, on, restarts):
    its.turn(int(bool(on)))
    its.restarts += bool(restarts)
    return 0


def activate(its):
    if guest.arg(2):
        its.turn(1)
    its.emits = int(bool(guest.arg(2)))
    if guest.arg(3) and its.on:
        its.ending = 1
    return 0


def lets(its, on, then_off):
    its.emits = int(bool(on))
    if then_off and its.on:
        its.ending = 1
    return 0


def emits():
    mist().emits = int(bool(guest.arg(1)))
    return 0


def makes():
    self = now["world"]
    say(f"makes {guest.said(guest.arg(2))} 1 {guest.arg(3)}")
    if guest.arg(1):
        raise SystemExit("another way to make an effect")
    if not self.scene["there is death"]:
        return 0
    self.death = Mist()
    self.death.turn(1)
    return self.death.at


def gives_back():
    assert guest.arg(1) == now["world"].death.at
    now["world"].death = None
    return say("gives it back")


def plays(joint, file, group, values, flags):
    """Which it is from now on, as the original's handles have it: what it is and which use of that."""
    self = now["world"]
    say(f"sound {guest.said(file)} '{joint}' {guest.said(group)} {hexes(values)} {''.join(str(each) for each in flags)}")
    self.sounds.append(its := room(8))
    guest.put(its, 1, len(self.sounds))
    guest.put(guest.arg(0), its, len(self.sounds))
    return 0


def loop():
    volume, pitch, near, far, fade_in, fade_out = floats(6)
    with_action, *others = (each & 0xFF for each in on_stack(4))
    return plays("", guest.arg(2), guest.arg(3), (volume, near, far, pitch, fade_in, fade_out), (1, with_action, *others))


def sound():
    group, *flags = on_stack(6)
    return plays(guest.said(guest.arg(2)) if guest.arg(2) else "", guest.arg(3), group, (*floats(5), 0), [each & 0xFF for each in flags])


def ends_sound():
    return say(f"ends {word(guest.arg(1) + 4)} {hexes(floats(2))}")


def hit():
    at, self = guest.arg(1), now["world"]
    say(f"hit {word(at + 4):x} {int(word(at + 8) == self.samus)} {byte(at + 0xC)} {byte(at + 0xD)} {byte(at + 0xE)} {byte(at + 0xF)} {byte(at + 0x1C)} {word(at + 0x64):x}")
    return 1 if self.scene["hurts"] else 7


def number():
    uc.reg_write(S0, now["world"].numbers[guest.said(guest.arg(0))])
    return 0


def placed():
    its = mist()
    its.place = three(guest.arg(1))
    return 0


def restarts():
    mist().restarts += 1
    return 0


def in_view():
    return int(now["seen"] and real_of(word(guest.arg(0) + 0x70)) > 0)


def hangs():
    now["on"] = guest.arg(1)
    assert guest.arg(2) == 0
    return 0


def lives_on():
    its = mist()
    return int(now["world"].scene["death lives"] if its is now["world"].death else its.lives)


def wakes():
    uc.mem_write(guest.arg(0) + 0x1C5, bytes([guest.arg(1)]))
    return 0


def goes():
    guest.put(guest.arg(0) + 0x40, word(guest.arg(0) + 0x40) & ~0xFF | 1)
    return 0


STANDS = {
    0x1C5C40: lambda: named(lambda its: switch(its, guest.arg(2), guest.arg(3))), 0x2675EC: lambda: switch(mist(guest.arg(1)), guest.arg(2), guest.arg(3)), 0x17FF4C: lambda: named(activate),
    0x267330: lambda: lets(mist(guest.arg(1)), guest.arg(2), guest.arg(3)), 0x26A488: lambda: named(lambda its: its.at), 0x1F1EE0: lambda: named(lambda its: its.kept), 0x577320: emits,
    0x1B7394: lambda: setattr(mist(), "ending", mist().on) or 0, 0x1B6054: lambda: mist().turn(guest.arg(1)) or 0, 0x5E06AC: lives_on, 0x2657FC: makes, 0x1E0858: lambda: switch(mist(guest.arg(1)), guest.arg(2), guest.arg(3)),
    0x2661AC: gives_back, 0x592A38: loop, 0x593378: sound, 0x5933E0: ends_sound, 0x3D2290: number, 0x1A5654: lambda: now["world"].plays, 0x25B630: lambda: 0, 0x25B574: lambda: int(now["inside"]),
    0x1ED38C: lambda: int(now["tag"] and guest.said(guest.arg(1)) == "Ignore AI Navigation"), 0x1EB828: lambda: guest.arg(0), 0x1214AC: lambda: 0, 0x126044: lambda: 0, 0x19E80C: lambda: now["world"].plays,
    0x1E9878: lambda: now["world"].part if guest.arg(0) == now["world"].samus else 0, 0x1C895C: lambda: life.real(now["amount"]), 0x1BE718: in_view, 0x2B6E00: hangs, 0x345E24: lambda: 0, 0x1D71EC: goes, 0x5927A4: wakes,
    0x389D90: lambda: int(byte(guest.arg(0) + 0x18) and now["on it"] and not 0 <= real_of(uc.reg_read(S0)) < 5), 0x217048: lambda: now["group"], 0x3A8288: lambda: 0, 0x29D3A8: lambda: 0,
    SLOTS["hit"]: hit, SLOTS["dies"]: lambda: say(f"dies {guest.arg(1)} {guest.arg(2)}"), SLOTS["placed"]: placed, SLOTS["lives"]: lives_on, SLOTS["restarts"]: restarts,
    SLOTS["mode"]: lambda: say(f"mode {uc.reg_read(S0):x}"), SLOTS["released"]: lambda: say(f"released {hexes(three(guest.arg(1)))}"),
}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def __init__(self, damage, rate, top_speed, speed_up, seed):
        guest.begin()
        uc.mem_write(guest.GAME, bytes(0x1C00))
        for at, text in NAMES.items():
            guest.new_name(at, text)
        for at, text in FILES.items():               # as a String
            guest.put(at, letters := room(len(text) + 1), len(text), 0, 0, guest.hash_of(text))
            uc.mem_write(letters, text + b"\0")
        out.clear()
        now["world"], self.death, self.sounds, self.scene = self, None, [], {}
        self.numbers = {"fDamageFleechSwarmDefault": damage, "fDamageFleechSwarmRate": rate}
        self.samus, self.ball, self.swarm, self.point = (room(0x1C8) for _ in range(4))
        self.other = room(0x1C8)
        self.fx = {each: room(0x108) for each in ("samus", "ball", "own")}
        self.of = {"samus": Mist(), "ball": Mist(), "own": Mist(), "old": Mist()}
        self.kept = {(self.fx[each], "swarm"): self.of[each] for each in self.fx} | {(self.fx["samus"], "swarmdeath"): self.of["old"]}
        self.life, self.own_life, self.items = room(0x100), room(0x100), room(0x70)
        table = room(0x200)
        guest.put(table + 0x8C, SLOTS["hit"])
        guest.put(table + 0x88, SLOTS["dies"])
        guest.put(self.life, table)
        guest.put(self.own_life, table)
        guest.call(0x4147CC)
        self.part = uc.reg_read(guest.R[0])
        guest.put(self.part + 8, self.samus)
        uc.mem_write(self.part + 0x18, b"\0")
        self.settings, self.moves, self.way, self.ai, self.nest = room(0x44), room(0x1B0), room(0x2438), room(0x8EC), room(0xA0)
        guest.put(self.settings + 0x3C, top_speed, speed_up)
        for part, vtable in ((self.moves, 0x6D4CD4), (self.way, 0x6DEC34), (self.ai, 0x6D8214)):
            guest.put(part, vtable)
            guest.put(part + 8, self.swarm)
        guest.put(self.moves + 0x28, self.settings)
        guest.put(self.moves + 0x198, self.settings)
        guest.put(self.nest + 8, self.point)
        self.mode, modes = room(0x40), room(0x40)
        guest.put(self.mode, modes)
        guest.put(modes + 0x10, SLOTS["mode"], 0, 0, 0, 0, SLOTS["released"])
        guest.put(self.way + 0x58 + 0x34, 5)
        guest.put(self.swarm + 0x194, self.fx["own"])
        guest.put(self.swarm + 0x12C, self.own_life)
        guest.put(self.swarm + 0x15C, room(0x40))
        guest.put(self.swarm + 0x1AC, room(0x40))    # any: only that there is one
        self.group, self.nodes = room(0x1D8), {name: room(0x28) for name in ("damage", "emission", "marked", "water", "view")}
        for node in self.nodes.values():
            guest.put(node + 0xC, self.swarm)
        self.refs = {}
        for name, entity in (("first", self.samus), ("second", self.ball), ("other", self.other), ("leeches", self.part)):
            self.refs[name] = room(0x10)
            guest.put(self.refs[name] + 8, entity)
        guest.put(guest.GAME + 0xF0, self.refs["first"], self.refs["second"])
        self.plays = self.samus
        guest.call(0x101000 | 1, seed)

    def mists(self):
        return [*self.of.values(), *([self.death] if self.death else [])]

    def heard(self, at):
        """The number of a sound that a handle has, 0 once it is over."""
        its, use = guest.words(at, 2)
        return use if its and use and word(its + 4) == use else 0

    def do(self, what, *rest):
        c = guest.call
        if what == "scene":
            plays_, waters, time, lives, hurts, ended, effects, *place = rest
            self.plays = (self.samus, self.ball, 0)[plays_]
            guest.put(guest.GAME + 0xFC, (self.refs["first"], self.refs["second"], 0)[plays_])
            guest.put(guest.GAME + 0x124, waters)
            guest.put(guest.GAME + 0x1860, time)
            guest.put(self.samus + 0x12C, self.life if lives else 0)
            uc.mem_write(self.life + 0x51, bytes([2 if lives == 2 else 0]))
            for bit, at in ((1, self.part + 0xC0), (2, self.part + 0xC8), (4, self.part + 0xD0), (8, self.ai + 0x8DC)):
                if ended & bit and word(at):
                    guest.put(word(at), 0, 0)
            guest.put(self.samus + 0x194, self.fx["samus"] if effects & 1 else 0)
            guest.put(self.ball + 0x194, self.fx["ball"] if effects & 2 else 0)
            self.scene = {"hurts": hurts, "there is death": effects & 4, "death lives": effects & 8}
            self.of["own"].lives = int(bool(effects & 16))
            for entity in (self.samus, self.ball):
                for offset, value in zip((0x70, 0x80, 0x90), place):
                    guest.put(entity + offset, value)
        elif what == "begins":
            c(0x414E88, self.part)
        elif what == "steps":
            uc.reg_write(S0, rest[0])
            c(0x415638, self.part)
        elif what == "enters":
            c(0x415104, self.part)
        elif what == "leaves":
            c(0x414CD4, self.part)
        elif what == "changes":
            c(0x4150C0, self.part, self.ball if rest[0] else self.samus)
        elif what == "since":
            c(0x414E50, self.part)
            say(f"since {uc.reg_read(S0):x}")
        elif what == "sounds":
            now["inside"] = self.plays and all(0 <= real_of(word(self.plays + at)) <= 100 for at in (0x70, 0x80))
            uc.reg_write(S0, rest[0])
            c(0x3B7188, self.ai)
            say(f"pursues {byte(self.ai + 0x8E8)} {self.heard(self.ai + 0x8DC)}")
        elif what == "struck":
            uc.mem_write(self.swarm + 0x1C5, bytes([rest[0]]))
            c(0x3B73FC, self.ai, 0)
            say(f"answer {uc.reg_read(guest.R[0])} sleeps {byte(self.swarm + 0x1C5)}")
        elif what in ("moves", "there"):
            m, (how_much, change, asked, *vectors) = self.moves, rest[:18]
            origin, there, way, look, speed = (vectors[i:i + 3] for i in range(0, 15, 3))
            guest.put(m + 0x60, how_much)
            guest.put(m + 0x19C, asked, change, *there)
            guest.put(m + 0x68, *origin)
            guest.put(m + 0x30, *way)
            guest.put(m + 0x48, *look)
            guest.put(m + 0x90, *speed)
            uc.mem_write(m + 0x2D, b"\0")
            which, *given = rest[18:]
            at = room(0x40)
            guest.put(at, *given[:10])
            pointers = [at + 12 * i if what == "there" or which >> i & 1 else 0 for i in range(2)]
            much = at + 36 if what == "there" or which & 4 else 0
            if what == "there":
                guest.put(guest.STACK_TOP - 64, at + 24)
            c(0x381460 if what == "there" else 0x3813C0, m, *pointers, much)
            uc.reg_write(S0, given[10])
            c(0x3814A0, m)
            say(f"to {hexes(floats(3))} much {word(m + 0x60):x} {word(m + 0x1A0):x} {word(m + 0x19C):x} {hexes(three(m + 0x1A4))} {hexes(three(m + 0x30))} {hexes(three(m + 0x48))} {hexes(guest.words(m + 0x90, 4))} {byte(m + 0x2D)}")
        elif what == "hangs":
            refs = [self.refs[name] for name in ("first", "second", "other")] + [0]
            now["on"] = word(refs[rest[0]] + 8) if rest[0] < 3 else 0
            guest.put(self.moves + 0x178, refs[rest[0]])
            uc.reg_write(S0, 0)
            c(0x3815D8, self.moves)
            say(f"on {self.which(now['on'])}")
        elif what == "way":
            n, m = self.way, self.moves
            how, how_much = rest[:2]
            place, way, look, (much,), to, to_look, (to_much,), here, (delta,) = (rest[2:][a:b] for a, b in ((0, 3), (3, 6), (6, 9), (9, 10), (10, 13), (13, 16), (16, 17), (17, 20), (20, 21)))
            uc.mem_write(n + 0x2D, bytes([how & 1]))
            uc.mem_write(n + 0x2401, bytes([bool(how & 2)]))
            now["tag"] = how & 4
            uc.mem_write(self.own_life + 0x51, bytes([2 if how & 8 else 0]))
            guest.put(n + 0x60, self.mode if how & 16 else 0)
            guest.put(self.swarm + 0x148, m)
            guest.put(m + 0x60, how_much)
            uc.mem_write(m + 0x2D, b"\0")
            guest.put(m + 0x1A0, 0, 0, 0, 0)
            guest.put(n + 0x30, *place, *way, *look, much)
            guest.put(self.mode + 0x10, *to, *to_look, to_much)
            for offset, value in zip((0x70, 0x80, 0x90), here):
                guest.put(self.swarm + offset, value)
            uc.reg_write(S0, delta)
            c(0x4306D8, n)
            asked = f" {hexes(three(m + 0x30))} {hexes(three(m + 0x48))} {word(m + 0x19C):x} {hexes(three(m + 0x1A4))}" if byte(m + 0x2D) else ""
            say(f"held {byte(n + 0x2401)} {hexes(guest.words(n + 0x30, 10))} moves{asked}")
        elif what == "nest":
            how, now["amount"], pause, since = rest
            for entity in (self.samus, self.ball):
                guest.put(entity + 0x18C, self.items if how & 1 and entity == self.samus else 0)
            uc.mem_write(self.nest + 0x18, bytes([bool(how & 2)]))
            now["on it"], now["group"] = how & 4, self.group if how & 8 else 0
            guest.put(self.group + 0x9C, pause)
            guest.put(self.nest + 0x9C, self.refs["leeches"] if how & 16 and self.plays == self.samus else 0)
            uc.reg_write(S0, since)
            c(0x430C14, self.nest)
            say(f"may {uc.reg_read(guest.R[0]) & 0xFF} on {byte(self.nest + 0x18)}")
        elif what == "goes_over":
            node = self.nodes["damage"]
            now["on"] = 0
            guest.put(self.swarm + 0x40, 0)
            guest.put(self.swarm + 0x148, self.moves)
            if rest[0] & 1:
                c(0x290E68, node)
            if rest[0] & 2:
                c(0x290D00, node)
                say(f"runs {uc.reg_read(guest.R[0])}")
            if rest[0] & 4:
                c(0x290DF8, node, 5)
            say(f"on {self.which(now['on'])} going {byte(self.swarm + 0x40)}")
        elif what == "emits":
            node, how = self.nodes["emission"], rest[0]
            guest.new_name(node + 0x18, b"swarm" if how & 1 else b"other" if how & 2 else b"")
            if not how & 3:
                guest.put(node + 0x18, word(0x7049EC) + 4)
            uc.mem_write(node + 0x1C, bytes(bool(how & bit) for bit in (4, 8, 16)))
            c(0x290158, node)
            c(0x28FFB0, node)
            runs = uc.reg_read(guest.R[0])
            c(0x28FFFC, node)
            say(f"runs {runs} {uc.reg_read(guest.R[0])}")
        elif what == "asks":
            how, answers = rest[0], []
            guest.put(self.swarm + 0x40, how & 1)
            now["seen"] = how & 2
            guest.put(self.swarm + 0x70, bits(1 if how & 8 else -1), 0, 0, 0, 0, 0, 0, 0, 0)
            uc.mem_write(self.nodes["view"] + 0x1B, bytes([bool(how & 4)]))
            for node, at in (("marked", 0x280D64), ("water", 0x27E0E0), ("view", 0x282FCC)):
                c(at, self.nodes[node])
                answers.append(str(uc.reg_read(guest.R[0]) & 0xFF))
            say("asks " + " ".join(answers))
            guest.put(self.swarm + 0x40, 0)
        p = self.part
        lines = out[:]
        out.clear()
        lines.append(f"leeches {word(p + 0x30)} {byte(p + 0x34)} {byte(p + 0x18)} {int(word(p + 0x38) != 0)} {word(p + 0xB8):x} {word(p + 0xBC):x} {self.heard(p + 0xC0)} {self.heard(p + 0xC8)} {self.heard(p + 0xD0)}")
        lines += [self.of[name].say(name) for name in ("samus", "ball", "own", "old")]
        if self.death:
            lines += [f"death {hexes(self.death.place)}", self.death.say("death")]
        return lines

    def which(self, entity):
        return {self.samus: 0, self.ball: 1, self.other: 2}.get(entity, 3) if entity else 3


def requests(rng):
    """One course: leeches come to her and go, and between that the single parts are asked."""
    a, near, some = rng.choice, lambda size: rng.uniform(-size, size), lambda chance: rng.random() < chance   # noqa: E731
    vector = lambda size: [bits(a((near(size), near(size), 0))) for _ in range(3)]      # noqa: E731
    odd = lambda value: a((value,) * 12 + (0.0, float("nan")))                          # noqa: E731
    time, waters = rng.uniform(0, 500), 0
    for _ in range(45):
        time += rng.uniform(0, 3)
        waters = a((0, 0, 1, 2)) if some(0.25) else waters
        ended = sum(bit for bit in (1, 2, 4, 8) if some(0.15))
        effects = sum(bit for bit, chance in ((1, 0.95), (2, 0.95), (4, 0.9), (8, 0.6), (16, 0.5)) if some(chance))
        at = [bits(a((rng.uniform(1, 99), near(300)))) for _ in range(2)]
        yield "scene", a((0, 0, 0, 1, 1, 2)), waters, bits(time), a((1, 1, 1, 1, 1, 1, 0, 2)), int(some(0.7)), ended, effects, *at, bits(near(50))
        what = a(("begins",) * 2 + ("steps",) * 7 + ("sounds",) * 3 + ("moves", "there", "there", "way", "way", "way", "nest", "nest", "goes_over", "emits", "asks", "changes", "since", "hangs", "struck", "enters", "leaves"))
        if what in ("steps", "sounds"):
            yield what, bits(a((1 / 60, 1 / 30, 0.2, 0.5, 3)))
        elif what in ("changes", "struck"):
            yield what, rng.randrange(2)
        elif what in ("moves", "there"):
            origin, speed, delta = [near(900) for _ in range(3)], [near(2000) for _ in range(3)], a((1 / 60, 1 / 30))
            along = a((0.5, 1, 2, 5, -1))            # the place it is to go is before it or behind it
            there = [o + s * delta * along + a((0, near(9))) for o, s in zip(origin, speed)]
            yield (what, *(bits(odd(rng.uniform(0, 1.2))) for _ in range(1)), bits(odd(a((4, -4, 0.5, -0.5, 0)))), bits(rng.uniform(0, 1)), *map(bits, origin), *map(bits, there), *vector(1), *vector(1), *map(bits, speed),
                   rng.randrange(8), *vector(1), *vector(1), *vector(900), bits(odd(rng.uniform(0, 1))), bits(delta))
        elif what == "hangs":
            yield what, rng.randrange(4)
        elif what == "way":
            here = [near(900) for _ in range(3)]
            to = [each + a((near(900), near(30), near(2), 0)) for each in here] if some(0.9) else here
            how = sum(bit for bit, chance in ((1, 0.95), (2, 0.3), (4, 0.15), (8, 0.1), (16, 0.9)) if some(chance))
            how |= 16 if how & 2 else 0              # the original reads through null as one without a mode is let go
            yield (what, how, bits(rng.uniform(0, 1)), *vector(900), *vector(1), *vector(1), bits(rng.uniform(0, 1)), *map(bits, to), *vector(1), bits(rng.uniform(0, 1)), *map(bits, here), bits(a((1 / 60, 1 / 30))))
        elif what == "nest":
            how = sum(bit for bit, chance in ((1, 0.8), (2, 0.6), (4, 0.95), (8, 0.8), (16, 0.9)) if some(chance))
            yield what, how, bits(a((0, 0, 0, 1))), bits(a((0, 1, 5, 200))), bits(a((-1, -1, 9, 9, 2)))
        elif what in ("goes_over", "emits", "asks"):
            yield what, a((1, 2, 4, 7, 3)) if what == "goes_over" else rng.randrange(32)
        else:
            yield (what,)


def main():
    rng = random.Random("fleech_swarm")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        lines = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            lines.append(its.rstrip("\n"))
        return lines

    count = 0
    for _ in range(600):
        numbers = [rng.choice(((20, 0.5), (15, 0.25), (3, 0.1))), (rng.choice((2000, 500)), rng.choice((4, 1)))]
        begin = [*(bits(each) for pair in numbers for each in pair), rng.randrange(1, 1 << 31)]
        theirs = Original(*begin)
        send("new", *begin)
        state = 0
        for line in requests(rng):
            if theirs.death and line[0] == "scene":  # the part that made it is there, or the original reads through null
                line = (*line[:7], line[7] | 1, *line[8:])
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found[line[0]] += 1
            if wanted != got:
                differs = [f"    {a}\n    {b}" for a, b in zip(wanted, got) if a != b]
                raise SystemExit(f"request {count}, {line}\n  the original's and ours:\n" + "\n".join(differs) + ("" if len(wanted) == len(got) else f"\n  {wanted}\n  {got}"))
            now_is = int(next(each for each in wanted if each.startswith("leeches")).split()[1])
            found[f"from {state} to {now_is}"] += now_is != state
            state = now_is
            for each in wanted:
                words = each.split()
                if words[0] in ("sound", "ends", "hit", "makes", "gives", "dies", "released", "may", "pursues", "asks"):
                    found[" ".join(words[:2] if words[0] in ("sound", "may", "pursues") else words[:1])] += 1
    for each in ("from 0 to 1", "from 1 to 2", "from 2 to 0", "from 1 to 0", "sound relax", "sound pursuit", "sound tear", "sound of_her", "sound death_1", "sound death_2", "sound actors/samus/damage_alarm.wav", "ends", "hit",
                 "makes", "gives", "dies", "released", "may 0", "may 1", "pursues 0", "pursues 1"):
        if found[each] < 20:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items()) if times))


if __name__ == "__main__":
    main()
