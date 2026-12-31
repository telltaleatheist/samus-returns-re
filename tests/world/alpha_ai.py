#!/usr/bin/env python3
"""The AI of an Alpha Metroid out of a fight, ours (src/game/world/alpha_ai.h, boss_ai.h, src/game/behavior/boss_behaviors.h) against the original's: its settings (0x3E7648, 0x3E56DC with 0x3E5654),
what it is when it is new (0x30D97C, 0x30A434), what a blow of Samus's melee does to it (0x5C1C20), whether it goes as fast as its action moves (0x5AD820), what a hit does to it (0x30CA44 with 0x30B218, 0x5B4BCC), its paths
for mines (0x39144C), whether something is within the shape of its spawn point (0x25B0FC), what a boss's step counts (0x2E941C), the two nodes that ask about that (0x29B39C, 0x28A900), the ground
far under it (0x30BF84), and an arena of several layers: which one it and Samus are in and which it is to be in (0x30A830, 0x30B9AC), whether it may attack (0x30BD28) or is on its way to another (0x5AD84C), which paths
are its own there (0x5AD7E0, 0x5AD7A4, 0x5AD8C8, told by 0x30BB9C, 0x30BC8C, 0x30BDCC) and the two nodes of that (0x29B2FC, 0x29B264, 0x29B1F8); over which of its group's floors both are, and how far down the camera shows its giant mine (both in 0x30BF84, and 0x5BA564). Places, shapes, kinds of hits and times are drawn.

Stood in for: the target (0x19E80C: none but in the layers), what a thing is (0x1EB828), the action's tags (0x1ED38C, 0x1ED304), whether two shapes touch (0x1FBB34) and what a line comes to first (0x20B438), which
`shapes_drawn` and `lines_drawn` compare: here by the test's own reckoning, for circles in and around polygons, without those that nearly touch; the space that its spawn point has (vtable +0x12C),
whether the level has a path (0x59D734), the cameras of its death and its attacks (0x3E5CD8, 0x3E6AD0), and that it finds its way along the ground (vtable +0x10C, only that it is told to), and what begins and ends its fight at each step (0x2E9034, 0x2E7E78), which `boss_fight`
has. Not run: that it gets angry, which `queen_ai` has, its colors and flashes, which `boss_colors` has (0x2E6A78, 0x2E86D4, 0x2E70B0); and, as ours leaves them out, its arena's ends and what keeps plasma off. Not run, as `metroid_reacts` has it: how fast a hit has
it go (0x30B9F4) and what a Super Missile does to it, so it is hit while one holds it already (+0xD2C). What all AIs do as they are renewed (0x256560) and at each step (0x25B630) is in `ai`.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gullugg_dive  # noqa: E402
from gullugg_dive import attack_choice, bits, byte, guest, now, out, real, room, uc, word  # noqa: E402

BOSS, MOVES = 0x78101C, 0x7915EC
SPACE, LEVEL_SPACE = 0x7000, 0x7100
PATHS = ("PATH_a", "PATH_b", "PATH_c")
WORDS = (*range(0x158, 0x178, 4), 0x17C, 0x184, 0x188, *range(0x198, 0x1B0, 4), 0x1B4, 0x1B8, 0x1BC, *range(0x1C0, 0x1EC, 4), 0x1F4, 0x1F8, 0x1FC, 0x20C)
FLAGS = (0x69, 0x98, 0x99, 0x114, 0x11C, 0x154, 0x178, 0x179, 0x17A, 0x180, 0x181)
TEXTS = (0x18C, 0x190, 0x194, 0x1B0, 0x1EC, 0x1F0, 0x200, 0x204, 0x208)
found = collections.Counter()


def apart(at, polygon):
    """How far a point is from a closed polygon's edges."""
    least = math.inf
    for a, b in zip(polygon, polygon[1:] + polygon[:1]):
        along = (b[0] - a[0], b[1] - a[1])
        share = min(1, max(0, ((at[0] - a[0]) * along[0] + (at[1] - a[1]) * along[1]) / (along[0] ** 2 + along[1] ** 2)))
        least = min(least, math.dist(at, (a[0] + share * along[0], a[1] + share * along[1])))
    return least


