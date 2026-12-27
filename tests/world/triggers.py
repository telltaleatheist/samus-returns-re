#!/usr/bin/env python3
"""A level's triggers, ours (src/game/world/trigger_component.h) against the original's (0x3D6AC4): what the level says of one (0x3D633C, 0x3D6A6C, 0x321E4C), its shape (0x3D6830, 0x1AD040),
who is in it after a step (0x3238C0, 0x322578, 0x3D63E4, 0x5C0690, 0x323B34, 0x1EE2FC), all going out when it is turned off (0x3213AC) or leaves the scenario (0x3224C4, 0x322AA8, 0x322AF0),
an entity that leaves the scenario leaving its triggers (0x1B9D10, 0x1C85CC), and one player taking the other's place in them (0x1F2918). Three triggers, some with one of two shapes of the level's, and two players, of whom one or none plays.
At the end the original is asked for a trigger for everyone, with the player's collider in the level's space: it finds nobody (docs/triggers.md).

With them what water does: the count of the player's waters and of what slows them (0x3239B0, 0x323674, 0x32376C), the actions for water and the splashes (0x252EDC, 0x15C97C, 0x354294, 0x186814),
whether the chest and the ears are under (0x253ACC, 0x253290), and which sound is asked for (0x3217C8); the sound itself is stood in for (0x51D560, 0x1B1A58, 0x1CFED0, 0x365C6C, 0x365CE8), and firing
the splash (effects_noted.py). The players' trees have no nodes here; samus_walks.py plays the actions for water.

"areas": some of the three are areas of music (0x3557F4, 0x355780) or of a sound (0x355CD0, 0x355BC4, 0x35599C) instead, with all that they are given drawn. Compared is what each asks
for; the music (0x1B5CB0, 0x172CA4) and the sounds themselves (0x1B1CA8, 0x1E490C) are stood in for, and each sound asked for begins.

Stood in for: the text "WATER" (0x1445DC), a collider of the player's by its name
(0x19DEA4) and its being put in place (0x203FCC), and the C library's small letters (0x1048E4). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import effects_noted  # noqa: E402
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


COLLIDERS = {"Feet": 0x90, "Chest Collider": 0xA0, "Listener": 0xA4}
BALLS_CLASS = 0xBA11
sound = [0xFFFFFFFF, 0xFFFFFFFF]                                    # which was asked for last: the room's, and the filter


def by_name():
    at = COLLIDERS.get(guest.said(guest.arg(1)))
    return word(guest.arg(0) + at) if guest.arg(0) and at else 0


def sounds(which, says):
    def does():
        sound[which] = says()
        return 0
    return does


def amount():
    """0x1C895C, of the Gravity Suit."""
    if guest.said(guest.arg(1)) != "ITEM_GRAVITY_SUIT":
        raise SystemExit("another item is asked for")
    uc.reg_write(guest.arm.UC_ARM_REG_S0, word(guest.arg(0)))
    return 0


board, made, SECTION = {}, [0], 7                                              # the level's part of the blackboard, by name


def keeps():
    if word(guest.arg(1)) != SECTION:
        raise SystemExit("another section of the blackboard is written")
    board[guest.said(guest.arg(2))] = byte(guest.arg(3))
    return 0


def make_section():
    rows, at = room(12 * len(board) + 12), room(0x100)
    for i, each in enumerate(board):
        guest.put(rows + 12 * i, guest.hash_of(each.encode()), i, ord("b"))
    guest.put(at + 4, rows, len(board))
    uc.mem_write(at + 0x34, bytes(uc.mem_read(base.Original.stream(None, bytes(board.values())), 0x24)))
    made[0] = at


uc.hook_del(guest.HOOKS.pop(0x1A5654))                              # who plays: the original's own
def told():
    """0x203D84: a script's function, its format and what it is given."""
    line, rest = f"script {guest.text_at(guest.arg(1)).decode()}", [guest.arg(3), *guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 4)]
    for letter, value in zip(guest.text_at(guest.arg(2)).decode(), rest):
        line += {"s": lambda: f" '{guest.text_at(value).decode()}'", "b": lambda: f" {value & 0xFF}", "v": lambda: f" {w(value)} {w(value + 4)} {w(value + 8)}"}[letter]()
    # The scripts that ours has: X.OnA, but not X.OnNone. A trigger's own are called with the scenario before them.
    table, _, function = line.split(" ")[1].partition(".")
    return base.say(line) if table in ("X", "scenario") and function in ("On", "OnEnable", "OnDisable", "OnA", "OnB") else 0


