#!/usr/bin/env python3
"""The part of a creature that freezes, ours (src/game/world/frozen_component.h) against the original's (0x2F37F0): what a hit does to it (0x2F3530, 0x2F2BB4, 0x2F0000), its states
(0x2F35DC, 0x2F02A0, 0x2EF960, 0x2EFBB0), its step (0x2F3328 with 0x2F083C, 0x2F0C88, 0x2F0EC4, 0x2F2DAC, 0x2F3114), how long it stays frozen (0x2EED24), and how its movement turns it
(0x2BC654, 0x34E0F8). With it three nodes of behavior trees: one that asks for it (0x29D688), and those that start an action and wait for it (0x27C14C, 0x27BD3C, 0x280D88). Each request comes to a part whose fields were drawn; after it all that the part keeps is compared, with what plays, the movement, the model's trembling and the angles.
How it looks, too (src/game/world/frozen_look.cpp): the colors of its model's three materials, and where its two models of ice are and how large (in the states and the step, and 0x2F0504, 0x2F0AE8, 0x2F0A9C, 0x2F019C, 0x2EFEDC, 0x2EFB20).

The original's own, too: what an action's nodes say of it (0x5B3498, 0x1D8414, 0x19E888, 0x5B37F8, 0x1E1F48, 0x1C8804, 0x1D8444, 0x5B3E6C) and how a part is switched (0x17F5A0). Stood in for: the action's
tags (0x1ED38C, 0x5B33F8), the start of an action (0x1E1FF8), whether there is one (0x203F64), what its file says of one (0x1BBCD4), the nodes by a name (0x1D77CC), the time of a node (0x1F2420),
the turn of an entity (0x1D7200), the colliders by the action (0x35F810), the next random number (0x103580), and that it goes (0x1D71EC). So is what the look goes to: a model of ice is
made (0x154C14, 0x155628), its file (0x1B17B8), the scene that it comes into and goes from (0x19B1B4, 0x19B120), whether it is on and shown (0x173314, 0x17334C), its place, angles and size (0x1733B0, 0x173384, 0x57D368), the joint for it (0x19DFBC), the materials' colors (0x57D2A8, 0x586048, 0x5E0D98). How one comes and goes (0x2F0148, 0x2EF6D8) is the original's own. Not compared: the effects (0x26A488, 0x2EF5EC, which `fx_component` runs, 0x1BD000, 0x1A058C), which
`frozen_in_play` looks at. The pieces that it goes to (0x26D768) are only asked for: `pieces` has them. Not covered: an action that
a value names (0x5A5F88), and one that a tag names. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
import sounds_noted  # noqa: E402
from branches import Branches  # noqa: E402
from life import bits, byte, guest, out, room, uc, word  # noqa: E402

S = [getattr(guest.arm, f"UC_ARM_REG_S{i}") for i in range(3)]
NAMES = {0x748D30: b"weapons/ice_explode_01.wav", 0x748D34: b"weapons/ice_explode_02.wav", 0x708230: b"", 0x707D40: b"Action", 0x708560: b"Ignore Freeze", 0x708334: b"Freeze In Frame", 0x708354: b"FullBody", 0x708348: b"frozen", 0x708F18: b"unfreeze", 0x7088BC: b"metroid", 0x748D58: b"Fall After Frozen",
         0x7082BC: b"fall", 0x7081F8: b"DROP", 0x768654: b"left", 0x768658: b"right", 0x76865C: b"water", 0x768660: b""}
CREATURES = ("chuteleech", "drivel", "drivelstronger", "gawron", "glowfly", "glowflypuzzle", "gravitt", "gravittadamant", "gullugg", "gulluggstronger", "gulluggelectric", "halzyn", "hornoad",
             "hornoadstronger", "metroid", "moheek", "moheekwall", "moto", "motostronger", "ramulken", "ramulkenstronger", "rockicicle", "tsumuri", "tsumurialternative", "moheekgreen", "Hornoad")
NUMBERS = 0x78F31C + 0x38
ON, OFF, AIR, NOTHING, ENDS, ALLOWS, ROOM = (guest.RETURN + at for at in (0x910, 0x920, 0x930, 0x940, 0x950, 0x960, 0x970))
now, found = {"drew": 0}, collections.Counter()
say = base.say


UPDATES = random.Random("updates")


def starts():
    assert uc.reg_read(S[0]) == bits(-1)
    return say(f"starts '{guest.said(guest.arg(1))}' {guest.arg(2):x} {guest.arg(3) - (guest.arg(3) >> 31 << 32)}", int("Refuses" not in base.tags))


def draws():
    now["drew"] += 1
    return now["first"]


def turns():
    guest.put(guest.arg(0) + 0xA4, *guest.words(guest.arg(1), 3))
    guest.put(guest.arg(0) + 0xBC, 3)                 # its matrix isn't the one for them
    return 0


def time_of_node():
    """No further than the action's end; without events there is nothing more to it."""
    play, seconds = guest.arg(0), uc.reg_read(S[0])
    if action := word(play + 0x28):
        real = lambda its: struct.unpack("<f", struct.pack("<I", its))[0]          # noqa: E731
        guest.put(play + 0x10, word(action + 0x10) if real(word(action + 0x10)) < real(seconds) else seconds)
        frames = real(word(play + 0x10)) * 30
        frame = 0 if math.isnan(frames) else round(frames) if abs(frames - round(frames)) < 0.001 else int(frames)
        guest.put(play + 0x14, frame & 0xFFFFFFFF)
    assert guest.arg(1) == 0 and guest.arg(2) == 1
    return 0