def reach():
    """How much nearer than touching the circle is to what is asked for, and whether it is asked in the right way."""
    circle, at = now["area_circle"], now["who_at"]
    its, _, listener, flags = guest.words(uc.reg_read(attack_choice.attack.SP), 4)
    if (guest.arg(2), its, listener, flags) != (now["area_shape"], now["who_shape"], 0, 0 if circle else 1):
        raise SystemExit("two shapes are asked about otherwise")
    return now["who_radius"] + (circle[2] - math.dist(at, circle[:2]) if circle else -min(apart(at, each) for each in now["polygons"]))


def shapes_touch():
    guest.put(guest.arg(0), int(reach() > 0))
    return guest.arg(0)


def line():
    space, layers, way, listener = (guest.arg(i) for i in range(4))
    x, y, to_x, to_y, along, up = (real(word(way + 4 * i)) for i in range(6))
    if space != LEVEL_SPACE or layers != 1 or to_x != x or along or abs(up - to_y + y) > 1e-3 or abs(to_y - y + now.get("down", 5000)) > 1e-3:
        raise SystemExit("the ground is looked for otherwise")
    tops = [(at[1] + math.sqrt(at[2] ** 2 - (x - at[0]) ** 2), which) for which, at in enumerate(now["floors"]) if abs(x - at[0]) < at[2]]
    below = [each for each in tops if to_y <= each[0] <= y]
    if below:
        guest.put(listener + 4, now["handles"][max(below)[1]], 0xFFFFFFFF)
        guest.put(now["handles"][max(below)[1]] + 4, word(now["handles"][max(below)[1]] + 4) + 1)
    return int(bool(below))


class Every:
    """What is of every class that it is asked about."""
    def __contains__(self, _):
        return True


def told(what):
    return lambda: out.append(what) or 0


STANDS = {0x1FBB34: shapes_touch, 0x20B438: line, 0x59D734: lambda: int(guest.text_at(guest.arg(1)).decode() in now["paths"]), 0x1F7364: lambda: guest.arg(0),
          **{each: lambda: 0 for each in (0x3E5CD8, 0x3E6AD0, 0x256560, 0x2E9034, 0x2E7E78, 0x2E6A78, 0x2E86D4, 0x2E70B0, 0x2E8CCC, 0x30B9F4, 0x391AC0)}, 0x1FDFD0: lambda: 0}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
