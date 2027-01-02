#!/usr/bin/env python3
"""An Alpha's ram, ours (src/game/world/aerial_ramming.h, alpha_ai.h) against the original's: its settings (0x3E6AD0 with 0x3E5E04, 0x41D3F8), where Samus is for it (0x3916E4), whether it may ram
(0x5B7974 with 0x5B7A10, 0x5B7D78, 0x5B82C8, 0x5B804C and 0x5B87DC), with which action it begins (0x5B7CC0), and all that it does then: its begin, steps and end (0x37C62C, 0x37C578, 0x5B86E0, 0x5B871C),
as it goes (0x37C228), the triple ram's own (0x3E6C44, 0x5C8558, 0x42EFDC, 0x42EE20 with 0x5B804C told not to slow down), as something is in its way (0x37BC38, with the shake of 0x257D00, at which the Spider Ball lets go), as it is past her (0x37BA64), with its six states. Compared are those states, the way that it flies, what it asks its navigation for and
which actions it starts. The level around it is made up: floors with steps and slopes, whose spaces are the original's own.

Stood in for: the target (0x19E80C), what a thing is (0x1EB828), the actions' tags (0x1ED38C, 0x5B33F8), the start of an action (0x1E1FF8) and which plays (0x1BECA4), the action before the ram and how it
moves (0x1BBCD4, 0x5B3938: the test of the animations has them; here ours says how), how Samus's collider drops to the ground (vtable +0x9C, which `movements` has), its navigation (0x1E2360: only what an
order leaves in it), and what all attacks ask for before they are chosen (0x5E19D4, which `attack_choice` has), the camera (0x26EFC0) and what else the ball does as it lets go (0x3431A4). It has no effects, so that it glows near to her isn't compared.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1] / "collision")]
import space  # noqa: E402

OF_SPACES = {each: space.guest.CALLED[each] for each in space.guest.HOOKS}                 # what stands in as a level's shapes are made; the rest comes after this
import alpha_ai  # noqa: E402
from alpha_ai import attack_choice, bits, byte, guest, now, out, real, room, uc, word  # noqa: E402
from attack import signed  # noqa: E402
from branches import Branches  # noqa: E402
import seen_near  # noqa: E402

RAM, SETTINGS, TRIPLE, TRIPLES, PRESET, S0 = 0x1158, 0x210, 0x12D0, 0x2FC, 0x77C4A0, attack_choice.S0
TURN, WARN, RAMS, END, IMPACT = (b"attackaerialramming" + each for each in (b"turn", b"init", b"", b"end", b"impact"))
found = collections.Counter()
named = lambda name, triple: name.decode().replace("aerial", "tripleaerial" if triple else "aerial")            # noqa: E731


class All:
    """What is of every class that it is asked about."""
    def __contains__(self, _):
        return True


def order():
    at, all_of_it, nav = guest.arg(1), guest.arg(2), now["nav"]
    kind = word(at + 0x28)
    given = lambda flag, *offsets: [word(at + each) for each in offsets] if byte(at + flag) else None     # noqa: E731
    mode = nav["modes"][nav["at"] if kind in (0, 5) else kind]

    def take(name, value):
        if all_of_it or value is not None:
            mode[name] = value
    take("look", given(0x10, 4, 8, 0xC))
    take("much", given(0x18, 0x14))
    take("when", given(0x24, 0x20) and [1])
    if kind == 1:
        take("stands", given(0x18, 0x14))
        take("place", given(0x38, 0x2C, 0x30, 0x34))
    elif kind == 2:
        take("follows", given(0x18, 0x14))
        for name, offset in FOLLOW:
            take(name, given(offset + 4, offset))
        if mode["path"] != [Original.now.its_part + 0x190]:
            raise SystemExit("it follows another path")
        mode["path"] = [1]
    if kind not in (0, 5):
        nav["at"] = kind
    return 0


FOLLOW = (("path", 0x2C), ("type", 0x34), ("reached", 0x3C), ("ahead", 0x44), ("change", 0x4C), ("up", 0x54), ("full", 0x5C), ("most", 0x64))


def starts():
    name = guest.said(guest.arg(1))
    out.append(f"starts '{name}' {uc.reg_read(S0):x} {guest.arg(2):x} {signed(guest.arg(3))}")
    return int(name in now["may"])


def moves_so():
    matrix = word(uc.reg_read(attack_choice.attack.SP) + 4)
    if guest.arg(1) != now["action"] or guest.arg(2) or guest.arg(3) != 1 or uc.reg_read(S0) or word(word(uc.reg_read(attack_choice.attack.SP))) != 2:
        raise SystemExit("the way of an action is asked for otherwise")
    guest.put(matrix, *(bits(row == column) if column < 3 else now["motion"][row] for row in range(3) for column in range(4)))
    return matrix


def finds():
    if guest.said(guest.arg(1)) != "FullBody" or guest.said(guest.arg(2)) != named(WARN, Original.now.triple):
        raise SystemExit("another action is looked for")
    return now["action"]


def drops():
    if uc.reg_read(S0) != bits(1000) or guest.arg(2) or guest.arg(3) or guest.words(guest.arg(1), 3) != now["her"]:
        raise SystemExit("she is dropped otherwise")
    for register, value in zip((S0, S0 + 1, S0 + 2), now["dropped"]):
        uc.reg_write(register, value)
    return 0


def shakes():
    out.append(f"shakes '{guest.said(guest.arg(1))}' " + " ".join(f"{each:x}" for each in guest.words(guest.arg(2), 3)))
    return 1


def goes_over():
    if (guest.arg(1), guest.arg(2), guest.arg(3)) != (1, 1, 1):
        raise SystemExit("the ball is told to move otherwise")
    uc.mem_write(guest.arg(0) + 0x284, b"\1")
    return 0


DROPS = 0x7230
STANDS = {0x1E2360: order, 0x1E1FF8: starts, 0x5B3938: moves_so, 0x1BBCD4: finds, DROPS: drops, 0x5B33F8: lambda: 0, 0x5E19D4: lambda: 1, 0x1A5654: lambda: now["target"], 0x26EFC0: shakes, 0x3431A4: goes_over,
          0x1BECA4: lambda: int(now["crazy"] and guest.said(guest.arg(1)) == "crazy")}
for each, its in STANDS.items():
    if each in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED[each] = its
    guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)
for each in (0x5DE638, 0x20B438, 0x1FBB34, 0x1F7364, 0x1FDFD0):      # what the tests before stand in for
    uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED.pop(each)


ALWAYS = 0x19E928, 0x19E958                           # these two have a hook of their own in tests/collision/colliders.py


def only(stands):
    """These alone stand in from now on."""
    for each in list(guest.HOOKS):
        uc.hook_del(guest.HOOKS.pop(each))
    guest.CALLED.update(stands)
    guest.HOOKS.update({each: uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each) for each in stands if each not in ALWAYS})


def put_layers(alpha, count, hanging, after, *numbers):
    """The numbers of an arena of several layers: which is next, which is now, its own and hers."""
    guest.put(alpha + 0xD48, count)
    uc.mem_write(alpha + 0x1154, bytes([hanging]))
    guest.put(alpha + 0xD5C, after)
    for offset, value in zip((0xD54, 0xD58, 0xD60, 0xD64), numbers, strict=True):
        guest.put(alpha + offset, value)


def layers_drawn(rng):
    a = rng.choice
    now_in, minus = a((0, 1)), 0xFFFFFFFF
    return "layers", a((0, 1, 2, 2, 2, 2)), a((0, 1)), bits(a((0.5, 1, 1.5, 4, 4))), a((minus, minus, minus, 0, 1)), now_in, a((now_in, now_in, now_in, minus, 0, 1)), a((now_in, now_in, minus, 0, 1))


OF_THE_RAM = {each: guest.CALLED[each] for each in guest.HOOKS}


class Original(alpha_ai.Original):
    now = None

    def __init__(self, walls, triple=False):
        self.triple = triple
        now["is"] = {}
        only(OF_SPACES)
        shapes = space.Original(walls, b"MSCD" + bytes(8))
        only(OF_THE_RAM)
        begins, guest.begin = guest.begin, lambda: None
        try:
            super().__init__()
        finally:
            guest.begin = begins
        guest.put(0x76F2C4, 0)                       # what does the tests of ways, made once
        for each in (0x77B95C, 0x781A98):            # upward
            guest.put(each, 0, bits(1), 0)
        Original.now = self
        self.shapes_of_level = shapes
        for at, text in ((0x707E58, b"Attack"), (0x708354, b"FullBody"), (0x708ECC, b"Turn"), (0x7080D0, b"crazy"), (0x708418, b"Grapple"), (0x708494, b"Hang"), (0x70F780, b"blockingattackinit"),
                         (0x70F784, b"blockingattackend"), (0x707D7C, b"a way")):
            guest.new_name(at, text)
        guest.put(guest.GAME + 0x318, shapes.at)
        self.ram, self.ram_settings = self.alpha + (TRIPLE if triple else RAM), self.settings + (TRIPLES if triple else SETTINGS)
        self.its_part = room(0x200)
        guest.call(0x17F8D0, self.its_part + 0x190, guest.name(b"its way"), 4)
        self.moving_settings, self.her_part, self.her_model = room(0x200), room(0x10), room(0x40)
        guest.new_name(self.moving_settings + 0x64, b"relaxes")
        guest.put(self.its_moves + 0x28, self.moving_settings)
        guest.put(self.its_moves + 0x144, self.moving_settings)
        guest.put(self.her_part + 8, self.hers)
        self.samus, self.ball, table = room(0x400), room(0x400), room(0x200)
        guest.put(table + 0x9C, DROPS)
        for each in (self.samus, self.ball):
            guest.put(each, table)
            guest.put(each + 8, self.hers)
        self.wall, self.her_circle, self.own_circle, self.others_circle = shapes.colliders[:4]
        self.handles = {}
        for each in shapes.colliders:
            guest.put(handle := room(12), 0, 1000, each)
            guest.put(each + 4, handle)
            self.handles[each] = handle
        guest.put(self.her_circle + 8, self.her_part)
        guest.put(self.others_circle + 8, others := room(0x10))
        guest.put(others + 8, room(0x1C8))
        uc.mem_write(shapes.shape(0) + 0x6C, b"\1")
        for polygon in space.rows(shapes.shape(0) + 0x44, 0x30):
            uc.mem_write(polygon + 0x1D, b"\1")
        guest.call(0x1B44D4, shapes.space(0), self.her_circle)       # the walls are in it already
        guest.call(0x1B44D4, shapes.space(0), self.others_circle)
        guest.put(self.its_moves + 0x1BC, self.own_circle)
        guest.put(self.entity + 0x19C, room(0x100))
        guest.put(self.entity + 0x190, self.its_part)
        for each in (0x148, 0x158):
            guest.put(self.entity + each, self.its_moves)
        guest.put(self.ram + 8, self.entity)
        now["action"] = room(0x40)
        everything = All()
        now["is"] = {each: everything for each in (others, self.alpha, self.settings, self.ram_settings, self.its_moves, self.her_part, self.samus, self.ball)}
        now["nav"] = {"at": 1, "modes": {kind: collections.defaultdict(lambda: None) for kind in (1, 2)}}

    def move(self, collider, x, y):
        guest.put(collider + 0x34, bits(1), 0, 0, x, 0, bits(1), 0, y, 0, 0, bits(1), 0, 0, 0, 0, bits(1))
        uc.mem_write(collider + 0x8E, b"\1")

    def show(self):
        a = self.ram
        w = lambda *all_of_them: " ".join(f"{word(a + each):x}" for each in all_of_them)          # noqa: E731
        state = word(a + 0x18)
        out.append(f"state {word(state + 8) if state else 0} {word(a + 0x124)} {byte(a + 0x134)}{byte(a + 0x135)} to {w(0x128, 0x12C, 0x130)} from {w(0x138, 0x13C, 0x140)} much {w(0x144)} "
                   f"stopped {w(0x154, 0x158, 0x15C)} for {w(0x160, 0x164, 0x168)} turns {w(0x16C)}")
        lines = space.rows(self.its_part + 0x1A8, 0x38)
        out.append("way " + " / ".join(" ".join(f"{each:x}" for at in space.rows(line + 4, 0x10) for each in guest.words(at + 4, 3)) for line in lines))
        nav = now["nav"]
        mode = nav["modes"][nav["at"]]
        names = ("look", "much", "when", *(("stands", "place") if nav["at"] == 1 else ("follows", *(name for name, _ in FOLLOW))))
        out.append(f"goes {nav['at']} " + " ".join(name + " " + ("-" if mode[name] is None else " ".join(f"{each:x}" for each in mode[name])) for name in names))
        turned = " ".join(f"{word(self.entity + each):x}" for each in (0xA4, 0xA8, 0xAC)) if byte(self.entity + 0x108) else "-"
        out.append(f"turned {turned} speed " + " ".join(f"{word(self.its_moves + each):x}" for each in (0x128, 0x12C, 0x130)))

    def do(self, what, *given):
        entity, ram, moves = self.entity, self.ram, self.its_moves
        if what == "settings":
            its = self.ram_settings
            guest.put(self.settings + 0x1C0, given[0])
            only({each: its_own for each, its_own in OF_THE_RAM.items() if each != 0x3E6AD0})
            guest.put(PRESET + 8, 0x390094)          # what makes a preset
            guest.call(0x3E6AD0, self.settings)
            only(OF_THE_RAM)
            guest.call(0x42EFF4 if self.triple else 0x37C6B0, ram, its)
            guest.new_name(self.alpha + 0x8B8, b"")
            out.append(" ".join(f"'{guest.said(its + each)}'" for each in (0x24, 0x20, 0x84, 0x88, 0x8C, 0xA4, 0xE0, 0xE4)) + f" {byte(its + 0x28)} {byte(its + 0x29)}")
            out.append("numbers " + " ".join(f"{word(its + at):x}" for at in (0x2C, 0x48, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x74, 0x78, 0x7C, *range(0x90, 0xA4, 4), *range(0xA8, 0xB4, 4), *range(0xB8, 0xE0, 4), 0xE8)))
            for preset in guest.words(word(its + 8), word(its + 0xC)):
                out.append("preset " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C)) + f" {byte(preset + 0xC)} {byte(preset + 0x40)} {word(preset + 0x44)}")
        elif what == "numbers":
            guest.put(self.moving_settings + 0x30, given[0])
            guest.put(self.settings + 0x1B8, *given[1:3])
            for offset, value in zip((0x90, 0x94, 0x98, 0x9C, 0xC4, 0xC8, 0xCC, 0xD0, 0xD4, 0xD8), given[3:13], strict=True):
                guest.put(self.ram_settings + offset, value)
            guest.new_name(self.ram_settings + 0x84, named(TURN, self.triple).encode() if given[13] else b"")
            guest.new_name(self.ram_settings + 0xA4, b"a shake" if given[14] else b"")
        elif what == "around":
            how, edge, turn, share, floor_below, spins, *places = given
            here, her, foot, normal, speed, dropped = (places[i:i + 3] for i in range(0, 18, 3))
            tags = lambda bit, *names: {name for i, name in enumerate(names) if how >> bit + i & 1}           # noqa: E731
            now["target"] = self.hers if how & 1 else 0
            now["tags"] = tags(1, "Turn", "Attack"), tags(3, "Hang", "Grapple")
            now["crazy"] = how >> 5 & 1
            now["may"] = tags(6, *(named(each, self.triple) for each in (END, IMPACT)), "relaxes")
            plays, other = (self.ball, self.samus) if how >> 9 & 1 else (self.samus, self.ball)
            now["her"], now["dropped"] = tuple(her), dropped
            guest.put(self.hers + 0x148, plays)
            guest.put(self.hers + 0x150, 0 if how >> 9 & 1 else self.samus)
            guest.put(self.hers + 0x154, self.ball if how >> 9 & 1 else 0)
            guest.put(self.hers + 0x160, self.her_model)
            guest.put(self.hers + 0x15C, self.animations[1])
            guest.put(self.her_model + 0x38, floor_below)
            guest.put(self.samus + 0x2CC, spins)
            uc.mem_write(plays + 0x81, bytes([how >> 10 & 1]))
            guest.put(plays + 0xA0, self.handles[self.wall] if how >> 11 & 1 else 0, edge, *foot, 0, 0, 0, *normal)
            uc.mem_write(self.alpha + 0x974, bytes([how >> 12 & 1]))
            for whose, at in ((entity, here), (self.hers, her)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 3)
            guest.put(entity + 0xA4, 0, turn, 0)
            seen_near.put(entity)
            uc.mem_write(entity + 0x108, b"\0")
            guest.put(moves + 0x90, *speed, share)
            guest.put(moves + 0x128, 0, 0, 0)
            uc.mem_write(moves + 0x81, b"\1")        # it is in the air all the time
            self.move(self.her_circle, *her[:2])
            self.move(self.own_circle, *here[:2])
            uc.mem_write(self.shapes_of_level.space(0) + 0x3C, b"\1")
        elif what == "another":
            self.move(self.others_circle, *given)
            uc.mem_write(self.shapes_of_level.space(0) + 0x3C, b"\1")
        elif what == "layers":
            put_layers(self.alpha, *given)
        elif what == "she":
            guest.call(0x3916E4, self.alpha)
            guest.put(self.alpha + 0xCBC, uc.reg_read(guest.R[0]))
            out.append(f"she {word(self.alpha + 0xCBC)}")
        elif what == "may":
            guest.call(0x2E3E90, asked := room(0x30), entity, self.alpha + 0x1DC)
            guest.call(0x5C8558 if self.triple else 0x5BFD78, ram, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
        elif what == "action":
            guest.call(0x5B7CC0, ram, entity)
            out.append(f"action '{guest.said(uc.reg_read(guest.R[0]))}'")
        elif what == "met":
            touch = room(0x38)
            guest.put(touch + 0x14, *given)
            uc.mem_write(self.ball + 0x284, b"\2")   # the Spider Ball holds on
            guest.put(self.ball + 0x434, 0)
            uc.mem_write(self.ball + 0x440, b"\1")
            guest.call(0x37BC38, ram, entity, touch)
            out.append(f"ball {byte(self.ball + 0x284)} {word(self.ball + 0x434):x} {byte(self.ball + 0x440)}")
        elif what == "step":
            uc.reg_write(S0, given[0])
            guest.call(0x3CC5B0, ram)
        elif what == "ends":
            guest.call(0x5B86E0, ram)
        else:
            guest.call({"begins": 0x42EFDC if self.triple else 0x37C62C, "goes": 0x37C228, "past": 0x37BA64, "again": 0x42EE20}[what], ram, entity)
            if self.triple:
                out.append(f"rams {word(ram + 0x17C)}")
        if what in ("begins", "again", "goes", "past", "met", "step", "ends"):
            self.show()
        done = out[:]
        out.clear()
        return done


MORE = random.Random("what came later")


def level(rng):
    """The corners of a closed floor: flat parts, slopes, steps and holes. And the file with it, with her circle, its own shape and another's."""
    a = rng.choice
    x, y = -2000.0, a((0.0, 40.0))
    corners = [(x, y)]
    while x < 2000:
        kind = rng.random()
        if kind < 0.6:
            x += a((100, 250, 600, 900))
        elif kind < 0.8:
            x, y = x + a((50, 150, 300)), y + a((20, -20, 100, -100, 200))
        else:
            y += a((100, 250, -100, -250, 700))
        corners.append((x, y))
    corners += [(x, -3000.0), (-2000.0, -3000.0)]
    at = lambda *all_of_them: struct.pack(f"<{len(all_of_them)}f", *all_of_them)                   # noqa: E731
    polygons = struct.pack("<I", 1) + struct.pack("<I", len(corners)) + at(0) + b"\1" + b"".join(at(*each) + struct.pack("<I", 1) for each in corners) + at(0, 0, 0, 0) + at(0, 0, 0, 0) + b"\0"
    one = lambda name, layers, kind, data: name + b"\0\0\0" + layers + b"\0\1" + kind + b"\0" + data    # noqa: E731
    its = one(b"its", b"CHARACTER_ENEMY", b"CIRCLE", at(0, 0, 0, a((60, 75))))
    if MORE.random() < 0.5:
        its = one(b"its", b"CHARACTER_ENEMY", b"AABOX2D", at(0, 0, 0, *MORE.choice(((150, 90), (80, 140), (100, 100)))))
    return corners, b"MSCD" + bytes(4) + struct.pack("<I", 1) + b"layer\0" + struct.pack("<I", 4) + one(b"collision", b"GENERIC", b"POLYCOLLECTION2D", at(0, 0, 0) + polygons) + \
        one(b"her", b"HITTABLE_PLAYER", b"CIRCLE", at(0, 0, 0, a((40, 60)))) + its + one(b"others", b"HITTABLE_PLAYER", b"CIRCLE", at(0, 0, 0, 40))