def unit(value):
    """As 0x19921C leaves a color's number."""
    real = struct.unpack("<f", struct.pack("<I", value))[0]
    return 0 if real <= 0 else 0x3F800000 if value - (value >> 31 << 32) >= 0x3F800000 else value


MATERIALS = ("body", "Extra", "eyes")
ons = {}                                             # whether each model of ice is on and shown
looks = {}                                           # the three colors of each material; and of each model of ice where it is, its angle and its size


PASSES = 5
in_passes = {}                                       # the models of ice, by the number of their pass
passes = random.Random("passes")


def made():
    model = guest.arg(0)
    guest.put(model + 4, 0x1009F001)
    guest.put(model + 0x10, now["of models"])
    looks[model] = [0, 0, 0, 0, bits(1)]
    ons[model] = [0, 0]
    return model


def enters():
    scene, model, number = (guest.arg(i) for i in range(3))
    assert scene == now["scene"]
    if model and number < PASSES:
        in_passes.setdefault(number, set()).add(model)
    return 0


def goes():
    scene, model, number = (guest.arg(i) for i in range(3))
    assert scene == now["scene"]
    in_passes[number].remove(model)
    return 0


def switches(which):
    def its():
        ons[guest.arg(0)][which] = guest.arg(1)
        return 0
    return its


def of_ice(at, count, first=0):
    def its():
        """As the scene's things take their places: what is off by next to nothing stays."""
        old, new = looks[guest.arg(0)][at:at + count], guest.words(guest.arg(1) + first, count)
        if any(abs(a - b) > 0.001 for a, b in zip(struct.unpack(f"<{count}f", struct.pack(f"<{count}I", *old)), struct.unpack(f"<{count}f", struct.pack(f"<{count}I", *new)))):
            looks[guest.arg(0)][at:at + count] = new
        return 0
    return its


def joint():
    if not now["joint"] or not guest.arg(0):
        return 0
    assert guest.said(guest.arg(1)) == "DC_Ice"
    guest.put(guest.arg(2), *(bits(its) for its in (0.6, -0.8, 0, 10, 0.8, 0.6, 0, 20, 0, 0, 1, 30)))
    return 1


def pieces():
    stack = uc.reg_read(guest.arm.UC_ARM_REG_SP)
    return say(" ".join([f"pieces {guest.said(guest.arg(2))} {guest.arg(3)}", *(f"{each:x}" for at in (stack, stack + 4) for each in guest.words(word(at), 3))]))


def set_all():
    for each in MATERIALS:
        looks[each][guest.arg(1)] = [unit(its) for its in guest.words(guest.arg(2), 4)]
    return 0