AREA, PATH, BODY = 0x7200, 0x7210, 0x7220        # the stand-ins of functions of tables, on a page of their own
uc.mem_map(0x7000, 0x1000)
for each, its in ((AREA, lambda: now["area"]), (PATH, told("path")), (BODY, lambda: now["body"] if now["who_has"] else 0)):
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(attack_choice.Original):
    def __init__(self):
        super().__init__()
        guest.new_name(word(0x5C1C50), b"Alpha Allow Push")
        for at, text in ((word(0x30CEA8), b"FX Control"), (0x7210FC, b"core"), (0x721100, b"head"), (word(0x5B4C18), b"")):
            guest.new_name(at, text)
        self.settings, self.alpha, self.life = room(0x5B8), room(0x14B4), room(0x100)
        guest.put(0x783DC8 + 8, 0x264884)            # what makes a preset
        guest.call(0x3E7648, self.settings)
        guest.call(0x3E56DC, self.settings)
        guest.call(0x30D97C, self.alpha)
        for offset in (0x28, 0x814, 0xA80, 0xCC0, 0xCD0):
            guest.put(self.alpha + offset, self.settings)
        guest.put(self.alpha + 8, self.entity)
        guest.put(own := room(0x240), *guest.words(word(self.alpha), 0x90))
        guest.put(own + 0x12C, AREA)
        guest.put(own + 0x10C, PATH)
        guest.put(self.alpha, own)
        self.plain, table = self.ai, room(0x200)                    # an AI that isn't a boss's
        guest.put(table, *guest.words(word(self.plain), 0x80))
        guest.put(table + 0x12C, AREA)
        guest.put(self.plain, table)
        self.node, self.level = room(0x1C), room(0x500)
        self.her, self.watch = room(0x1C8), room(0x1C)
        self.mine, self.mine_handle, self.lowest = room(0x1C8), room(12), room(0x24)
        guest.put(self.watch + 0x18, 0xFFFFFFFF)
        guest.put(self.level + 0x4D8, LEVEL_SPACE)
        guest.put(guest.GAME + 0x318, self.level)
        guest.put(self.entity + 0x60, self.level)
        self.body, self.its_moves, own = room(0x90), room(0x3E4), room(0x140)
        guest.put(self.its_moves, own)
        guest.put(own + 0xFC, BODY)
        guest.put(self.its_moves + 8, self.entity)
        guest.put(self.body + 0x74, 0x7300)
        self.colliders, self.row = room(0x40), room(0x1C)
        guest.put(self.colliders + 0x30, self.row, 1)
        now.update({"is": {self.alpha: (BOSS,), self.its_moves: (MOVES,)}, "target": 0, "paths": (), "area": 0, "body": self.body, "who_shape": 0x7300, "floors": [], "handles": []})
        guest.put(self.entity + 0x15C, self.animations[0])
        guest.put(self.entity + 0x16C, self.alpha)

    def state(self):
        a = self.alpha
        w = lambda *all: " ".join(f"{word(a + each):x}" for each in all)          # noqa: E731
        paths = [" ".join(guest.text_at(word(at + 4 + 0x14 * i)).decode() for i in range(word(at))) for at in (a + 0xAC4 + 0xA4 * i for i in range(word(a + 0xAC0)))]
        return f"is {byte(a + 0x968)} {w(0x96C, 0x970, 0xA58)} {byte(a + 0xA5C)} {w(0xA60)} {byte(a + 0xD28)} {byte(a + 0x1154)} ground {self.ground()} mines {'/'.join(paths)}"

    def ground(self):
        handle = word(self.alpha + 0xCD4)
        return now["handles"].index(handle) if handle else "none"

    def do(self, what, *given):
        a, entity, moves = self.alpha, self.entity, self.its_moves
        if what == "settings":
            its = self.settings
            out.append("words " + " ".join(f"{word(its + each):x}" for each in WORDS))
            out.append("flags " + " ".join(str(byte(its + each)) for each in FLAGS) + f" {word(its + 0x30)}")
            out.append("texts " + " ".join(f"'{guest.said(its + each)}'" for each in TEXTS))
            out.append(f"begins {byte(a + 0x224)} {self.state()}")
        elif what == "renew":
            guest.call(0x30A434, a)
            now["handles"], now["floors"] = [], []
            out.append(self.state())
        elif what == "around":
            has, tags, x, y, radius, kind, *numbers = given
            now["tags"][0].clear()
            now["tags"][0].update(each for bit, each in ((1, "Alpha Allow Push"), (2, "Flying")) if tags & bit)
            guest.put(entity + 0x148, moves if has & 1 else 0)
            now["who_has"] = bool(has & 2)
            for offset, value in ((0x70, x), (0x80, y), (0x90, 0)):
                guest.put(entity + offset, value)
            guest.put(entity + 0xBC, 3)
            now.update(who_at=(real(x), real(y)), who_radius=real(radius), area=0, area_circle=None, polygons=[])
            if kind:
                guest.put(space := room(0x20) + 0, 0, 0, 0, its := room(8))
                guest.put(its, collider := room(0x90), 0)
                guest.put(collider + 0x74, shape := room(0x90))
                now.update(area=space, area_shape=shape)
            if kind == 1:
                guest.put(shape, 0x6E74E0, *(bits(row == column) for row in range(4) for column in range(4)), *numbers)
                now["area_circle"] = [real(each) for each in numbers]
            elif kind == 2:
                rows, numbers = [], numbers[::-1]
                for _ in range(numbers.pop()):
                    closed, count = numbers.pop(), numbers.pop()
                    rows.append((closed, [(numbers.pop(), numbers.pop()) for _ in range(count)]))
                guest.put(shape, 0x6E7610)
                guest.put(shape + 0x44, first := room(0x30 * len(rows)), len(rows))
                for i, (closed, corners) in enumerate(rows):
                    guest.put(at := first + 0x30 * i, points := room(12 * len(corners)), len(corners))
                    for j, corner in enumerate(corners):
                        guest.put(points + 12 * j, *corner, 1)
                    uc.mem_write(at + 0x1C, bytes([closed, 1]))
                    now["polygons"].append([(real(each), real(other)) for each, other in corners])
        elif what == "asks":
            for whole in (0, 1):
                guest.call(0x25B0FC, a, entity, whole)
                out.append(f"inside {uc.reg_read(guest.R[0])}")
            guest.call(0x5C1C20, self.settings, entity)
            out.append(f"struck {uc.reg_read(guest.R[0])}")
            guest.call(0x5AD820, a)
            out.append(f"flies {uc.reg_read(guest.R[0])}")
            for whose in (a, self.plain, 0, None):
                guest.put(entity + 0x16C, whose or 0)
                guest.put(self.node + 0xC, 0 if whose is None else entity)
                for each in (0x29B39C, 0x28A900):
                    guest.call(each, self.node)
                    out.append(f"node {uc.reg_read(guest.R[0])}")
            guest.put(entity + 0x16C, a)
        elif what == "factors":
            guest.put(self.settings + 0x1C0, given[0])
            guest.put(0x70EBF8, given[1])
            for whole, first in ((0x781B0C, 2), (0x781BBC, 32)):
                guest.put(whole + 0x38, *given[first:first + 30])
        elif what == "hit":
            part, fights, sleeps, kinds, touched, damage, held = given
            guest.put(entity + 0x184, holds := room(0xFC) if held else 0)
            if held > 1:                             # a hold of its own, from one side or the other
                guest.put(holds + 0x38 + 4 * (held - 2), handle := room(0xC))
                guest.put(handle + 8, entity)
            guest.put(entity + 0x1A0, self.colliders if part != "-" else 0)
            guest.new_name(self.row + 4, part.encode())
            guest.put(self.row + 0x18, self.body if part != "other" else self.body + 4)
            uc.mem_write(a + 0xA5C, bytes([fights]))
            uc.mem_write(entity + 0x1C5, bytes([sleeps]))
            uc.mem_write(a + 0x21C, bytes([sleeps]))
            uc.mem_write(a + 0x48, b"\0")
            guest.put(a + 0xD2C, bits(1))
            hit = room(0x80)
            guest.put(hit + 4, damage)
            guest.put(hit + 0x20, self.body if touched else 0)
            guest.put(hit + 0x64, kinds)
            guest.call(0x30CA44, a, hit)
            out.append(f"hit {uc.reg_read(guest.R[0])} {word(hit + 4):x} {byte(a + 0x48)} {byte(entity + 0x1C5)} {byte(a + 0x21C)}")
        elif what == "mines":
            preset, name, there = given
            now["paths"] = (name,) if there else ()
            guest.put(text := room(64), preset)
            uc.mem_write(text + 4, name.encode() + b"\0")
            guest.call(0x1D13D4, at := room(0x24))
            uc.mem_write(guest.STACK_TOP - 64, bytes(16))
            guest.call(0x1D1378, at, text, 5 + len(name), 1)
            guest.call(0x1D1240, at, 0, 0)
            guest.call(0x39144C, a, at)
            out.append(self.state())
        elif what == "step":
            fights, delta = given
            uc.mem_write(a + 0xA5C, bytes([fights]))
            uc.reg_write(attack_choice.S0, delta)
            guest.call(0x2E941C, a)
            out.append(self.state())
        elif what == "attacked":
            guest.call(0x2E6DD0, a)
            out.append(self.state())
        elif what == "floors":
            now["floors"] = [[real(each) for each in given[i:i + 3]] for i in range(0, len(given), 3)]
            now["handles"] = []
            for _ in now["floors"]:
                guest.put(handle := room(12), 0, 1000, floor := room(0x90))      # held by so many that it is never let go
                guest.put(floor + 4, handle)
                now["handles"].append(handle)
            guest.put(a + 0xCD4, 0)
        elif what == "layers":
            guest.put(a + 0xD48, given[0], 0, 0, 0, 0, 0, 0xFFFFFFFF, 0xFFFFFFFF)
            for offset in (0xD68, 0xEB4, 0x1000):
                guest.put(a + offset, *[0] * 83)
            its = list(given[2:])[::-1]
            for layer in range(given[0]):
                closed, count = its.pop(), its.pop()
                guest.put(polygon := room(0x30), corners := room(12 * count), count)
                uc.mem_write(polygon + 0x1C, bytes([closed, 1]))
                for i in range(count):
                    guest.put(corners + 12 * i, its.pop(), its.pop(), 1)
                guest.put(a + 0xD4C + 4 * layer, polygon)
            for _ in range(given[1]):
                kind, layer, name = its.pop(), its.pop(), its.pop()
                guest.put(text := room(64), *[0] * 16)
                uc.mem_write(text, name.encode())
                guest.call((0x30BB9C, 0x30BC8C, 0x30BDCC)[kind], a, layer, text)
        elif what == "under":
            delta, x, y, her_x, her_y, there, mine_y, low, *its = given
            now["target"] = self.her
            for whose, *at in ((entity, x, y), (self.her, her_x, her_y), (self.mine, 0, mine_y)):
                for offset, value in zip((0x70, 0x80, 0x90), (*at, 0)):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 3)
            guest.put(a + 0xD1C, floors := room(0x10))
            guest.put(floors, rows := room(0x1C * (len(its) // 4 + 1)), len(its) // 4)
            for i in range(0, len(its), 4):
                guest.put(rows + 7 * i, *its[i:i + 4])
            guest.put(a + 0xCB0, self.mine_handle if there else 0)
            guest.put(self.mine_handle, 0, 1000, self.mine)
            guest.put(entity + 0x12C, 0)
            uc.reg_write(attack_choice.S0, delta)
            uc.hook_del(guest.HOOKS.pop(0x391AC0))   # here the original's own, without a boss's step
            guest.CALLED[0x2E941C] = lambda: 0
            guest.HOOKS[0x2E941C] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x2E941C, end=0x2E941C)
            guest.call(0x30BF84, a)
            uc.hook_del(guest.HOOKS.pop(0x2E941C))
            guest.HOOKS[0x391AC0] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=0x391AC0, end=0x391AC0)
            out.clear()
            guest.put(a + 0x960, self.lowest if low else 0)
            guest.put(at := room(4), bits(9999.0))
            guest.put(self.lowest + 0x18, low)
            guest.call(0x5BA564, a, at)
            out.append(f"floors {word(a + 0xD20):x} {word(a + 0xD24):x}")
            out.append(f"mine {byte(a + 0xCB4)} {word(a + 0xCB8):x} low {uc.reg_read(guest.R[0]) & 0xFF} {word(at):x}")
            now["target"] = 0
            guest.put(a + 0xD1C, 0)
        elif what == "layer":
            has, fights, preset, delta, x, y, her_x, her_y = given
            now["target"], kept = self.her if has else 0, now["is"]
            now["is"] = {a: Every()}
            for whose, *at in ((entity, x, y), (self.her, her_x, her_y)):
                for offset, value in zip((0x70, 0x80, 0x90), (*at, 0)):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 3)
            uc.mem_write(a + 0xA5C, bytes([fights]))
            guest.put(entity + 0x16C, a)
            guest.put(self.watch + 0xC, entity)
            if preset != 9:
                guest.put(a + 0x1C0, preset)
                guest.call(0x30B9AC, a)
                guest.call(0x29B264, self.watch)
            uc.reg_write(attack_choice.S0, delta)
            guest.call(0x30A830, a)
            out.append("layers " + " ".join(f"{word(a + each):x}" for each in (0xD54, 0xD58, 0xD5C, 0xD60, 0xD64)))
            for name, each, of in (("may", 0x30BD28, a), ("changes", 0x5AD84C, a), ("several", 0x29B2FC, self.watch), ("goes on", 0x29B1F8, self.watch)):
                guest.call(each, of)
                out.append(f"{name} {uc.reg_read(guest.R[0]) & 0xFF}")
            for each, first in ((0x5AD7E0, 0xD6C), (0x5AD7A4, 0x1004), (0x5AD8C8, 0xEB8)):
                guest.call(each, a, 0)
                at = uc.reg_read(guest.R[0])
                out.append("paths " + " ".join(guest.text_at(word(at + 4 + 0x14 * i)).decode() for i in range(word(at))) if first <= at - a < first + 0x148 else "its own")
            now["target"], now["is"] = 0, kept
            guest.put(a + 0x1C0, 0)
        elif what == "falls":
            guest.put(entity + 0x12C, self.life if given[0] else 0)
            uc.mem_write(self.life + 0x51, bytes([given[0]]))
            uc.reg_write(attack_choice.S0, given[1])
            guest.call(0x30BF84, a)
            if "path" not in out:
                out.append("no path")
            out.append(f"ground {self.ground()}")
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a = rng.choice
    yield ("settings",)
    for _ in range(3):
        yield ("renew",)
        for _ in range(6):
            x, y, radius = rng.uniform(-900, 900), rng.uniform(-900, 900), a((20, 60, 150))
            kind, numbers = a((0, 1, 2, 2, 2, 2)), []
            polygons = []
            if kind == 1:
                numbers = [rng.uniform(-900, 900), rng.uniform(-900, 900), a((100, 400, 900))]
            elif kind == 2:
                for _ in range(a((1, 1, 2))):
                    middle, count = (rng.uniform(-500, 500), rng.uniform(-500, 500)), a((3, 4, 7))
                    corners = [(middle[0] + math.cos(angle) * far, middle[1] + math.sin(angle) * far)
                               for i in range(count) for angle, far in ((2 * math.pi * (i + rng.uniform(0, 0.8)) / count, rng.uniform(200, 1200)),)]
                    polygons.append(corners)
                    numbers += [int(rng.random() < 0.95), count, *(value for corner in corners for value in corner)]
                numbers.insert(0, len(polygons))
            near = radius + numbers[2] - math.dist((x, y), numbers[:2]) if kind == 1 else min(abs(radius - apart((x, y), each)) for each in polygons) if polygons else 9
            if abs(near) < 0.5:
                continue
            yield ("around", a((3, 3, 3, 2, 1)), rng.randrange(4), bits(x), bits(y), bits(radius), kind, *(bits(each) if isinstance(each, float) or kind == 1 else each for each in numbers))
            for _ in range(rng.randrange(3)):
                yield "step", a((0, 1)), bits(a((1 / 60, 1 / 30, 0.5, 0)))
            if rng.random() < 0.2:
                yield ("attacked",)
            yield ("asks",)
            yield "factors", a((1, 2, 3)), bits(a((1, 1, 0.5))), *(bits(rng.uniform(0, 3)) for _ in range(60))
            for _ in range(6):
                yield "hit", a(("core", "core", "head", "head", "shell", "other", "-")), a((0, 1)), a((0, 0, 1)), a((0, 1 << rng.randrange(25), 1 << rng.randrange(9) | 1 << rng.randrange(9), 2, 0x402, 4, 8, 0x1000001)) | a((0, 0, 0x80, 0x2080, 0x4080, 0x8080, 0xE080)), a((0, 1, 1)), bits(a((30, 100))), a((0, 0, 1, 2, 3))
            if rng.random() < 0.6:
                yield "mines", bits(a((0, 0, 1, 2, 2, 3, 7, 1.75))), a(PATHS), a((0, 1, 1, 1))
        floors = [value for _ in range(a((0, 1, 2, 3))) for value in (rng.uniform(-300, 300), rng.uniform(-5500, -300), rng.uniform(200, 500))]
        yield "floors", *map(bits, floors)
        for _ in range(5):
            x, y = rng.uniform(-300, 300), rng.uniform(300, 900)
            tops = [floors[i + 1] + math.sqrt(floors[i + 2] ** 2 - (x - floors[i]) ** 2) for i in range(0, len(floors), 3) if abs(x - floors[i]) < floors[i + 2] - 0.5]
            hidden = [1 for i in range(0, len(floors), 3) if abs(abs(x - floors[i]) - floors[i + 2]) <= 0.5]
            if hidden or any(abs(each - y) < 1 or abs(y - 5000 - each) < 1 for each in tops) or any(each > y for each in tops) or any(floors[i + 1] - floors[i + 2] < y - 5000 < floors[i + 1] + floors[i + 2] for i in range(0, len(floors), 3)):
                continue
            yield "around", 3, 0, bits(x), bits(y), bits(60), 0
            yield "falls", a((0, 1, 1, 1, 2)), bits(1 / 60)
        yield from layers(rng)
        yield from under(rng)