def text_of(text):
    at = room(16)
    uc.mem_write(at, text + b"\0")
    return at


def own():
    """0x20F0F0: a function of the entity's own script."""
    script, function = guest.text_at(word(guest.arg(0) + 0x5C)).decode(), guest.text_at(guest.arg(1)).decode()
    line, rest = f"script {script}.{function} of {said_of(word(guest.arg(0) + 8))}", [guest.arg(3), *guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 4)]
    for letter, value in zip(guest.text_at(guest.arg(2)).decode(), rest):
        line += {"s": lambda: f" '{guest.text_at(value).decode()}'", "b": lambda: f" {value & 0xFF}", "v": lambda: f" {w(value)} {w(value + 4)} {w(value + 8)}"}[letter]()
    return base.say(line, 1) if script == "Own" and function != "OnAllExit" else 0


def acts():
    condition = guest.arg(0) - 0x3C
    trigger = next(t for t in Original.now.triggers if condition in [each for each in walk(t + 0x1A4)])
    return base.say(f"{said_of(word(trigger + 8))} acts {guest.text_at(word(condition)).decode()} {said_of(guest.arg(1))}")


for at, its in {**{each: sets_off("in", True) for each in (0x3239B0, 0x3557F4, 0x355CD0)}, **{each: sets_off("out", True) for each in (0x323674, 0x355780, 0x355BC4)}, 0x32376C: sets_off("stays", False), 0x323D30: sets_off("empty", False)}.items():
    uc.hook_add(guest.UC_HOOK_CODE, lambda *_, its=its: its(), begin=at, end=at)
for at, its in {0x203D84: told, 0x202CF0: acts, 0x20F0F0: own, 0x1DB19C: keeps, 0x1ED424: lambda: SECTION, 0x1C5428: lambda: made[0], 0x1035B8: lambda: uc.mem_write(guest.arg(0), guest.text_at(guest.arg(2)) + b"\0") or 0,
                0x51D560: sounds(1, lambda: guest.arg(1)), 0x1B1A58: sounds(0, lambda: guest.arg(1)), 0x1CFED0: sounds(0, lambda: 0xFFFFFFFF), 0x365C6C: lambda: 0, 0x365CE8: lambda: 0, 0x1C895C: amount,
                0x1EB828: lambda: int(guest.arg(0) == Original.now.scenario or guest.arg(1) == BALLS_CLASS and guest.arg(0) == word(Original.now.players[1] + 0x148)), 0x1A8F44: lambda: BALLS_CLASS,
                0x19E888: lambda: 0, 0x1445DC: lambda: 0, 0x19DEA4: by_name, 0x203FCC: lambda: 0,
                0x1048E4: lambda: ord(chr(guest.arg(0)).lower())}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


effects_noted.listen()
real = lambda register: bits(struct.unpack("<f", struct.pack("<I", uc.reg_read(register)))[0])   # noqa: E731
FLOATS = [getattr(guest.arm, f"UC_ARM_REG_S{i}") for i in range(5)]
asked, handles = [], {}                                             # what areas asked for, and each handle's number and name
music = ["", 0]


def hexed(value):
    return f"{NAN if value & 0x7FFFFFFF > 0x7F800000 else value:x}"