def set_one():
    if (name := guest.said(guest.arg(1))) in MATERIALS:
        looks[name][guest.arg(2)] = [unit(its) for its in guest.words(guest.arg(3), 4)]
    return 0


def get_one():
    if (name := guest.said(guest.arg(1))) in MATERIALS:
        guest.put(guest.arg(3), *looks[name][guest.arg(2)])
    return 0


STANDS = {0x154C14: made, 0x19B1B4: enters, 0x19B120: goes, 0x173314: switches(0), 0x17334C: switches(1), 0x1B17B8: lambda: int(guest.said(guest.arg(1)) != "broken"),
          0x26D768: pieces, 0x1733B0: of_ice(0, 3), 0x173384: of_ice(3, 1, 8), 0x57D368: of_ice(4, 1), 0x57D2A8: set_all, 0x586048: set_one, 0x5E0D98: get_one, 0x19DFBC: joint} | {each: lambda: 0 for each in (0x26A488, 0x2EF5EC, 0x1A058C, 0x1A3BEC, NOTHING, 0x307608, 0x155628, 0x154C7C, 0x18FDA0)} | {
    0x1BD000: lambda: 1, 0x1ED38C: lambda: int(guest.said(guest.arg(1)) in base.tags), 0x5B33F8: lambda: now["empty"] if guest.said(guest.arg(1)) in base.tags else 0, 0x1E1FF8: starts, 0x203F64: lambda: int(guest.said(guest.arg(1)) in now["actions"]),
    0x1BBCD4: lambda: now["thaws"] if guest.said(guest.arg(2)) in now["actions"] else 0, 0x1D77CC: lambda: now["named"], 0x1F2420: time_of_node, 0x1D7200: turns,
    0x35F810: lambda: say("colliders"), 0x103580: draws, ON: lambda: say("moves"), OFF: lambda: say("stops"), AIR: lambda: say("falls"), ROOM: lambda: guest.allocate(guest.arg(1)), ENDS: lambda: now["ends"], ALLOWS: lambda: now["allows"]}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
sounds_noted.listen()


