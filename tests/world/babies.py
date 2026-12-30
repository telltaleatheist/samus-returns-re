#!/usr/bin/env python3
"""The Baby Metroid that follows Samus, ours (src/game/world/baby_ai.h, baby_movement.h and src/game/behavior/baby_behaviors.h) against the original's: its AI's step (0x3CE668) with the place that it means to be at
(0x168A18, 0x18B0F0, 0x18B4F4, 0x1ACC74, 0x1ACEB4, 0x18AEE4) and whether she uses something (0x168B84), its jump out of the picture (0x3CD8F8, 0x3CDCE0), the depth that it flies at (0x3A384C), the node that follows
her (0x295E80, 0x2946D8, 0x294C78, 0x29506C, 0x2953F0, 0x295A4C, 0x295B78, 0x294AFC, 0x295D08), the one for the depth (0x29066C, 0x29053C) and three conditions (0x29C650, 0x29BA2C, 0x297CEC); the search for a wall of crystal among
drawn groups of blocks (0x3CDD7C), and the nodes that keep to it, fly there and eat it (0x298238, 0x29BFCC, 0x29BB04, 0x29BB54, 0x29BEA8, 0x29AD9C, 0x29ACF8);
the node for when she uses something (0x2937A4, 0x2930E8, 0x293580, 0x293680, 0x29328C), and the one of Ridley's fight on drawn paths (0x2986D4, 0x298554, 0x298290, 0x5A5C84). Its navigation steers it on ways through
drawn polygons, some of them narrow, where it keeps to the line between two places (0x3A1C68 with 0x445BF4). What is around it is drawn, and between two steps it goes about where its navigation wants it.
What all of these keep is compared after each call, bit by bit.

Stood in for: the steps that they extend (0x25B630, 0x32BC60: `ai` and others have them), what plays and how it is started (0x19E888, 0x1BECA4, 0x1ED38C,
0x1E1FF8), joints (0x1BD000), what an entity has as a part (0x1E9878) and of which class a thing is (0x1EB828), where a place is in the picture (0x1D9BD0), that it is put somewhere (0x1D73E0), and what its circle
touches (0x1BD84C), for which ours is asked. The level's paths by name (0x59D734), and Ridley, of whom only his room is there. What a block does when it breaks (0x15D7AC) is of `blocks`. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import larvae  # noqa: E402
from larvae import S0, ai, bits, byte, crawl, found, guest, node, real, room, said, send, uc, word  # noqa: E402

AI, MOVEMENT, BALL, STAND_IN = 0x782EC0, word(0x1663E0), word(0x1A8F4C), 0x3E0050
IS_PATH, PLACES, PLACE, MAKES_ROOM = 0x3E0060, 0x3E0070, 0x3E0080, 0x76F228   # what a path, a line and a place of it are asked through
WAY = 0x18                                    # in the node: its way
USES = ("useinit", "usecharge", "usechargeinit", "usechargeend", "useplatform", "useplatformend", "useplatforminit", "useteleporterend", "useteleporterinit", "useelevator")
PLAYS = ("relax", "run", *(f"relaxspecial{i}" for i in range(3)), *(f"turn{i}{side}" for i in range(3) for side in "lr"), "teleportinit", "teleportend", "relaxinteract0", *(f"ridleystage2special{i}" for i in range(3)))
f = lambda at, *all: [f"{word(at + each):x}" for each in all]                   # noqa: E731
now = {}


def is_a():
    its, kind = guest.arg(0), guest.arg(1)
    t = ai.theirs
    return int(its == t.ball) if kind == BALL else int(kind == AI) if its == t.ai else int(its != 0)


def plays(whole):
    name = now["hers"] if guest.arg(0) == word(ai.theirs.hers_plays + 0x30) else now["plays"]
    wanted = guest.said(guest.arg(1))
    return int(name == wanted if whole else wanted in name)


def starts():
    name = guest.said(guest.arg(1))
    begins = name != now["plays"]
    if begins:                                # one that plays goes on
        said.append(f"plays {name} {uc.reg_read(S0):x} {guest.arg(2):x}")
        found["starts " + name.rstrip("lr") if name[:4] == "turn" else "starts " + name] += 1
        now["plays"], now["frame"] = name, ai.signed_of(guest.arg(3))
    return int(begins)


def joint():
    where = now["hand"] if guest.arg(0) == ai.theirs.hers_model else now["elevator"]
    if not guest.arg(0) or where is None or guest.said(guest.arg(1)) != ("DC_Grab" if guest.arg(0) == ai.theirs.hers_model else "DC_Baby"):
        return 0
    guest.put(guest.arg(2), *where)
    return 1


def in_picture():
    x, y = (real(each) for each in guest.words(guest.arg(1), 2))
    guest.put(guest.arg(2), math.floor((x - now["from"][0]) / 4) + 200 & 0xFFFFFFFF)
    guest.put(guest.arg(3), 120 - math.floor((y - now["from"][1]) / 4) & 0xFFFFFFFF)
    return 1


def put_at():
    ai.theirs.puts(*guest.words(guest.arg(1), 3))
    guest.put(ai.theirs.movement + 0x9C, 0)   # its movement starts over from there
    return 0


def broken():
    """A block is: its list, its walls and what it shows are `blocks`' to compare."""
    uc.mem_write(guest.arg(0) + 0x38, bytes([guest.arg(1)]))
    assert (guest.arg(1), guest.arg(2)) == (2, 0)          # broken, and seen and heard
    said.append(f"breaks {ai.theirs.blocks.index(guest.arg(0))}")
    return 0


