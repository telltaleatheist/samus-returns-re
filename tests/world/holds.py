#!/usr/bin/env python3
"""The part by which one entity holds another, ours (src/game/world/grab_component.h) against the original's (0x2C0A18, vtable 0x6CDA80). Two entities, the first of them Samus or not, are drawn: where they stand, whether they live, what
moves them, and what they play. One asks for a hold of the other (0x2BDBEC), both step (0x2C0060, with 0x5A9860, 0x2BF120, 0x2BDFD0, 0x2BEC74, 0x2BE13C, 0x2BE84C, 0x2BE2C8, 0x2BFAFC), are renewed and left behind (0x2BDF90, 0x2BEF88), are told of an event of their action that takes both to the middle of a Zeta's arena (0x2BE538), and
the hold ends by itself, as an action does, or by those (0x2C02BC). Both have an AI, as do two others that stand by, the first of them the Baby Metroid or not (0x26CE84, 0x26CDA8). Compared after each: all that both parts keep but what is left out, both places, both actions and
their times, which parts are on, where they look, what the scripts are told, and which abilities may be used and which is chosen (0x2BF4B4, 0x2C03F8), if one of them has any; and whether the hold keeps its gun from charging (0x5A9388).

Stood in for: the animation parts, as a clock with names, lengths and tags (0x1E1FF8, 0x1E1F48, 0x1ED38C, 0x5B37F8, 0x1D8414, 0x1D83EC, 0x5B3498, 0x1C8804); the joint (0x212C5C, 0x20A35C, 0x19DFBC: there is none here; elevator_in_play sees hers), the
mover (0x5432A8), which is asked in an empty level, what is an entity of the store (0x32FFA4: none), Samus's place on the ground (vtable +0xA8, +0x98: stands compares it), the camera, the attack turns and the abilities themselves (0x3084C0, 0x308480, 0x306054, 0x307340). The drawer's number that the original keeps here for a hold (0x1D9C68, 0x19B320) is compared too. Run by the test ledger
(docs/testing.md), which sets MSR_PROGRAM."""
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
from life import S0, bits, byte, guest, room, say, uc, word  # noqa: E402

HOLDS, HELD = "Grabber Track", "Grabbed Track"
# The frames of each, whether it repeats, and its tags
ACTIONS = {"idle": (40, 1), "stays": (40, 0, "Other"), "hold": (40, 0, HOLDS), "hold_short": (3, 0, HOLDS), "hold_round": (7, 1, HOLDS), "hold_stays": (40, 0, HOLDS, "Ignore Grab Movement"), "hold_free": (40, 0, HOLDS, "Ignore Collision"),
           "held": (40, 0, HELD), "held_short": (4, 0, HELD), "held_round": (7, 1, HELD), "held_stays": (40, 0, HELD, "Ignore Grab Movement"), "held_free": (40, 0, HELD, "Ignore Collision"), "both": (40, 0, HOLDS, HELD),
           "both_short": (4, 0, HOLDS, HELD), "both_round": (7, 1, HOLDS, HELD), "both_stays": (40, 0, HOLDS, HELD, "Ignore Grab Movement"), "both_free": (40, 0, HOLDS, HELD, "Ignore Collision")}
BOTH = [each for each in ACTIONS if each.startswith("both")]
NAMES = {0x7049F8: b"", 0x708414: HOLDS.encode(), 0x708568: b"Ignore Grab Movement", 0x70840C: HELD.encode(), 0x708544: b"Ignore Collision", 0x708354: b"FullBody", 0x70814C: b"DC_Grab", 0x707E7C: b"attacksynchrofail",
         0x707E80: b"attacksynchronograbfail", 0x708410: b"GrabbedCharClass", 0x70824C: b"EnergyShield", 0x708250: b"EnergyWave", 0x708A80: b"PhaseDisplacement", 0x708C6C: b"ScanningPulse", 0x707D2C: b"ABILITY", 0x7089B8: b"OffsetX", 0x708E94: b"Time", 0x7085B4: b"Ignore Rotation"}