def layers(rng):
    """Two shapes that overlap, and both of them going to and fro between them."""
    a = rng.choice
    count, told, shapes = a((0, 1, 2, 2, 2, 2)), rng.randrange(8), []
    for layer in range(count):
        middle = (rng.uniform(-100, 100), 500 * layer)
        shapes.append([(middle[0] + math.cos(angle) * far, middle[1] + math.sin(angle) * far) for corners in (a((3, 4, 7)),)
                       for i in range(corners) for angle, far in ((2 * math.pi * (i + rng.uniform(0, 0.8)) / corners, rng.uniform(300, 700)),)])
    names = [each for _ in range(told) for each in (rng.randrange(3), rng.randrange(2), a(PATHS))]
    yield "layers", count, told, *(each for shape in shapes for each in (int(rng.random() < 0.95), len(shape), *(bits(value) for corner in shape for value in corner))), *names
    places = [[0.0, 0.0], [0.0, 0.0]]
    for _ in range(25):
        for place in places:
            if rng.random() < 0.4:
                place[:] = rng.uniform(-300, 300), rng.uniform(-400, 900)
        if any(apart(place, shape) < 0.5 for place in places for shape in shapes):
            continue
        yield "layer", int(rng.random() < 0.9), int(rng.random() < 0.8), a((9, 9, 9, 9, 9, 0, 1, 2)), bits(a((1 / 30, 0.3, 0.6))), *(bits(value) for place in places for value in place)