class Original:
    def __init__(self):
        guest.begin()
        for at, text in NAMES.items():
            guest.new_name(at, text)
        uc.mem_write(guest.GAME, bytes(0x1C00))
        self.part, self.entity, self.settings, self.moves, self.life, self.model, self.animation, self.tree, self.ai, self.minds, self.other = (
            room(size) for size in (0xA0, 0x1C8, 0xB8, 0x420, 0xC0, 0x340, 0x140, 0x150, 0x900, 0xA0, 0x1C8))
        guest.call(0x2F37F0, self.part)
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x28, self.settings)
        guest.put(self.part + 0x6C, self.settings)
        held = room(0x1B4)
        guest.put(self.model + 0x30, held)
        guest.put(held + 0xF0, held)
        in_passes.clear()
        now["of models"], now["scene"], things = room(0x4C), room(0x220), room(0x40)
        guest.put(now["of models"] + 0x48, NOTHING)
        guest.put(now["scene"] + 0x210, things)
        guest.put(0x76F360, now["scene"])
        guest.put(0x76F2D8, now["scene"])
        allocator, its = room(4), room(0x24)
        guest.put(allocator, its)
        guest.put(its + 0x20, ROOM)
        guest.put(things + 4, allocator)
        guest.put(things + 0x10, room(4 * 64), 64, 64)
        self.creature, self.how_it_moves, table, minds_table = room(0x120), room(0x100), room(0x170), room(0x170)
        guest.put(self.entity + 0x5C, self.creature)
        guest.put(self.moves, table, 0, self.entity)
        guest.put(self.moves + 0x3E0, self.how_it_moves)
        guest.put(table + 0x58, ON, OFF)
        guest.put(table + 0x88, AIR)
        self.table = table
        guest.put(self.ai, minds_table)
        guest.put(minds_table + 0x138, NOTHING)
        guest.put(self.ai + 0x28, self.minds)
        guest.put(self.life + 8, self.entity)
        guest.put(self.animation + 0x30, self.tree)
        self.nodes, self.plays, all_nodes, now["named"], now["thaws"] = [room(0xA0), room(0xA0)], [room(0xF8), room(0xF8)], room(8), room(0x1C), room(0xF8)
        guest.put(all_nodes, *self.nodes)
        guest.put(self.tree + 0xB4, all_nodes, 2)
        guest.put(now["named"], all_nodes, 2)
        guest.put(self.entity + 0xB0, *[bits(1)] * 3, 3)
        for at, its in ((0x70, 3), (0x80, 4), (0x90, 5)):
            guest.put(self.entity + at, bits(its))
        for node in self.nodes:
            guest.new_name(node + 0x94, b"")
        guest.put(self.entity + 0x1B4, self.part)
        self.node, now["empty"], now["ends"], now["allows"], self.ends = room(0x34), room(0x50), room(4), room(4), room(0x60)
        guest.put(self.ends + 0x4C, ENDS, ALLOWS)

    def do(self, what, *given):
        part, entity = self.part, self.entity
        now["drew"] = 0
        uc.mem_write(entity + 0x40, b"\0")
        if what == "new":
            name, restores, absorbs, pieces, thaws, keeps, shakes_for, shakes_by, *numbers, scale, first, second, extra = given[:-20]
            guest.new_name(self.creature + 0x38, name.encode())
            uc.mem_write(part + 0x38, bytes([restores]))
            uc.mem_write(self.settings + 0x30, bytes([absorbs, pieces, thaws]))
            uc.mem_write(self.settings + 0x58, bytes([keeps]))
            guest.put(self.settings + 0x5C, shakes_for, shakes_by)
            guest.put(NUMBERS, *numbers)
            for at in (0x44, 0x50):
                guest.new_name(self.settings + at, b"DC_Ice")
            for at, each in ((0x34, first), (0x38, second), (0x40, first), (0x4C, second), (0x64, extra)):
                guest.new_name(self.settings + at, each.encode()) if each != "-" else guest.put(self.settings + at, word(0x7049EC) + 4)
            guest.put(self.settings + 0x48, scale), guest.put(self.settings + 0x54, scale)
            guest.put(self.settings + 0x68, *given[-20:])
            looks.clear(), looks.update({each: [[bits(0.5)] * 4 for _ in range(3)] for each in MATERIALS})
        elif what == "around":
            how, x, y, turned, shakes, *rest = given
            base.tags.clear(), base.tags.update(each.replace("~", " ") for each in rest[:rest.index(".")])
            rest = rest[rest.index(".") + 1:]
            now["actions"], (seconds, *nodes) = rest[:rest.index(".")], rest[rest.index(".") + 1:]
            guest.put(now["thaws"] + 0x10, seconds)
            for offset, bit, its in ((0x15C, 1, self.animation), (0x148, 2, self.moves), (0x12C, 32, self.life), (0x1A0, 128, 1), (0x160, 256, self.model)):
                guest.put(entity + offset, its if how & bit else 0)
            guest.put(entity + 0x158, self.moves if how & 18 == 18 else 0)
            guest.put(entity + 0x16C, self.ai)
            guest.put(self.table + 0x12C, 0x34E0F8 if how & 8 else 0x2BC654)
            uc.mem_write(self.moves + 0x81, bytes([how >> 2 & 1]))
            uc.mem_write(self.moves + 0x18, bytes([how >> 14 & 1]))
            uc.mem_write(self.life + 0x51, bytes([1 + (how >> 6 & 1)]))
            uc.mem_write(entity + 0x1C4, bytes([how >> 9 & 1]))
            uc.mem_write(entity + 0x120, bytes([how >> 10 & 1]))
            guest.put(entity + 0x60, how >> 15 & 1)
            guest.put(self.model + 0x34, (how >> 17 & 3) - 1 & 0xFFFFFFFF)
            now["joint"] = how >> 16 & 1
            uc.mem_write(part + 0x18, bytes([how >> 11 & 1]))
            uc.mem_write(self.how_it_moves + 0xDD, bytes([how >> 12 & 1]))
            uc.mem_write(self.minds + 0x99, bytes([how >> 12 & 2]))
            guest.put(entity + 0xA4, x, y, turned, 0x3F800000, 0x3F800000, 0x3F800000, 3)
            guest.put(self.model + 0x44, shakes, 0, bits(5))
            for node, plays, (runs, name, kind, length, time, asked) in zip(self.nodes, self.plays, (nodes[:6], nodes[6:])):
                uc.mem_write(node + 0x10, bytes([runs]))
                uc.mem_write(plays + 4, bytes([kind]))
                guest.put(plays + 0x10, length)
                guest.new_name(plays + 0x20, name.strip("-").encode())
                guest.put(node + 0x60, bits(7))
                guest.put(node + 0x6C, time, 11 + self.nodes.index(node))
                guest.put(node + 0x84, plays if name != "-" else 0)
                guest.new_name(node + 0x94, asked.strip("-").encode())
        elif what == "poke":
            state, since, charged, *seconds = given
            uc.mem_write(part + 0x44, bytes([state]))
            guest.put(part + 0x48, since)
            uc.mem_write(part + 0x68, bytes([charged]))
            guest.put(part + 0x5C, *seconds)
        elif what == "hit":
            hit = room(0x80)
            guest.put(hit + 4, given[0], self.other if given[2] else 0)
            guest.put(hit + 0x64, given[1])
            answer = self.slot(0x80, hit)
            out.append(f"answers {answer} {word(hit + 4):x} {byte(hit + 0x1C)} {byte(hit + 0xE)} {byte(hit + 0xF)}")
        elif what == "frozen?":
            guest.put(self.node + 0xC, entity)
            guest.call(0x29D688, self.node)
            out.append(f"holds {uc.reg_read(guest.R[0])}")
        elif what in ("sets", "ends"):
            place, forced, waits, if_frozen, goes_on, updates, action, *rest = given
            node, sets = self.node, what == "sets"
            uc.mem_write(node, bytes(0x34))
            guest.put(node, 0x6E12E4 if sets else self.ends, 0, 0, entity)
            guest.put(self.animation + 0x128, place)
            if sets:
                guest.new_name(node + 0x18, action.strip("-").encode())
                guest.new_name(node + 0x1C, b"")
                uc.mem_write(node + 0x20, bytes([forced, updates, waits, if_frozen]))
                guest.put(node + 0x24, *rest, 0xFFFFFFFF)
                uc.mem_write(node + 0x31, bytes([goes_on]))
                guest.call(0x27C14C, node)
            else:
                guest.new_name(now["ends"], action.strip("-").encode())
                guest.new_name(now["allows"], rest[0].strip("-").encode())
                uc.mem_write(node + 0x18, bytes([forced, waits, if_frozen, 0, goes_on]))
            for _ in range(2):
                guest.call(0x27BD3C if sets else 0x280D88, node)
                out.append(f"runs {uc.reg_read(guest.R[0])}")
            out.append(f"node {byte(node + (0x30 if sets else 0x1B))} {struct.unpack('<i', uc.mem_read(node + 0x2C, 4))[0] if sets else -1}")
        elif what == "flash":
            uc.reg_write(S[0], given[0])
            guest.call(0x2F019C, part)
        elif what == "step":
            uc.reg_write(S[0], given[0])
            self.slot(0x54)
        else:
            self.slot({"off": 0x5C, "renew": 0x34, "begins": 0x2C, "away": 0x38}[what])
        w = lambda at: f"{word(at):x}"            # noqa: E731
        out.append(f"drew {now['drew']} gone {byte(entity + 0x40)}")
        out.append(f"part {byte(part + 0x44)} {w(part + 0x48)} {w(part + 0x5C)} {w(part + 0x60)} {w(part + 0x64)} {byte(part + 0x68)} '{guest.said(part + 0x3C)}' {w(part + 0x40)}")
        m = self.model
        out.append(f"around {byte(self.moves + 0x18)} {byte(self.moves + 0x81)} {w(entity + 0xA4)} {w(entity + 0xA8)} {w(entity + 0xAC)} model {w(m + 0x44)} {w(m + 0x48)} {w(m + 0x4C)}")
        out.append(f"look {w(part + 0x94)} {w(part + 0x90)} " + " ".join(f"{each:x}" for each in guest.words(part + 0x70, 8) + tuple(its for name in MATERIALS for color in looks[name] for its in color)))
        for slot in (0x4C, 0x50):
            its = word(part + slot)
            out.append("ice " + " ".join(f"{each:x}" for each in (*looks[its], *ons[its])) if its else "no ice")
        out.append("passes " + " ".join(str(len(in_passes.get(number, ()))) for number in range(PASSES)))
        out.append("nodes " + " ".join(f"{w(node + 0x60)} {w(node + 0x6C)}" for node in self.nodes))
        done = out + sounds_noted.said()
        out.clear()
        return done

    def slot(self, offset, *arguments):
        guest.call(word(word(self.part) + offset), self.part, *arguments)
        return uc.reg_read(guest.R[0])