STUB = guest.RETURN + 0x900
NOTHING, ENABLES, STEPS, ENDS_INPUT, JUMPS = STUB, STUB + 4, STUB + 8, STUB + 12, STUB + 16
found, now = collections.Counter(), {}
f32 = lambda value: struct.unpack("<f", struct.pack("<f", value))[0]   # noqa: E731
real_s0 = lambda: struct.unpack("<f", struct.pack("<I", uc.reg_read(S0)))[0]   # noqa: E731
seconds_of = lambda name: f32(ACTIONS[name][0] * f32(1 / 30))           # noqa: E731


def plays():
    its = now["animations"][guest.arg(0)]
    name = guest.said(guest.arg(1))
    assert uc.reg_read(S0) == bits(-1) and guest.arg(2) == 2 and guest.arg(3) == 0
    if name in ACTIONS:
        its.update(name=name, time=0.0)
    return 1


def holds():
    now["animations"][guest.arg(0)]["held"] = guest.arg(1)
    return 0


def says():
    return int(guest.said(guest.arg(1)) in ACTIONS[now["trees"][guest.arg(0)]["name"]][2:])


def is_over():
    its = now["animations"][guest.arg(0)]
    return int(not ACTIONS[its["name"]][1] and its["time"] == seconds_of(its["name"]))


def animation_steps():
    its, delta = now["animations"][guest.arg(0)], real_s0()
    assert not its["held"]
    end, at = seconds_of(its["name"]), f32(its["time"] + delta)
    if at >= f32(end - 0.001):
        at = f32(at - end) if ACTIONS[its["name"]][1] else end
        found["an action goes round" if ACTIONS[its["name"]][1] else "an action is over"] += 1
    its["time"] = max(at, 0.0) if ACTIONS[its["name"]][1] else at
    return 0


def its_seconds():
    return base.real(bits(now["animations"][guest.arg(0)]["time"]))


def its_name():
    guest.new_name(at := room(4), now["animations"][guest.arg(0)]["name"].encode())
    return at


def takes_seconds():
    its = now["animations"][guest.arg(0)]
    assert guest.arg(2) == 1
    its["time"] = min(seconds_of(its["name"]), real_s0())
    return 0


def moves():
    """In a level without anything."""
    _, options, motion, to = (guest.arg(i) for i in range(4))
    assert word(options) == 2 and word(options + 8) == bits(15) and word(options + 0x28) == now["collider"]
    assert [word(options + at) >> shift & 0xFFFF for at, shift in ((0x38, 16), (0x3C, 0), (0x3C, 16))] == [now["stopping"]] * 3, "the layers"
    delta, *place = struct.unpack("<4f", uc.mem_read(motion, 16))
    speeds = struct.unpack("<9f", uc.mem_read(motion + 0x1C, 36))
    raw, carried = struct.unpack("<3f", uc.mem_read(motion + 0x40, 12)), struct.unpack("<3f", uc.mem_read(motion + 0x4C, 12))
    assert not any(speeds) and raw == carried
    goes = any(abs(each / delta) > 0.001 for each in carried[:2])
    uc.mem_write(to, struct.pack("<3f", *(f32(a + b) if goes else a for a, b in zip(place, carried))))
    found["goes through the level"] += goes
    return 0


def tells():
    name = guest.text_at(guest.arg(1)).decode()
    whose = now["scripts"][guest.arg(0)]
    found[name] += 1
    return say(f"{whose} {name}" + (" " + guest.text_at(guest.arg(3)).decode() if name in ("OnStartGrab", "OnEndGrab") else ""), 1)


def enables():
    uc.mem_write(guest.arg(0) + 0x18, bytes([guest.arg(1) & 0xFF]))
    return 0


