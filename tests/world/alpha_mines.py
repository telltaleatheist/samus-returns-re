#!/usr/bin/env python3
"""The electric mines that an Alpha leaves, ours (src/game/world/electric_mines.h, alpha_ai.h) against the original's: the two attacks' settings (0x3E60B0, 0x3E6AD0), when it leaves one (0x3913FC,
0x390DD8, 0x391AC0 with 0x39158C and 0x3909E0), the attack that leaves them as it flies about (0x3CC9F8, 0x3CC6FC with 0x41D1D8, 0x41CF80; 0x41CE38), and the one that leaves a few close together (0x42EBF4, 0x390E94,
0x42EAC4), whether each may be chosen (0x5BFDEC with 0x5C5920, 0x5C8348, 0x5E19D4), the pause after (0x5C5A38), which of its paths it takes (0x5A0984, 0x5A0424) the giant mine (0x3E6200, 0x5C5844 with 0x5C9344, 0x41CC0C with 0x4379E4, 0x41C644, 0x41C520 with 0x437984, 0x4375F4), and whether a path turns round (0x5C4574
with 0x5C4170, 0x5C407C), and what it is told of the ground that it will make electric (0x42E58C). Compared is all that they keep, what they ask the navigation for and which actions they start.

Stood in for, but for what alpha_ram has: the mine that is made (0x1C8540) with its movement (0x1E9878), the navigation's own numbers on a path, which are ours (`ai` compares them), where she is for the ram (0x3916E4),
what a boss counts (0x2E941C, in `alpha_ai`), whether one of the rams may come (0x37C6B0's own table +0x24), and which action plays (0x19E888). It has no effects and no script here: `alpha_mines_in_play` has them.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import alpha_ram  # noqa: E402
from alpha_ram import FOLLOW, S0, bits, byte, guest, now, only, out, real, room, uc, word  # noqa: E402
from attack import signed  # noqa: E402
from branches import Branches  # noqa: E402
import seen_near  # noqa: E402

TRIPLE, MINES, SINGLE, GIANT = 0x12D0, 0x1450, 0x1494, 0x1470
GROUND = 0x76F218                                    # what has the electric ground
LEAVES = "attackgiantelectricmine"
MAY = guest.RETURN + 0xA00                            # what the rams' tables have here
SHOOTER, ROOM, FREE = MAY + 4, MAY + 8, MAY + 12
AREA, COPIES = 0x354, 0x42E58C                        # what the giant mine will make electric, and how it is told of it
found = collections.Counter()
areas = random.Random("areas")
NEVER = {0x42E5A0: "it isn't told of its own", (0x42E5B0, 0x42E5E4): "a list that is emptied doesn't grow", (0x42E634, 0x42E664): "nothing is left in it to take along",
         (0x42E6A4, 0x42E774): "there is room for all from before", (0x42E784, 0x42E790): "a corner's place is never null"}
f = lambda *values: [bits(each) for each in values]                                                  # noqa: E731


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
        Original.now.follow(word(at + 0x2C) if byte(at + 0x30) else None, given(0x38, 0x34), all_of_it)
    if kind not in (0, 5):
        nav["at"] = kind
    return 0


def made():
    self = Original.now
    if guest.said(guest.arg(2)) != now["makes"]:
        raise SystemExit("a mine is made otherwise")
    entity, moves = room(0x1C8), room(0x400)
    guest.put(moves, table := room(0x100))
    guest.put(table + 0xF0, SHOOTER)
    guest.put(entity + 0xB0, *f(1, 1, 1), 7)
    guest.put(moves + AREA, *self.before)
    self.mines.append((entity, moves))
    now["is"][moves] = alpha_ram.All()
    return entity


def its_movement():
    return next((moves for entity, moves in Original.now.mines if entity == guest.arg(0) and guest.said(guest.arg(1)) == "MOVEMENT"), 0)


def shooter():
    guest.put(guest.arg(0) + 0x178, guest.arg(1))
    return 0


def touch():
    guest.put(guest.arg(0), now["touches"])
    return guest.arg(0)


STANDS = {**alpha_ram.OF_THE_RAM, 0x19DEA4: lambda: Original.now.body if now["has_ground"] else 0, 0x1FDFD0: lambda: guest.arg(0), 0x1FBB34: touch, 0x1E2360: order, 0x3A1800: lambda: Original.now.mode if now["nav"]["at"] == 2 else 0, 0x1C8540: made, 0x1E9878: its_movement, SHOOTER: shooter, ROOM: lambda: guest.allocate(guest.arg(1)), FREE: lambda: 0,
          0x3916E4: lambda: 0, 0x2E941C: lambda: 0, 0x19E888: lambda: int(now["plays"] and guest.said(guest.arg(1)) in ("attacksingleelectricmines", LEAVES)), 0x26A488: lambda: 0, 0x1C5C40: lambda: 0, 0x17FF4C: lambda: 0,
          0x59D734: lambda: now["level"].get(guest.text_at(guest.arg(1)).decode(), 0), MAY: lambda: int(now["rams"] >> (guest.arg(0) != Original.now.ram) & 1)}
for each in (0x103580, 0x5E19D4, 0x391AC0):                     # the original's own
    STANDS.pop(each, None)


class Original(alpha_ram.Original):
    before = (0,) * 13                               # of the mine that is made next: what it has of an area

    def __init__(self, walls):
        super().__init__(walls)
        only(STANDS)
        Original.now = self
        now.update(plays=0, rams=0, level={}, has_ground=0, touches=0, makes="alphaelectricmine")
        guest.put(GROUND, room(0x71F4))
        for at, text in ((word(0x41D1C8), b"Dodge"), (word(0x391274), b"Dodge"), (word(0x3CC9E4), b"Dodge"), (word(0x391268), b"attacksingleelectricmines"), (word(0x5A9F40), b"Spin Jump"), (0x70891C, b"MOVEMENT"), (word(0x3CC9EC), b"RAMMING"),
                         (word(0x3CC9F4), b"TRIPLERAMMING"), (word(0x5BFFB4), b"SINGLEMINES"), (word(0x5C8548), b"MINES")):
            guest.new_name(at, text)
        for at, text in ((0x71F9A4, b"Dodge"), (0x71F9A8, b"attackgiantelectricmine")):
            guest.new_name(at, text)
        for at in (word(0x5BFFB0), word(0x5C8544)):
            guest.put(at, guest.name(b"") - 4)
        guest.new_name(self.alpha + 0x8B8, b"")
        guest.put(word(0x5C4760), *f(1, 0, 0))
        self.mines, self.mode, self.nav, self.nav_settings = [], room(0x1200), word(self.entity + 0x19C), room(0x100)
        guest.put(self.mode + 0xC, self.entity)
        guest.put(self.hers + 0x14C, self.samus)
        guest.put(self.entity + 0x1A0, room(0x40))
        guest.put(self.nav + 0x28, self.nav_settings)
        guest.put(self.nav_settings + 0x40, bits(10))
        self.attacks = {"giant": self.alpha + GIANT, "mines": self.alpha + MINES, "single": self.alpha + SINGLE, "ram": self.ram}
        self.their = {"giant": self.settings + 0x48C, "mines": self.settings + 0x3F0, "single": self.settings + 0x52C, "ram": self.ram_settings}
        everything = now["is"][self.alpha]
        for each in self.their.values():
            now["is"][each] = everything
        guest.put(self.alpha + 0x818, 4, self.ram, self.alpha + TRIPLE, self.attacks["mines"], self.attacks["single"])
        guest.call(0x2EC3FC, none := room(0x84))
        self.none = none
        for each in self.attacks.values():
            guest.put(each + 8, self.entity)
        for each in (self.ram, self.alpha + TRIPLE):
            guest.put(table := room(0x60), *guest.words(word(each), 0x18))
            guest.put(table + 0x24, MAY)
            guest.put(each, table)
        now["is"][self.settings + 0x2FC] = everything

    def follow(self, path, kind, all_of_it):
        """What our navigation has of the path is what the original's finds here."""
        now["nav"]["modes"][2]["path"] = None if path is None and all_of_it else [self.names[path]] if path is not None else now["nav"]["modes"][2]["path"]
        if path is not None:
            guest.put(self.mode + 0xD4, path, 1)
        if kind or all_of_it:
            guest.put(self.mode + 0xDC, kind[0] if kind else 0, int(bool(kind)))
        at, way, first = now["ours"]
        guest.put(self.mode + 0x64, at)
        guest.put(self.mode + 0x6C, first)
        guest.put(self.mode + 0x74, way)

    def area(self, had, room_for, surface, closed, old, number, *more):
        """What its path is when it is electric; and what the mine has of one before."""
        bounds, corners = more[:4], more[4:]
        guest.put(allocator := room(4), table := room(0x28))
        guest.put(table + 0x20, ROOM, FREE)
        its = self.alpha + 0x884
        guest.put(its, places := room(4 * max(1, len(corners))), len(corners) // 3, len(corners) // 3, 4, 4, allocator, number, closed | old << 8, *bounds, surface)
        guest.put(places, *corners)
        guest.put(before := room(12 * max(1, room_for)), *[7] * 3 * had)
        self.before = before if room_for else 0, had, room_for, 4, 4, allocator, 5, 0, 0, 0, 0, 0, 9

    def show(self):
        a, m, s = self.alpha, self.alpha + MINES, self.alpha + SINGLE
        w = lambda at, *all_of_them: " ".join(f"{word(at + each):x}" for each in all_of_them)      # noqa: E731
        out.append(f"mines {byte(a + 0xA8C)} {w(a, 0xA84, 0xA90, 0xA94)} {signed(word(a + 0xA98))} {signed(word(a + 0xA9C))} {signed(word(a + 0xAA0))} at {w(a, 0xAA4, 0xAA8, 0xAAC)} left {word(a + 0xAB0)}")
        for entity, moves in self.mines:
            out.append("mine " + w(entity, 0x70, 0x80, 0x90) + f" way {w(moves, 0x30, 0x34, 0x38, 0x60)} {int(word(moves + 0x178) == self.entity)}")
        out.append(f"attack {w(m, 0x10)} {byte(m + 0x1C)} single {w(s, 0x14, 0x18)} {byte(s + 0x1C)} at once {byte(a + 0xD44)}")
        nav = now["nav"]
        mode = nav["modes"][nav["at"]]
        names = ("look", "much", *(("stands", "place") if nav["at"] == 1 else ("follows", *(name for name, _ in FOLLOW))))
        out.append(f"goes {nav['at']} " + " ".join(name + " " + ("-" if mode[name] is None else " ".join(each if isinstance(each, str) else f"{each:x}" for each in mode[name])) for name in names))

    def giant(self):
        g = self.alpha + GIANT
        out.append(f"giant {word(g + 0x1C):x} {byte(g + 0x20)} {byte(g + 0x14)} taken {byte(word(GROUND) + 0x164)}")

    def do(self, what, *given):
        entity, alpha = self.entity, self.alpha
        if what == "falls":
            self.area(*given)
        if what == "settings":
            guest.put(self.settings + 0x1C0, given[0])
            only({each: its for each, its in STANDS.items() if each != 0x3E6AD0})
            guest.put(alpha_ram.PRESET + 8, 0x390094)
            guest.call(0x3E6AD0, self.settings)
            only(STANDS)
            guest.call(0x37C6B0, self.ram, self.ram_settings)
            guest.call(0x42EFF4, self.alpha + TRIPLE, self.settings + 0x2FC)
            guest.call(0x3CCA64, self.attacks["mines"], self.their["mines"])
            guest.call(0x42ED48, self.attacks["single"], self.their["single"])
            guest.call(0x41CD5C, self.attacks["giant"], self.their["giant"])
            for name, more in (("mines", range(0x84, 0x9C, 4)), ("single", (0x84, 0x88)), ("giant", (0x88, 0x8C, 0x90, 0x9C))):
                its = self.their[name]
                out.append(f"'{guest.said(its + 0x24)}' '{guest.said(its + 0x20)}' {byte(its + 0x28)} " + " ".join(f"{word(its + each):x}" for each in (0x2C, 0x68, *more)))
                for preset in guest.words(word(its + 8), word(its + 0xC)):
                    now["is"][preset] = now["is"][self.alpha]
                    out.append("preset " + " ".join(f"{word(preset + at):x}" for at in (0x18, 0x1C, 0x20, 0x28, 0x2C, 0x30)) + f" {byte(preset + 0x40)}")
        elif what == "paths":
            guest.call(0x101000 | 1, given[0])
            self.names = {0: "none"}
            its = list(given[2:])[::-1]
            for _ in range(given[1]):
                text, lines = its.pop(), its.pop()
                path = room(0x30)
                self.names[path], now["level"][text] = text, path
                guest.put(path, 0x6CBC00)
                guest.put(path + 0x18, first := room(0x38 * lines), lines)
                for i in range(lines):
                    count = its.pop()
                    guest.put(first + 0x38 * i, 0x6CD4C8, places := room(0x10 * count), count)
                    uc.mem_write(first + 0x38 * i + 0x1C, b"\1")
                    for j in range(count):
                        guest.put(places + 0x10 * j, 0x6CDE9C, its.pop(), its.pop(), its.pop())
        elif what == "takes":
            for name in given:
                guest.put(text := room(64), bits(0))
                uc.mem_write(text + 4, name.encode() + b"\0")
                guest.call(0x1D13D4, at := room(0x24))
                uc.mem_write(guest.STACK_TOP - 64, bytes(16))
                guest.call(0x1D1378, at, text, 5 + len(name), 1)
                guest.call(0x1D1240, at, 0, 0)
                guest.call(0x39144C, alpha, at)
            out.append(f"takes {word(alpha + 0xAC4)}")
        elif what == "layers":
            alpha_ram.put_layers(alpha, *given)
        elif what == "takes_in":
            for layer, name in zip(given[::2], given[1::2]):
                guest.put(text := room(64), layer)
                uc.mem_write(text + 4, name.encode() + b"\0")
                guest.call(0x1D13D4, at := room(0x24))
                uc.mem_write(guest.STACK_TOP - 64, bytes(16))
                guest.call(0x1D1378, at, text, 5 + len(name), 1)
                guest.call(0x1D1240, at, 0, 0)
                guest.call(0x30BD74, alpha, at)
        elif what == "ground":
            floor, hers, has, touches, taken, closed, *its = given
            guest.put(alpha + 0xD20, floor, hers)
            now["has_ground"], now["touches"] = has, touches
            guest.put(self.samus + 0x240, self.body if has < 2 else 0)
            guest.put(word(GROUND) + 0x164, taken, 1)
            guest.put(alpha + 0x4C, points := room(max(1, len(its)) * 6), len(its) // 2)
            for i in range(0, len(its), 2):
                guest.put(points + 6 * i, its[i], its[i + 1], 1)
            uc.mem_write(alpha + 0x68, bytes([closed]))
        elif what == "falls":
            now["makes"] = "alphagiantelectricmine"
            guest.call(0x4375F4, self.attacks["giant"], entity)
            now["makes"] = "alphaelectricmine"
            moves = self.mines.pop()
            out.append("falls from " + " ".join(f"{word(moves[0] + each):x}" for each in (0x70, 0x80, 0x90)) + " way " + " ".join(f"{word(moves[1] + each):x}" for each in (0x30, 0x34, 0x38, 0x60, 0x388))
                       + f" {int(word(moves[1] + 0x178) == entity)} floor {byte(moves[1] + 0x34C)} {word(moves[1] + 0x350) if byte(moves[1] + 0x34C) else 0:x}")
            its = moves[1] + AREA
            out.append(f"area {' '.join(f'{each:x}' for each in guest.words(word(its), 3 * word(its + 4)))} {word(its + 0x18):x} {byte(its + 0x1C)} {byte(its + 0x1D)} {' '.join(f'{each:x}' for each in guest.words(its + 0x20, 5))}")
            self.giant()
        elif what == "numbers":
            for name, first, count in (("mines", 0x84, 6), ("single", 0x84, 2), ("giant", 0x88, 3), ("giant", 0x9C, 1)):
                guest.put(self.their[name] + first, *given[:count])
                given = given[count:]
            guest.put(self.settings + 0x198, *given[:7])
            guest.put(self.settings + 0x1B4, given[7])
            guest.put(self.settings + 0x20C, given[8])
            guest.put(self.none + 0x68, given[9])
        elif what == "around":
            how, jumps, here, her, turn = given[0], given[1], given[2:5], given[5:8], given[8]
            now["target"] = self.hers if how & 1 else 0
            now["tags"] = {each for i, each in enumerate(("Dodge",)) if how >> 1 + i & 1}, {each for i, each in enumerate(("Hang", "Spin Jump")) if how >> 2 + i & 1}
            guest.put(self.hers + 0x150, 0 if how & 16 else self.samus)
            guest.put(self.hers + 0x15C, self.animations[1])
            guest.put(self.samus + 0x324, jumps)
            uc.mem_write(alpha + 0x974, bytes([how >> 5 & 1]))
            now["plays"], now["rams"] = how >> 6 & 1, how >> 8 & 3
            now["may"] = {"relaxes", *(("attacksingleelectricmines", LEAVES) if how >> 7 & 1 else ())}
            for whose, at in ((entity, here), (self.hers, her)):
                for offset, value in zip((0x70, 0x80, 0x90), at):
                    guest.put(whose + offset, value)
                guest.put(whose + 0xBC, 3)
            guest.put(entity + 0xA4, 0, turn, 0)
            seen_near.put(entity)
        elif what == "ai":
            for offset, value in zip((0x8CC, 0x2C8, 0xA58, 0xA60, 0xA94), given):
                guest.put(alpha + offset, value)
            guest.put(guest.GAME + 0x1860, given[5])
            guest.put(self.settings + 0x1C0, given[6])
        elif what == "done":
            guest.put(guest.GAME + 0x1860, given[1])
            guest.call(0x25794C, alpha, self.attacks[given[0]], 1)
        elif what == "gone":
            if self.mines:
                guest.put(word(self.mines[-1][0] + 0x124) + 8, 0)
        elif what == "mode":
            name, kind, at, way, first = given
            now["ours"] = at, way, first
            now["nav"]["modes"][2] = collections.defaultdict(lambda: None)
            now["nav"]["modes"][2]["type"] = [kind]
            self.follow(now["level"][name], [kind], 1)
            now["nav"]["at"] = 2
        elif what == "turns":
            uc.reg_write(S0, given[0])
            guest.call(0x5C4574, self.mode, 0, 0, 0)
            out.append(f"turns {uc.reg_read(guest.R[0])}")
        elif what == "may":
            attack = self.attacks[given[0]]
            its = word(attack + 0xC)
            guest.put(attack + 0xC, self.none)
            guest.put(alpha + 0x7F4, bits(5))
            guest.call(0x2E3E90, asked := room(0x30), entity, alpha + 0x1DC)
            guest.call({"mines": 0x5BFDEC, "single": 0x5C8348, "giant": 0x5C5844}[given[0]], attack, asked, 0)
            out.append(f"may {uc.reg_read(guest.R[0]) & 0xFF}")
            guest.put(attack + 0xC, its)
        elif what == "pause":
            guest.call(0x5C5A38, self.attacks["mines"], entity, 0)
            out.append(f"pause {uc.reg_read(S0):x}")
        elif what == "starts":
            guest.call(0x3913FC, alpha, given[0] & 0xFFFFFFFF)
        elif what == "stops":
            guest.call(0x390DD8, alpha)
        elif what == "leaves":
            uc.reg_write(S0, given[0])
            guest.call(0x391AC0, alpha)
        else:
            attack = self.attacks[given[0]]
            which = ("single", "mines", "giant").index(given[0])
            if what == "step":
                uc.reg_write(S0, given[1])
            guest.call({"begins": (0x42EBF4, 0x3CC9F8, 0x41CC0C), "step": (0x390E94, 0x3CC6FC, 0x41C644), "ends": (0x42EAC4, 0x41CE38, 0x41C520)}[what][which], attack)
        if what in ("starts", "stops", "leaves", "begins", "step", "ends"):
            self.show()
            self.giant()
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a = rng.choice
    chance = lambda much: rng.random() < much                                                       # noqa: E731
    yield "settings", (kind := a((1, 1, 2, 3)))
    paths, kinds = [], {}
    names = [f"PATH_{each}" for each in "abcd"[:a((1, 2, 3, 4))]]
    for name in names:
        paths += (name, lines := a((1, 1, 1, 1, 1, 1, 2, 0)))
        kinds[name] = 0
        x, y = rng.uniform(-900, 900), rng.uniform(-100, 100)
        for i in range(lines):
            paths.append(count := a((2, 2, 3, 4, 5)))
            kinds[name] = kinds[name] or count
            for _ in range(count):
                paths += f(x, y, 0)
                x, y = x + a((1, 1, -1)) * rng.uniform(50, 500), y + rng.uniform(-60, 60)
    yield "paths", rng.randrange(1, 1 << 31), len(names), *paths
    yield "takes", *(a((*names, "PATH_none")) for _ in range(a((0, 1, 2, 3, 3))))
    yield "takes_in", *(each for _ in range(a((0, 1, 3, 5))) for each in (bits(a((0, 1, 1.5))), a(names)))
    followed = [each for each in names if kinds[each]]
    here, her, clock = [0.0, 200.0, 0.0], [rng.uniform(-600, 600), 0.0, 0.0], 100.0
    looks = math.pi / 2
    speed = rng.uniform(-900, 900)

    def around(there=0.95):
        """Without her the original reads through null as it asks whether she is near."""
        nonlocal looks
        if chance(0.1):
            looks = a((math.pi / 2, -math.pi / 2, 0.0))
        if chance(0.2):
            her[0] = here[0] + rng.uniform(-900, 900)
        how = chance(there) | chance(0.1) << 1 | chance(0.15) << 2 | chance(0.3) << 3 | chance(0.1) << 4 | chance(0.9) << 5 | chance(0.15) << 6 | chance(0.7) << 7 | chance(0.3) << 8 | chance(0.3) << 9
        return "around", how, a((0, 0, 1, 3)), *f(*here, *her, looks)

    def ai():
        return "ai", *f(a((-1, -1, -1, 0, 1, 2, 2.5)), a((-1, 0, 1, 3, 4)), a((0, 1, 2, 5)), a((0, 1, 2, 3, 9)), a((0, 0, 0, 0.1, -0.1)), clock), a((kind, 1, 2, 3))

    def ground(taken):
        corners, x, y = [], rng.uniform(-900, 0), rng.uniform(-300, 0)
        for _ in range(a((0, 1, 2, 3, 5))):
            corners += f(x, y)
            x, y = x + a((1, 1, 1, 0, -0.5)) * rng.uniform(50, 500), y + rng.uniform(-90, 90)
        return "ground", a((0xFFFFFFFF, 0, 1, 2)), a((0xFFFFFFFF, 0, 1, 2)), a((0, 1, 1, 1, 2)), a((0, 0, 1)), taken, a((0, 0, 0, 1)), *corners

    def mode():
        name = a(followed)
        return "mode", name, a((1, 2, 3)), rng.randrange(kinds[name]), a((1, 0xFFFFFFFF)), 0

    for _ in range(6):
        yield ("numbers", *f(a((6, 6, 1, 0.2)), a((1, 1, 0, 0.5)), a((10, 10, 0, 2)), a((3, 3, -1)), a((1, 0.5)), a((0.3, 1, 0))), *f(a((3, 0.3, 1)), a((300, 100, 900))),
               *f(a((0, 0, 7)), a((0, -9)), a((0, 2)), a((3, 0.5))), *f(a((0, 0, 30)), a((0, -40)), 0, a((1, 0.4)), a((300, 90)), a((150, 60)), 0), *f(a((80, 80, 5, 300))), *f(a((2.5, 1, 0))), *f(a((-1, 0, 2, 2))))
        yield around()
        for _ in range(3):
            yield ai()
            yield alpha_ram.layers_drawn(rng)
            yield "may", "mines"
            yield "may", "single"
            yield ground(a((0, 0, 0, 1)))
            yield "may", "giant"
            had, corners = areas.randrange(6), [(*f(areas.uniform(-900, 900), areas.uniform(-300, 300)), areas.randrange(3)) for _ in range(areas.choice((0, 1, 3, 4, 6, 9)))]
            yield ("falls", had, had + areas.choice((0, 0, 2, 6)), areas.randrange(5), areas.randrange(2), areas.randrange(2), *f(*(areas.uniform(-9, 9) for _ in range(5))), *(each for corner in corners for each in corner))
            yield ("pause",)
            yield around()
            if chance(0.4):
                yield "done", a(("mines", "single", "ram")), bits(clock)
            clock += a((0.5, 3, 12))
        if followed:
            for _ in range(4):
                yield mode()
                yield "turns", bits(a((100, 200, 300, 900, 4000)))
        which = a(("mines", "single", "giant"))
        yield ground(0)
        yield ("ai", *f(-1, -1, 5, 9, 0, clock), kind)
        yield alpha_ram.layers_drawn(rng)
        yield "begins", which
        if followed and chance(0.7):
            yield mode()
        for _ in range(a((20, 60))):
            delta = a((1 / 30, 1 / 30, 1 / 60, 0.2))
            here[0] += speed * delta
            speed = -speed if abs(here[0]) > 900 or chance(0.03) else speed
            yield around(1 if which == "single" else 0.95)
            if chance(0.2):
                yield ground(1)
            if chance(0.3):
                yield alpha_ram.layers_drawn(rng)
            yield "step", which, bits(delta)
            if which == "single" and chance(0.03):
                yield "starts", a((0, -1, 2))
            yield "leaves", bits(delta)
            if chance(0.1):
                yield ("gone",)
        yield "ends", which
        yield "leaves", bits(1 / 30)
        yield ("stops",)


def main():
    rng = random.Random("alpha_mines")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*(each if isinstance(each, str) else f"{each & 0xFFFFFFFF:x}" for each in line), file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    count, ways = 0, Branches(uc, (COPIES, COPIES + 624))
    for _ in range(int(os.environ.get("ROUNDS", 60))):
        _, walls = alpha_ram.level(rng)
        now["motion"] = [0, 0, 0]
        send("new")
        theirs = Original(walls)
        last = None
        for line in requests(rng):
            got = send(*line)
            if got and got[-1].startswith("mode "):
                now["ours"] = [int(each, 16) for each in got.pop().split()[1:]]
            wanted = theirs.do(*line)
            count += 1
            for each in wanted:
                words = each.split()
                found[" ".join(words[:2]) if words[0] in ("may", "turns", "starts") else words[0]] += 1
                found["at once"] += words[0] == "attack" and words[-1] == "1"
                found["passes"] += words[0] == "pause" and words[1] == "0"
            if wanted != got:
                raise SystemExit(f"request {count}: {line} after {last}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))
            last = line if line[0] == "around" else last
    for case in ("may 0", "may 1", "turns 0", "turns 1", "starts 'relaxes'", "starts 'attacksingleelectricmines'", "mine", "at once", "passes", "falls", "starts 'attackgiantelectricmine'"):
        if found[case] < 20:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike, {found['mine']} mines seen, {found['may 1']} times an attack may come and {found['may 0']} times not, {found['turns 1']} paths turn round, {ways.check(20, NEVER)} conditions of the area either way")


if __name__ == "__main__":
    main()