def sound_begins():
    """0x1B1CA8: the volume, how near and how far, the pitch and the fade; its answer's place, the manager, 0, the name; the place, whether it repeats."""
    place, repeats = guest.words(uc.reg_read(guest.arm.UC_ARM_REG_SP), 2)
    its = room(8)
    guest.put(its, 1, len(handles) + 1)
    handles[its] = guest.said(guest.arg(3))
    asked.append(f"begins {handles[its]} {w(place)} {w(place + 4)} {w(place + 8)} " + " ".join(hexed(uc.reg_read(each)) for each in FLOATS) + f" {repeats & 0xFF}")
    guest.put(its, its)
    guest.put(guest.arg(0), its, len(handles))
    return guest.arg(0)


def sound_ends():
    asked.append(f"ends {handles[guest.arg(1)]} {hexed(uc.reg_read(FLOATS[0]))}")
    return 1


def music_begins():
    if text := guest.text_at(word(guest.arg(1))).decode():
        music[:] = text, word(uc.reg_read(guest.arm.UC_ARM_REG_SP))
    return 1


def music_ends():
    music[:] = "", 0
    return 0


for at, its in {0x1B1CA8: sound_begins, 0x1E490C: sound_ends, 0x1B5CB0: music_begins, 0x172CA4: music_ends}.items():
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


PLAIN, SOUND, MUSIC = 0, 1, 2


