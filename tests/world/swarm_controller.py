#!/usr/bin/env python3
"""A swarm of pictures, ours (src/game/world/billboard_component.h, billboard_group.h, billboard_parts.h, swarm_controller.h) against the original's: what its settings' lists are read as (0x4100B4, 0x441B5C), how its groups
are made, turned on and off and take their steps, how large and how loud it is (0x356960, 0x3568CC, 0x357130, 0x356024, 0x356C54, 0x35703C, 0x3560D4), its colliders (0x40EA48, 0x40ECF0) and its life part (0x3B1A14,
0x3B1CC4, 0x3B1CB4), and its controller: the beginning with the drops counted out (0x3E20B4, 0x3E3D74, 0x43A85C, 0x5C9F48, 0x5CA0C4), how a group goes to a place (0x3E1210, 0x3E1F20), hits of every kind (0x356E74, 0x3E336C,
0x3E2980, 0x3E2BF8, 0x3E2F30, 0x3E1544, 0x54627C, 0x309498), her blow and her armor (0x3E143C, 0x3E2E40), what its attack part makes of a touch (0x3A0C5C, 0x3A0A5C, 0x3A0BC4), and how the creatures die (0x3E1CFC, 0x3E30BC). Drawn swarms, hits that go by, several lives, sounds that end,
missing parts. After each request what was asked for, every group, picture and collider, the lives and the next random number are compared.

Stood in for: the texture and the pass as in `picture_pool`, sounds, the effect of a blow (0x1A058C), what falls (0x2B3D84, of which `drops` has its own requests), how the base hurts (0x2E58C4, `attack`), the life part's end (vtable +0x88), colliders being made
(0x35E4B4), what classes and settings say of themselves, a level's paths. Some swarms flock (0x439CFC, 0x439A64, 0x5C9854), about a target
that goes along a path (0x6A8270, 0x439300, 0x439778); of the others the kinds' own ways of a controller are stood in for: how fast a group goes and where to (vtable +0xB8, +0xBC). Run by the test ledger
(docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import picture_pool as pool  # noqa: E402
from picture_pool import bits, byte, flags, guest, real, room, uc, word  # noqa: E402

STATE = 0x7CC11C, 0xE4                             # of the random numbers
ZERO, ONE = 0, bits(1)
NAMES = {0x707EC8: b"BILLBOARD", 0x707F58: b"CIRCLE", 0x708044: b"COLLISION", 0x708170: b"DEFAULT", 0x7081F8: b"DROP", 0x708230: b"", 0x707CE4: b"CONTROLLER", 0x745400: b"CONTROLLER", 0x7467F8: b"death", 0x7467FC: b"impact", 0x746800: b"impact2"}
SLOTS = {name: guest.RETURN + 0x9A0 + 4 * i for i, name in enumerate(("dies", "speed", "target", "arrived", "group died", "lines", "line", "places", "place", "point"))}
BOMB, REST = 0xB0B0, 0xB0C0
out, found, now = [], collections.Counter(), {}
hexes = lambda numbers: "".join(f" {each:x}" for each in numbers)            # noqa: E731
real_of = lambda number: struct.unpack("<f", struct.pack("<I", number))[0]   # noqa: E731
floats = lambda first, count: [uc.reg_read(guest.arm.UC_ARM_REG_S0 + first + i) for i in range(count)]   # noqa: E731
on_stack = lambda i: word(uc.reg_read(guest.arm.UC_ARM_REG_SP) + 4 * i)      # noqa: E731
said = lambda at: guest.said(at)                                             # noqa: E731


def say(line, answer=0):
    out.append(line)
    return answer


def writes():
    text = guest.text_at(guest.arg(1))
    if text == b"group%d":
        text = b"group%d" % guest.arg(2)
    elif text == b"%s%d.wav":
        text = guest.text_at(guest.arg(2)) + b"%d.wav" % guest.arg(3)
    else:
        raise SystemExit(f"another text is made: {text}")
    uc.mem_write(guest.arg(0), text + b"\0")
    return 0


def new_collider():
    part = guest.arg(0)
    its = [said(guest.arg(1)), said(guest.arg(2)), said(guest.arg(3)), on_stack(1) & 0xFFFF, said(on_stack(0)), on_stack(2) & 0xFF]
    if its[2:] != ["", 0x1100, "CIRCLE", 1] or its[0] != its[1]:
        raise SystemExit(f"another collider: {its}")
    self = now["world"]
    at = room(0x90)
    guest.put(at + 0x74, shape := room(0x54))
    guest.put(shape, 0x6E74E0)
    guest.new_name(at + 0x28, its[0].encode())
    for i in range(4):
        guest.put(at + 0x34 + 0x14 * i, ONE)
    flags(at + 0x8A, 1), flags(at + 0x8E, 1)
    row = word(part + 0x30) + 0x1C * len(self.colliders)
    guest.new_name(row, its[0].encode()), guest.new_name(row + 4, its[1].encode()), guest.new_name(row + 8, b"")
    flags(row + 0xC, 1)
    guest.put(row + 0x10, 0, its[3], at)
    guest.put(at + 0x24, len(self.colliders))      # 0x35E638
    self.colliders.append(at)
    guest.put(part + 0x34, len(self.colliders))
    return at


def begins():
    self = now["world"]
    say(f"begins {said(guest.arg(3))} {said(on_stack(1))} {guest.arg(2)} {on_stack(0) & 0xFF}{hexes(floats(0, 3))}")
    self.sound = its = room(8)
    guest.put(its, its, 1)
    guest.put(guest.arg(0), its, 1)
    return 0


def once():
    say(f"once {said(guest.arg(3))} {said(on_stack(2))} {guest.arg(2)} {on_stack(1) & 0xFF}{hexes(floats(0, 5))}{hexes(guest.words(on_stack(0), 3))}")
    guest.put(guest.arg(0), 0, 0)
    return 0


def ends(line):
    self = now["world"]
    if guest.arg(1) != self.sound:
        raise SystemExit("another sound ends")
    guest.put(self.sound, 0, 0)
    return say(line)


def louder():
    if word(guest.arg(0)) != now["world"].sound:
        raise SystemExit("another sound's loudness")
    return say(f"loudness{hexes(floats(0, 1))}")


def falls():
    if word(now["world"].controller + 0x6C) & 0x200:       # what the armor killed leaves nothing (`drops`)
        return 0
    say(f"falls{hexes(guest.words(guest.arg(1), 3))}")
    uc.mem_write(STATE[0], now["seven"])
    return 0


def read_names():
    for name, at in zip(now["given"], (guest.arg(2), guest.arg(3))):
        uc.mem_write(at, name.encode() + b"\0")
    return len(now["given"])


def named_way():
    return now["world"].paths.get(guest.text_at(guest.arg(1)).decode(), 0)


def goes_to():
    real(*(now["target"] if now["speed"] else (0, 0, 0)))
    return 0


def part_named():
    return now["world"].parts.get(said(guest.arg(1)), 0) if guest.arg(0) == now["world"].swarm else 0


def is_of():
    if guest.arg(1) == BOMB:
        return int(now["is bomb"])
    return guest.arg(0)


def hurts():
    if (guest.arg(0), guest.arg(1), guest.arg(3)) != (now["world"].attack, now["world"].samus, 0):
        raise SystemExit("another is hurt")
    return say(f"hurts{hexes([word(guest.arg(2) + 4)])}", 7)


def number_of(which):
    return now["world"].index[(which, guest.arg(0))]


STANDS = {
    0x2E58C4: hurts,
    0x1035B8: writes, 0x35E4B4: new_collider, 0x16C948: begins, 0x1B1CA8: once, 0x1B237C: lambda: ends("stops"), 0x1E490C: lambda: ends(f"fades{hexes(floats(0, 2))}"), 0x19BB6C: louder,
    0x1A058C: lambda: say(f"effect {said(guest.arg(1))}{hexes(floats(0, 10))}"), 0x301920: lambda: guest.new_name(room(4), b"system/fx/generic/energyblock.bcptl") if (guest.arg(0), guest.arg(1)) == (2, 3) else 1 / 0,
    0x2B3D84: falls, 0x1A3BEC: lambda: guest.arg(0), 0x1E9878: part_named, 0x1EB828: is_of, 0x11EC9C: lambda: BOMB, 0x1D0E40: read_names, 0x59D734: named_way, 0x59DA4C: lambda: now["world"].shape,
    0x35DBAC: lambda: 0, 0x2499C8: lambda: 0, 0x2499DC: lambda: 0, 0x2498D0: lambda: 0, 0x35EE08: lambda: 0, 0x1A5654: lambda: now["plays"], 0x1B17B8: lambda: say(f"holds {said(guest.arg(1))} 1", 1) if said(guest.arg(1)) else 1,
    **{each: lambda: REST for each in (0x1A94D4, 0x125C50, 0x125F30, 0x12309C, 0x11F014)},
    SLOTS["dies"]: lambda: say(f"dies {guest.arg(1)} {guest.arg(2)}"), SLOTS["speed"]: lambda: real(now["speed"]) or 0, SLOTS["target"]: goes_to, SLOTS["arrived"]: lambda: say(f"arrived {guest.arg(1)}"),
    SLOTS["group died"]: lambda: say(f"group {guest.arg(1)} died"), SLOTS["lines"]: lambda: word(guest.arg(0) + 4), SLOTS["line"]: lambda: word(word(guest.arg(0) + 8) + 4 * guest.arg(1)),
    SLOTS["places"]: lambda: word(guest.arg(0) + 4), SLOTS["place"]: lambda: word(word(guest.arg(0) + 8) + 4 * guest.arg(1)), SLOTS["point"]: lambda: guest.arg(0) + 4,
}


def stand_in(at, its):
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


for at, its in STANDS.items():
    stand_in(at, its)


class Original:
    renews, counts = 0x43A810, 0x3E24A0

    def __init__(self, seed, pictures, numbers, names, controller, lives, tunables, mode, place, drift):
        self.base = pool.Original()
        out.clear()
        now.update({"world": self, "plays": 0, "speed": 0, "target": (0, 0, 0), "is bomb": False})
        for at, text in NAMES.items():
            guest.new_name(at, text)
        guest.call(0x101000 | 1, 7)
        now["seven"] = bytes(uc.mem_read(*STATE))
        self.colliders, self.paths, self.sound, self.shape = [], {}, 0, room(8)
        self.swarm, self.samus, self.by = (room(0x1C8) for _ in range(3))
        for entity in (self.swarm, self.samus, self.by):
            self.put_at(entity, (0, 0, 0))
            guest.put(entity + 0xBC, 7)
        self.put_at(self.swarm, place)
        guest.put(self.swarm + 0x11C, drift)
        b, c = self.of_pictures, self.of_controller = room(0xB8), room(0xF8)
        guest.call(0x410708, b), guest.call(0x5181A0, c)
        guest.call(0x4100B4, b, self.stream(pictures)), guest.call(0x441B5C, c, self.stream(controller))
        groups, radius, least, most, own, columns, rows, *color = numbers[:7 + 8]
        any_brightness, any_color, alpha = color[3], color[4:7], color[7]
        any_alpha, factor, group_factor, turned, many, near, far, impacts, impact_near, impact_far = numbers[15:]
        guest.put(b + 0x30, groups, radius, least, most, own), guest.put(b + 0x48, columns, rows, *color[:3], any_brightness, *any_color, alpha, any_alpha)
        guest.put(b + 0x7C, factor), guest.put(b + 0x84, group_factor), flags(b + 0x88, turned), guest.put(b + 0x98, many), guest.put(b + 0xA0, near, far), guest.put(b + 0xAC, impacts, impact_near, impact_far)
        for at, name in zip((0x44, 0x74, 0x78, 0x80, 0x94, 0x9C, 0xA8), names):
            guest.new_name(b + at, b"" if name == "-" else name.encode())
        guest.put(c + 0x44, lives[0]), guest.put(c + 0x4C, lives[1] & 0xFFFFFFFF), guest.put(c + 0xD4, lives[2])
        for offset, value in zip((0x3C, 0x40, 0x44, 0x48, 0x38), tunables):
            guest.put(0x78E164 + offset, value)
        self.pictures, self.controller, self.collision, self.life = room(0xB0), room(0x168), room(0x9C), room(0xBC)
        guest.call(0x356820, self.pictures), guest.call(0x43B2B0, self.controller), guest.call(0x40E9F0, self.collision), guest.call(0x3B19BC, self.life)
        self.parts = {"BILLBOARD": self.pictures, "CONTROLLER": self.controller, "COLLISION": self.collision, "LIFE": self.life, "DROP": room(0x10)}
        for part, settings in ((self.pictures, b), (self.controller, c), (self.collision, room(0x60)), (self.life, room(0x60))):
            guest.put(part + 8, self.swarm)
            guest.put(part + 0x28, settings)
        self.attack, self.of_attack = room(0xA8), room(0xBC)
        guest.put(self.attack + 8, self.swarm), guest.put(self.attack + 0x28, self.of_attack)
        guest.call(0x3A0C5C, self.attack)
        guest.put(self.pictures + 0x30, b), guest.put(self.controller + 0x5C, c), guest.put(self.controller + 0x70, c)
        own = room(0x100)
        uc.mem_write(own, bytes(uc.mem_read(0x6DF730, 0x100)))
        for at, its in ((0x80, 0x3E20A8), (0x84, 0x3E336C), (0xAC, 0x3E20B0), (0xB8, SLOTS["speed"]), (0xBC, SLOTS["target"]), (0xB4, SLOTS["arrived"]), (0xA8, SLOTS["group died"])):
            guest.put(own + at, its)
        self.slots = own
        guest.put(self.controller, own), guest.put(self.controller + 0xBC, mode)
        own = room(0x100)
        uc.mem_write(own, bytes(uc.mem_read(0x6D7D64, 0x100)))
        guest.put(own + 0x88, SLOTS["dies"]), guest.put(self.life, own)
        guest.put(self.collision + 0x30, room(0x1C * 16), 0, 16), flags(self.collision + 0x48, 1)
        guest.put(self.swarm + 0x1A0, self.collision), guest.put(self.swarm + 0x12C, self.life)
        self.hers, self.bomb = room(0x90), room(0x2E0)
        guest.put(self.hers + 0x24, 0xFFFFFFFF)
        self.circle, self.box = room(0x54), room(0x54)
        guest.put(self.circle, 0x6E74E0), guest.put(self.box, 0x6E74B8)
        guest.call(0x101000 | 1, seed)

    def put_at(self, entity, place):
        for i in range(3):
            guest.put(entity + 0x64 + 0x14 * i, ONE), guest.put(entity + 0x70 + 0x10 * i, place[i])

    def stream(self, data):
        guest.call(0x1D13D4, at := room(0x24))
        uc.mem_write(filled := room(len(data)), data)
        uc.mem_write(guest.STACK_TOP - 64, bytes(16))
        guest.call(0x1D1378, at, filled, len(data), 1)
        guest.put(at + 0xC, 0)                     # from its start
        return at

    def way(self, lines):
        def thing(size, slots, *numbers):
            at, table = room(size), room(0x40)
            for offset, name in slots.items():
                guest.put(table + offset, SLOTS[name])
            guest.put(at, table, *numbers)
            return at

        def listed(all_):
            guest.put(at := room(4 * len(all_) + 4), *all_, 0)
            return at
        rows = [thing(0x10, {0xC: "places", 0x10: "place"}, len(line), listed([thing(0x10, {8: "point"}, *each) for each in line])) for line in lines]
        return thing(0x10, {0x10: "lines", 0x14: "line"}, len(rows), listed(rows))

    def group(self):
        guest.call(0x1C8ED8, self.base.pool, word(self.pictures + 0x34))
        return uc.reg_read(guest.R[0])

    def do(self, what, *given):
        c = guest.call
        if what == "path":
            name, kind, lines = given
            self.paths[name] = self.way(lines)
            now["given"] = ("shape", name) if kind == 3 else (name,)
            c((0x3E10AC, 0x3E1110, 0x3E13D4, 0x43959C)[kind], self.controller, room(4))
            return []
        if what == "shape":
            kind, corners, closed = given
            self.shape = room(0x90) if kind else 0
            if kind:
                guest.put(self.shape, 0x6E7610 if kind == 2 else 0x6E74E0)
            if kind == 2:
                guest.put(self.shape + 0x44, all_ := room(0x30 * len(corners) + 4), len(corners), len(corners))
                for i, line in enumerate(corners):
                    guest.put(all_ + 0x30 * i, at := room(0xC * len(line) + 4), len(line), len(line)), flags(all_ + 0x30 * i + 0x1C, closed, 1)
                    for k, corner in enumerate(line):
                        guest.put(at + 0xC * k, *corner, 1)
            return []
        if what == "flocks":
            guest.put(self.of_controller + 0x30, given[0]), guest.put(self.of_controller + 0xD8, *given[1:8]), flags(self.of_controller + 0xF4, given[8])
            for at in (0x80, 0x84, 0xAC, 0xB8, 0xBC):
                guest.put(self.slots + at, word(0x6DF730 + at))
            return []
        if what == "made":
            c(0x356960, self.pictures)
        elif what == "renew":
            c(0x3568CC, self.pictures), c(self.renews, self.controller)
        elif what == "on":
            c(0x357130, self.pictures)
        elif what == "off":
            c(0x356024, self.pictures)
        elif what == "away":
            c(0x356C54, self.pictures)
        elif what == "begins":
            c(0x40EA48, self.collision), c(0x3B1A14, self.life), c(0x3A0A5C, self.attack), c(0x3E20B4, self.controller), c(0x3E3D74, self.controller)
        elif what == "steps":
            which, delta, *place = given[:5]
            now["plays"] = self.samus if which & 1 else 0
            self.put_at(self.samus, place)
            if which & 2 and self.sound:
                guest.put(self.sound, 0, 0)
            now["speed"], now["target"] = given[5], given[6:]
            for address, part in ((0x35703C, self.pictures), (0x3E1210, self.controller), (0x40ECF0, self.collision)):
                real(delta)
                c(address, part)
        elif what in ("hit", "armor", "blow"):
            damage, kinds, group, how, *rest = given
            hit = room(0x80)
            c(0x20EE08, hit)
            guest.put(hit + 4, damage), guest.put(hit + 0x64, kinds), guest.put(hit + 0x28, *rest[:6]), guest.put(hit + 0x50, rest[6])
            circle, *box = rest[7:12]
            guest.put(self.circle + 0x4C, rest[12])
            guest.put(self.hers + 0x74, self.circle if circle else self.box, *box), flags(self.hers + 0x8E, 0)
            self.put_at(self.by, rest[13:16]), guest.put(self.by + 0xA4, *rest[16:19]), guest.put(self.bomb + 0x2B4, rest[19])
            guest.put(self.by + 0x148, self.bomb if how & 12 else 0)
            now["is bomb"] = bool(how & 4)
            guest.put(hit + 8, self.by if how & 1 else 0), guest.put(hit + 0x54, self.hers if how & 2 else 0)
            touched = self.colliders[group] if group < len(self.colliders) else self.hers
            if what == "hit":
                guest.put(hit + 0x20, touched)
                c(0x3B1CC4, self.life, hit)
                say(f"answer {uc.reg_read(guest.R[0])}{hexes(guest.words(hit + 0x28, 3))} {word(hit + 0x50):x}")
            elif what == "armor":
                guest.put(hit + 0x20, self.hers), guest.put(hit + 0x54, touched)
                c(0x3E2E40, self.controller, self.by, hit)
            else:
                touch, link = room(0x38), room(0xC)
                guest.put(link, 0, 1, touched)
                guest.put(touched + 4, link)
                guest.put(touch, link, 0xFFFFFFFF, *rest[:6]), guest.put(touch + 8 + 0x28, rest[6])
                guest.put(guest.STACK_TOP - 64, int(bool(how & 16)))
                c(0x3E143C, self.controller, self.by, self.hers, touch)
        elif what == "touches":
            group, damage, most = given
            guest.put(hit := room(0x80), 0, damage)
            guest.put(self.of_attack + 0xB8, most)
            guest.put(hit + 0x54, 0 if group == 0xFF else self.colliders[group] if group < len(self.colliders) else self.hers)
            c(0x3A0BC4, self.attack, self.samus, hit, 0)
            say(f"answer {uc.reg_read(guest.R[0])}")
        elif what == "through":
            c(0x3B1CB4, self.life, 0, given[0])
            say(f"through {uc.reg_read(guest.R[0])}")
        elif what == "numbers":
            which = given[0]
            c(0x5B4FA0, self.collision, self.colliders[which] if which < len(self.colliders) else self.hers)
            number = uc.reg_read(guest.R[0])
            c(self.counts, self.controller, which - 1 & 0xFFFFFFFF)
            say(f"number {number - (1 << 32) if number >> 31 else number} left {uc.reg_read(guest.R[0])}")
        return self.state()

    def moves(self, at):
        name = lambda its: said(its) if its else "-"   # noqa: E731
        return f" {name(word(at + 8))} {name(word(at + 0x10))}{hexes((word(at + 0xC), byte(at + 0x14), *guest.words(at + 0x18, 6), byte(at + 0x30), word(at + 0x34)))}"

    def state(self):
        b, group = self.pictures, self.group()
        groups = word(b + 0x38)
        count = word(self.of_pictures + 0x30) if groups else 0
        held = word(group + 0xC) if group else 0
        lines = [f"swarm {int(bool(group))} {count}{hexes([byte(held + 0xE1)]) if group else ''}{hexes((word(b + 0x64), int(self.heard()), *guest.words(b + 0x68, 4), *guest.words(b + 0x80, 3), word(b + 0x7C), byte(self.swarm + 0x40)))}"]
        first, pictures = (word(group + 8), word(group + 4)) if group else (0, 0)
        for i in range(count):
            g = groups + 0x84 * i
            its = guest.words(word(g + 0x2C), word(g + 0x30)) if word(g + 0x30) else ()
            lines.append(f"group{hexes((byte(g + 0x14), word(g + 0x10), int(word(g + 4) == self.swarm), byte(g + 0x28), word(g + 0x18) if word(g + 4) else ONE, *guest.words(g + 0x1C, 3), *guest.words(g + 0x64, 3)))}{self.moves(g + 0x44)}"
                         + hexes((each - first) // pool.PICTURE for each in its))
        name = lambda its: said(its) if its else "-"   # noqa: E731
        for i in range(pictures):
            p = first + pool.PICTURE * i
            drawn = word(p + 0xC)
            lines.append(f"picture{hexes(((word(p + 8) - groups) // 0x84 + 1 if word(p + 8) else 0, byte(p + 0x14), byte(p + 0x24), byte(p + 0x7C), *guest.words(p + 0x18, 3)))} {name(word(p + 0x28))} {name(word(p + 0x2C))}"
                         f"{hexes((word(p + 0x30), word(p + 0x38)))}{self.moves(p + 0x3C)}{hexes((*guest.words(p + 0xA8, 4), *guest.words(drawn, 3), *uc.mem_read(drawn + 0x1C, 5)))}")
        for at in self.colliders:
            lines.append(f"collider {byte(at + 0x8A)}{hexes((word(at + 0x40), word(at + 0x50), word(at + 0x60), *guest.words(word(at + 0x74) + 0x44, 3)))}")
        c = self.controller
        for i in range(word(c + 0x48)):
            g = word(c + 0x44) + 0x2C * i
            lines.append(f"lives{hexes((byte(g), byte(g + 1), word(g + 0x28), *guest.words(g + 4, 3), *guest.words(word(g + 0x10), word(g + 0x14)), *self.way_of(i)))}")
        lines += self.leads(f"controller{hexes((byte(c + 0x60), *guest.words(c + 0x64, 3)))}")
        guest.call(0x103580 | 1)
        lines.append(f"drew {uc.reg_read(guest.R[0]):x}")
        return lines

    def way_of(self, group):
        c = self.controller
        return guest.words(word(c + 0x74) + 0xC * group, 3) if group < word(c + 0x78) else ()

    def leads(self, line):
        """What the kind of controller has of its own."""
        c = self.controller
        return [f"{line}{hexes((*guest.words(c + 0x90, 6), word(c + 0x8C), *guest.words(c + 0xA8, 5), word(word(c + 0xC8) + 8)))} {next((name for name, at in self.paths.items() if at == word(c + 0x144)), chr(45))}"]

    def heard(self):
        its, use = guest.words(self.pictures + 0x5C, 2)
        return its and use and word(its) and word(its + 4) == use


KINDS = [0x1, 0x1, 0x2, 0x2000, 0x4000, 0x8000, 0x4, 0x8, 0x10, 0x20, 0x40, 0x200, 0x400, 0x80000000, 0x80000000, 0x800, 0x14, 0]


class Course:
    """Both sides, and what a drawn swarm is."""

    def __init__(self, rng, ours):
        self.rng, self.ours, self.done = rng, ours, []

    def ask(self, line, *given):
        self.done.append(line)
        print(line, file=self.ours.stdin, flush=True)
        mine = []
        for each in iter(self.ours.stdout.readline, ".\n"):
            if not each:
                sys.exit("ours stopped at\n  " + "\n  ".join(each[:300] for each in self.done[-6:]))
            mine.append(each.rstrip("\n"))
        expected = [*(self.theirs.do(line.split()[0], *given) if given or line.split()[0] != "new" else []), ]
        expected = out + expected
        out[:] = []
        if mine != expected:
            where = next((i for i, (x, y) in enumerate(zip(mine, expected)) if x != y), min(len(mine), len(expected)))
            sys.exit(f"request {len(self.done)} differs at line {where}:\n  theirs {expected[where:where + 3]}\n  ours   {mine[where:where + 3]}\n  " + "\n  ".join(each[:400] for each in self.done[-6:]))
        for each in expected:
            what = each.split()[0]
            if what == "controller" and line.startswith("steps") and now["flocks"]:
                following, goes = int(each.split()[12], 16), "along its path" if each.split()[17] == "2" else "at rest"
                found[f"round {goes}"] += following < now.get("following", 0)
                found[f"flocks {goes}"] += 1
                now["following"] = following
            if what == "controller" and now["flocks"]:
                state = each.split()[17:]
                if line.startswith("hit") and state != now.get("goes") and state[0] == "2":
                    found["goes along a shape's path" if int(state[1][-1]) > 2 else "goes along its own path"] += 1
                now["goes"] = state
            if what not in ("swarm", "group", "picture", "collider", "lives", "controller", "link", "bees", "goes", "thrower", "drew") or (what == "group" and each.endswith("died")):
                found["a group died" if what == "group" else what if what != "answer" else "answer " + each.split()[1]] += 1
        return expected

    def say(self, what, *given):
        return self.ask(" ".join([what, *(f"{each & 0xFFFFFFFF:x}" for each in given)]), *given)

    def hit(self, what, groups, may_be=KINDS):
        """At one of the creatures, or a little beside it."""
        rng = self.rng
        a, flag = rng.choice, lambda chance=0.5: int(rng.random() < chance)
        some = lambda low, high: bits(rng.uniform(low, high))   # noqa: E731
        value = lambda number: struct.unpack("<f", struct.pack("<I", number))[0]   # noqa: E731
        state = self.theirs
        first = word(state.group() + 8)
        which = rng.randrange(word(state.group() + 4))
        guest.call(0x5AA8C0, first + pool.PICTURE * which)
        at = [value(each) for each in floats(0, 3)]
        its = word(first + pool.PICTURE * which + 8)
        group = (its - word(state.pictures + 0x38)) // 0x84 if its and flag(0.93) else rng.randrange(groups + 1)
        beside = a((2, 10, 60, 300))
        near = [each + rng.uniform(-beside, beside) for each in at[:2]] + [at[2]]
        toward = [rng.uniform(-1, 1), rng.uniform(-1, 1), 0]
        size = sum(each * each for each in toward) ** 0.5 or 1
        toward = [each / size for each in toward]
        from_ = [each - 80 * to for each, to in zip(near, toward)]
        wide, high = rng.uniform(4, 60), rng.uniform(4, 60)
        stands = [near[0] + rng.uniform(-90, 90), near[1] + rng.uniform(-60, 20), 0]
        how = (1 if flag(0.95) else 0) | (2 if flag(0.93) else 0) | a((0, 4, 4, 8)) | a((0, 16, 16))
        kinds = a(may_be)
        if not how & 1:                            # the original reads through null
            kinds &= ~(0x30 | 0x80000000)
            how |= int(what != "hit")
        self.say(what, some(1, 60) if flag(0.6) else bits(1000), kinds, group, how, *map(bits, from_), *map(bits, toward), a((0x20, 0x20, 0x28, 0)), flag(0.8), *map(bits, (near[0] - wide, near[1] - high, near[0] + wide, near[1] + high)),
                   some(5, 60), *map(bits, stands), 0, bits(a((-1.5, 1.5)) + rng.uniform(-0.1, 0.1)), 0, some(20, 150))
        found[f"{what} of kind {kinds:x}" if what == "hit" else f"{what} {how >> 4}"] += 1


def text(value):
    return value.encode() + b"\0"


def begin(course, rng, original):
    """A new swarm, and whether it has any groups, how many, and where it is."""
    a, flag = rng.choice, lambda chance=0.5: int(rng.random() < chance)
    some = lambda low, high: bits(rng.uniform(low, high))   # noqa: E731
    value = lambda number: struct.unpack("<f", struct.pack("<I", number))[0]   # noqa: E731
    now["bank"] = now.get("bank", 0) + 1
    bank = f"bank{now['bank']}"
    strips = [each for each in ("relax", "death", "impact", "impact2", "fly", "turn") if flag(0.9)]
    movements = [f"way{i}" for i in range(rng.randrange(4))]
    pictures = text(bank) + struct.pack("<i", len(strips))
    for each in strips:
        pictures += text(each) + struct.pack("<iii?iif", rng.randrange(1, 6), rng.randrange(4), rng.randrange(2), each in ("relax", "fly", "impact2") or flag(0.1), a((8, 20, -12, 0)), a((8, 20, -12)), a((1, 1, 0.5, 3)))
    pictures += text("another") + struct.pack("<i", len(movements))
    for each in movements:
        frames = rng.randrange(1, 9)
        pictures += text(each) + struct.pack(f"<?i{3 * frames}f", flag(0.8), frames, *(rng.uniform(-3, 3) for _ in range(3 * frames)))
    listed = lambda names, most: (lambda its: struct.pack("<i", len(its)) + b"".join(text(each) for each in its))([a(names) for _ in range(rng.randrange(most))] if names else [])   # noqa: E731
    controller = listed([*movements, "none"], 4) + listed([*movements, "none"], 4) + listed([*(each for each in strips if each not in ("death",)), "none"], 4)
    least = rng.randrange(1, 5)
    groups = rng.randrange(1, 9)
    numbers = [groups, some(30, 90), least, least + rng.randrange(3), some(4, 25), a((1, 4, 8)), a((1, 2)), *(some(0, 1.2) for _ in range(3)), a((0, some(0, 0.3))), *(a((0, some(0, 0.3))) for _ in range(3)), some(0.5, 1.1), a((0, some(0, 0.4))),
               some(0, 20), a((0, bits(1), some(5, 20))), flag(), a((bits(0.2), some(0, 1))), some(0, 300), some(301, 1500), a((0, 1, 4)), some(100, 500), some(500, 2000)]
    if flag(0.06):
        numbers[a((0, 2, 5, 6))] = 0               # then it makes none
    names = ["a/texture" if flag(0.97) else "-", "relax" if flag(0.9) else "-", a(("-", *movements)), a(("-", "none", *movements)), a(("-", "many.wav", "many.wav")), a(("-", "few.wav", "few.wav")), a(("-", "impact_0", "impact_0"))]
    lives = [a((bits(1), bits(1), bits(30), some(5, 100))), a((-1, 0, 1, 2, 3, 5, 40)), some(20, 200)]
    tunables = [some(20, 90) for _ in range(5)]
    mode, place, drift = a((1, 2, 2, 2, 2, 3, 3, 4)), [some(-300, 300) for _ in range(3)], some(0.2, 1)
    seed = rng.randrange(1 << 32)
    course.theirs = original(seed, pictures, numbers, names, controller, lives, tunables, mode, place, drift)
    line = " ".join(["new", f"{seed:x}", (bytes(4) + pictures).hex(), *(f"{each:x}" for each in numbers), *names, (bytes(4) + controller).hex(), *(f"{each & 0xFFFFFFFF:x}" for each in (*lives, *tunables, mode, *place, drift))])
    course.ask(line)
    return bool(all(numbers[i] for i in (0, 2, 5, 6)) and names[0] != "-"), groups, place


def swarm(course, rng):
    a, flag = rng.choice, lambda chance=0.5: int(rng.random() < chance)
    some = lambda low, high: bits(rng.uniform(low, high))   # noqa: E731
    value = lambda number: struct.unpack("<f", struct.pack("<I", number))[0]   # noqa: E731
    begun = begin(course, rng, Original)
    place = begun[2]
    now["following"] = 0
    flocks = flag(0.6)
    now["flocks"] = flocks
    if flocks:
        course.say("flocks", some(100, 900), rng.randrange(1, 4), some(1, 12), *(some(0, 3) for _ in range(5)), flag())
    for i, kind in enumerate((0, 1, 2, 3, 3, 3, 3)):
        if flag(0.4 + 0.3 * flocks):
            name = f"path{now['bank']}_{i}"
            most = 2 + 3 * flocks                  # in one place alone a target that moves never arrives, in the original
            wide = a((30, 120, 300)) if flocks else 300
            lines = [[[some(-wide, wide) for _ in range(3)] for _ in range(rng.randrange(2 if flocks else int(kind < 2), most + 1))] for _ in range(rng.randrange(3))]   # a line without a place the original reads past
            if kind == 3:                          # around where the swarm is, so that who hits it is often inside
                of_kind, closed, home = a((0, 1, *[2] * 8)), flag(0.85), [value(each) for each in place] if flag() else [0, 0]
                corners = [[[bits(home[k] + rng.uniform(-400, 400)) for k in range(2)] for _ in range(a((2, 3, 4, 6, 9)))] for _ in range(a((0, *[1] * 8, 2)) if of_kind == 2 else 0)]
                if corners and flag():
                    corners[0] = [[some(300, 600) if right else some(-600, -300), some(300, 600) if up else some(-600, -300)] for right, up in ((0, 0), (1, 0), (1, 1), (0, 1))]
                course.ask(" ".join(["shape", f"shape_{name}", f"{of_kind:x} {len(corners):x} {closed:x}", *(" ".join([f"{len(line):x}", *(f"{x:x}" for corner in line for x in corner)]) for line in corners)]), of_kind, corners, closed)
            course.ask(" ".join(["path", name, f"{kind:x}", f"{len(lines):x}", *(" ".join([f"{len(each):x}", *(f"{x:x}" for point in each for x in point)]) for each in lines)]), name, kind, lines)
    return begun


def main():
    rng = random.Random("swarm controller")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    course, a, flag = Course(rng, ours), rng.choice, lambda chance=0.5: int(rng.random() < chance)
    some = lambda low, high: bits(rng.uniform(low, high))   # noqa: E731
    value = lambda number: struct.unpack("<f", struct.pack("<I", number))[0]   # noqa: E731

    turns = int(os.environ.get("TURNS", 90))
    for _ in range(turns):
        makes, groups, place = swarm(course, rng)
        course.say("made")
        found["made" if makes else "none made"] += 1
        for _ in range(a((1, 1, 2)) if makes else 0):   # of one that made none the original resets groups through null
            course.say("renew")
            course.say("on")
            course.say("begins")
            for _ in range(rng.randrange(20, 90)):
                what = a(("steps", "steps", "steps", "hit", "hit", "hit", "armor", "blow", "through", "numbers", "touches", "touches"))
                if what == "steps":
                    there = [bits(value(each) + rng.uniform(-900, 900) * a((0, 1))) for each in place]
                    for _ in range(a((1, 1, 3, 12)) * (1 + 2 * now["flocks"])):
                        course.say("steps", flag(0.9) | a((0, 0, 0, 2)), bits(a((1 / 30, 1 / 30, 1 / 60, 0.2))), *there, a((0, some(10, 900))), *(some(-300, 300) for _ in range(3)))
                elif what == "through":
                    course.say(what, a((0x8000, 1, 0x8001, 0xFFFF7FFF)))
                elif what == "touches":
                    course.say(what, a((*range(groups), *range(groups + 1), 0xFF)), a((some(1, 60), bits(20), 0x7FC00000)), a((0, bits(99), some(1, 200))))
                elif what == "numbers":
                    course.say(what, rng.randrange(groups + 2))
                else:
                    course.hit(what, groups)
            course.say(a(("away", "off")))
            course.say("off")
    ours.stdin.close()
    if ours.wait():
        sys.exit(f"ours ended with {ours.returncode}")
    wanted = ("made", "none made", "begins", "once", "stops", "fades", "loudness", "effect", "falls", "dies", "arrived", "a group died", "round at rest", "round along its path", "goes along a shape's path", "goes along its own path", "answer 0", "answer 1", "answer 12", "blow 0", "blow 1", *(f"hit of kind {each:x}" for each in set(KINDS)))
    print(f"{len(course.done)} requests: " + ", ".join(f"{each}: {count}" for each, count in sorted(found.items())))
    if turns >= 90 and (few := [each for each in wanted if found[each] < 3]):
        sys.exit(f"hardly any case of {few}")


if __name__ == "__main__":
    main()