def requests(rng, corners, triple):
    a = rng.choice
    yield "settings", a((1, 2, 3))
    edges = [(i, corners[i], corners[i + 1]) for i in range(len(corners) - 3)]
    for _ in range(5):
        wild = rng.random() < 0.3
        yield ("numbers", bits(a((750, 750, 500, 0))), bits(a((150, 400))), bits(a((100, 300))), *(bits(each) for each in ((a((0, 30, -1)), a((1000, 300, 0)), a((300, 100, 0)), a((1200, 700))) if wild else (0, 1000, 300, 1200))),
               *(bits(each) for each in ((a((0, 0.35)), a((0, 0.2)), a((0, 0.1)), a((0, 200)), 30.0, 400.0) if wild else (0.35, 0, 0, 0, 0, 0))), int(rng.random() < 0.9), int(rng.random() < 0.7))
        which, begin, end = a(edges)
        share = a((0, 1, 0.5, rng.random(), rng.random()))
        foot = [begin[0] + (end[0] - begin[0]) * share, begin[1] + (end[1] - begin[1]) * share, 0.0]
        far = math.dist(begin, end)
        normal = [-(end[1] - begin[1]) / far + 0.0, (end[0] - begin[0]) / far, 0.0]
        her = [foot[0] + normal[0] * 60, foot[1] + normal[1] * 60 + a((0, 0, 0, 200)), 0.0]
        side = a((1, -1))
        here = [her[0] + side * a((60, 350, 600, 900, 1100, 1500)) + rng.uniform(-50, 50), her[1] + a((250, 400, 500, 700, -50, 1100)) + rng.uniform(-50, 50), a((0.0, 0.0, 3.0))]
        looks = a((math.pi / 2, math.pi / 2, -math.pi / 2)) * -side
        speed = [rng.uniform(-900, 900), rng.uniform(-900, 900), 0.0] if rng.random() < 0.8 else [0.0, 0.0, 0.0]
        base = a((0, 0, 0, 1 << 9, 1 << 9 | 1 << 10))

        def around(near=1.0, there=0.95):
            """Everything as it is now, a little of it by chance."""
            likely = lambda bit, chance: rng.random() < chance and 1 << bit                          # noqa: E731
            how = base | likely(0, there) | likely(1, 0.4) | likely(2, 0.9) | likely(3, 0.1) | likely(4, 0.1) | likely(5, 0.3) | likely(6, 0.9) | likely(7, 0.9) | likely(8, 0.5) | likely(11, 0.75) | likely(12, 0.9)
            at = [her[0] + (here[0] - her[0]) * near, her[1] + (here[1] - her[1]) * near, here[2]]
            if rng.random() < 0.1:
                here[0] = her[0] - (here[0] - her[0])
            how_fast = math.sqrt(sum(each * each for each in speed))
            values = (looks, a((how_fast, how_fast, 0.5)), a((90.0, 90.0, 60.0)), a((0.0, 0.0, 1.0, 1.5)), *at, *her, *foot, *normal, *speed, *(her[0], foot[1] + a((60, 90)), 0.0))
            return "around", how, which, *map(bits, values)
        yield layers_drawn(rng)
        for _ in range(3):
            part = MORE.choice((0.3, 0.4, 0.5, 0.7, None, None, None))
            yield "another", *(bits(here[i] * part + her[i] * (1 - part) if part else 9000) for i in (0, 1))
            yield around(there=1)                    # without her the original reads through null as it asks whether it may
            yield ("she",)
            yield ("may",)
            yield ("action",)
        yield "another", bits(9000), bits(9000)
        yield ("begins",)
        for near in (1, 0.98, 0.98):
            yield around(near)
            if rng.random() < 0.5:
                yield ("she",)
            yield "step", bits(a((1 / 30, 1 / 60)))
        if rng.random() < 0.9:
            yield ("goes",)
        speed = [(foot[i] - here[i]) * 2 for i in (0, 1)] + [0.0]
        for near in sorted((rng.random() for _ in range(6)), reverse=True):
            yield (there := around(near))
            yield "step", bits(a((1 / 30, 1 / 60, 0.2)))
            if rng.random() < 0.6:
                nx, ny = a(((0, 1), (1, 0), (-1, 0), (0.6, 0.8), (normal[0], normal[1]), (-0.3, 0.7)))
                yield (met := ("met", *map(bits, (a((-1, 0, 1)), a((-1, 0, 1)), 0, 0 + nx, 0 + ny, 0))))
                for _ in range(MORE.choice((0, 2, 3))):        # again, hardly farther than it was or a little
                    there, axis = list(there), MORE.choice((7, 8, 9))
                    there[axis] = bits(struct.unpack("<f", struct.pack("<I", there[axis]))[0] + MORE.choice((0, 0.05, -0.05, 0.4, -0.4)))
                    yield tuple(there)
                    yield met
        if rng.random() < 0.7:
            yield ("past",)
        for _ in range(5):
            yield around(0.2)
            yield layers_drawn(rng)
            yield "step", bits(a((1 / 30, 0.2, 0.3)))
            if rng.random() < 0.3:
                yield (met := ("met", *map(bits, (a((-1, 1)), a((-1, 1)), 0, a((1, -1)), 0, 0))))
                if MORE.random() < 0.5:
                    yield met                        # it stands already
        for _ in range(4 if triple else 0):          # each of the next ones, if the way is free
            yield around()
            yield ("she",)
            yield ("again",)
            yield "step", bits(1 / 30)
        yield ("ends",)