class Original:
    def __init__(self, kinds=(PLAIN,) * 3):
        self.kinds = kinds
        asked.clear(), handles.clear(), board.clear()
        music[:] = "", 0
        guest.begin()
        Original.now = self
        for at, text in CALLS.items():
            guest.put(at, guest.name(text))
        for at, text in ((0x758AA8, b"actors/characters/samus/fx/watersplash.bcptl"), (0x758AAC, b"actors/characters/samus/fx/waterexit.bcptl")):
            guest.new_name(at, text)
        sound[:] = 0xFFFFFFFF, 0xFFFFFFFF
        guest.put(word(0x3218B8), room(0x1F8))                      # the surroundings, the crossing and the shared effects
        guest.put(word(0x2530F8), room(0x1C8))
        guest.put(word(0x253118), room(0x100))
        uc.mem_write(guest.GAME, bytes(0x1C00))
        uc.mem_write(guest.GAME + 0x12E, b"\1")
        guest.put(0x76F2C8, 1)                                      # the music and the sounds are there
        guest.put(0x76F340, 1)
        guest.put(0x76F2C0, 0, 0)                                   # who has all colliders, and who tests shapes: made when first needed
        self.scenario = room(0x54C)
        guest.put(self.scenario, 0x6E0B48)
        for offset in (0x1A8, 0x1C0, 0x1D8, 0x1F0):
            a_list(self.scenario + offset)
        guest.put(self.scenario + 0x2F8, room(4), 1, 1)             # the shapes: a table with one row
        guest.put(self.scenario + 0x4D8, room(0xEC))                # an empty space
        guest.new_name(self.scenario + 0xC, b"scenario")
        guest.put(guest.GAME + 0x318, self.scenario)
        self.places, self.triggers, self.players, self.plays, self.colliders = [], [], [0, 0], [0, 0], [0, 0]
        for i in range(3):
            entity, part = self.entity(b"Trigger%d" % i), room(0x1F0)
            guest.call(0x355878 if kinds[i] == MUSIC else 0x3D6AC4, part)
            if kinds[i] == SOUND:                                   # as 0x3558EC has it
                guest.put(part, 0x6D2ED8)
                guest.put(part + 0x1C4, *[bits(1)] * 4, *[word(0x7049EC) + 4] * 3, 0, 0)
            guest.put(part + 8, entity)
            guest.put(entity + 0x140, room(0x70), part)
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
        self.plays[i], self.colliders[i] = plays, _ = room(0x140), room(0x100)
        guest.put(plays + 0x30, room(0x150))
        guest.put(at + 0x15C, plays if i else 0)
        guest.put(at + 0x11C, bits(1))
        moves, kind, state = room(0xBE4), room(0x120), room(0xC)
        table = 0x6CDC74 if i == 0 else room(0x160)
        if i:
            guest.put(table + 0x15C, 0x1EB9F8)
        guest.put(state + 8, 1)
        guest.put(moves + 0x7A8, state)
        guest.put(moves, table)
        guest.put(moves + 8, at)
        guest.put(at + 0x148, moves, moves)
        guest.put(at + 0x140, room(0x70))
        guest.new_name(kind + 0x38, (SAMUS, BALL)[i])
        guest.put(at + 0x5C, kind)
        guest.put(guest.GAME + 0xF0 + 4 * i, word(at + 0x124))

    def do(self, what, *given):
        if what == "shape":
            name, kind, *numbers = given
            node, row = room(0x14), word(self.scenario + 0x2F8)
            guest.put(node, guest.name(name.encode()), shape(kind, numbers), 0, 0, word(row))
            guest.put(row, node)
        elif what == "plays":
            guest.put(guest.GAME + 0xFC, word(self.players[given[0] - 1] + 0x124) if given[0] else 0)
        elif what == "over":                                        # that one plays now, and is in all triggers that the other was in, as at 0x1E1048
            to, before = self.players[given[0]], self.players[1 - given[0]]
            guest.put(guest.GAME + 0xFC, word(to + 0x124))
            for trigger in list(walk(before + 8)):
                guest.call(0x1F2918, word(trigger + 0x144), to, before)
                out.append(f"{said_of(trigger)} over")
            guest.call(0x1F2A60, to)
        elif what == "suit":
            who, has, much = given
            bag = room(4)
            guest.put(bag, much)
            guest.put(self.players[who] + 0x18C, bag if has else 0)
        elif what == "speed":
            guest.put(word(self.players[given[0]] + 0x148) + 0x94, given[1])
            guest.put(self.players[given[0]] + 0x11C, given[2])
        elif what == "crossing":
            guest.put(word(word(0x2530F8)) + 8, given[0])
        elif what in ("body", "feet", "chest", "ears"):
            who, has, x, y, kind, *numbers = given
            collider = room(0x90)
            guest.call(0x1D279C, collider)
            matrix(collider + 0x34, x, y)
            guest.call(0x1E5470, collider, shape(kind, numbers))
            if what == "body":
                guest.put(word(self.players[who] + 0x14C) + 0x1BC, collider if has else 0)
            else:
                at = {"feet": 0x90, "chest": 0xA0, "ears": 0xA4}[what]
                guest.put(self.colliders[who] + at, collider if has or what == "feet" else 0)
                if what == "feet":
                    guest.put(self.players[who] + 0x1A0, self.colliders[who] if has else 0)
        elif what == "gone":
            handle = word(self.players[given[0]] + 0x124)
            guest.put(handle + 8, 0)
            self.player(given[0])
        elif what in ("leaves", "comes"):
            guest.call(0x1B9D10, self.players[given[0]], self.scenario if what == "comes" else 0)
        elif what == "goes":
            who, *numbers = given
            at = self.players[who]
            guest.put(word(at + 0x148) + 0x68, *numbers[:3])
            for offset, value in zip((0x70, 0x80, 0x90), numbers[3:6]):
                guest.put(at + offset, value)
            guest.put(at + 0xCC, *numbers[6:])
        elif what == "hangs":
            guest.put(word(word(self.players[0] + 0x148) + 0x7A8) + 8, 3 if given[0] & 1 else 1)
            guest.put(self.players[0] + 0x15C, self.plays[0] if given[0] & 2 else 0)
        elif what == "scripted":
            who, has = given
            its = (self.players + self.places)[who]
            guest.put(its + 0x140, script := room(0x70) if has else 0)
            if has:
                guest.put(script + 8, its)
                guest.put(script + 0x5C, (0, 0, text_of(b"Own"), text_of(b"Gone"))[has])
        elif what == "time":
            guest.put(guest.GAME + 0x1860, given[0])
        elif what == "sounds":
            guest.put(0x79A5D8, *given)
        else:
            i, *given = given
            entity, part = self.places[i], self.triggers[i]
            if what == "area":
                names, numbers = given[0].split(), given[1:]
                guest.put(part + 0x1C4, *numbers[:4])
                if self.kinds[i] == SOUND:
                    for offset, name in zip((0x1D4, 0x1D8, 0x1DC), names):
                        guest.put(part + offset, word(0x7049EC) + 4) if name == "-" else guest.new_name(part + offset, name.encode())
                else:
                    guest.put(part + 0x1D4, *numbers[4:])
                    text = names[0].strip("-").encode()
                    guest.put(part + 0x1DC, room(len(text) + 1), len(text))
                    uc.mem_write(word(part + 0x1DC), text + b"\0")
            elif what == "place":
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
            elif what == "call":
                call = room(0x34)
                guest.new_name(call + 4, given[0].encode())
                uc.mem_write(call + 8, bytes(uc.mem_read(base.Original.stream(None, given[2]), 0x24)))
                uc.mem_write(call + 0x30, bytes([given[1]]))
                guest.call(0x323EB0, part, call)
                out.append(f"answers {uc.reg_read(guest.R[0]):x}")
            elif what == "going":
                uc.mem_write(entity + 0x40, bytes([given[0]]))
            elif what == "turn":
                guest.call((0x321A80, 0x3218BC)[given[0]], part, 0, room(8))
            elif what == "begins":
                make_section()
                guest.call(0x3214DC, part)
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
            out.append(line + f" harms {byte(t + 0x18C)} {word(t + 0x190):x} was {byte(t + 0x172)}{byte(t + 0x173)} calls {byte(t + 0x2D)}{''.join(str(byte(t + 0x3A + each)) for each in range(4))} sounds {byte(t + 0x38)}")
            for c in walk(t + 0x1A4):
                line = f" condition '{guest.text_at(word(c)).decode()}' {byte(c + 0x14):x} '{guest.text_at(word(c + 0x18)).decode()}' " + "".join(str(byte(c + at)) for at in range(0x2C, 0x32))
                line += f" {w(c + 0x34)} {w(c + 0x38)} {byte(c + 0x110)} does" + "".join(f" '{guest.text_at(word(c + 0x3C + at)).decode()}'" for at in (0x0C, 0x20, 0x38, 0x50, 0x64, 0x78, 0x94, 0xAC))
                line += " " + "".join(str(byte(c + 0x3C + at)) for at in (0x08, 0x34, 0x4C, 0x90, 0x91, 0x92, 0xA8, 0xA9, 0xAA, 0xC4))
                out.append(line + f" {w(c + 0xC8)} {word(c + 0xFC):x} " + " ".join(w(c + 0x3C + at) for at in (0xC8, 0xCC, 0xD0)))
        out.append(f"edges {byte(guest.GAME + 0x12E)}")
        out.append(f"waters {word(guest.GAME + 0x124):x} slowed {word(guest.GAME + 0x128):x} under {byte(guest.GAME + 0x12C)}{byte(guest.GAME + 0x12D)} place {word(self.plays[0] + 0x128):x} {word(self.plays[1] + 0x128):x} sound {sound[0]:x} {sound[1]:x}")
        out.extend(effects_noted.said())
        out.append(" ".join(["kept", *sorted(f"{each}={value}" for each, value in board.items())]))
        out.extend(asked)
        asked.clear()
        if any(self.kinds):
            out.append(f"music '{music[0]}' {music[1]:x} loops" + "".join(f" {handles[word(t + 0x1E0)]}" for t, kind in zip(self.triggers, self.kinds) if kind == SOUND and word(t + 0x1E0)))
        for each in self.players:
            out.append(" ".join([said_of(each), "in", *map(said_of, walk(each + 8))]))
        out.append(" ".join(["level", *map(said_of, walk(self.scenario + 0x1A8))]))
        done = out[:]
        out.clear()
        return done