def under(rng):
    """Floors of which some go on one from another; it and Samus above and below them, and a mine that falls and is gone."""
    a = rng.choice
    floors, x, y = [], -600.0, 0.0
    for _ in range(a((0, 1, 3, 5))):
        x, y = (x, y) if rng.random() < 0.5 else (x + a((0.05, 0.3, 90)), y + a((0.05, -40, 60)))
        to = x + rng.uniform(100, 400), y + a((0, 0, 50))
        floors += (x, y, *to)
        x, y = to
    height, there = 500.0, 0
    for _ in range(12):
        there = a((there, there, 0, 1))
        height = height - 80 if there else 500.0
        yield "under", *(bits(each) for each in (a((1 / 30, 0.1, 0.4)), rng.uniform(-700, 900), a((600.0, 200.0, -20.0)), rng.uniform(-700, 900), a((300.0, 20.0, -90.0)))), there, bits(height), bits(a((0.0, 0.0, 100.0, 450.0))), \
            *map(bits, floors)


def main():
    rng = random.Random("alpha_ai")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(120):
        theirs = Original()
        send("new")
        for line in requests(rng):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            if line[0] == "asks":
                found.update(f"{'in part' if i == 0 else 'whole'} {each}" for i, each in enumerate(wanted[:2]))
                found.update(f"boss {i} {each}" for i, each in enumerate(wanted[4:6]))
                found.update(f"plain {i} {each}" for i, each in enumerate(wanted[6:8]))
                found.update(wanted[2:4])
            found.update(each[:5] if each[:3] == "hit" else each for each in wanted if line[0] in ("hit", "falls", "layer"))
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in ("in part inside 0", "in part inside 1", "whole inside 0", "whole inside 1", "boss 0 node 0", "boss 0 node 1", "boss 1 node 0", "boss 1 node 1", "plain 0 node 0", "plain 0 node 1", "struck 1", "struck 4",
                 "flies 0", "flies 1", "hit 0", "hit 1", "hit 7", "path", "no path", "ground none", "ground 0", "ground 1", "may 0", "may 1", "changes 0", "changes 1", "several 0", "several 1", "goes on 2", "goes on 6", "its own"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {found['hit 0']} hits that may hurt, {found['hit 7']} that can't, {found['in part inside 1']} times inside, {found['path']} times other ground")


if __name__ == "__main__":
    main()