NEVER = {0x2EF704: "0x2F0148 asks for none where there is one", (0x2EF770, 0x2EF78C): "there is always room for one", 0x2EF7A8: "it has looked for the empty name before",
         (0x2EF7C8, 0x2EF7E4): "the files' keeper is there from the start", (0x2EF834, 0x2EF83C): "the scene's table has its places from the start", 0x2EF874: "there is always room for its row"}

KINDS = (0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x1000, 0x2000, 0x4000, 0x8000, 0x400000, 0x1000000)
TAGS = ("Ignore~Freeze", "Freeze~In~Frame", "Fall~After~Frozen", "Refuses", "Ends")


def requests(rng, fresh):
    a, f = rng.choice, lambda *values: bits(rng.choice(values))
    odd = lambda *values: math.nan if rng.random() < 0.04 else a(values)          # noqa: E731
    if fresh:
        yield ("new", a(CREATURES), *(a((0, 1)) for _ in range(5)), f(0.33, 0.33, 0.33, 0, 1, math.nan), f(3, 3, 3, 0, math.nan), *(bits(rng.choice((0.5, 1, 1.5, 3, 10, rng.random()))) for _ in range(77)), f(1.2, 1, 2.5, math.nan), a(('one', 'one', 'one', 'broken', '-')), a(('two', 'two', '-')), a(('Extra', 'Extra', 'none', '-')), *(bits(odd(0, 1, 0.25, 0.7, -0.5, 1.5, rng.random())) for _ in range(20)))
    how = sum(1 << i for i in range(17) if rng.random() < {6: 0.15, 9: 0.95, 10: 0.5, 11: 0.95, 15: 0.9}.get(i, 0.6))
    how |= 0x100 | passes.randrange(4) << 17                                      # which pass it is in, too
    how |= 3                                                                      # the original reads the animation and, where it falls, the movement through null
    tags = {each for each in TAGS if rng.random() < {"I": 0.05, "R": 0.3}.get(each[0], 0.45)} | {"Disable~Colliders"}
    actions = {each for each in ("unfreeze", "fall", "frozen") if rng.random() < 0.6}
    nodes = []
    for _ in range(2):
        length = a((0.5, 1, 1.25))
        name = a(("unfreeze", "unfreeze", "frozen", "walk", "walk", "walk1", "leftwalk2", "rightwalk", "-"))
        nodes += [int(rng.random() < 0.7), name, a((0, 0, 1, 2)), bits(length), bits(odd(length, length, 0.25)), a((name, name, "walk", "-"))]
    yield "around", how, f(0, 0.25), f(1.5, -1.5, 0), f(0, 0, 0.5), bits(odd(0, -1, 0.2)), *sorted(tags), ".", *sorted(actions), ".", f(0.5, 1), *nodes
    charged, plain, thaw = odd(10, 3, 1), odd(1.5, 0.75, 2), odd(0, 0.5, 1)
    ends = [0, charged - plain, plain - thaw, plain - 0.33, plain, 1.5 - thaw]
    yield "poke", a((0, 0, 1, 2, 3, 5, 5, 6, 7)), bits(odd(*(end + near for end in ends for near in (0, -0.02, 0.02, -0.5)))), a((0, 1)), bits(thaw), bits(charged), bits(plain)
    for _ in range(3):
        what = a(("hit", "hit", "hit", "step", "step", "step", "step", "off", "renew", "begins", "flash", "flash", "away", "frozen?", "sets", "sets", "ends", "ends"))
        if what == "hit":
            kinds = {a(KINDS) for _ in range(a((1, 1, 2)))} | ({2} if rng.random() < 0.5 else set()) | ({0x400} if rng.random() < 0.3 else set()) | ({0x80} if rng.random() < 0.2 else set())
            yield what, bits(odd(25, 100, 0)), sum(kinds), int(rng.random() < 0.85)
        elif what == "step":
            yield what, f(1 / 30, 1 / 60, 0.02, 0)
        elif what == "flash":
            yield what, f(0.1, 0.05, 0.02, 0, math.nan)
        elif what in ("sets", "ends"):
            yield (what, a((0, 1, 2, 4)), *(int(rng.random() < odds) for odds in (0.5, 0.8, 0.5, 0.5)), UPDATES.randrange(2), a(("walk", "walk", "walk1", "frozen", "unfreeze", "-")),
                   *(a(((0xFFFFFFFF, 0xFFFFFFFF), (0xFFFFFFFF, 0xFFFFFFFF), (1, 2), (1, 1), (0, 9), (3, 0xFFFFFFFF))) if what == "sets" else (a(("-", "Ends")),)))
        else:
            yield (what,)