NUMBERS = tuple(map(bits, (0, 0, 10, -10, 40, -40, 100, 60.5, -100))) + (NAN,)
KINDS = (b"SPIKES", b"SPIKES", b"BRAMBLES", b"LAVA", b"POISON", b"HEAT", b"ALL", b"NONE_OF_THEM")
EVENTS = {b"OnEnter": 0x708A18, b"OnExit": 0x708A2C, b"OnAllExit": 0x7089F4, b"OnStay": 0x708A40, b"OnEnable": 0x708A10, b"OnDisable": 0x708A08, b"DeleteAllActivationConditions": 0x708180,
          b"AddActivationCondition": 0x707D5C, b"SetCallEntityLuaCallback": 0x708C9C, b"OnEnterAlways": 0x708A1C, b"OnStayAlways": 0x708A44, b"OnExitAlways": 0x708A30,
          b"OnAllExitAlways": 0x7089F8, b"OnEnableAlways": 0x708A14, b"OnDisableAlways": 0x708A0C}
CALLS = {0x7049F8: b"", word(0x1BA3EC): b"", 0x708230: b"", 0x708000: b"Chest Collider", 0x7087EC: b"Listener", 0x7086CC: b"ITEM_GRAVITY_SUIT", 0x708444: b"grapplehang", **{at: text for text, at in EVENTS.items()}}
SUITS, SPEEDS = tuple(map(bits, (0, 0, 0, 0.5, 1, 2))), tuple(map(bits, (0, 20, -20, 100, -200, 450, -900, 899, 900, 2000, -2000)))
SIZES = tuple(map(bits, (100, 100, 200, 50, 400, 1, 0, -30))) + (NAN,)


