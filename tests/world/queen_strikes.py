#!/usr/bin/env python3
"""What the Metroid Queen's roar and her stamp do, ours (src/game/world/queen_attacks.h) against the original's. The roar (0x2F601C, with 0x2F5CD0 and 0x2F5B1C; 0x2F6B7C, 0x2F5FD8): when its wind blows, which missiles it catches,
how they slow down, and when each is blown away and how it is turned then. The stamp (0x3BA2FC, with 0x2C59A4): the Spider Ball lets go, and whoever is in a Spin Jump falls. The three shapes of the level, the missiles and
what everybody does are drawn. What the wind does to her is `held_player`'s, and when the roar ends `queen_ai`'s.

Stood in for: what an action has (0x1ED38C: drawn), what begins an action (0x1E1FF8: drawn whether it may), the level's shapes (0x59DA4C: drawn), who the player is (0x1A5654), random numbers (0x103580: drawn), how the ball
lets go (0x3431A4), that a missile is turned (0x1D7200) and that its effects end (0x1C5BEC). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
import random
import struct
import subprocess

import queen_ai
from queen_ai import bits, byte, call, host, name_at, now, put, stand_in, text_in, uc, word
from queen_combos import PLACES

ROAR, JUMP = 10, 8
SHAPES = ("LS_QueenRoarMouth", "LS_QueenRoar", "LS_QueenRoarAll")
NAMES_THERE = {0x738F80: b"LS_QueenRoar", 0x738F84: b"LS_QueenRoarMouth", 0x738F88: b"LS_QueenRoarAll", 0x738F8C: b"blownaway", 0x738F90: b"Queen Roar Attack", 0x708D98: b"Spin Jump", 0x7082BC: b"fall"}
KIND, TAKES_ROOM, GIVES_BACK = 0x2B951C, 0x2B9520, 0x2B9524   # functions that nothing here calls, in the place of those that are asked through a table
POLYGONS, KROLLS = 0x10, 1
found = collections.Counter()


def has():
    name = name_at(host.arg(1))
    if name not in ("Queen Roar Attack", "Spin Jump"):
        raise SystemExit(f"the original asks for the tag '{name}', which isn't drawn")
    return now["roars"] if name == "Queen Roar Attack" else now["spins"]


def plays():
    name = name_at(host.arg(1))
    host.out.append(f"plays {name} {host.arg(2):x} {uc.reg_read(host.S0):x}\n")
    found[name] += 1
    if name != "blownaway":
        return now["starts"]
    return now["blown"]


def shape():
    return now["shapes"][SHAPES.index(name_at(host.arg(1)))]


def turned():
    host.out.append("turned" + "".join(f" {word(host.arg(1) + 4 * i):x}" for i in range(3)) + "\n")
    return 0


def lets_go():
    if [host.arg(i) for i in (1, 2, 3)] != [KROLLS, 1, 1]:
        raise SystemExit("the ball lets go in another way")
    uc.mem_write(host.arg(0) + 0x284, bytes([KROLLS]))
    return 0


host.CALLED[0x1ED38C] = has
host.CALLED[0x1E1FF8] = plays
host.CALLED[0x1FAA48] = lambda: now["spins"]
for at, does in {0x59DA4C: shape, 0x1A5654: lambda: now["player"], 0x3431A4: lets_go, 0x1D7200: turned, 0x1C5BEC: lambda: 0, KIND: lambda: now["kinds"][host.arg(0)], TAKES_ROOM: lambda: host.allocate(0x1C), GIVES_BACK: lambda: 0}.items():
    stand_in(at, does)
for at, name in NAMES_THERE.items():
    if not word(at):
        call(0x1B2D94, at, text_in(host.SCRATCH, name))
if not word(0x76F314):
    put(0x76F314, its := host.allocate(0x2000))
    uc.mem_write(its, bytes(0x2000))
host.START = host.keep()


def room(size):
    uc.mem_write(at := host.allocate(size), bytes(size))
    return at


class Original:
    def __init__(self):
        self.queen = queen_ai.Original()
        self.ai, self.entity = self.queen.ai, self.queen.entity
        self.roar, self.jump = self.ai + PLACES[ROAR], self.ai + PLACES[JUMP]
        self.game, self.level, self.ball, self.moves, self.samus = word(0x76F314), room(0x400), room(0x500), room(0x500), room(0x200)
        self.table, self.heap = room(0x40), room(0x40)
        put(self.table + 8, KIND)
        put(self.heap, self.heap + 4)
        put(self.heap + 4 + 0x20, TAKES_ROOM, GIVES_BACK)
        put(self.game + 0x318, self.level)
        put(self.entity + 0x15C, room(0x40))
        put(self.samus + 0x15C, room(0x40))
        put(self.moves + 8, self.samus)
        put(self.ball + 8, self.samus)
        put(self.ball, self.heap + 0x30)             # which class it is
        put(self.heap + 0x38, 0x1A8F44)
        self.missiles = []
        now.update(shapes=[0, 0, 0], kinds={}, player=0, spins=0, roars=0, starts=0, blown=0, samus=self.samus, random=[])

    def do(self, what, *given):
        host.out.clear()
        roar = self.roar
        if what == "shape":
            which, there, closed, *corners = given
            now["shapes"][which] = at = room(0x90) if there else 0
            if there:
                put(at, self.table)
                now["kinds"][at] = POLYGONS if there != 2 else 1
                put(at + 0x44, its := room(0x60), 2 if there == 3 else 1)
                put(its, places := room(6 * len(corners)), len(corners) // 2)
                for i in range(len(corners) // 2):
                    put(places + 12 * i, *corners[2 * i:2 * i + 2])
                uc.mem_write(its + 0x1C, bytes([closed, 1]))
        elif what == "missiles":
            self.missiles, last = [], 0
            put(self.level + 0x24C, len(given) // 9, 0)
            for i in range(0, len(given), 9):
                x, y, *way, stands, bounces, has_animation, angle = given[i:i + 9]
                one, entity, node = room(0x380), room(0x200), room(8)
                put(one + 8, entity)
                put(one + 0x2D4, *way)
                uc.mem_write(one + 0x36C, bytes([stands]))
                uc.mem_write(one + 0x35C, bytes([bounces]))
                put(entity + 0x70, x)
                put(entity + 0x80, y)
                put(entity + 0x90, 0)
                put(entity + 0x64 + 0x44, angle)
                put(entity + 0xBC, 1)                # its angles are known
                put(entity + 0x15C, room(0x40) if has_animation else 0)
                put(node, one, 0)
                put(last + 4 if last else self.level + 0x250, node)
                last = node
                self.missiles.append(one)
            put(roar + 0x20, 0, 0, 0, self.heap)
        elif what == "wind":
            uc.mem_write(self.game + 0x14C, bytes([given[0]]))
            put(self.game + 0x150, given[1])
            put(roar + 0x18, given[2])
        elif what == "steps":
            now["roars"], now["starts"], now["blown"], wanted, since, delta, *now["random"] = given
            put(self.queen.combo + 0x10, wanted)
            put(self.ai + 0x16AC, self.queen.combo)
            put(self.ai + 0x16C4, since)
            call(0x2F601C, roar, floats=(delta,))
        elif what == "begins":
            call(0x2F6B7C, roar)
        elif what == "ends":
            now["blown"] = given[0]
            call(0x2F5FD8, roar)
        elif what == "stamps":
            who, way, now["spins"], *speed = given
            now["player"] = self.samus if who else 0
            put(self.samus + 0x148, self.ball if who & 2 else 0)
            put(self.samus + 0x150, self.moves if who & 4 else 0)
            now["samus"] = now["player"]
            uc.mem_write(self.ball + 0x284, bytes([way]))
            put(self.ball + 0x434, 0)
            uc.mem_write(self.ball + 0x440, b"\1")
            put(self.moves + 0x128, *speed)
            call(0x3BA2FC, self.jump)
            host.out.append(f"stamped {byte(self.ball + 0x284)} {word(self.ball + 0x434):x} {byte(self.ball + 0x440)}" + "".join(f" {word(self.moves + 0x128 + 4 * i):x}" for i in range(3)) + "\n")
            found["let go"] += way == 2 and byte(self.ball + 0x284) == 1
        caught, node = [], word(roar + 0x24) if word(roar + 0x20) else 0
        while node:
            caught.append(f"{self.missiles.index(word(node))}" + "".join(f" {word(node + at):x}" for at in range(4, 0x18, 4)))
            node = word(node + 0x18)
        found["caught by the near one" if any(each.endswith(" 40000000") for each in caught) else "caught by the far one" if caught else "none caught"] += what == "steps"
        host.out.append(f"wind {byte(self.game + 0x14C)} {word(self.game + 0x150):x} {word(roar + 0x18):x} caught {len(caught)}\n")
        host.out.extend(each + "\n" for each in caught)
        for one in self.missiles:
            its = word(one + 8)
            host.out.append(f"missile {word(its + 0x70):x} {word(its + 0x80):x} {word(its + 0x90):x} {byte(its + 0xF8)} {byte(one + 0x36C)}\n")
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done


def ring(rng, x, y, wide, count):
    """Corners around a place, in turn."""
    for i in range(count):
        far, angle = wide * rng.uniform(0.5, 1), 2 * math.pi * (i + rng.uniform(0, 0.8)) / count
        yield from (bits(x + far * math.cos(angle)), bits(y + far * math.sin(angle)))


def requests(rng):
    a, u = rng.choice, rng.uniform
    for turn in range(700):
        for which, (x, wide) in enumerate(((0, 60), (150, 250), (300, 600))):
            corners = [*ring(rng, x, 0, wide, a((3, 4, 5, 8)))]
            if rng.random() < 0.2:                   # an upright box, as the player's file has them
                corners = [bits(each) for each in (x - wide, -wide, x + wide, -wide, x + wide, wide, x - wide, wide)]
            yield "shape", which, a((0, 2, 3)) if rng.random() < 0.05 else 1, int(rng.random() < 0.97), *corners
        missiles = []
        for _ in range(a((0, 1, 2, 3, 4))):
            angle, fast = a((math.pi, u(0, 2 * math.pi), u(math.pi / 2, 3 * math.pi / 2))), a((99, 101, u(300, 2000), u(300, 2000), u(300, 2000)))
            missiles += [bits(a((0, u(-100, 700), u(-100, 400)))), bits(a((0, u(-400, 400), u(-100, 100)))), bits(fast * math.cos(angle)), bits(fast * math.sin(angle)), bits(a((0, 0, u(-20, 20)))),
                         int(rng.random() < 0.1), int(rng.random() < 0.1), int(rng.random() < 0.9), bits(u(-3, 3))]
        yield "missiles", *missiles
        yield "wind", a((0, 0, 1)), bits(u(0, 3)), bits(a((0, 0, 0.5e-5, u(0, 2))))
        if rng.random() < 0.5:
            yield ("begins",)
        for _ in range(a((3, 10, 25))):
            wanted, since = a(((1.0, 0), (u(0.2, 3), 0), (0, a((0, 0.5, 0.51)))))
            yield "steps", a((0, 1, 1, 1, 1)), a((0, 1, 1)), int(rng.random() < 0.9), bits(wanted), bits(since), bits(a((1 / 30, 1 / 30, 1 / 60, 0.2))), *(rng.randrange(1 << 31) for _ in range(5))
        if rng.random() < 0.5:
            yield "ends", int(rng.random() < 0.9)
        for _ in range(3):
            yield "stamps", a((0, 3, 3, 5, 5, 1)), a((1, 2, 2, 3, 4, 5)), a((0, 1)), *(bits(u(-500, 500)) for _ in range(3))


def with_edges(lines):
    """The same, with missiles at a corner of a shape, in line with one and on an edge; and some that fly straight up, down or out of the picture."""
    rng, shapes = random.Random("edges"), {}
    a, real = rng.choice, lambda value: struct.unpack("<f", struct.pack("<I", value))[0]   # noqa: E731
    for what, *given in lines:
        if what == "shape":
            shapes[given[0]] = [(real(given[i]), real(given[i + 1])) for i in range(3, len(given), 2)]
        if what == "missiles":
            for _ in range(a((0, 1, 1, 2))):
                corners = shapes[a((0, 1, 1, 2, 2))]
                at = rng.randrange(len(corners))
                (x, y), (x2, y2), off, far = corners[at], corners[at - 1], a((0, 0, 0.0005, -0.0005, 0.002, -0.002)), rng.uniform(-300, 300)
                x, y = a(((x + off, y), (x, y + off), (x + off, y + far), (x + off, y + far), (x + far, y + off), (x + far, y + off), ((x + x2) / 2, (y + y2) / 2), (x2 + off, y2)))
                given += [bits(x), bits(y), *map(bits, a(((0, 150, 0), (0, -150, 0), (0, 0, 150), (0, 0, -150), (-200, 0, 0), (-200, 100, 0)))), 0, 0, 1, bits(a((1, -1)))]
        yield (what, *given)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), []
    for what, *given in with_edges(requests(random.Random("queen_strikes"))):
        line = " ".join([what, *(f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, *given)
        before = [*before[-9:], line]
        if said != wanted:
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}:\n  the original: {wanted}\n  ours:         {said}")
        asked[what] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    if rare := [each for each in ("blownaway", "attackroarend", "fall", "let go", "caught by the near one", "caught by the far one", "none caught") if found[each] < 50]:
        raise SystemExit(f"hardly any case of {rare}")
    print(", ".join(f"{n} {what}" for what, n in (*asked.items(), *found.items())))


if __name__ == "__main__":
    main()