def main():
    rng = random.Random("frozen")
    ways = Branches(uc, (0x2F0148, 0x2F0148 + 84), (0x2EF6D8, 0x2EF6D8 + 648))
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count, now["first"] = 0, int(send("first")[0])
    for _ in range(500):
        theirs, state = Original(), "0"
        for line in (each for turn in range(5) for each in requests(rng, turn == 0)):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            before, state = state, next(each.split(" ")[1] for each in wanted if each.startswith("part"))
            found.update([line[0]] + [" ".join(each.split(" ")[:2]) for each in wanted if each[:4] in ("star", "answ", "coll", "fall", "move", "stop", "hold")])
            if line[0] in ("sets", "ends"):
                found.update(f"{line[0]} {each}" for each in wanted if each[:4] == "runs")
            if line[0] in ("hit", "step"):
                found[f"{line[0]} from {before} to {state}"] += 1
            found["shakes"] += "model 3ea8f5c3" in " ".join(wanted)
            found["flashes"] += any(each.startswith("look 3") for each in wanted)
            found["at the joint"] += any(each.startswith("ice 41200000 41a00000") for each in wanted)
            found["where it is"] += any(each.startswith("ice 40400000 40800000") for each in wanted)
            found["both kinds of ice"] += sum(each.startswith("ice") for each in wanted) == 2
            found.update(" ".join(each.split(" ")[:2]) for each in wanted if each.startswith(("sound ", "stops 3")))
            found["gone"] += "drew 1 gone 1" in wanted
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for each in ("starts 'frozen'", "starts 'unfreeze'", "starts 'fall'", "starts 'walk'", "holds 0", "holds 1", "sets runs 2", "sets runs 5", "sets runs 6", "ends runs 2", "ends runs 5", "ends runs 6", "answers 0", "answers 1", "answers 7", "colliders", "falls", "moves", "stops", "shakes", "gone", "hit from 0 to 2",
                 "hit from 0 to 3", "hit from 0 to 5", "hit from 0 to 6", "hit from 0 to 7", "hit from 3 to 3", "step from 1 to 0", "step from 1 to 1", "step from 2 to 1", "step from 2 to 2",
                 "step from 3 to 2", "step from 3 to 3", "step from 5 to 0", "step from 5 to 5", "step from 6 to 5", "step from 6 to 6", "step from 7 to 0", "step from 7 to 7", "flashes", "at the joint", "where it is", "both kinds of ice",
                 "sound generic/ice_unfreeze_02.wav", "sound weapons/ice_explode_02.wav", "stops 3dcccccd"):
        if found[each] < 10:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike, {found['hit']} hits, {found['step']} steps, {ways.check(20, NEVER)} conditions of the ice either way")


if __name__ == "__main__":
    main()