def event(given):
    """Its values, as (name, "f" or "i", bits)."""
    values, rows, data = room(0x58), room(12 * len(given) + 12), room(64)
    for i, (name, kind, value) in enumerate(given):
        guest.put(rows + 12 * i, guest.hash_of(name.encode()), 4 * i, ord(kind))
        guest.put(data + 4 * i, value)
    guest.put(values, rows, len(given))
    guest.put(values + 0x30, 0x6E6E84)
    guest.put(values + 0x44, data, 64)
    return values


ABILITIES = ("PhaseDisplacement", "ScanningPulse", "EnergyShield", "EnergyWave")


named = lambda at: "" if word(at) == word(0x7049F8) else guest.said(at)   # noqa: E731


def part_of():
    if guest.arg(1) == 0x707D2C:
        return now["abilities"] if guest.arg(0) == now["able"] else 0
    return now["has"] if guest.arg(1) == 0x707EA0 else 0


def ability(which):
    def does():
        its = now["each"].get(guest.said(guest.arg(1)))
        if its and which == "off":
            assert guest.arg(2) == 0
            found["an ability goes off"] += its["on"]
            its["on"] = 0
        elif its:
            its[which] = guest.arg(2) & 1
        return 0
    return does


def chooses():
    """As 0x305E14 does it, with 0x2BE470."""
    name = guest.said(guest.arg(1))
    assert guest.arg(2) == 1
    if name in now["each"] and name != guest.said(now["chosen"]):
        guest.new_name(now["chosen"], name.encode())
        guest.put(word(now["able"] + 0x184) + 0xF8, word(0x7049F8))
        found["chooses " + name] += 1
    return 0