def main():
    rng = random.Random("alpha_ram")
    ways = Branches(uc, (0x37BE94, 0x37BF14), (0x37BFB0, 0x37BFD8), (0x5B7F24, 0x5B7F90))    # whether it still stands where it was; whether it stopped as it braked; who is first on its way
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count = 0
    for _ in range(int(os.environ.get("ROUNDS", 150))):
        corners, walls = level(rng)
        motion = [rng.uniform(-200, 200) for _ in range(3)]
        triple = _ % 3 == 2
        now["motion"] = [int(each, 16) for each in send("new", int(triple), walls.hex(), *map(bits, motion))[0].split()]
        theirs = Original(walls, triple)
        guest.put(now["action"] + 0x10, bits(1))
        last = None
        for line in requests(rng, corners, triple):
            wanted, got = theirs.do(*line), send(*line)
            count += 1
            found.update(" ".join(each.split()[:2]) for each in wanted if each[:2] != "tu")
            if wanted != got:
                raise SystemExit(f"request {count}: {line} after {last}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
            last = line if line[0] == "around" else last
    for case in ("she 1", "she 2", "she 3", "may 0", "may 1", "action 'attackaerialrammingturn'", "action 'attackaerialramminginit'", *(f"state {i}" for i in range(1, 7)), "starts 'attackaerialrammingend'",
                 "starts 'attackaerialrammingimpact'", "starts 'relaxes'", "starts 'aircrazyend'", "starts 'attackaerialrammingendloopend'", "goes 1", "goes 2", "shakes 'a", "ball 1", "ball 2", "starts 'attacktripleaerialramminginit'", "rams 1", "rams 2", "rams 3"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found}")
    ways.check(5)
    print(f"{count} requests alike, {found['may 1']} times it may ram and {found['may 0']} times not; {found['state 4']} times it rams, {found['state 5'] + found['state 6']} it comes out of it")


if __name__ == "__main__":
    main()