for each in (0x1EB9FC, 0x1EB9D4):              # her collider, and whether she hangs: the original's own
    uc.hook_del(guest.HOOKS.pop(each))
for at, its in {0x1EB828: is_a, 0x19E888: lambda: plays(True), 0x1BECA4: lambda: plays(False), 0x1E1FF8: starts, 0x1BD000: joint, 0x1E9878: lambda: now["smart"], 0x1D9BD0: in_picture, 0x1D73E0: put_at, 0x15D7AC: broken,
                0x19DF08: lambda: guest.arg(1), 0x1BCF98: lambda: ai.theirs.groups[guest.arg(1)],
                0x1ED38C: lambda: int(guest.arg(0) == word(ai.theirs.hers_plays + 0x30) and guest.said(guest.arg(1)) in now["tags"]), 0x25B630: lambda: 0, 0x32BC60: lambda: 0,
                0x59D734: lambda: ai.theirs.path, IS_PATH: lambda: 1, PLACES: lambda: word(guest.arg(0) + 8), PLACE: lambda: guest.arg(0) + 4,
                STAND_IN: lambda: int("Climbing" in now["tags"])}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
NAMES = {0x71789C: "useteleporterinit", 0x717898: "useteleporterend", 0x717A74: "ridleystage2special", **{0x77E510 + 4 * i: f"ridleystage2special{i}" for i in range(3)}, 0x70814C: "DC_Grab", 0x72508C: "DC_Baby", 0x708494: "Hang", 0x708D48: "SMARTOBJECT", 0x725088: "useinit",
         **dict(zip(range(0x725064, 0x725088, 4), ("usecharge", "usechargeinit", "usechargeend", "useplatform", "useplatformend", "useplatforminit", "useteleporterend", "useteleporterinit", "useelevator")))}


class Paths(dict):
    def __missing__(self, at):
        return ""