for at, its in {0x1E1FF8: plays, 0x1E1F48: holds, 0x1ED38C: says, 0x5B37F8: is_over, STEPS: animation_steps, 0x1D8414: its_seconds, 0x1D83EC: lambda: 0, 0x5B3498: its_name, 0x1C8804: takes_seconds, 0x212C5C: lambda: 0, 0x20A35C: lambda: 0,
                0x19DFBC: lambda: 0, 0x5432A8: moves, 0x20F0F0: tells, ENABLES: enables, NOTHING: lambda: 0, ENDS_INPUT: lambda: found.update(["her input ends"]) or 0, 0x32FFA4: lambda: 0, 0x163ACC: lambda: guest.arg(0), 0x1802CC: lambda: now["camera"], JUMPS: lambda: found.update(["the camera jumps"]) or say("the camera jumps", 0),
                0x15D4F0: lambda: guest.arg(0), 0x15CF18: lambda: 0, 0x120468: lambda: 1, 0x1EB828: lambda: int(guest.arg(0) in now["characters"]), 0x1EB9FC: lambda: word(guest.arg(0) + 0x1BC),
                0x163DE0: lambda: 0, 0x1A5654: lambda: 0, 0x1E9878: part_of, 0x3084C0: ability("may"), 0x308480: ability("there"), 0x307340: ability("off"), 0x306054: chooses, 0x5AD3EC: lambda: now["chosen"]}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    """What is drawn of each: x, y, angle, whether it is about to go, its life, 0 for none, its movement (without any the original reads through null), 1: any, 2: a character's, 3: that with a collider, whether it has a script and an interpolation part, which link, its model's floor,
    a push and its seconds, and its action."""

    def __init__(self, samus, ones, others, zeta, baby, slanted):
        guest.begin()
        guest.put(0x76F360, scene := room(0x240))
        self.drawer = room(0x9010)
        guest.put(scene + 0x230, self.drawer)
        guest.put(self.drawer + 0x9008, slanted)
        for at, text in NAMES.items():
            guest.new_name(at, text)
        guest.put(0x79AD30, *[bits(1)] * 3)         # what the program makes as it starts: how much of an action's own way is left in a push, and ahead
        guest.put(0x79AD6C, 0, 0, bits(1))
        uc.mem_write(guest.GAME, bytes(0x1C00))
        guest.put(guest.GAME + 0x340, bits(1 / 32))
        for mask in (0x75DC84, 0x74D914, 0x75760C):       # what a new matrix makes of a place's angles and scale: unknown
            guest.put(mask, 3)
        now.update(animations={}, trees={}, scripts={}, characters=set(), collider=room(0x90), stopping=9, able=0, abilities=0, each={}, chosen=0)
        self.entities, self.parts, self.samus = [], [], None
        table = room(0x200)
        guest.put(table, *(NOTHING,) * 0x80)
        for at, its in ((0x54, STEPS), (0x134, ENDS_INPUT), (0x15C, ENABLES)):
            guest.put(table + at, its)
        quiet = room(0x200)
        guest.put(quiet, *(NOTHING,) * 0x80)
        now["camera"] = room(0x80)
        guest.put(now["camera"] + 0x44, shows := room(4))
        guest.put(shows, shown := room(4))
        guest.put(shown, its_calls := room(0x80))
        guest.put(its_calls + 0x3C, JUMPS)
        guest.put(moves_as := room(0x200), *(NOTHING,) * 0x80)
        guest.put(moves_as + 0x94, 0x5B26D4)             # whether it keeps its angles
        guest.put(moves_as + 0xE4, 0x1EF53C)             # those with which it looks some way
        for i, (x, y, angle, goes, life, movement, script, between, link, floor, push_x, push_y, push_for, action) in enumerate(ones):
            entity, part, animation, tree, model = room(0x1C8), room(0xFC), room(0x140), room(0x150), room(0x40)
            guest.call(0x2C0A18, part)
            guest.put(part + 0x34, link)
            guest.put(part + 8, entity)
            uc.mem_write(part + 0x18, b"\1")
            guest.new_name(entity + 0x3C, (b"Samus", b"thing")[i])
            self.placed(entity, x, y, angle)
            guest.put(entity + 0xF4, bits(1) if goes else bits(-1))
            if life:
                guest.put(entity + 0x12C, lives := room(0x60))
                uc.mem_write(lives + 0x51, bytes([life]))
            for at, its in ((0x15C, animation), (0x160, model), (0x184, part)):
                guest.put(entity + at, its)
            guest.put(animation, table)
            guest.put(animation + 8, entity)
            guest.put(animation + 0x30, tree)
            guest.put(model, quiet, 0, entity)
            guest.put(model + 0x38, floor)
            uc.mem_write(model + 0x18, b"\1")
            uc.mem_write(entity + 0x1C4, b"\1")
            now["animations"][animation] = now["trees"][tree] = dict(name=action, time=0.0, held=0)
            if movement:
                guest.put(entity + 0x148, its := room(0x244))
                guest.put(its, moves_as, 0, entity)
                uc.mem_write(its + 0x18, b"\1")
                guest.put(its + 0x48, bits(1))
                guest.put(its + 0x15C, push_x, push_y, 0, 0, 0, 0, push_for)
                if movement > 1:
                    now["characters"].add(its)
                    guest.put(its + 0x1C4, now["stopping"] | 0x55 << 16)
                    guest.put(its + 0x1BC, now["collider"] if movement > 2 else 0)
            if script:
                guest.put(entity + 0x140, its := room(8))
                now["scripts"][its] = f"S{i}"
            if between:
                guest.put(entity + 0x168, its := room(0x40))
                guest.put(its, quiet, 0, entity)
                uc.mem_write(its + 0x18, b"\1")
            self.entities.append(entity), self.parts.append(part)
        if samus:
            guest.put(self.entities[0] + 0x150, her := room(0xBE4))
            guest.put(her, table)
            guest.put(her + 0x2B4, 2)
            self.samus = her
        self.minds, all_ = [], room(16)
        for i, has_model in enumerate((1, 1, *others)):
            entity = self.entities[i] if i < 2 else room(0x1C8)
            if i > 1:
                guest.new_name(entity + 0x3C, b"by%d" % i)
                uc.mem_write(entity + 0x1C4, b"\1")
                if has_model < 2:
                    guest.put(entity + 0x160, model := room(0x40))
                    guest.put(model + 8, entity)
                    uc.mem_write(model + 0x18, bytes([has_model]))
            guest.put(entity + 0x16C, mind := room(0xAF0))
            guest.put(mind, table, 0, entity)
            uc.mem_write(mind + 0x18, b"\1")
            self.minds.append(mind)
            if i == zeta[0]:
                now["characters"].add(mind)
                guest.put(mind + 0xAE0, zeta[1], 0, zeta[2], 0)
            guest.put(all_ + 4 * i, entity)
        guest.put(guest.GAME + 0x18, all_, 0, 4)
        handles = room(0x18)                             # of Samus and of the Baby
        guest.put(handles + 8, self.entities[0], 0, 0, word(all_ + 8))
        now["has"] = room(0x34) if baby else 0
        if baby:
            guest.put(guest.GAME + 0xF0, handles)
            guest.put(now["has"] + 0x30, handles + 0xC)
            now["characters"].add(now["has"])

    def placed(self, entity, x, y, angle):
        guest.put(entity + 0x64, *(bits(1) if i % 5 == 0 else 0 for i in range(16)))
        guest.put(entity + 0xB0, bits(1), bits(1), bits(1), 7)
        guest.put(vector := room(12), 0, angle, 0)
        guest.call(0x1D7200, entity, vector, 0)
        guest.put(vector, x, y, 0)
        guest.call(0x1D73E0, entity, vector, 0)

    def who(self, handle):
        its = handle and word(handle + 8)
        return self.entities.index(its) if its else "-"

    def do(self, what, *given):
        base.out.clear()
        if what == "ask":
            which, leads, action, other, seconds, turns, shots, burst = given
            asked = room(0x6C)
            guest.call(0x2C0A18, made := room(0xFC))        # a new description is as a new part's
            uc.mem_write(asked, bytes(uc.mem_read(made + 0x50, 0x6C)))
            uc.mem_write(asked, bytes([leads]))
            guest.new_name(asked + 8, action.encode())
            if other != "-":
                guest.new_name(asked + 12, other.encode())
            guest.put(asked + 0x10, seconds)
            uc.mem_write(asked + 0x16, bytes([turns, shots, burst]))
            guest.call(0x2BDBEC, self.parts[which], asked, self.entities[1 - which])
        elif what == "choose":                          # Samus herself, as 0x305E14 does it
            if now["able"] and given[0] in now["each"] and given[0] != named(now["chosen"]):
                guest.new_name(now["chosen"], given[0].encode())
                guest.call(0x2BE470, word(now["able"] + 0x184))
        elif what == "abilities":                       # whose, which there are, which are on, the chosen one, and the Aeion
            whose, there, on, chosen, aeion = given
            now.update(able=self.entities[whose], abilities=(its := room(0x100)), chosen=(name := room(4)))
            guest.put(its + 0xA0, handle := room(12))
            guest.put(handle + 8, has := room(0x40))
            guest.put(has + 0x34, aeion)
            now["characters"].add(its)
            now["each"] = {each: {"may": 1, "there": 1, "on": on >> i & 1} for i, each in enumerate(ABILITIES) if there >> i & 1}
            if chosen and there >> chosen - 1 & 1:
                guest.new_name(name, ABILITIES[chosen - 1].encode())
            else:
                guest.put(name, word(0x7049F8))
        elif what == "step":
            base.real(given[1])
            guest.call(0x2C0060, self.parts[given[0]])
        elif what == "renew":
            guest.call(0x2BDF90, self.parts[given[0]])
        elif what == "off":
            guest.call(0x2BEF88, self.parts[given[0]])
        elif what == "pushes":
            guest.call(0x2BE538, self.parts[given[0]], given[1], event([each for each in (("Time", *given[2:4]), ("OffsetX", *given[4:6])) if each[1] != "-"]))
        elif what == "plays":
            now["animations"][word(self.entities[given[0]] + 0x15C)].update(name=given[1], time=0.0)
        return [*base.out, *self.lines()]

    def lines(self):
        lines = []
        for entity, part in zip(self.entities, self.parts):
            its = now["animations"][word(entity + 0x15C)]
            known = word(entity + 0xBC)
            movement, between = word(entity + 0x148), word(entity + 0x168)
            lines.append(f"part {byte(part + 0x48)} {self.who(word(part + 0x38))} {self.who(word(part + 0x3C))} {self.who(word(part + 0x4C))} {byte(part + 0x50)} '{guest.said(part + 0x58)}' '{guest.said(part + 0x5C)}' {word(part + 0x60):x} "
                         + " ".join(str(byte(part + 0x64 + i)) for i in range(5)) + f" {byte(part + 0xBC)} " + " ".join(f"{word(part + at):x}" for at in (0xC0, 0xC4, 0xC8, 0xCC, 0xD0, 0xD4, 0xD8, 0xF0)))
            lines.append(f"plays {its['name']} {bits(its['time']):x} {its['held']}")
            matrix = guest.words(entity + 0x64, 16)
            lines.append(f"at {known} " + " ".join(f"{each:x}" for each in (matrix if known & 4 else matrix[3:12:4])) + (" by " + " ".join(f"{each:x}" for each in guest.words(entity + 0xA4, 3)) if known & 1 else ""))
            lines.append("moves " + (f"{byte(movement + 0x18)} " + " ".join(f"{each:x}" for each in guest.words(movement + 0x48, 3)) + f" {word(movement + 0x174):x}" if movement else "-") + f" between {byte(between + 0x18) if between else '-'} slanted {word(part + 0x30):x} {word(self.drawer + 0x9008):x}")
        able = ""
        if now["able"]:
            able = "abilities " + " ".join(f"{its['may']}{its['there']}{its['on']}" for its in now["each"].values()) + f" '{named(now['chosen'])}' "
        for part in self.parts:
            guest.call(0x5A9388, part)
            able += f"'{named(part + 0xF8)}' {guest.arg(0) & 0xFF} "
        lines.append(able + (f"samus {byte(self.samus + 0x2C0)} {word(self.samus + 0x2B4)} " if self.samus else "") + "minds " + " ".join(str(byte(each + 0x18)) for each in self.minds) + f" {byte(guest.GAME + 0x7B9)}")
        return lines


