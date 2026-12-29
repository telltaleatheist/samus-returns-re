#!/usr/bin/env python3
"""The life part of a door, ours (src/game/world/door_life.h) against the original's (0x32FA54): what its level says of it (0x32D684, 0x32DFF0), how it begins (0x32C454, 0x32F900,
0x32DE38, 0x32D390), what a hit does (0x32F580, 0x5AFE54, 0x32CF04), its states and its step (0x32F204, 0x6A6DBC, 0x6A6EB0, 0x32C998, 0x32D110, 0x32C73C), its sub-area turned on and
off (0x32DDA8, 0x32EC6C), what scripts ask (0x32FA10, 0x32D3DC, 0x5B01F8) and how a fight locks it (0x32F480, 0x32F3C4, 0x32C0A4, 0x32C7E0, 0x32CF70). With "colliders": what an action does to a creature's colliders, frozen or not (0x35F810 with 0x360F7C, 0x360244 and
0x35FFF0; ours in src/game/world/collision_component.h).

Stood in for: whether an action plays and its start (0x19E888, 0x1E1FF8, 0x1D846C, 0x351C10), an action's tags (0x1ED304, 0x1ED38C), who plays (0x1A5654) with the collider and the
inventory, where someone is (0x1D9E7C), the door's own collider (0x19DEA4), the blackboard (0x1C5428, 0x1DB19C), the look-up of its shield (0x1C5E0C), where it was made (0x2C1144),
the colliders going into the space (0x35ECA0) and, for a door, following its action (0x35F810). Of the door's model only the three colors of the material that glows are there (0x5E0D98, 0x586048, 0x586214); what it makes of them (0x32DB00, 0x32E0B0 and in 0x32F204) is compared, the colors it starts from being those of 0x635844. The effects are only asked for, on both sides (0x2657FC, 0x17C6B0), and compared by where they are put, how they are mirrored and what they are called; that no particles are born of them yet isn't. Not compared: the map. Its sounds are what both ask for (sounds_noted.py). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402
import sounds_noted  # noqa: E402
from life import bits, byte, guest, out, room, uc, word  # noqa: E402

S = [getattr(guest.arm, f"UC_ARM_REG_S{i}") for i in range(3)]
S16, S17 = guest.arm.UC_ARM_REG_S16, guest.arm.UC_ARM_REG_S17
NAMES = {0x708170: b"DEFAULT", 0x708230: b"", 0x707CD0: b"DOOR_FAIL", 0x74BE68: b"props/doorchargecharge/door_fail.wav", 0x708014: b"close", 0x708018: b"closed", 0x708A50: b"open", 0x708A58: b"opened", 0x708A54: b"openBroken", 0x708AEC: b"powerbomb", 0x708710: b"ITEM_WEAPON_CHARGE_BEAM",
         0x708354: b"FullBody", 0x708334: b"Freeze In Frame", 0x708904: b"Modify Collider State", 0x7085D4: b"Disable Colliders", 0x74BE80: b"door", 0x74BE84: b"props/doorchargecharge/doorfire_opened.wav", 0x74BE88: b"props/doorchargecharge/doorfire_closed.wav", 0x708934: b"MP_FlowAdditiveAlphaClipMtl00_01",
         0x74BE8C: b"actors/props/door/fx/doorchargecharge_heatfx.bcptl", 0x74BE90: b"actors/props/door/fx/doorchargecharge_heatopenfx.bcptl", 0x74BE94: b"areafx", 0x74BE98: b"areaopenfx",
         0x708034: b"Colliders Enabled", 0x7087B4: b"Layers Enabled", 0x708028: b"Colliders Disabled", 0x7087A8: b"Layers Disabled",
         0x708038: b"Colliders Enabled (2)", 0x7087B8: b"Layers Enabled (2)", 0x70802C: b"Colliders Disabled (2)", 0x7087AC: b"Layers Disabled (2)"}
now = {"plays": "", "player": 0, "collider": 0, "tag": 0, "takes_out": False, "opened": 2}
places, found = {}, collections.Counter()


def real(value):
    return struct.unpack("<f", struct.pack("<I", value))[0]


def place_of():
    for register, value in zip(S, places[guest.arg(0)]):
        uc.reg_write(register, value)
    return 0


def starts():
    now["plays"] = guest.said(guest.arg(1))
    return base.say(f"starts {now['plays']} {guest.arg(2):x}", 1)


def section_with(opened):
    """With whether it was opened, unless nothing is kept (2)."""
    at, rows = room(0x5C), room(0xC)
    guest.put(at + 4, rows, int(opened < 2))
    guest.put(rows, guest.hash_of(b"entity_Door001_open"), 0, ord("b"))
    uc.mem_write(at + 0x34, bytes(uc.mem_read(stream(bytes([opened & 1])), 0x24)))
    return at


def is_kept():
    if guest.said(guest.arg(2)).endswith("_dead"):                # for the map
        return base.say(f"keeps {guest.said(guest.arg(2))} {byte(guest.arg(3))}")
    now["opened"] = byte(guest.arg(3))
    return base.say(f"keeps {guest.said(guest.arg(2))} {now['opened']}")


def in_space():
    uc.mem_write(guest.arg(0) + 0x48, b"\1")
    return 0


def tag():
    its = now[{"Freeze In Frame": "in_frame", "Modify Collider State": "tag"}[guest.said(guest.arg(1))]]
    guest.put(guest.arg(2), its)
    return int(its != 0)


def colored():
    """At once: a change of that color is over."""
    assert guest.said(guest.arg(1)) == GLOWS
    now["colors"][guest.arg(2)] = guest.words(guest.arg(3), 4)
    now["changes"].pop(guest.arg(2), None)
    return 1


def recolors():
    assert guest.said(guest.arg(1)) == GLOWS
    now["changes"][guest.arg(2)] = (*guest.words(guest.arg(3), 4), uc.reg_read(S[0]))
    return 1


def its_color():
    assert guest.said(guest.arg(1)) == GLOWS
    guest.put(guest.arg(3), *now["colors"][guest.arg(2)])
    return 1


def takes():
    now["effects"][at := room(0x100)] = {"size": (bits(1),) * 3}
    return base.say(f"takes {guest.said(guest.arg(2))} {guest.arg(1)} {guest.arg(3)}", at)


def puts():
    now["effects"][guest.arg(0)]["at"] = guest.words(guest.arg(1), 3)
    return 0


def sizes():
    now["effects"][guest.arg(0) - 0x14]["size"] = guest.words(guest.arg(1), 3)
    return 0


def holds():
    now["effects"][guest.arg(1)]["name"] = guest.said(guest.arg(2))
    return 0


def emits():
    assert guest.arg(1) == 0 and guest.arg(0) - 0x14 in now["effects"]
    return 0


GLOWS = "MP_FlowAdditiveAlphaClipMtl00_01"
NOTHING = (0x2C1144, 0x1A3BEC, 0x1AE614, 0x1CEE98, 0x1F5AEC, 0x51030C, 0x4EBD54, 0x1E472C,
           0x508B60, 0x20A154)
STANDS = {each: lambda: 0 for each in NOTHING} | {
    0x19E888: lambda: int(now["plays"] == guest.said(guest.arg(1))), 0x1E1FF8: starts, 0x1D846C: lambda: 5,
    0x351C10: lambda: base.say("at its end" if uc.reg_read(S[0]) == bits(5 / 30) else "elsewhere"), 0x1A5654: lambda: now["player"], 0x1EB9FC: lambda: now["collider"],
    0x1D9E7C: place_of, 0x19DEA4: lambda: now["door"], 0x1C5428: lambda: now["sections"][now["opened"]], 0x1DB19C: is_kept, 0x1C5E0C: lambda: now["shield"] if guest.said(guest.arg(1)) == "LE_Shield" else 0,
    0x17C6B0: lambda: base.say(f"ahead {guest.said(guest.arg(1))} {guest.arg(2)} {guest.arg(3)}"), 0x2657FC: takes, 0x57D9B0: puts, 0x581A78: sizes, 0x266208: holds, 0x581C04: emits,
    0x586048: colored, 0x586214: recolors, 0x5E0D98: its_color, 0x35ECA0: in_space, 0x1ED304: tag, 0x1ED38C: lambda: int(now["takes_out"])}
for at, its in STANDS.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
sounds_noted.listen()
uc.hook_del(guest.HOOKS.pop(0x35EF70))                          # out of the space: the original's own


def stream(data):
    at = base.Original.stream(None, data)
    if data:
        guest.call(0x1D1240, at, 0, 0)
    return at


def begin():
    guest.begin()
    for at, text in (base.NAMES | NAMES).items():
        guest.new_name(at, text)
    uc.mem_write(guest.GAME, bytes(0x1C00))
    guest.put(0x76F320, guest.GAME)
    guest.put(0x76ADB4, 0)                                      # the word "ALL", which is made once
    now.update(colors=[(0,) * 4] * 3, changes={}, effects={})
    for register, value in ((S16, 0.0), (S17, 1.0), (guest.arm.UC_ARM_REG_SP, None)):      # as the initializer has them where it begins with the door's colors
        uc.reg_write(register, room(0x400) + 0x200 if value is None else bits(value))
    uc.emu_start(0x635B20, 0x635EA4)


def entity_of(kind=b"other"):
    at, its = room(0x1C8), room(0x120)
    guest.new_name(its + 0x38, kind)
    guest.put(at + 0x5C, its)
    guest.put(at + 0x124, room(0xC))
    guest.put(word(at + 0x124), 0, 100, at)
    return at


class Door:
    def __init__(self):
        begin()
        self.part, self.entity, self.settings = room(0x244), entity_of(), room(0x60)
        self.player, self.bomb, self.items, self.hers = entity_of(), entity_of(b"powerbomb"), room(0x64), room(0x90)
        now.update(plays="", cutscene=0, player=0, collider=0, opened=2, door=room(0x90), shield=entity_of())
        guest.call(0x32FA54, self.part)
        now["sections"] = [section_with(opened) for opened in range(3)]
        guest.new_name(self.entity + 0x3C, b"Door001")
        guest.put(self.entity + 0x15C, room(0x34))
        guest.put(word(self.entity + 0x15C) + 0x30, 1)          # it has a tree
        guest.put(self.entity + 0x1A0, 1)
        guest.put(self.entity + 0x160, room(0x34))
        guest.put(word(self.entity + 0x160) + 0x30, room(0xF4))
        self.cutscene = room(0xF8)
        uc.mem_write(self.cutscene + 0xF4, b"\1")
        guest.put(self.entity + 0x11C, bits(1))
        guest.put(self.player + 0x14C, 1)
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x28, self.settings)
        guest.put(0x790B54 + 0x38, bits(0.4))
        places.clear()
        for each in (self.entity, self.player, self.bomb):
            places[each] = (0, 0, 0)

    def slot(self, offset, *arguments):
        guest.call(word(word(self.part) + offset), self.part, *arguments)
        return uc.reg_read(guest.R[0])

    def do(self, what, *given):
        part, entity = self.part, self.entity
        if what == "around":                                     # where the door and she are, her collider, the door's, what plays, what is kept, the shield's seconds, flags
            x, y, she_x, she_y, wide, high, door_wide, door_high, plays, opened, seconds, drift, how = given
            places[entity], places[self.player] = (x, y, 0), (she_x, she_y, 0)
            now.update(plays=plays.strip("-"), opened=opened, player=self.player if how & 1 else 0, collider=self.hers if how & 2 else 0)
            guest.put(self.hers + 0x78, 0, 0, wide, high)
            guest.put(now["door"] + 0x78, 0, 0, door_wide, door_high)
            guest.put(now["shield"] + 0xF4, seconds)
            guest.put(word(entity + 0x5C) + 0xE8, drift)
            guest.put(entity + 0x11C, bits(1))
            guest.put(self.player + 0x18C, self.items if how & 4 else 0)
            base.amounts.clear()
            base.amounts["ITEM_WEAPON_CHARGE_BEAM"] = bits(how >> 3 & 1)
            guest.put(guest.GAME, self.cutscene if how & 16 else 0)
            now["cutscene"] = how & 16
        elif what == "looks":
            now.update(colors=[given[i:i + 4] for i in (0, 4, 8)], changes={})
        elif what == "level":
            least, beyond, overcharged, shield, *glows = given
            self.slot(0x24, stream(struct.pack("<IIB", least, beyond, overcharged) + shield.strip("-").encode() + b"\0" + struct.pack("<2I", *glows)))
            for each in now["effects"].values():
                out.append(f"holds {each['name']} " + " ".join(f"{n:x}" for n in each["at"]) + " size " + " ".join(f"{n:x}" for n in each["size"]))
        elif what == "sides":
            self.slot(0xB8, stream(b"".join(each.strip("-").encode() + b"\0" for each in given)))
        elif what in ("pre_begin", "begin", "renew", "entered", "left", "reset"):
            self.slot({"pre_begin": 0x2C, "begin": 0x30, "renew": 0x34, "entered": 0x44, "left": 0x48, "reset": 0x4C}[what], guest.GAME + 0x4A8 if what == "reset" else 0)
        elif what == "step":
            uc.reg_write(S[0], given[0])
            self.slot(0x54)
        elif what == "close":
            guest.call(0x32FA10, part)
        elif what in ("lock", "lock_at_once"):
            guest.call(0x32F480, part, int(what != "lock"))
            out.append(f"locks {uc.reg_read(guest.R[0])}")
        elif what == "script_locks":
            guest.call(0x32F3C4, part)
        elif what == "unlock":
            guest.call(0x32C0A4, part)
            out.append(f"unlocks {uc.reg_read(guest.R[0])}")
        elif what == "safe":
            answer = room(8)
            guest.call(0x32D3DC, part, 0, answer)
            out.append(f"answers {byte(answer + 4)}")
        elif what == "hit":
            how, seconds, kinds, says, toward, *normal, shooter_x = given
            uc.mem_write(entity + 0x1C4, bytes([how & 1]))
            uc.mem_write(part + 0x18, bytes([how >> 1 & 1]))
            uc.mem_write(entity + 0x120, bytes([how >> 2 & 1]))
            uc.mem_write(part + 0x48, bytes([how >> 3 & 1]))
            guest.put(part + 0x4C, seconds)
            hit = room(0x80)
            shooter = self.bomb if how & 16 else self.player
            before = places[shooter]
            places[shooter] = (shooter_x, 0, 0)
            guest.put(hit + 8, shooter)
            guest.put(hit + 0x34, toward, 0, 0, *normal, 0, 0, says)
            guest.put(hit + 0x64, kinds)
            out.append(f"answers {self.slot(0x8C, hit)}")
            places[shooter] = before
        w = lambda offset: f"{word(part + offset):x}"            # noqa: E731
        state, shield = word(part + 0xE0), word(part + 0xD4)
        out.append(f"door {w(0xC8)} {w(0xCC)} {byte(part + 0xD0)} {int(shield != 0)} {word(state + 8) if state else 4} {w(0x10C)} {byte(part + 0x110)} {w(0x180)} {w(0x198)} {w(0x19C)} "
                   f"{w(0x1A0)} {w(0x1A4)} {w(0xB4)} {w(0x1B8)} {w(0x1BC)} {w(0x1C4)} {w(0x1C8)} {w(0x184)} {byte(part + 0x1CC)} {word(entity + 0x11C):x} {now['plays'] or '-'}")
        out.append(f"light {byte(part + 0x188)} {byte(part + 0x189)} {w(0x18C)} {w(0x190)} {w(0x194)} {byte(part + 0x1CD)} {w(0x1D0)} "
                   + " ".join(f"{each:x}" for each in (*guest.words(part + 0x1D4, 24), *(number for color in now["colors"] for number in color)))
                   + "".join(f" change {which} " + " ".join(f"{each:x}" for each in change) for which, change in sorted(now["changes"].items())))
        done = sorted(out, key=lambda line: line[:5] in ("keeps", "door ", "light"))    # ours knows only at the end what is kept
        done[-2:-2] = sounds_noted.said()
        out.clear()
        return done


KINDS = ("POWER_BEAM", "CHARGE_BEAM", "MISSILE", "POWER_BOMB", "MELEE_CHARGE_BEAM", "ICE_BEAM", "BOMB")
SIDES = ("POWER_BEAM|ICE_BEAM|MISSILE|BOMB|POWER_BOMB", "CHARGE_BEAM|POWER_BOMB", "MISSILE", "MELEE_CHARGE_BEAM", "ALL", "-", "NOTHING", "POWER_BEAM|CHARGE_BEAM")
ACTIONS = ("-", "open", "opened", "close", "closed", "openBroken")


def door_requests(rng, fresh):
    a, f = rng.choice, lambda *values: bits(rng.choice(values))
    x, y = a((0, 3050, -18950)), a((0, 1100, 5400))

    def around():
        away = a((0, 99, 100, 101, 130.5, 131, 150, 350, 399.9, 400, 401, 600, 3000)) * a((1, -1))
        return ("around", bits(x), bits(y), bits(x + away), bits(y + a((0, 150, 150, 310, 312, 560, -260, 900))), f(60, 60, 80, 900), f(150, 180), f(200, 0, 900), f(320, 0), a(ACTIONS), a((0, 1, 2, 2)),
                f(-1, 0, 0.5), f(-1, 1, 0.5), a((3, 3, 3, 7, 15, 1, 0, 2)) | a((0, 0, 0, 16)))
    yield around()
    if fresh:
        yield "level", f(-1, 0, 3, 0.1), f(-1, 0, 100, 200, 201, 400), a((0, 0, 0, 1)), a(("-", "-", "LE_Shield", "LE_None")), a((0, 1, 1, 2)), a((0, 0, 1, 3))
        yield "sides", *(a(SIDES) for _ in range(4))
        yield ("pre_begin",)
        yield ("begin",)
    locks = ("lock", "lock", "lock_at_once", "script_locks", "unlock", "unlock", "unlock") if rng.random() < 0.3 else ()
    for _ in range(9):
        what = a(("around", "hit", "hit", "hit", "hit", "step", "step", "step", "step", "renew", "entered", "left", "left", "reset", "close", "safe", "pre_begin", "looks", "looks", "looks", *locks))
        if what == "around":
            yield around()
        elif what == "looks":                                    # above all how bright the first is
            yield what, *(f(0, 0.2, 0.75, 1) for _ in range(3)), f(0, 0, 0.0005, 0.002, 0.3, 0.4985, 0.4995, 0.5, 0.5, 0.5005, 0.5015, 1, 1), *(f(0, 0.3, 1) for _ in range(8))
        elif what == "step":
            yield what, f(1 / 30, 0.2, 0.2, 1, 3)
        elif what == "hit":
            normal = a(((-1, 0), (1, 0), (-1, 0), (1, 0), (0, 1), (0, -1), (-0.95, 0.3), (0.95, 0.3), (0.89, 0.45), (-0.7, 0.7), (0.001, 0.9995), (0, 0)))
            yield what, a((3, 3, 3, 3, 3, 3, 19, 19, rng.randrange(32))), f(0, 0, 0, 0, 1), sum({1 << a((0, 0, 10, 2, 5, 8, 1, 4)) for _ in range(a((1, 1, 2, 3)))}), \
                a((0x38, 0x38, 0x38, 0x10, 0x20, 0)), f(1, -1, 0, 0.5), *map(bits, normal), bits(x + a((-1, 1, -0.95, 1.05, -99, 99, -101, 101, 500, -500)))
        else:
            yield (what,)


LAYERS = ("HITTABLE_PROP", "PLAYER_COLLISIONS|HITTABLE_PROP|AI", "GENERIC", "ALL", "", "NONE")
ALL_KINDS = ("door", "damage", "body", "")


class Colliders:
    def __init__(self):
        begin()
        now.update(tag=0, in_frame=0, takes_out=False)
        self.part, self.entity, self.count, self.settings, self.tags = room(0x94), entity_of(), 0, room(0x50), []
        guest.call(0x361D58, self.part)
        guest.put(self.part + 8, self.entity)
        guest.put(self.part + 0x28, self.settings)
        guest.put(self.entity + 0x15C, room(0x34))
        self.ice = room(0xA0)
        guest.put(link := room(12), 0, 100, self.ice)
        guest.put(self.part + 0x90, link)

    def do(self, what, *given):
        part = self.part
        if what == "rows":
            rows = room(0x1C * len(given))
            for i, each in enumerate(given):
                kind, layers = each.split("/")
                guest.new_name(rows + 0x1C * i, b"some")
                guest.new_name(rows + 0x1C * i + 4, kind.encode())
                uc.mem_write(rows + 0x1C * i + 0x14, struct.pack("<H", int(layers, 16)))
                collider = room(0x90)
                uc.mem_write(collider + 0x88, struct.pack("<H", int(layers, 16)))
                guest.put(rows + 0x1C * i + 0x18, collider)
            guest.put(part + 0x30, rows, len(given))
            self.count = len(given)
        elif what == "tag":                                      # its texts: kinds and layers, four times. All are there: the original reads through null for one that isn't
            names = (b"Colliders Enabled", b"Layers Enabled", b"Colliders Disabled", b"Layers Disabled")
            rows, data = room(0xC * 8), b""
            for i, text in enumerate(given):
                guest.put(rows + 0xC * i, guest.hash_of(names[i % 4] + (b" (2)" if i > 3 else b"")), len(data), ord("s"))
                data += text.strip("+").replace("~", " ").encode() + b"\0"
            span, values = room(0xC), room(0x54)
            guest.put(values, rows, 8)
            uc.mem_write(values + 0x30, bytes(uc.mem_read(stream(data), 0x24)))
            guest.put(span + 8, values)
            self.tags.append(span)
        elif what == "says":
            now.update(tag=self.tags[given[0] - 1] if given[0] else 0, takes_out=bool(given[1]), in_frame=self.tags[given[2] - 1] if given[2] else 0)
            uc.mem_write(self.ice + 0x44, bytes([given[3]]))
        elif what == "more":                                     # as scripts and movements do
            collider = word(word(part + 0x30) + 0x1C * given[0] + 0x18)
            guest.call(0x1D2730, collider, given[1])
        elif what != "nothing":
            uc.reg_write(S[0], bits(1 / 30))
            guest.call({"step": 0x14B344, "renew": 0x35FFD0, "on": 0x361D34, "off": 0x35EF6C}[what], part)
        layers = "".join(f" {word(word(word(part + 0x30) + 0x1C * i + 0x18) + 0x88) & 0xFFFF:x}" for i in range(self.count))
        out.append(f"colliders{layers} in {byte(part + 0x48)} was {byte(part + 0x4A)} {byte(part + 0x4B)} says {int(word(part + 0x4C) != 0)}")
        done = out[:]
        out.clear()
        return done


def collider_requests(rng, fresh):
    a = rng.choice
    if fresh:
        yield "rows", *(f"{a(ALL_KINDS)}/{a((0x40A, 0x81, 0, 0x1CAB, 0xFFFF)):x}" for _ in range(rng.randrange(1, 5)))
        for _ in range(4):
            names = lambda: a(("+", "door", "door", "door,damage", "body,,door", "damage,", "door,~body", "none"))   # noqa: E731
            yield "tag", *(names() if i % 2 == 0 else a(LAYERS) or "+" for i in range(8))
    for _ in range(12):
        what = a(("says", "says", "step", "step", "step", "on", "off", "renew", "more"))
        if what == "says":
            yield what, rng.randrange(5), a((0, 0, 1)), a((0, 0, 1, 2, 3, 4)), a((0, 0, 1, 2, 5))
        elif what == "more":
            yield what, 0, a((0x40A, 0, 0x80, 0xFFFF))
        else:
            yield (what,)


def main():
    kind = "colliders" if sys.argv[1:] == ["colliders"] else "door"
    rng = random.Random(kind)
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each or "+" if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    if kind == "door":                                          # which has no rows of colliders
        guest.CALLED[0x35F810] = lambda: 0
        guest.HOOKS[0x35F810] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x35F810, end=0x35F810)
    count = 0
    for _ in range(700):
        theirs = Door() if kind == "door" else Colliders()
        wanted, got = theirs.do("nothing"), send("new", kind)
        requests = []
        for line in (each for turn in range(3) for each in (door_requests if kind == "door" else collider_requests)(rng, turn == 0)):
            if wanted != got:
                break
            requests.append(line)
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if kind == "door":
                of_it, light = wanted[-2].split(), wanted[-1].split()
                at_light = real(int(light[5], 16)), light[4] != "0"
                found.update(each for each, is_so in (("rests", at_light == (0.5, True)), ("is as bright as can be", at_light == (1, True)), ("goes out", at_light[0] == 0 and "change" in light), ("flashes", light[7] not in ("0", "bdcccccd")),
                                                      ("is red", light[6] == "1"), ("pales", light[1] == "1"), ("was seen open", light[2] == "1"), ("changes", "change" in light), ("in a cutscene", now["cutscene"] and of_it[5] == "3"), ("locked", of_it[5] == "3"), ("waits for her", of_it[-3] == "1")) if is_so)
            found.update([line[0]] + [each for each in wanted if each[:5] not in ("door ", "light", "colli", "sound", "ends ")] + [f"{each.split()[0]} {name}" for each in wanted for name in re.findall(r"^(?:sound|ends).*/(\w+)\.wav", each)] + ([wanted[-1].split(" in ")[0]] if kind != "door" else []))
        if wanted != got:
            raise SystemExit(f"{kind}, request {count}: {requests}\n  original {wanted}\n  ours     {got}")
    if kind == "door":
        for each in ("answers 0", "answers 1", "answers 2", "answers 8", "answers 9", "starts open 0", "starts open 14", "starts openBroken 0", "starts opened 0", "starts close 0", "starts closed 0", "at its end", "locks 0", "locks 1", "unlocks 0", "unlocks 1", "locked", "waits for her", "rests", "is as bright as can be", "goes out", "flashes", "is red", "pales", "was seen open", "changes", "in a cutscene", "ahead actors/props/door/fx/door_open_overcharge.bcptl 1 0", "takes actors/props/door/fx/doorchargecharge_heatfx.bcptl 0 0", "keeps entity_Door001_dead 1", "sound door_fail", "sound doorfire_closed", "sound doorfire_opened", "ends doorfire_closed", "ends doorfire_opened"):
            if found[each] < 20:
                raise SystemExit(f"hardly any case of {each}: {found}")
        print(f"{count} requests alike, {found['answers 8']} hits open a door, {found['answers 2']} don't, {found['answers 9']} won't before it is charged, {found['starts close 0']} times it closes")
    else:
        print(f"{count} requests alike")


if __name__ == "__main__":
    main()