class Original(larvae.Original):
    """Of the parts that `larvae` makes, those of a Baby are larger."""
    def make(self, seed, through, polygons, closed, beside, over, flies, period, height, wide, has_depth, depth, half, high, animated, speed, reached, far, turn_speed, special, turn, specials, turns, near, to_block, rock, radius, far_block, stops, least, fast, there, waits, has_for, use_speed, elevator_speed, flight_speed, groups):
        now.update(plays="relax", hers="stand", frame=0, tags=(), smart=0, hand=None, elevator=None)
        now["from"] = 0, 0
        small = ai.room
        ai.room = lambda count: small({0x924: 0x1860, 0x3E4: 0x400}.get(count, count))
        values = [("fSnapZ", real(depth))] if has_depth else []
        self.new(1, 0, 1, 1, bits(120), b"BTRE" + struct.pack("<II", 1, len(values)) + b"".join(each.encode() + b"\0" + ai.in_file(each[0], value) for each, value in values)
                 + node("CRepeat", [("bWait", 1)], node("CWaitAction", [("fTime", 100.0)])))
        ai.room = small
        self.paths = Paths()
        for at, name in NAMES.items():
            guest.new_name(at, name.encode())
        uc.mem_write(self.settings + 0xC4, bytes([through]))
        guest.put(self.settings + 0x124, beside, over)
        for what in ("start", "pre_begin_play"):
            guest.call({"start": 0x2557C4, "pre_begin_play": 0x255B68}[what], self.ai)
        guest.call(0x3A1618, self.navigation)
        guest.call(0x5C9614, self.ai)
        guest.call(0x101000 | 1, seed)
        self.do("ways", polygons, through, 1, half ^ 0x80000000, high ^ 0x80000000, half, high, len(closed), *closed)
        self.do("cave", len(rock) // 2, *rock, 0, 0, radius, *(0, 0, 0) * 3)
        a = self.ai
        guest.call(0x6B82B4, a + 0x8E4)
        guest.put(a + 0x8DC, 0)
        uc.mem_write(a + 0x8E0, b"\0")
        guest.put(a + 0x1834, 0)
        uc.mem_write(a + 0x1838, bytes([flies]))
        guest.put(a + 0x183C, period, height, wide)
        uc.mem_write(a + 0x1848, b"\0\0\1\0")
        guest.put(self.movement + 0x3F4, bits(170), 0, 0)
        uc.mem_write(self.movement + 0x1C4, struct.pack("<3H", 1, 1, 1))
        guest.put(self.movement + 0x144, its := room(0x100))
        guest.put(its + 0x30, flight_speed)
        guest.put(self.entity + 0x160, self.model)
        guest.put(self.entity + 0x15C, self.animation if animated else 0)
        guest.call(0x296354, room(0xFEC))
        self.follows = n = guest.arg(0)
        guest.put(n + 0xC, self.entity)
        for at, name in ((0xF90, "relax"), (0xF94, "run"), (0xF98, "relaxspecial"), (0xF9C, "turn")):
            guest.new_name(n + at, name.encode())
        guest.put(n + 0xF7C, reached)
        guest.put(n + 0xF8C, far)
        guest.put(n + 0xFA0, speed, specials, special)
        guest.put(n + 0xFB8, turn)
        guest.put(n + 0xFC8, turn_speed, turns)
        self.snaps, self.near, self.uses = room(0x2C), room(0x24), room(0x1C)
        for each in (self.snaps, self.near, self.uses):
            guest.put(each + 0xC, self.entity)
        guest.put(self.near + 0x1C, near)
        uc.mem_write(self.near + 0x20, bytes([to_block]))
        self.flies, self.eats, self.locks, self.has = room(0x38), room(0x20), room(0x1C), room(0x20)
        for each in (self.flies, self.eats, self.locks, self.has):
            guest.put(each + 0xC, self.entity)
        guest.put(self.flies + 0x18, far_block, stops, least, fast, there)
        uc.mem_write(self.eats + 0x19, bytes([waits]))
        guest.put(self.has + 0x1C, has_for)
        self.make_blocks(groups)
        guest.call(0x293044, 0)
        self.helps = u = guest.arg(0)
        guest.put(u + 0xC, self.entity)
        for at, name in ((0x24, "run"), (0x28, "teleportinit"), (0x2C, "teleportend"), (0x30, "relaxinteract"), (0x34, "useelevator")):
            guest.new_name(u + at, name.encode())
        guest.put(u + 0x20, use_speed)
        guest.put(u + 0x38, elevator_speed)
        guest.call(0x2989A0, room(0x7C))
        self.sails = guest.arg(0)
        guest.put(self.sails + 0xC, self.entity)
        guest.put(self.animation + 4, plays := room(12))
        guest.put(plays, 0, 1000, self.animation)
        self.path = 0
        # hers
        h = self.hers
        self.hers_plays, self.hers_model, self.aim, self.ball, self.touched, self.usable = room(0x100), room(0x100), room(0x40), room(0x400), room(12), room(12)
        guest.put(self.hers_plays + 0x30, room(4))
        guest.put(h + 0x15C, self.hers_plays, self.hers_model)
        guest.put(h + 0x160, self.hers_model)
        guest.put(self.aim + 0x38, room(0x10))
        table = room(0x200)
        guest.put(table + 0xD8, 0x5B26C8)
        guest.put(table + 0x164, STAND_IN)
        for each in (self.her_moves, self.ball):
            guest.put(each, table)
            guest.put(each + 8, h)
        guest.put(self.touched, 0, 1000, collider := room(0x90))
        guest.put(collider + 8, part := room(0x40))
        guest.put(part + 8, room(0x1C8))
        self.smart = room(0x108)
        guest.put(self.usable, 0, 1000, elevator := room(0x1C8))
        guest.put(elevator + 0x160, room(0x100))
        self.her_body = room(0x100)
        self.holds, self.player = room(0xFC), room(12)
        guest.put(self.player + 8, h)

    def make_blocks(self, groups):
        """Groups as 0x164170 leaves them, less their grids and walls."""
        self.groups, self.blocks, left = [], [], list(groups)
        while left:
            on, x, y, z, columns, rows, count, *left = left
            group = room(0xA8)
            uc.mem_write(group + 0xC, bytes([on, 1]))
            guest.put(group + 0x10, x, y, z, columns, rows)
            guest.put(group + 0x38, count, blocks := room(0x50 * count))
            guest.put(group + 0x48, x, y, bits(real(z) - 50), bits(real(x) + 100 * columns), bits(real(y) + 100 * rows), z)
            for i in range(count):
                kind, column, row, state, *left = left
                guest.put(blocks + 0x50 * i + 4, 1 | kind << 5, column, row)
                guest.put(blocks + 0x50 * i + 0x2C, bits(real(x) + 100 * column), bits(real(y) + 100 * row), group)
                uc.mem_write(blocks + 0x50 * i + 0x38, bytes([state]))
                self.blocks.append(blocks + 0x50 * i)
            self.groups.append(group)
        guest.put(guest.GAME + 0x1434, len(self.groups))

    def make_path(self, has_room, least, low, most, high, *places):
        """And who is the last boss: Ridley, of whom only his room counts, or none."""
        guest.new_name(self.sails + 0x18, b"path")
        self.path, line, table, count = room(0x30), room(0x10), room(0x20), len(places) // 3
        guest.put(table + 8, PLACE, PLACES, IS_PATH)
        guest.put(self.path, table)
        guest.put(self.path + 0x18, line)
        guest.put(line, table, places_at := room(16 * count), count)
        for i in range(count):
            guest.put(places_at + 16 * i, table, *places[3 * i:3 * i + 3])
        guest.put(MAKES_ROOM, turns := room(0x98))
        if has_room:
            guest.put(turns + 0x90, handle := room(12))
            guest.put(handle, 0, 1000, boss := room(0x1C8))
            guest.put(boss + 0x16C, its := room(0xD80))
            guest.put(its + 0xA90, least, low, most, high)
        guest.call(0x2986D4, self.sails)
        guest.put(MAKES_ROOM, 0)

    def puts(self, *place):
        ai.now["place"] = place
        for i in range(3):
            guest.put(self.entity + 0x70 + 0x10 * i, place[i])

    def around(self, x, y, z, angle, hx, hy, hz, h_angle, speed, out, way, in_air, h_speed, has_body, left, down, right, up, touches, holds, on_it, nx, ny, nz, lx, ly, lz, aim, playing, hers, hangs, climbs, has_hand, jx, jy, jz,
               has_elevator, ex, ey, ez, played, slowed, from_x, from_y, held):
        h, m = self.hers, self.movement
        self.puts(x, y, z)
        ai.now["hers"], ai.now["player"], ai.now["tags"] = (hx, hy, hz), h, set()
        for i, each in enumerate((hx, hy, hz)):
            guest.put(h + 0x70 + 0x10 * i, each)
        for who, turned in ((self.entity, angle), (h, h_angle)):
            guest.put(who + 0xA4, 0, turned, 0)
            guest.put(who + 0xBC, 1)
        self.put_circle(1, x, y)
        guest.put(m + 0x9C, speed)
        uc.mem_write(self.held + 0xEC, bytes([out]))
        its = self.ball if way == 2 else self.her_moves
        guest.put(h + 0x148, its, its if way else 0, self.her_moves, self.ball)
        uc.mem_write(its + 0x81, bytes([in_air]))
        guest.put(its + 0x9C, h_speed)
        guest.put(self.her_body + 0x78, left, down, right, up)
        for each in (self.her_moves, self.ball):
            guest.put(each + 0x1BC, self.her_body if has_body else 0)
        guest.put(self.her_moves + 0xA0, self.touched if touches else 0)
        now["smart"] = self.smart if touches > 1 else 0
        guest.put(self.smart + 0x94, self.usable if touches > 2 else 0)
        uc.mem_write(self.ball + 0x284, bytes([2 if holds else 0]))
        guest.put(self.ball + 0xA0, self.touched if on_it else 0)
        guest.put(self.ball + 0xC0, nx, ny, nz)
        guest.put(self.ball + 0x48, lx, ly, lz)
        guest.put(h + 0x1A8, self.aim if aim else 0)
        guest.put(word(self.aim + 0x38) + 8, 2 if aim == 2 else 1)
        if playing != "-":
            now["plays"], now["frame"] = playing, 0
        now.update(hers=hers, tags=[name for name, on in (("Hang", hangs), ("Climbing", climbs)) if on], hand=(jx, jy, jz) if has_hand else None, elevator=(ex, ey, ez) if has_elevator else None)
        guest.put(guest.GAME + 0x3B0, played)
        guest.put(0x70EBF8, slowed)
        guest.put(h + 0x184, self.holds if held else 0)
        guest.put(self.holds + 0x38, *((0, self.touched) if held == 2 else (self.touched, 0) if held == 3 else (0, 0)))
        guest.put(guest.GAME + 0xF0, self.player)
        now["from"] = tuple(ai.signed_of(each) for each in (from_x, from_y))

    def do(self, what, *given):
        if what in ("ways", "cave"):
            return super().do(what, *given)
        said.clear()
        uc.reg_write(S0, given[0] if what in ("step", "goes", "moves", "runs", "flying", "helping", "sailing") else 0)
        n = getattr(self, "follows", 0)
        answer = lambda: guest.arg(0) & 0xFF                                      # noqa: E731
        if what == "new":
            self.make(*given)
            said.clear()
        elif what == "around":
            self.around(*given)
        elif what == "enters":
            uc.mem_write(self.ai + 0x185E, b"\1")
        elif what == "snaps":
            guest.put(self.snaps + 0x18, given[0])
            guest.new_name(self.snaps + 0x1C, given[1].strip("-").encode())
            guest.put(self.snaps + 0x20, given[2])
            guest.call(0x29066C, self.snaps)
            said.append("snaps {} {}".format(*f(self.snaps, 0x24, 0x28)))
        elif what == "asks":
            answers = []
            for at, its in ((0x29C650, self.near), (0x29BA2C, self.uses), (0x29053C, self.snaps), (0x297CEC, self.has)):
                guest.call(at, its)
                answers.append(answer())
            said.append("holds {} {} {} {}".format(*answers))
        elif what == "locks":
            uc.mem_write(self.locks + 0x19, bytes([given[0]]))
            guest.call(0x298238, self.locks)
            said.append(f"locks {byte(self.locks + 0x18)}")
        elif what == "eats":
            guest.call(0x29AD9C, self.eats)
            guest.call(0x29ACF8, self.eats)
            said.append(f"eats {answer()}")
            guest.call(0x101000 | 1, given[0])        # what it shows as it breaks draws, too
        elif what == "sails":
            self.make_path(*given[:-1], *given[-1])
        else:
            of = {"helps": (0x2937A4, self.helps), "helping": (0x2930E8, self.helps), "leaves": (0x293680, self.helps), "sailing": (0x298554, self.sails), "step": (0x3CE668, self.ai), "goes": (0x3A1C68, self.navigation), "moves": (0x3A384C, self.movement), "jumps": (0x3CD8F8, self.ai), "begins": (0x295E80, n), "told": (0x295A40, n), "runs": (0x2946D8, n),
                  "ends": (0x295D08, n), "flies": (0x29BFCC, self.flies), "flying": (0x29BB04, self.flies), "lands": (0x29BEA8, self.flies)}[what]
            guest.call(*of)
            if what in ("jumps", "runs", "flying", "helping", "sailing"):
                self.answer = answer()
                said.append(f"{what} {self.answer}")
        if what in ("sails", "sailing"):          # which put it there themselves
            self.puts(*(word(self.entity + 0x70 + 0x10 * i) for i in range(3)))
        return said + list(self.shown())

    def shown(self):
        e, m, a, n, g = self.entity, self.movement, self.ai, self.follows, self.navigation
        b = lambda at, *all: [str(byte(at + each)) for each in all]              # noqa: E731
        u, s = self.helps, self.sails
        yield " ".join(("helps", *f(u, 0x18, 0x1C), *b(u, 0x3C), "sails", *f(s, 0x74), str(ai.signed(s + 0x78)), *(f(s, 0x64, 0x68, 0x6C, 0x70)), *f(s, *range(0x24, 0x24 + 4 * word(s + 0x20), 4))))
        yield " ".join(("at", *f(e, 0x70, 0x80, 0x90), "drifts", *f(e, 0x11C), "depth", *f(m, 0x3F4, 0x3F8, 0x3FC)))
        yield " ".join(("goal", *b(a, 0x185C), *f(a, 0x184C, 0x1850), "moved", *f(a, 0x1854, 0x1858), "uses", *b(a, 0x1849), "right", *b(a, 0x1848), "other", *b(a, 0x184B), "smooths", *b(a, 0x184A), "waits", *b(a, 0x185E)))
        way = [text for i in range(word(n + WAY + 0xC)) for text in (*f(n + WAY + 0x18 * (i + 1), 0, 4), *b(n + WAY + 0x24 + 0x18 * i, 0))]
        yield " ".join(("follows", str(word(n + 0xFD8)), "told", *b(n, 0xFAC), "from", *f(n, 0xF68, 0xF6C), "to", *f(n, 0xF70, 0xF74), "in", *(f"{struct.unpack('<H', uc.mem_read(n + each, 2))[0]:x}" for each in (0xF88, 0xF8A)),
                        *f(n, 0xF78, 0xFDC, 0xFE8, 0xFBC), "slow", *b(n, 0xFE4), "last", *b(n, 0xFD0), str(ai.signed(n + 0xFD4)), "way", *way))
        mode = word(g + 0x60)
        line = ["goes", *b(g, 0x2D), *f(g, *range(0x30, 0x3C, 4), *range(0x48, 0x54, 4)), *f(g, 0x54), "by", str(word(mode + 8) if mode else 0)]
        if mode and word(mode + 8) == 4:
            at, before = word(mode + 0x64), word(mode + 0x68)
            line += ["on", *("none" if each == 0x80000001 else str(ai.signed_of(each)) for each in (at, 0x80000001 if at == 0x80000001 else before)), str(ai.signed(mode + 0x74)), *b(mode, 0x80), "narrow", *b(mode, 0x108C),
                     *f(mode, 0x8C, 0x90, 0x1170, 0x1174, 0x1178, 0x117C)]
            found["narrow"] += byte(mode + 0x108C)
        yield " ".join(line)
        way = [text for i in range(word(a + 0x8E4 + 0xC)) for text in (*f(a + 0x8E4 + 0x18 * (i + 1), 0, 4), *b(a + 0x8E4 + 0x24 + 0x18 * i, 0))] if word(a + 0x8DC) else []
        yield " ".join(("block", str(self.blocks.index(word(a + 0x8DC)) if word(a + 0x8DC) else "none"), "keeps", *b(a, 0x8E0), "for", *f(a, 0x1834), "flies", *b(self.flies, 0x34), *f(self.flies, 0x2C, 0x30), "way", *way))
        yield f"plays {now['plays']} {now['frame']}"


def requests(rng):
    a, u = rng.choice, rng.uniform
    _, polygons, _, _, _, _, half, high, _, *closed = ai.some_ways(rng)
    corners, middle, size = a((3, 4, 5)), (u(-300, 300), u(-300, 300)), u(30, 150)
    rock = [bits(middle[i] + size * (math.sin, math.cos)[i](2 * math.pi * corner / corners)) for corner in range(corners) for i in (0, 1)]
    r = lambda *all: bits(a(all))                                                # noqa: E731
    groups = []
    for _ in range(a((0, 1, 2, 3))):
        columns, rows = a((1, 2, 4)), a((1, 3))
        cells = rng.sample([(column, row) for column in range(columns) for row in range(rows)], a(range(1, min(4, columns * rows) + 1)))
        groups += [int(rng.random() < 0.85), *map(bits, (u(-400, 300), u(-400, 300), a((0.0, 100.0)))), columns, rows, len(cells)]
        for cell in cells:
            groups += [a((8, 8, 8, 8, 3)), *cell, a((0, 1, 1, 1, 2))]
    yield ("new", rng.getrandbits(31), a((0, 1, 1)), polygons, closed, r(100, 60), r(50, 80), a((0, 0, 1)), r(7, 3), r(0, 10), r(30, 50), a((0, 1)), r(150, 230), half, high, int(rng.random() < 0.95), r(900, 1400), r(20, 0), r(500, 200, 20),
           r(400, 700), r(0.1, 0.5, 0.9), r(0.1, 0.5), a((1, 2, 3)), a((0, 1, 2, 3)), r(50, 200), int(rng.random() < 0.3), rock, r(60, 100, 400),
           r(500, 200), a((0, 1, 1)), r(0, 0.3), r(1, 0.6), r(20, 60), a((0, 1)), r(0, 0.1, 0.5), r(0.5, 1), r(1.5, 3), r(300, 900), groups)
    at, z, there = [u(-300, 300), u(-300, 300)], 150.0, [u(-300, 300), u(-300, 300)]
    angle, playing, hers, way, slow, played = a((math.pi / 2, -math.pi / 2)), "relax", "stand", a((1, 1, 2)), False, 0.0
    in_air, begun, run, hunts, helps, sails = 0, False, 0, False, False, 0
    for turn in range(28):
        if rng.random() < 0.12:
            there = [each + u(-300, 300) for each in there]
        there = [each + u(-15, 15) for each in there]
        if rng.random() < 0.2:
            angle = a((math.pi / 2, -math.pi / 2, 0.0))
        if rng.random() < 0.1:
            way = a((1, 1, 2, 2, 0))
        if rng.random() < 0.2:
            hers = a((*("stand",) * 10, *USES, "useelevator", "useelevator"))
        if rng.random() < 0.2:
            in_air = a((0, 0, 1))
        if rng.random() < 0.2:
            run = a((0, 0, 0, 74.99, 75, 200))
        slow = rng.random() < (0.5 if slow else 0.12)
        played += 1 / 30
        wide, tall = a((40, 60)), a((80, 160))
        spin = u(0, 2 * math.pi)
        its_z = z
        yield ("around", *map(bits, (*at, its_z, a((math.pi / 2, -math.pi / 2)), *there, 150.0, angle)), r(0, 0, 60, 75, 300), a((0, 1)), way, in_air, bits(run), int(rng.random() < 0.95),
               *map(bits, (there[0] - wide, there[1], there[0] + wide, there[1] + tall)), a((0, 0, 0, 0, 1, 2, 3, 3)), a((0, 1)), int(rng.random() < 0.8), *map(bits, (math.cos(spin), math.sin(spin), 0, *a(((1, 0, 0), (-1, 0, 0), (0.6, 0.8, 0), (0, 0, 0))))),
               a((0, 1, 1, 1, 1, 2) if turn % 5 == 0 else (1,)), a((*("-",) * 4, "relax", *PLAYS)), hers, int(rng.random() < 0.15), int(rng.random() < 0.15), int(rng.random() < 0.8), *map(bits, (there[0] + 20, there[1] + 90, 60)),
               a((0, 1)), *map(bits, (there[0] - 40, there[1] + 70, 20)), bits(played), bits(0.25 if slow else 1.0), *(int(each) & 0xFFFFFFFF for each in (at[0] + a((0, 0, 0, 400, 700, -900)), at[1] + a((0, 0, 0, 300, -500)))), a((0,) * 12 + (1, 2, 3)))
        if turn == 0 or rng.random() < 0.05:
            yield ("enters",)
        yield "step", bits(a((1 / 30, 1 / 30, 1 / 60)))
        has_block = word(ai.theirs.ai + 0x8DC) != 0
        if not hunts and not helps and not sails and rng.random() < 0.015:
            if begun:
                yield ("ends",)
            begun, sails = False, a((3, 6, 10))
            places = [[u(-900, 900), u(-300, 300), u(-1200, -800)] for _ in range(a((2, 2, 5, 9)))]
            least = there[0] - a((1400, 1500, 2000, 1200, 6000))
            yield "sails", int(rng.random() < 0.9), *map(bits, (least, -500, least + a((2801, 3200, 4000)), 500)), [bits(each) for place in places for each in place]
        if sails:                                 # what it does in Ridley's fight
            sails -= 1
            yield "sailing", bits(a((1 / 30, 1 / 30, 1 / 60, 0.5, 2.5)))
        elif not hunts and not helps and rng.random() < (0.15 if hers in USES else 0.01):
            if begun:
                yield ("ends",)
            begun, helps = False, True
            yield ("helps",)
        if helps:                                 # and while she uses something
            yield "helping", bits(1 / 30)
            if rng.random() < 0.3:
                yield ("leaves",)
                helps = False
        elif sails:
            pass
        elif hunts:                               # what its tree does with a wall: it keeps to it, flies there and eats it
            yield "flying", bits(1 / 30)
            if ai.theirs.answer != 2 or rng.random() < 0.08:
                yield ("lands",)
                if ai.theirs.answer == 5 or rng.random() < 0.5:
                    yield "eats", rng.getrandbits(31)
                yield "locks", 0
                hunts = False
        elif rng.random() < (0.3 if has_block else 0.02):
            if begun:
                yield ("ends",)
            begun, hunts = False, True
            yield "locks", 1
            yield ("flies",)
        if hunts or helps or sails:
            pass
        elif not begun or rng.random() < 0.05:
            if begun and rng.random() < 0.7:
                yield ("ends",)
            yield ("begins",)
            begun = True
        rests = not (hunts or helps or sails)
        if rests and rng.random() < 0.5:
            yield ("told",)
        if rests:
            yield "runs", bits(1 / 30)
        if rests and ai.theirs.answer == 6:   # its tree then ends it; steered on without a way the original reads through null
            yield ("ends",)
            begun = False
        yield "goes", bits(1 / 30)
        if rng.random() < 0.2:
            yield "snaps", r(170, 50), a(("-", "fSnapZ", "fNowhere")), r(100, 900)
        yield "moves", bits(1 / 30)
        yield ("asks",)
        if rng.random() < 0.25:
            yield ("jumps",)
        at, z = [real(word(ai.theirs.entity + 0x70 + 0x10 * i)) for i in (0, 1)], real(word(ai.theirs.entity + 0x90))
        its = [real(each) for each in guest.words(ai.theirs.navigation + 0x30, 2)]
        far = math.dist(its, at)
        if far < 1e9 and far:
            by = min(1, a((15, 60, 120)) / far)
            at = [at[i] + (its[i] - at[i]) * by + u(-1, 1) * a((0, 0, 8)) for i in (0, 1)]


def text(line):
    """How a request goes to ours: a list as how many it has and each of it, but for the rock, of which two numbers are a corner."""
    for i, each in enumerate(line):
        if isinstance(each, list):
            yield len(each) // 2 if line[0] == "new" and i == 26 else len(each)
            yield from each
        else:
            yield each


def main():
    rng = random.Random("babies")
    larvae.ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    ai.theirs, count, kept = Original(), 0, 0
    for _ in range(int(os.environ.get("TURNS", 500))):
        past, before = [], ""
        for line in requests(rng):
            past.append(line)
            if line[0] in ("new", "around"):          # ours is asked of what its circle touches meanwhile
                got = send(*text(line))
                wanted = ai.theirs.do(*line)
            else:
                wanted = ai.theirs.do(*line)
                got = send(*text(line))
            count += 1
            met = found["keeps off the rock"]
            if line[0] == "goes" and " narrow 1 " in wanted[-3]:
                found["narrow by the rock"] += met > kept
            kept = met
            state = wanted[-4].split()[1]
            if line[0] == "runs" and state != before:
                found["becomes " + state] += 1
            before = state
            for each in wanted:
                if each[:5] in ("runs ", "jumps", "holds", "snaps", "flyin", "eats ", "locks", "break", "helpi", "saili"):
                    found["snaps " + each[-1] if each[:5] == "snaps" else "breaks" if each[:5] == "break" else each[:11]] += 1
                found["has a wall"] += each[:5] == "holds" and each[-1] == "1"
            found["at an end"] += line[0] == "sailing" and wanted[-7].split()[5] in ("0", "3f800000")
            found["by the elevator"] += line[0] == "helping" and wanted[-3].split()[8] in ("3fc00000", "40400000")
            found["on the other side"] += " other 1 " in wanted[-5]
            found["finds a wall"] += line[0] == "step" and wanted[-2][:10] != "block none"
            found["a wall around a corner"] += line[0] == "step" and wanted[-2][:10] != "block none" and len(wanted[-2].split(" way ")[-1].split()) > 6
            found["uses"] += " uses 1 " in wanted[-5]
            found["no goal"] += wanted[-5][:6] == "goal 0"
            found["around a corner"] += len(wanted[-4].split(" way ")[-1].split()) > 6
            if wanted != got:
                pairs = [(one, other) for one, other in zip(wanted, got) if one != other] or [(wanted, got)]
                raise SystemExit(f"request {count}: {[each for each in past[-6:] if each[0] != 'new']}" + "".join(f"\n  original {one}\n  ours     {other}" for one, other in pairs[:5]))
    cases = ("narrow", "around a corner", "on the other side", "uses", "no goal", "keeps off the rock", "becomes 0", "becomes 1", "becomes 2", "becomes 3", "runs 2", "runs 6", "jumps 0", "jumps 1", "holds 0 0 2", "holds 1 0 2", "holds 0 1 2", "holds 0 0 5",
             "finds a wall", "a wall around a corner", "has a wall", "flying 2", "flying 5", "flying 6", "eats 5", "eats 6", "breaks", "helping 2", "helping 6", "sailing 2", "at an end", "by the elevator", "starts teleportinit", "starts teleportend", *(f"starts ridleystage2special{i}" for i in range(3)),
             "starts relax", "starts run", *(f"starts relaxspecial{i}" for i in range(3)), *(f"starts turn{i}" for i in range(3)))
    if min(found[each] for each in cases) < 15 or found["narrow by the rock"] < 4:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{found[each]} {each}" for each in cases))


if __name__ == "__main__":
    main()