def one(rng):
    a = rng.choice
    return (bits(f32(rng.uniform(-900, 900))), bits(f32(rng.uniform(-900, 900))), a((bits(f32(math.pi / 2)), bits(f32(-math.pi / 2)), bits(f32(rng.uniform(-3, 3))))), int(rng.random() < 0.04), a((0, 1, 1, 1, 1, 1, 2) if rng.random() < 0.4 else (0, 1)),
            a((3, 3, 3, 2, 1)), a((1, 1, 0)), a((0, 1)), a((1, 2, 2, 2, 0)), bits(a((85, 134, 0))), bits(f32(rng.uniform(-300, 300))), bits(f32(rng.uniform(-300, 300))), a((0, 0, bits(0.5), bits(9))), a(("idle", *ACTIONS)))


def requests(rng):
    a = rng.choice
    dt = lambda: bits(a((1 / 32, 1 / 32, 1 / 16)))                                                                  # noqa: E731
    if rng.random() < 0.7:
        yield "abilities", rng.randrange(2), a((15, 15, 15, rng.randrange(16))), rng.randrange(16), rng.randrange(5), a((0, bits(30)))
    for _ in range(rng.randrange(1, 4)):
        which = a((0, 0, 0, 1))
        holds_by = a(("hold", "hold", "hold_short", "hold_round", "hold_stays", "hold_free", "both", "stays", "unknown"))
        held_by = a(("held", "held", "held_short", "held_round", "held_stays", "held_free", "both", "-", "stays"))
        if rng.random() < 0.7:                           # what goes on for longer, as the one that follows plays what the other does
            holds_by = a(BOTH)
            held_by = a(("-", holds_by, "held_short"))
        yield "ask", which, a((1, 1, 1, 2, 2, 3)), holds_by, held_by, a((0, 0, 0, bits(0.25), bits(0.5), bits(1 / 32), bits(-1))), a((0, 1)), a((0, 1, 1)), a((0, 1))
        for _ in range(rng.randrange(3, 16)):
            if rng.random() < 0.04:
                yield "choose", a(ABILITIES)
            chance = rng.random()
            if chance < 0.03:
                yield "plays", rng.randrange(2), a(tuple(ACTIONS))
            elif chance < 0.05:
                yield "off", rng.randrange(2)
            elif chance < 0.06:
                yield "renew", which
            elif chance < 0.1:
                yield "step", 1 - which, dt()
            elif chance < 0.2:
                time = a((("f", bits(f32(rng.uniform(0.05, 0.6)))), ("f", bits(f32(rng.uniform(0.05, 0.6)))), ("i", 1), ("f", 0), ("-", 0)))
                yield "pushes", which, a((88, 88, 88, 88, 89)), *time, *a((("f", bits(f32(rng.uniform(-300, 300)))), ("i", rng.randrange(300)), ("-", 0)))
            else:
                yield "step", which, dt()


