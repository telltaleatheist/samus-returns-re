#!/usr/bin/env python3
"""A spawn group and its points, ours (src/game/world/spawn_group.h, spawn_point.h) against the original's: what a level's list tells them (0x387700, 0x38A608 with
0x3872A8), the group's step (0x388BC0 with 0x387514), its beginning and end (0x1E2240 with 0x38747C, 0x3875CC), its being turned on (0x388D24), Samus coming in and going out (0x3881E0 with 0x387E98), what else belongs to the creatures then (0x386B64, 0x387E58), as she does when the group is turned off (0x3881D8), which points make something then (0x1F35C8, 0x2041A0),
whether one may (0x389D90), what is noted of it (0x20F708, 0x216BC4) and of a death (0x38A35C, 0x386C7C), what is kept of groups and points on the blackboard (0x3871F4,
0x388D04 with 0x387FE0, 0x1F37B8, 0x388768, 0x38B2CC, 0x389D00), and what is asked and set by name (0x388D64, 0x38B35C). The fields that the code compares are drawn, their
borders among them.
Apart from these: which groups the level notes as ones of Metroids (0x3872A8 with 0x59DB00, 0x59DBEC and 0x2A3CC4), and that a group asks for the actor files of its points as it enters
the level (0x387FA8 with 0x38B050) and gives them back as it leaves (0x3885B4 with 0x38B1C0). Which files are there is made up, and how often each is in use is counted here (0x18451C, 0x162FC8).

Stood in for: making the creature itself (0x204514: here only an entity, which 0x20F708 is then told of), the store of entities (0x1C86B0: it has none, so
0x3300CC isn't asked), whether there is a player (0x1A5654: no) and so whether her collider touches the area (0x1F3480), the level's shapes (0x59DA4C: none, so a group
has no area and the two of a point, 0x38A128 and 0x38AC48, aren't made), whether there is room (points here never ask), which
of the blackboard's sections is the level's (0x1ED424, 0x1C5428: there is one), the entity of a name (0x1C5E0C), the removal itself (0x1D71EC), a call that the two classes don't know
(0x249A14), and who else hears of it (0x203D84, 0x213FA4: nobody). What the last death in an arena does
(0x2A417C) does nothing. A point has no script, so the function of a point (+0x54) isn't called.
tests/world/spawns_in_play_probe.cpp has most of these.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import itertools
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sub_areas as guest  # noqa: E402
from sub_areas import uc, word  # noqa: E402

S0, PC = guest.arm.UC_ARM_REG_S0, guest.arm.UC_ARM_REG_PC
SEED, TELLS = 0x101000, 0x50000000
STREAM, STREAM_SIZE = 0x14, 0x18              # in a stream: its bytes, and how many
out, found = [], collections.Counter()
bits = lambda value: struct.unpack("<I", struct.pack("<f", value))[0]          # noqa: E731
byte = lambda at: uc.mem_read(at, 1)[0]                                         # noqa: E731
signed = lambda at: struct.unpack("<i", uc.mem_read(at, 4))[0]                  # noqa: E731


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def handle_of(entity):
    if entity not in handles:
        handles[entity] = room(12)
        guest.put(handles[entity], 0, 1000, entity)
    return handles[entity]


def used(more):
    name = guest.said(guest.arg(1))
    if name not in THERE:
        return 0
    group.users[name] += more
    return 1


def turned():
    uc.mem_write(guest.arg(0) + 0x1C4, bytes([guest.arg(1)]))
    return 0


def entity_named():
    return next((word(each + 8) for each in group.points if word(word(each + 8) + 0x3C) == word(guest.arg(1))), 0)


def part_of():
    if guest.arg(1) == word(0x20F864):             # its script
        return 0
    return next((each for each in (group.part, *group.points) if word(each + 8) == guest.arg(0)), 0)


handles = {}
THERE = ("hornoad", "zeta", "gamma")               # the actor files that there are
METROIDS = {"alpha": 0x707DAC, "alphaevolved": 0x707DB0, "alphanewborn": 0x707DB4, "gamma": 0x7083AC, "gammaevolved": 0x7083B0, "zeta": 0x708FC4, "zetaevolved": 0x708FC8, "omega": 0x7089BC,
            "omegaevolved": 0x7089C0, "queen": 0x708B40, "metroid": 0x7088BC}
for each in (0x1D1240, 0x1D1318, 0x1B3180):             # texts out of a stream, and names that go: here the original's own, or nothing
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x1B3180: lambda: guest.arg(0), 0x19E928: lambda: room(guest.arg(0)), 0x1BEDB4: lambda: room(guest.arg(0)), 0x30490C: lambda: 0,
                0x249974: lambda: 0, 0x59DA4C: lambda: 0, 0x18451C: lambda: used(1), 0x162FC8: lambda: used(-1), 0x15103C: lambda: 0, 0x151084: lambda: 0, 0x1A5654: lambda: 0, 0x1C86B0: lambda: 0, 0x203D84: lambda: 0, 0x213FA4: lambda: 0,
                0x20A154: lambda: guest.SCENARIO, 0x1BB540: lambda: group.entity if guest.said(guest.arg(1)) == "group" else 0,
                0x1E9878: part_of, 0x1C5E0C: entity_named, 0x249A14: lambda: 2, 0x2A417C: lambda: 0,
                0x1D71EC: lambda: gone.append(f"goes {group.creatures.index(guest.arg(0))}") or 0, 0x1EB828: lambda: guest.arg(0), 0x1EEBD4: lambda: handle_of(guest.arg(0)),
                0x1B9B64: turned, 0x1035B8: lambda: uc.mem_write(guest.arg(0), b"\0") or 0}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


# In place of 0x204514: a new entity, of which 0x20F708 is told by a few instructions of our own.
def make(*_):
    point = guest.arg(0)
    creature = room(0x1C8)
    guest.new_name(creature + 0x3C, b"creature")
    guest.put(creature + 0x12C, life := room(0xC0))
    uc.mem_write(life + 0x51, b"\1")
    group.creatures.append(creature)
    guest.put(point + 0x94, word(point + 0x94) + 1 & 0xFFFFFFFF)
    made.append(creature)
    uc.reg_write(guest.R[1], creature)
    uc.reg_write(PC, TELLS)


DIES = TELLS + 0x800                           # in place of a life's +0x88, which has it die
guest.CALLED[DIES] = lambda: gone.append(f"dies {group.creatures.index(word(guest.arg(0) + 8))} {guest.arg(1)} {guest.arg(2)}") or 0
uc.mem_map(TELLS, 0x1000)                      # push {r4-r6, lr}; r4 = r0; r5 = r1; call 0x20F708; r0 = r5; pop {r4-r6, pc}
guest.put(TELLS, 0xE92D4070, 0xE1A04000, 0xE1A05001, 0xE59FC008, 0xE12FFF3C, 0xE1A00005, 0xE8BD8070, 0x20F708)
uc.hook_add(guest.UC_HOOK_CODE, make, begin=0x204514, end=0x204514)
guest.HOOKS[DIES] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=DIES, end=DIES)
made, gone = [], []
# What the two are called by, each in the global that the original has its name in.
POINT_CALLS = {"MaxToGenerate": 0x708878, "NumGenerated": 0x70899C, "CharClass": 0x707FE0, "RenderDebug": 0x708BA0, "StartAnimation": 0x708DCC, "SpawnOnFloor": 0x708D78,
               "OnBeforeGenerate": 0x7089FC, "OnEntityGenerated": 0x708A28, "GenerateEntity": 0x7083BC}
GROUP_CALLS = {"Enable": 0x708234, "Disable": 0x7081A4, "Reset": 0x708BA8, "OnBeforeGenerateEntity": 0x708A00, "OnEntityGenerated": 0x708A28, "OnEnable": 0x708A10,
               "OnDisable": 0x708A08, "OnMaxSimultaneous": 0x708A38, "OnMaxGenerated": 0x708A34, "OnEntityDead": 0x708A24, "OnEntityDamaged": 0x708A20, "OnAllEntitiesDead": 0x7089F0,
               "IsGenerator": 0x7086A8, "IsAutoenabled": 0x708690, "IsAutomanaged": 0x708694, "IsInfinite": 0x7086AC, "MaxToGenerate": 0x708878, "NumGenerated": 0x70899C,
               "MaxSimultaneous": 0x708868, "GenerateEvery": 0x7083C0, "AddTriggeredAction": 0x707D6C, "SetAmmoCharclasses": 0x708C90}
NUMBERS = {"MaxToGenerate", "NumGenerated", "MaxSimultaneous", "GenerateEvery"}
FLAGS = {"IsGenerator", "IsAutoenabled", "IsAutomanaged", "IsInfinite", "SpawnOnFloor"}


class Original:
    def new(self, seed, settings):
        global group
        group = self
        guest.begin()
        handles.clear(), made.clear()
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x318, guest.SCENARIO)
        guest.new_name(word(0x38B878), b"")        # the empty name that a point begins with
        for each, at in (POINT_CALLS | GROUP_CALLS | METROIDS).items():
            guest.new_name(at, each.encode())
        uc.mem_write(guest.SECTION, bytes(0x60))                     # the blackboard's, empty
        for its_list in (4, 0x1C):                                   # the values, and their names
            guest.put(guest.SECTION + its_list + 0xC, 10, 0x0F01, guest.ALLOCATOR)
        guest.call(0x1D13D4, guest.SECTION + 0x34)
        guest.call(SEED | 1, seed)
        self.part, self.points, self.creatures, self.things, self.users = 0, [], [], [], collections.Counter()
        uc.mem_write(guest.SCENARIO + 0x54, bytes(0x20))
        guest.put(guest.SCENARIO + 0x54, guest.SCENARIO, 0, 0, 0, 10, 0x0F01, guest.ALLOCATOR)       # its arenas
        guest.put(0x76F260, guest.SCENARIO)                                                          # the store of actor files, which is never looked into
        for at in (0x288, 0x2B8):                                                                    # its groups of Metroids, and the points that are in
            guest.put(guest.SCENARIO + at, 0, 0, 0, 0, guest.ALLOCATOR, 0x13)
        self.entity = self.one(b"group", 0x1D8, 0x389598)
        self.part = self.last
        guest.call(0x387700, self.part, self.stream(settings))
        guest.call(0x3871F4, self.part)

    def kept(self):
        names = {guest.hash_of(text): text.decode() for text in guest.ids}
        for at in guest.rows(guest.SECTION + 4, 12):
            its_hash, offset, kind = guest.words(at, 3)
            value = word(guest.SECTION + 0x34 + STREAM) + offset
            yield f"kept {names[its_hash]} {byte(value) if kind & 0xFF == 0x62 else signed(value)}"

    def called(self, function, part, name, sets, data):
        at = room(0x34)
        guest.new_name(at + 4, name.encode())
        guest.call(0x1D13D4, at + 8)
        if data:
            uc.mem_write(filled := room(len(data)), data)
            uc.mem_write(guest.STACK_TOP - 64, bytes(16))
            guest.call(0x1D1378, at + 8, filled, len(data), 1)
        uc.mem_write(at + 0x30, bytes([sets]))
        guest.call(function, part, at)
        size = word(at + 8 + STREAM_SIZE)
        return f"{uc.reg_read(guest.R[0]) & 0xFF} {uc.mem_read(word(at + 8 + STREAM), size).hex() if size else ''}"

    def one(self, name, size, constructor):
        entity, self.last = room(0x1C8), room(size)
        guest.new_name(entity + 0x3C, name)
        guest.put(entity + 0x60, guest.SCENARIO)
        guest.put(entity + 0x5C, its := room(0x120))       # its actor file
        guest.new_name(its + 0x38, b"spawnpoint")
        uc.mem_write(entity + 0x1C4, b"\1")
        guest.call(constructor, self.last)
        guest.put(self.last + 8, entity)
        return entity

    def stream(self, data):
        at = room(0x24)
        guest.call(0x1D13D4, at)
        uc.mem_write(filled := room(len(data)), data)
        uc.mem_write(guest.STACK_TOP - 64, bytes(16))
        guest.call(0x1D1378, at, filled, len(data), 1)
        guest.call(0x1D1240, at, 0, 0)
        return at

    def started(self):
        at = room(0x18)                            # the list that it notes the names in
        guest.put(at, 0, 0, 0, 0, guest.ALLOCATOR, 0x13)
        return at

    def do(self, what, *given):
        made.clear(), gone.clear()
        answer = None
        if what == "new":
            self.new(*given)
        elif what == "point":
            self.one(given[0].encode(), 0x9C, 0x38B738)
            self.points.append(self.last)
            guest.call(0x38A608, self.last, self.stream(given[1]))
        elif what == "another":                       # a group that is there before, of Metroids
            self.one(given[0].encode(), 0x1D8, 0x389598)
            guest.new_name((its := self.last) + 0xC8, given[1].encode())
            self.one(b"its point", 0x9C, 0x38B738)
            guest.call(0x3872A8, its, self.last, guest.new_name(room(4), b"queen"))
        elif what == "enters":
            guest.call(0x387FA8, self.part, guest.SCENARIO)
        elif what == "leaves":
            guest.call(0x3885B4, self.part, guest.SCENARIO)
        elif what == "poke":
            for offset, value in zip((0x78, 0x7D, 0xC4, 0x94, 0x98, 0xA0, 0xA8, 0xB4, 0xBC), given):
                uc.mem_write(self.part + offset, bytes([value]) if offset in (0x78, 0x7D, 0xC4) else struct.pack("<I", value))
            guest.put(guest.GAME + 0x1860, given[9])
        elif what == "poke_point":
            point = self.points[given[0]]
            uc.mem_write(point + 0x18, bytes([given[1]]))
            uc.mem_write(word(point + 8) + 0x1C4, bytes([given[2]]))
            uc.mem_write(point + 0x90, bytes([given[3]]))
            guest.put(point + 0x94, given[4])
        elif what == "step":
            uc.reg_write(S0, given[0])
            guest.call(0x388BC0, self.part)
        elif what == "begin":
            guest.call(0x1E2240, self.part, self.started()) if given[0] else guest.call(0x38747C, self.part)      # as scripts ask for it
        elif what == "turned_on":
            guest.call(0x388D24, self.part)
        elif what == "comes_in":
            guest.call(0x3881E0, self.part, 1)
        elif what == "goes_out":
            guest.call(0x3881E0, self.part, 0)
        elif what == "turned_off":
            guest.call(0x3881D8, self.part)
        elif what == "end":
            guest.call(0x3875CC, self.part)
        elif what == "begin_play":
            guest.call(0x388D04, self.part)
        elif what == "turn":
            guest.call(0x38B2CC if given[1] else 0x389D00, self.points[given[0]])
        elif what == "dies" and (theirs := [each for each in self.creatures if each not in self.things]):
            creature = theirs[given[0] % len(theirs)]
            uc.mem_write(word(creature + 0x12C) + 0x51, b"\2")
            guest.call(0x38A35C, next(each for each in self.points if word(word(each + 8) + 0x3C) == word(creature + 0xE0)), creature)
        elif what == "belongs":                        # a thing of theirs, with a life or none
            self.creatures.append(thing := room(0x1C8))
            self.things.append(thing)
            guest.new_name(thing + 0x3C, b"creature")
            if given[0]:
                guest.put(thing + 0x12C, life := room(0xC0))
                guest.put(life, kind := room(0xC0))
                guest.put(kind + 0x88, DIES)
                guest.put(life + 8, thing)
                uc.mem_write(life + 0x51, bytes([given[0]]))
            guest.call(0x386B64, self.part, thing)
        elif what == "call":
            answer = self.called(0x388D64, self.part, *given)
        elif what == "call_point":
            answer = self.called(0x38B35C, self.points[given[0]], *given[1:])
        elif what == "may_make":
            uc.reg_write(S0, given[1])
            guest.call(0x389D90, self.points[given[0]])
            answer = uc.reg_read(guest.R[0]) & 0xFF
        said = [f"made by {guest.said(each + 0xE0)}" for each in made] + sorted(gone, key=lambda each: each[:4]) + sorted(self.kept())
        if answer is not None:
            said.append(f"answers {answer}")
        said += [f"in use {name} {self.users[name]}" for name in THERE]
        row = word(guest.SCENARIO + 0x290)
        while row:
            said.append(f"of Metroids {guest.said(word(word(row) + 8) + 0x3C)}")
            row = word(row + 4)
        for arena in guest.rows(guest.SCENARIO + 0x58, 0x38):
            said.append(f"arena '{guest.said(arena)}'" + "".join(" " + guest.said(word(word(word(each) + 8) + 8) + 0x3C) for each in guest.rows(arena + 4, 4)))
        g, points = self.part, word(self.part + 0x30)
        x, i, b = lambda at: f"{word(at):x}", signed, byte
        said.append(" ".join(map(str, ("group", *(b(g + at) for at in (0x78, 0x79, 0x7A, 0x7B, 0x7C, 0x7D)), *(x(g + at) for at in (0x94, 0x98, 0x9C, 0xA0)),
                                       *(i(g + at) for at in (0xA4, 0xA8, 0xAC, 0xB0, 0xB4)), b(g + 0xB8), i(g + 0xBC), b(g + 0xC4), f"'{guest.said(g + 0xC8)}'", i(g + 0x4C)))))
        for p in (word(points + 4 * n) for n in range(word(g + 0x34))):
            said.append(f"point {guest.said(word(p + 8) + 0x3C)} {guest.said(p + 0x30)} '{guest.said(p + 0x3C)}' '{guest.text_at(word(p + 0x54)).decode()}' {b(p + 0x68)} {b(p + 0x69)} "
                        f"{x(p + 0x6C)} {i(p + 0x70)} '{guest.said(p + 0x84)}' {b(p + 0x88)} {guest.said(p + 0x8C)} {b(p + 0x90)} {i(p + 0x94)} {b(word(p + 8) + 0x1C4)}")
        return said


LEAST = 0x34000000
PAUSES = tuple(map(bits, (0, 0, 0, 1, 1, 10))) + (LEAST - 1, LEAST, LEAST + 1, 0x80000000, bits(-1))
TIMES = tuple(map(bits, (0, 0, 0.5, 1, 1 - 1 / 60, 10, 20, -1)))
FEW = (0, 0, 0, 1, 1, 2, 3, 0xFFFFFFFF)


def requests(rng):
    a = rng.choice
    text = lambda *all: b"".join(each.encode() + b"\0" for each in all)         # noqa: E731
    parts = [struct.pack("<BBIII", a((0, 1)), a((0, 0, 0, 1)), a(FEW), a(FEW), a(PAUSES)) + text(*[""] * 9), bytes([a((0, 0, 1))]), bytes([a((0, 1, 1))]), text(a(("", "a shape"))),
             struct.pack("<6f", *[0.0] * 6), b"\1", bytes(8), struct.pack("<I", a(FEW)), text(a(("", "arena"))), bytes([a((0, 1))])]
    parts[3] = text("a shape")
    yield "new", rng.randrange(1 << 31), b"".join(parts[:a((len(parts), len(parts), len(parts), rng.randrange(4, len(parts))))])
    count = a((0, 1, 2, 3, 4, 7))
    alone = [rng.random() < 0.1 for _ in range(count)]                         # without a group; the original reads through null when what one made has died
    for each in range(count):
        parts = [text("none" if alone[each] else "group", a(("", "hornoad", "moheek")), a(("", "relax")), "", a(("", "Scenario.OnIt"))) + bytes([a((0, 1))]), b"\0",
                 struct.pack("<II", a(TIMES), a((0xFFFFFFFF, 0xFFFFFFFF, 0, 1, 2))), text(""), text(""), bytes([a((0, 1, 1, 1)), a((0, 0, 1))]), text(a(("", "a route")))]
        yield "point", f"point{each}", b"".join(parts[:a((len(parts), len(parts), rng.randrange(1, len(parts))))])
    yield ("begin_play",)
    for _ in range(5):
        yield ("poke", a((0, 1, 1)), a((0, 0, 0, 1)), a((0, 0, 1)), a(TIMES), a(TIMES), a(TIMES + (bits(-1),) * 3), *(a((0, 0, 1, 2, 3)) for _ in range(2)), a((0, 0, 1, 0xFFFFFFFF)),
               a(tuple(map(bits, (0, 1, 5, 10, 11, 30)))))
        for each in range(count):
            if rng.random() < 0.6:
                yield "poke_point", each, a((0, 1, 1, 1, 1)), a((0, 1, 1, 1, 1)), 0 if alone[each] else a((0, 1)), a((0, 0, 1, 2))
        for _ in range(6):
            what = a(("step", "step", "step", "begin", "comes_in", "comes_in", "goes_out", "belongs", "turned_off", "turned_on", "turned_on", "turned_on", "end", "may_make", "dies", "dies", "turn", "call", "call_point", "begin_play"))
            if what == "step":
                yield what, a(tuple(map(bits, (1 / 60, 1 / 30, 1))))
            elif what == "may_make" and count:
                yield what, rng.randrange(count), a(TIMES)
            elif what == "turn" and count:
                yield what, rng.randrange(count), a((0, 1, 1))
            elif what == "begin":
                yield what, a((0, 1))
            elif what == "belongs":
                yield what, a((0, 1, 1, 2))
            elif what == "dies":
                yield what, rng.randrange(8)
            elif what == "call" or what == "call_point" and count:
                each = rng.randrange(max(count, 1))
                name, sets = a((*(GROUP_CALLS if what == "call" else POINT_CALLS), "Unknown")), a((0, 1))
                sets |= name == "CharClass"        # the one that a part of any class answers
                data = struct.pack("<I", a(FEW)) if name in NUMBERS else bytes([a((0, 1))]) if name in FLAGS else text("OnIt", "") if name != "AddTriggeredAction" else b""
                if what == "call_point" and name == "GenerateEntity" and alone[each]:   # the original reads through null
                    continue
                yield what, *(() if what == "call" else (each,)), name, sets, data if sets and (name not in (NUMBERS | FLAGS) - {"SpawnOnFloor"} or rng.random() < 0.9) or name == "SetAmmoCharclasses" else b""
            elif what not in ("may_make", "turn", "call_point"):
                yield (what,)


def of_metroids(rng):
    """Another sequence: a group whose points make Metroids, and what it asks for as it enters and leaves."""
    a = rng.choice
    text = lambda *all: b"".join(each.encode() + b"\0" for each in all)         # noqa: E731
    yield "new", rng.randrange(1 << 31), bytes(2) + bytes(12) + text(*[""] * 9) + b"\0\0" + text("a shape") + bytes(24) + b"\1" + bytes(12) + text(a(("", "one", "two"))) + b"\0"
    for each in range(a((0, 0, 1, 2))):
        yield "another", f"other{each}", a(("none", "one", "two"))
    inside = 0
    for each in range(rng.randrange(1, 12)):
        what = a(("point", "point", "enters", "leaves"))
        if what == "point" and not inside:                                       # all of them are there before it enters
            yield what, f"point{each}", text("group", a(("", "hornoad", "moheek", "zeta", "zeta", "gamma", *METROIDS)), "", "", "") + bytes(2)
        elif what == "enters":
            inside += 1
            yield (what,)
        elif what == "leaves" and inside:                                        # never more often than it entered: docs/fixes.md
            inside -= 1
            yield (what,)


def main():
    rng, others = random.Random("spawns"), random.Random("of Metroids")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else each.hex() if isinstance(each, bytes) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    theirs, count = Original(), 0
    for _ in range(1200):
        for line in itertools.chain(requests(rng), of_metroids(others)):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found["a thing dies"] += any(each[:4] == "dies" for each in wanted)
            found["goes"] += any(each[:4] == "goes" for each in wanted)
            found["kept"] += any(each[:4] == "kept" and "_deaths" in each for each in wanted)
            found["two of Metroids"] += sum(each[:11] == "of Metroids" for each in wanted) > 1
            found["an arena"] += any(each[:5] == "arena" for each in wanted)
            found[line[0], any(each[:6] == "in use" and each[-1] > "0" for each in wanted)] += 1
            found[line[0], sum(each[:4] == "made" for each in wanted), "answers 1" in wanted] += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in (("step", 0, False), ("step", 1, False), ("step", 3, False), ("begin", 1, False), ("turned_on", 1, False), ("turned_on", 0, False), ("comes_in", 1, False), ("comes_in", 3, False),
                 ("may_make", 0, True), ("may_make", 0, False), ("dies", 0, False), ("call_point", 1, False), "goes", "a thing dies", "kept", "two of Metroids", "an arena", ("enters", True), ("leaves", True), ("leaves", False)):
        if found[case] < 10:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {sum(times * case[1] for case, times in found.items() if len(case) == 3)} creatures made")


if __name__ == "__main__":
    main()
