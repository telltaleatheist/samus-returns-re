#!/usr/bin/env python3
"""A level's triggers, ours (src/game/world/trigger_component.h) against the original's (0x3D6AC4): what the level says of one (0x3D633C, 0x3D6A6C, 0x321E4C), its shape (0x3D6830, 0x1AD040),
who is in it after a step (0x3238C0, 0x322578, 0x3D63E4, 0x5C0690, 0x323B34, 0x1EE2FC), all going out when it is turned off (0x3213AC) or leaves the scenario (0x3224C4, 0x322AA8, 0x322AF0),
and an entity that leaves the scenario leaving its triggers (0x1B9D10, 0x1C85CC). Three triggers, some with one of two shapes of the level's, and two players, of whom one or none plays.
At the end the original is asked for a trigger for everyone, with the player's collider in the level's space: it finds nobody (docs/triggers.md).

Stood in for: what is set off (0x3239B0, 0x323674, 0x32376C, 0x323D30), conditions (0x3234FC), the edges (0x1F2A60), the look of water (0x1445DC), a collider of the player's by its name
(0x19DEA4) and its being put in place (0x203FCC), and the C library's small letters (0x1048E4). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
from life import bits, byte, guest, out, room, uc, word  # noqa: E402

SAMUS, BALL = b"Samus", b"Morph"
NAN = 0x7FC00000
found = collections.Counter()
w = lambda at: f"{0x7FC00000 if word(at) & 0x7FFFFFFF > 0x7F800000 else word(at):x}"   # noqa: E731   a NaN is one


def said_of(entity):
    return guest.said(entity + 0x3C)


def sets_off(what, at_place):
    def does():
        part, who, place = (guest.arg(i) for i in range(3))
        where = f" {w(place)} {w(place + 4)} {w(place + 8)}" if at_place and place else ""
        return base.say(f"{said_of(word(part + 8))} {what} {said_of(who)}{where}")
    return does


def by_name():
    return word(guest.arg(0) + 0x90) if guest.arg(0) and guest.said(guest.arg(1)) == "Feet" else 0


uc.hook_del(guest.HOOKS.pop(0x1A5654))                              # who plays: the original's own
for at, its in {0x3239B0: sets_off("in", True), 0x323674: sets_off("out", True), 0x32376C: sets_off("stays", False), 0x323D30: sets_off("empty", False),
                0x3234FC: lambda: room(0x114), 0x1F2A60: lambda: 0, 0x1445DC: lambda: 0, 0x19DEA4: by_name, 0x203FCC: lambda: 0,
                0x1048E4: lambda: ord(chr(guest.arg(0)).lower())}.items():
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def a_list(at):
    guest.put(at, 0x6E71F0, 0, 0, 0, guest.ALLOCATOR, 0x13)


def walk(at):
    each = word(at + 8)
    while each:
        yield word(each)
        each = word(each + 4)


def matrix(at, x, y, z=0):
    guest.put(at, bits(1), 0, 0, x, 0, bits(1), 0, y, 0, 0, bits(1), z, 0, 0, 0, bits(1))


def shape(kind, numbers):
    at = room(0x54)
    guest.call({1: 0x1D1A40, 2: 0x1D1B04}[kind], at)
    guest.put(at + 0x44, *numbers)
    return at


class Original:
    def __init__(self):
        guest.begin()
        guest.put(0x7049F8, guest.name(b""))
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(0x76F2C0, 0, 0)                                   # who has all colliders, and who tests shapes: made when first needed
        self.scenario = room(0x54C)
        guest.put(self.scenario, 0x6E0B48)
        for offset in (0x1A8, 0x1C0, 0x1D8, 0x1F0):
            a_list(self.scenario + offset)
        guest.put(self.scenario + 0x2F8, room(4), 1, 1)             # the shapes: a table with one row
        guest.put(self.scenario + 0x4D8, room(0xEC))                # an empty space
        guest.put(guest.GAME + 0x318, self.scenario)
        self.places, self.triggers, self.players = [], [], [0, 0]
        for i in range(3):
            entity, part = self.entity(b"Trigger%d" % i), room(0x1C4)
            guest.call(0x3D6AC4, part)
            guest.put(part + 8, entity)
            guest.put(entity + 0x144, part)
            guest.put(entity + 0x44, room(4), 1)
            guest.put(word(entity + 0x44), part)
            guest.put(entity + 0xF0, self.scenario)
            uc.mem_write(entity + 0x1C4, b"\1")
            self.places.append(entity), self.triggers.append(part)
        for i in range(2):
            self.player(i)

    def entity(self, name):
        at = room(0x1C8)
        a_list(at + 8)
        guest.new_name(at + 0x3C, name)
        matrix(at + 0x64, 0, 0)
        uc.mem_write(at + 0x120, b"\1")
        guest.put(at + 0x124, room(0xC))
        guest.put(word(at + 0x124), 0, 100, at)
        return at

    def player(self, i):
        self.players[i] = at = self.entity((SAMUS, BALL)[i])
        moves = room(0x200)
        guest.put(moves + 8, at)
        guest.put(at + 0x14C, moves)
        guest.put(guest.GAME + 0xF0 + 4 * i, word(at + 0x124))

    def do(self, what, *given):
        if what == "shape":
            name, kind, *numbers = given
            node, row = room(0x14), word(self.scenario + 0x2F8)
            guest.put(node, guest.name(name.encode()), shape(kind, numbers), 0, 0, word(row))
            guest.put(row, node)
        elif what == "plays":
            guest.put(guest.GAME + 0xFC, word(self.players[given[0] - 1] + 0x124) if given[0] else 0)
        elif what in ("body", "feet"):
            who, has, x, y, kind, *numbers = given
            collider = room(0x90)
            guest.call(0x1D279C, collider)
            matrix(collider + 0x34, x, y)
            guest.call(0x1E5470, collider, shape(kind, numbers))
            if what == "body":
                guest.put(word(self.players[who] + 0x14C) + 0x1BC, collider if has else 0)
            else:
                colliders = room(0x94)
                guest.put(colliders + 0x90, collider)
                guest.put(self.players[who] + 0x1A0, colliders if has else 0)
        elif what == "gone":
            handle = word(self.players[given[0]] + 0x124)
            guest.put(handle + 8, 0)
            self.player(given[0])
        elif what in ("leaves", "comes"):
            guest.call(0x1B9D10, self.players[given[0]], self.scenario if what == "comes" else 0)
        elif what == "sounds":
            guest.put(0x79A5D8, *given)
        else:
            i, *given = given
            entity, part = self.places[i], self.triggers[i]
            if what == "place":
                for offset, value in zip((0x70, 0x80, 0x90), given):
                    guest.put(entity + offset, value)
            elif what == "state":
                uc.mem_write(entity + 0x1C4, bytes([given[0] & 1]))
                uc.mem_write(entity + 0x120, bytes([given[0] >> 1 & 1]))
            elif what == "enter":
                guest.call(0x1B9D10, entity, self.scenario if given[0] else 0)
            elif what == "params":
                stream = base.Original.stream(None, given[1])
                guest.call((0x3D633C, 0x3D6A6C)[given[0]], part, stream)
            elif what == "turn":
                kept = byte(part + 0x1BC)                           # the blackboard is left out, as in ours
                uc.mem_write(part + 0x1BC, b"\0")
                guest.call((0x321A80, 0x3218BC)[given[0]], part, 0, room(8))
                uc.mem_write(part + 0x1BC, bytes([kept]))
            elif what == "step":
                guest.call(0x3238C0, part)
            elif what == "touches":
                name, at = room(4), room(12)
                guest.new_name(name, given[0].strip("-").encode())
                guest.put(at, *[bits(7)] * 3)
                if word(part + 0x1C0):                              # without a shape it reads through null, and ours says no
                    guest.call(0x5C0690, part, name, at)
                out.append(f"answers {uc.reg_read(guest.R[0]) if word(part + 0x1C0) else 0} {w(at)} {w(at + 4)} {w(at + 8)}")
        return self.lines()

    def lines(self):
        for i, t in enumerate(self.triggers):
            answer = room(8)
            guest.call(0x321C44, t, 0, answer)
            text = lambda offset: guest.text_at(word(t + offset)).decode()   # noqa: E731
            line = (f"trigger {i} " + "".join(str(byte(t + offset)) for offset in (0x18, 0x170, 0x171, 0x176, 0x174, 0x175, 0x1BC, 0x39)) + f" '{text(0x148)}' '{text(0x15C)}' "
                    f"{word(t + 0x30):x} {word(t + 0x34):x} {byte(answer + 4)} {w(t + 0x10)} {byte(t + 0x194)} {w(t + 0x198)} {w(t + 0x19C)} {w(t + 0x1A0)} '{guest.said(t + 0x144)}' in")
            for each in range(t + 0x44, t + 0x44 + 16 * word(t + 0x40), 16):
                who = word(word(each) + 8)
                line += f" {said_of(who) if who else 'nobody'} {w(each + 4)} {w(each + 8)} {w(each + 12)}"
            if collider := word(t + 0x1C0):
                its = word(collider + 0x74)
                kind = {0x6E74B8: 4, 0x6E7508: 8}[word(its)]
                line += f" shape {kind:x} layers {word(collider + 0x88) & 0xFFFF:x}"
                if kind == 4:
                    line += "".join(f" {w(its + offset)}" for offset in (0x44, 0x48, 0x4C, 0x50))
            out.append(line)
        for each in self.players:
            out.append(" ".join([said_of(each), "in", *map(said_of, walk(each + 8))]))
        out.append(" ".join(["level", *map(said_of, walk(self.scenario + 0x1A8))]))
        done = out[:]
        out.clear()
        return done


NUMBERS = tuple(map(bits, (0, 0, 10, -10, 40, -40, 100, 60.5, -100))) + (NAN,)
SIZES = tuple(map(bits, (100, 100, 200, 50, 400, 1, 0, -30))) + (NAN,)


def params(rng, box):
    a = rng.choice
    text = lambda *of: a(of) + b"\0"   # noqa: E731
    flags = lambda count: bytes(a((0, 1)) for _ in range(count))   # noqa: E731
    data = bytes([a((0, 1, 1, 1))]) + text(b"", b"", b"X.OnEnable") + text(b"", b"X.OnDisable") + b"".join(text(b"", b"X.On") for _ in range(3)) + flags(5)
    more = [bytes([rng.random() < 0.05]), *(flags(1) for _ in range(3)), text(b"none", b"water", b"Water", b"LAVA", b"lava", b"")]
    if not box and rng.random() < 0.15:                             # cut short: nothing is left for the shape
        return data + b"".join(more[:rng.randrange(5)])
    return data + b"".join(more) + (struct.pack("<3I", *(a(SIZES) for _ in range(3))) if box else text(b"LS_A", b"LS_A", b"LS_B", b"LS_None", b""))


def a_body(rng):
    a = rng.choice
    if rng.random() < 0.5:
        x, y = a((10, 20, 35)), a((10, 30, 80))
        return 1, *map(bits, (-x, 0, x, y))
    return 2, 0, bits(40), bits(a((10, 30))), bits(a((5, 20)))


def requests(rng):
    a = rng.choice
    for name in ("LS_A", "LS_B"):
        yield "shape", name, *a_body(rng)
    yield "sounds", *(a((0xFFFFFFFF, 0xFFFFFFFF, 7, 1550)) for _ in range(4))
    for who in (0, 1):
        yield "body", who, int(rng.random() < 0.95), a(NUMBERS), a(NUMBERS), *a_body(rng)
    yield "plays", a((1, 1, 2))
    for i in range(3):
        yield "place", i, a(NUMBERS), a(NUMBERS), a(NUMBERS)
        yield "enter", i, 1
        box = a((0, 1, 1))
        yield "params", i, box, params(rng, box)
    for who in (0, 1):
        yield "comes", who
    for _ in range(25):
        what, i, who = a(("step",) * 14 + ("body",) * 6 + ("plays", "gone", "leaves", "comes", "enter", "turn", "turn", "state", "params", "place", "touches", "touches", "feet")), rng.randrange(3), a((0, 1))
        if what in ("body", "feet"):
            yield what, who, int(rng.random() < 0.95), a(NUMBERS), a(NUMBERS), *a_body(rng)
            for each in range(3):
                yield "step", each
        elif what == "plays":
            yield what, a((0, 1, 1, 2, 2))
        elif what in ("leaves", "comes"):
            yield what, who
        elif what == "gone":                                        # without having left: the next step notices. The original's other ways read through null
            for each in range(3):
                yield "state", each, 3
            yield what, who
            for each in range(3):
                yield "step", each
        elif what in ("enter", "turn"):
            yield what, i, a((0, 1, 1))
        elif what == "state":
            yield what, i, a((0, 1, 3, 3, 3))
        elif what == "params":
            box = a((0, 1))
            yield what, i, box, params(rng, box)
        elif what == "place":
            yield what, i, a(NUMBERS), a(NUMBERS), a(NUMBERS)
        elif what == "touches":
            for each in range(3):
                yield what, each, a(("-", "Feet", "Hand"))
        else:
            yield what, i


def for_everyone():
    """The original's alone: she stands in a trigger that is for everyone, and her collider is in the level's space on a layer that counts."""
    theirs = Original()
    theirs.do("body", 0, 1, 0, 0, 1, *map(bits, (-10, 0, 10, 50)))
    theirs.do("plays", 1)
    theirs.do("enter", 0, 1)
    theirs.do("params", 0, 1, b"\1" + bytes(5) + bytes(5) + bytes([0]) + bytes(3) + b"none\0" + struct.pack("<3f", 100, 100, 100))
    if not any("in Samus" in line for line in theirs.do("step", 0)):
        raise SystemExit("she isn't in the trigger that is for the player")
    space, group, part = word(theirs.scenario + 0x4D8), room(0x24), room(0x94)
    collider = word(word(theirs.players[0] + 0x14C) + 0x1BC)
    guest.put(part, 0x6D3360)                                       # a CCollisionComponent
    guest.put(part + 8, theirs.players[0])
    guest.put(collider + 8, part)
    uc.mem_write(collider + 0x88, struct.pack("<H", 0x10))
    uc.mem_write(collider + 0x8A, b"\1")
    guest.put(space + 0x58, 1, 1)
    guest.put(space + 0x5C, guest.name(b"all"), 0xFFFF, 0)
    room_of_one = room(4)
    guest.put(room_of_one, collider)
    guest.put(space + 0x68, room_of_one, 1, 1)
    met = []
    hook = uc.hook_add(guest.UC_HOOK_CODE, lambda *_: met.append(1), begin=0x6BA654, end=0x6BA654)
    uc.mem_write(theirs.triggers[0] + 0x176, b"\1")
    said = theirs.do("step", 0)
    uc.hook_del(hook)
    if not met or not any("out Samus" in line for line in said):
        raise SystemExit(f"a trigger for everyone: touched {len(met)} times, {said}")


def main():
    rng = random.Random("triggers")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else each.hex() if isinstance(each, bytes) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for run in range(600):
        theirs = Original()
        send("new")
        asked = []
        for line in requests(rng):
            asked.append(line)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(each.split(" ")[1] for each in wanted if each.startswith("Trigger"))
            found.update(["touch" for each in wanted if each.startswith("answers 1")])
            found.update(["gone" for each in wanted if "nobody" in each])
            if wanted != got:
                differs = next(i for i in range(max(len(wanted), len(got))) if wanted[i:i + 1] != got[i:i + 1])
                raise SystemExit(f"run {run}, request {count}: {line}\n  original {wanted[differs:differs + 2]}\n  ours     {got[differs:differs + 2]}\n  after {asked[-6:]}")
    for each in ("in", "out", "stays", "empty", "touch", "gone"):
        if found[each] < 40:
            raise SystemExit(f"hardly any case of {each}: {found}")
    for_everyone()
    print(f"{count} requests alike: {dict(found)}")


if __name__ == "__main__":
    main()