def main():
    rng = random.Random("holds")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print("\t".join(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    for name, (frames, goes_round, *tags) in ACTIONS.items():
        send("action", name, frames, bits(seconds_of(name)), goes_round, *tags)
    count = 0
    for _ in range(1200):
        samus, ones, others = rng.randrange(2), [one(rng) for _ in range(2)], [rng.choice((0, 1, 2)) for _ in range(2)]
        zeta = rng.choice((0, 1, 1, 1, 2)), bits(f32(rng.uniform(-1500, -100))), bits(f32(rng.uniform(100, 1500)))
        baby, slanted = rng.randrange(2), bits(rng.choice((1, 1, 0.5, -1)))
        theirs, asked = Original(samus, ones, others, zeta, baby, slanted), []
        wanted, got = theirs.lines(), send("new", samus, *others, *ones[0], *ones[1], *zeta, baby, slanted)
        for line in requests(rng):
            if wanted != got:
                break
            if line[0] == "renew" and "2" in (wanted[-9].split()[1], wanted[-5].split()[1]):
                continue                                 # a hold that has forgotten whom it holds: the original reads through null when it ends
            asked.append(line)
            before = wanted[-9].split()[1:4]
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if line[0] == "pushes" and wanted[4 * line[1]].split()[-2] != "0":
                found["a push"] += 1
            after = wanted[-9].split()[1:4]
            if baby and others[0] == 2 and wanted[-1].endswith("1 0 0"):
                found["the Baby goes on"] += 1
            if line[0] == "step" and after[0] == "2" and before == after:
                found["steps of a hold"] += 1
        if wanted != got:
            pair = next(((w, g) for w, g in zip(wanted, got) if w != g), (wanted, got))
            raise SystemExit(f"{samus} {ones} {others}, request {count}: {asked}\n  original {pair[0]}\n  ours     {pair[1]}" + ("\n" + "\n".join(["-", *wanted, "-", *got]) if "HOLDS_ALL" in os.environ else ""))
    for each in ("OnStartGrab", "OnGrabbedBy", "OnEndGrab", "OnEndGrabbedBy", "her input ends", "goes through the level", "an action is over", "an action goes round", "steps of a hold", "a push", "the Baby goes on", "chooses EnergyWave", "chooses EnergyShield", "chooses ScanningPulse", "an ability goes off"):
        if found[each] < 30:
            raise SystemExit(f"hardly any case of {each}: {found}")
    print(f"{count} requests alike; {dict(found)}")


if __name__ == "__main__":
    main()