def params(rng, box):
    a = rng.choice
    text = lambda *of: a(of) + b"\0"   # noqa: E731
    on = (b"", b"X.On", b"X.OnA", b"X.OnB", b"X.OnNone")
    flags = lambda count: bytes(a((0, 1)) for _ in range(count))   # noqa: E731
    data = bytes([a((0, 1, 1, 1))]) + text(b"", b"", b"OnEnable") + text(b"", b"OnDisable") + b"".join(text(*on) for _ in range(3)) + flags(5)
    more = [bytes([rng.random() < 0.05]), *(flags(1) for _ in range(3)), text(b"none", b"water", b"Water", b"LAVA", b"lava", b"")]
    if not box and rng.random() < 0.15:                             # cut short: nothing is left for the shape
        return data + b"".join(more[:rng.randrange(5)])
    return data + b"".join(more) + (struct.pack("<3I", *(a(SIZES) for _ in range(3))) if box else text(b"LS_A", b"LS_A", b"LS_B", b"LS_None", b""))


def a_call(rng):
    """What a level's file tells a trigger besides: mostly a condition."""
    a = rng.choice
    text = lambda *of: a(of) + b"\0"   # noqa: E731
    flag = lambda: bytes([a((0, 1))])   # noqa: E731
    number = lambda *of: struct.pack("<I", a(of))   # noqa: E731
    if rng.random() < 0.3:
        which = a([each for each in EVENTS if each != b"AddActivationCondition"])
        return which.decode(), int(rng.random() < 0.95), text(b"", b"X.On", b"X.OnA", b"OnEnable") if not (which.endswith(b"Always") or which.startswith(b"Set")) else flag()
    sides = b"\1" * 4 if rng.random() < 0.4 else b"".join(flag() for _ in range(4))
    data = text(b"Damage", b"Other", b"_DefaultOnEnter") + struct.pack("<i", a((1, 1, 1, 2, 3, 4, 4))) + sides + a((b"\1", b"\1", b"\1", b"\0")) + flag() + text(b"", b"", b"", b"Samus", b"Morph")
    data += number(*map(bits, (-1, -1, 0, 0.5, 2)), NAN)
    data += a((b"\0", b"\0", b"\0", b"\1")) + text(b"", b"Someone") + text(b"", b"X.OnA", b"X.OnB", b"X.OnNone") + flag() + text(b"", b"Group") + flag() + b"".join(text(b"", b"Place") for _ in range(3))
    more = [number(*map(bits, (0, 14, 15, 15, -1)), NAN) + flag() + flag() + text(b"None", b"Low", b""), flag(), flag(), flag(),
            text(*KINDS), flag(), number(0, bits(1)) + number(0, bits(5))]
    return "AddActivationCondition", 1, data + b"".join(more[:7 if rng.random() < 0.8 else rng.randrange(8)])


def a_body(rng):
    a = rng.choice
    if rng.random() < 0.5:
        x, y = a((10, 20, 35)), a((10, 30, 80))
        return 1, *map(bits, (-x, 0, x, y))
    return 2, 0, bits(40), bits(a((10, 30))), bits(a((5, 20)))


def an_area(rng, kind):
    a = rng.choice
    names = " ".join(a(("-", "a.wav", "b.wav", "c.wav")) for _ in range(3))
    return names, *(a((*map(bits, (0, 1, 0.5, 2)), NAN)) for _ in range(4)), a((0, 1, 2)), a((0, 1, 2))


def requests(rng, kinds=(PLAIN,) * 3):
    a = rng.choice
    for name in ("LS_A", "LS_B"):
        yield "shape", name, *a_body(rng)
    yield "sounds", *(a((0xFFFFFFFF, 0xFFFFFFFF, 7, 1550)) for _ in range(4))
    for who in (0, 1):
        yield "body", who, int(rng.random() < 0.95), a(NUMBERS), a(NUMBERS), *a_body(rng)
        for each in ("feet", "chest", "ears"):
            yield each, who, int(rng.random() < 0.9), a(NUMBERS), a(NUMBERS), *a_body(rng)
        yield "suit", who, int(rng.random() < 0.9), a(SUITS)
    yield "plays", a((1, 1, 2))
    for i in range(3):
        yield "place", i, a(NUMBERS), a(NUMBERS), a(NUMBERS)
        yield "enter", i, 1
        if kinds[i]:
            yield "area", i, *an_area(rng, kinds[i])
        box = a((0, 1, 1))
        yield "params", i, box, params(rng, box)
        for _ in range(a((0, 1, 2, 3))):
            yield "call", i, *a_call(rng)
        if rng.random() < 0.4:
            yield "scripted", 2 + i, a((2, 2, 2, 3))
            yield "call", i, "SetCallEntityLuaCallback", 1, b"\1"
    for who in (0, 1):
        yield "comes", who
    for _ in range(35):
        if any(kinds) and rng.random() < 0.15 and kinds[i := rng.randrange(3)]:
            yield "area", i, *an_area(rng, kinds[i])
        if any(kinds) and rng.random() < 0.05:
            yield "going", rng.randrange(3), a((0, 0, 1))
        what, i, who = a(("step",) * 14 + ("body",) * 8 + ("plays", "gone", "gone", "leaves", "comes", "enter", "turn", "turn", "state", "params", "place", "touches", "touches", "feet") + ("time", "goes") * 4 + ("suit", "speed", "speed", "speed", "crossing", "chest", "ears") + ("over",) * 6 + ("hangs", "hangs", "scripted", "going", "call", "call", "begins", "begins")), rng.randrange(3), a((0, 1))
        if what in ("body", "feet", "chest", "ears"):
            yield what, who, int(rng.random() < 0.95), a(NUMBERS), a(NUMBERS), *a_body(rng)
            for each in range(3):
                yield "step", each
        elif what == "suit":
            yield what, who, int(rng.random() < 0.95), a(SUITS)
        elif what == "speed":
            yield what, who, a(SPEEDS), a(tuple(map(bits, (1, 1, 0.5))))
        elif what == "crossing":
            yield what, a((0, 0, 0, 1))
        elif what == "plays":
            to = a((0, 1, 1, 2, 2))
            for each in range(0 if to else 3):                      # out of all water: a splash without a player reads through null in the original
                yield "enter", each, 0
            yield what, to
            for each in range(0 if to else 3):
                yield "enter", each, 1
        elif what in ("leaves", "comes", "over"):
            yield what, who
        elif what == "gone":                                        # without having left: the next step notices. The original's other ways read through null
            for each in range(3):
                yield "state", each, 3
            yield "plays", who + 1                                  # so that the other is in none any more
            for each in range(3):
                yield "step", each
            yield what, who
            for each in range(3):
                yield "step", each
        elif what == "time":
            yield what, a((*map(bits, (0, 0.25, 0.5, 1, 2, 3, 7)), NAN))
        elif what == "goes":
            yield what, who, *(a(NUMBERS) for _ in range(6)), *(a(SIZES) for _ in range(3)), a(NUMBERS)
            yield "step", i
        elif what == "hangs":
            yield what, a((0, 0, 1, 2, 3, 3))
            yield "step", i
        elif what == "scripted":
            yield what, rng.randrange(5), a((0, 1, 2, 2, 3))
        elif what == "going":
            yield what, i, a((0, 0, 1))
        elif what == "call":
            yield what, i, *a_call(rng)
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
    areas = sys.argv[1:] == ["areas"]
    rng = random.Random("areas" if areas else "triggers")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else each.hex() if isinstance(each, bytes) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for run in range(300 if areas else 400):
        kinds = tuple(rng.choice((PLAIN, SOUND, SOUND, MUSIC, MUSIC)) for _ in range(3)) if areas else (PLAIN,) * 3
        theirs = Original(kinds)
        send("new", *kinds)
        before = []
        for line in requests(rng, kinds):
            before.append(line)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(each.split(" ")[1] for each in wanted if each.startswith("Trigger"))
            found.update(["touch" for each in wanted if each.startswith("answers 1")])
            found.update(["own script" for each in wanted if each.startswith("script Own")] + ["script" for each in wanted if each.startswith("script")] + ["edges let go" for each in wanted if each == "edges 0"])
            for each in wanted:
                if each.startswith("fired"):
                    found["splash " + each.split("/")[-1].split(".")[0]] += 1
                elif each.startswith("waters"):
                    its = each.split(" ")
                    found.update([name for name, is_so in (("slowed", its[3] != "0"), ("dry in water", its[1] != "0" and its[3] == "0"), ("ears under", its[5] == "11"), ("acts for water", "4" in its[7:9]), ("muffled", its[-1] != "ffffffff")) if is_so])
            found.update([each.split(" ")[0] + (" a loop" if each.endswith(" 1") and each.startswith("begins") else "") for each in wanted if each.startswith(("begins", "ends"))])
            found.update(["music of an area" for each in wanted if each.startswith("music '") and not each.startswith("music ''")])
            found.update([each.split("=")[0].rsplit("_", 1)[1] for each in wanted if each.startswith("kept ") for each in each.split(" ")[1:]])
            found.update(["gone" for each in wanted if "nobody" in each])
            if wanted != got:
                differs = next(i for i in range(max(len(wanted), len(got))) if wanted[i:i + 1] != got[i:i + 1])
                raise SystemExit(f"run {run}, request {count}: {line}\n  original {wanted[differs:differs + 2]}\n  ours     {got[differs:differs + 2]}\n  after {before[-6:]}")
    for each in ("in", "out", "begins", "begins a loop", "ends", "music of an area") if areas else ("in", "out", "stays", "empty", "touch", "gone", "script", "own script", "acts", "edges let go", "over", "splash watersplash", "splash waterexit", "slowed", "dry in water", "ears under", "acts for water", "muffled", "Done", "Enabled"):
        if found[each] < (20 if areas else 40):
            raise SystemExit(f"hardly any case of {each}: {found}")
    if not areas:
        for_everyone()
    print(f"{count} requests alike: {dict(found)}")


if __name__ == "__main__":
    main()
