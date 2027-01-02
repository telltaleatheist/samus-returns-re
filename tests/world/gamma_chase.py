#!/usr/bin/env python3
"""How a creature goes after Samus along the ground, ours (src/game/behavior/gamma_behaviors.h, CChaseTargetAction) against the original's: from its beginning through its steps to its end (0x282D34, 0x281FE8,
0x282C7C), with how near and how far it goes by itself, its settings or its attack (0x282B7C), and whether she jumps over its path. With it what the Gamma Metroid's behaviors ask it (0x28F51C, 0x290FDC,
0x298CAC) and that one has it thaw (0x294070), and which action shows how a frozen one walks (0x41C068). Places, paths, numbers and what there is are drawn, numbers that a compare turns at and those next to them
on purpose, and each instruction with a condition has to go either way often enough (branches.py).

Stood in for: as in `gamma_goes`, and the distances of an attack (0x5E270C: drawn), its preset (0x5E2E84), which actions there are (0x1BBCD4) and which one plays (0x19E888), and how other enemies walk (0x3B0AE4).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gamma_goes as goes  # noqa: E402
from gamma_goes import HAS, FLAGS, bits, byte, flat_line, guest, near, now, out, real, room, uc, word  # noqa: E402
from gamma_attacks import stand_in  # noqa: E402
from branches import Branches  # noqa: E402

DISTANCES, WALKS, EMPTY = 0x5E270C, 0x41C068, 0x7049EC
CODE = {0x281FE8: 2444, 0x282B7C: 252, 0x282D34: 100, 0x282C7C: 172, 0x294070: 120, 0x28F51C: 64, 0x290FDC: 64, 0x298CAC: 64, WALKS: 1076}
# What no state that is drawn can turn, with why.
ALWAYS = (   # there is its creature, with its AI, that one's settings, and its movement where she is asked for hers
    0x282008, 0x282010, 0x282014, 0x282034, 0x282038, 0x28203C, 0x282040, 0x282044, 0x282048, 0x28204C, 0x282054, 0x2820B0, 0x2820B4, 0x2826B4, 0x2826B8, 0x282B9C,
    0x282BA0, 0x282BA4, 0x282BA8, 0x282BB0, 0x282D74, 0x282D78, 0x282C94, 0x282C98, 0x294084, 0x294088, 0x2940A4, 0x28F52C, 0x28F530, 0x28F54C, 0x28F550, 0x290FEC,
    0x290FF0, 0x29100C, 0x291010, 0x298CBC, 0x298CC0, 0x298CDC, 0x298CE0, 0x41C080, 0x41C084, 0x41C0A0, 0x41C0C0, 0x41C0C4, 0x41C0C8, 0x41C0CC, 0x41C0D4, 0x41C0D8)
FLAT = (   # a way and a look up, down, or into the picture, of which it has none
    0x28277C, 0x282794, 0x2827A8, 0x2827C0, 0x282830, 0x282844, 0x282870, 0x282884, 0x2828AC)
NEVER = {**dict.fromkeys(ALWAYS, "always there"), **dict.fromkeys(FLAT, "only along the ground"), 0x282098: "the preset isn't asked about", 0x282370: "it always wants the distance", 0x2823C8: "the same",
         0x28243C: "its angles are old each time", **dict.fromkeys((0x2821C4, 0x2821C8, 0x2821E0, 0x2821EC, 0x2821F0), "where a second collider of its own would be")}
MORE = FLAGS + ["wants_to_flee", "wants_a_valve"]


def distances():
    for at, its in zip((guest.arg(2), guest.arg(3)), now["far"][guest.arg(0)]):
        guest.put(at, its)
    return 0


def other_enemies():
    out.append("as other enemies")
    return 0


class Original(goes.Original):
    def __init__(self, walls):
        super().__init__(walls)
        for at, its in {DISTANCES: distances, 0x5E2E84: lambda: 0, 0x3B0AE4: other_enemies, 0x1BBCD4: lambda: int(guest.said(guest.arg(2)) in now["actions"]),
                        0x19E888: lambda: int(guest.said(guest.arg(1)) == now["plays"])}.items():
            stand_in(at, its)
        table = room(0x80)
        guest.put(table + 0x40, DISTANCES)
        self.attacks = room(0x10), room(0x10)
        for each in self.attacks:
            guest.put(each, table)
        self.part, self.walking, self.shows, self.name, self.its_names = room(0x200), room(0x20), room(4), room(4), room(0x200)
        guest.put(self.walking + 0xC, self.entity)
        guest.put(self.walking + 0x18, self.its_names)
        guest.put(EMPTY, guest.name(b"") - 4)

    def put(self, has, flags, *others):
        super().put(has, flags, *others)
        uc.mem_write(self.gamma + 0xCEF, bytes([flags >> 10 & 1, flags >> 11 & 1]))

    def do(self, what, kind, *given):
        a, n = self.gamma, self.node
        if what == "with":
            least, most, near_it, before, keeps, anyway, over, does, half, attacks, *far = given
            guest.put(n + 0x4C, least, most)
            guest.put(n + 0x34, near_it)
            guest.put(n + 0x58, before)
            uc.mem_write(n + 0x38, bytes([keeps, anyway]))
            uc.mem_write(n + 0x54, bytes([over]))
            guest.put(n + 0x40, does)
            guest.put(self.entity + 0xC0, half)
            now["far"] = {self.attacks[0]: far[:2], self.attacks[1]: far[2:]}
            guest.put(a + 0x1C4, self.attacks[0] if attacks & 1 else 0)
            guest.put(self.part + 0xD0, self.attacks[1] if attacks & 2 else 0)
            guest.put(self.entity + 0x190, self.part if attacks & 4 else 0)
        elif what == "walks":
            has, flags, shows, how_much, way, look, empty, there, plays = given
            guest.put(self.entity + 0x16C, a if flags >> MORE.index("ai") & 1 else 0)
            guest.put(self.entity + 0x15C, self.animations[0] if has >> HAS.index("animation") & 1 else 0)
            guest.put(self.animations[0] + 0x30, self.tree if plays != 8 else 0)
            guest.put(self.entity + 0x158, self.its_moves)
            uc.mem_write(a + 0xCCC, bytes([flags >> MORE.index("frozen") & 1]))
            guest.put(self.its_moves + 0x60, how_much)
            guest.put(self.its_moves + 0x30, way)
            guest.put(self.its_moves + 0x48, look)
            for i in range(7):
                guest.put(self.its_names + 0xEC + 4 * i, guest.name(b"" if empty >> i & 1 else b"n%d" % i))
            now.update(actions={f"n{i}" for i in range(7) if there >> i & 1}, plays=f"n{plays}" if plays < 7 else None)
            guest.put(self.shows, shows)
            guest.put(self.name, guest.name(b""))
            guest.call(WALKS, self.walking, self.shows, self.name)
            if not out:
                out.append(f"shows '{guest.said(self.name)}' {byte(self.shows)}")
        elif what in ("only", "asks"):
            self.put(*given)
            now["goes"] = {"look": None, "much": None, "place": None}
            if what == "only":
                uc.reg_write(goes.lands.S0, bits(1 / 30))
                guest.call(0x281FE8, n)
                out.append(f"is {uc.reg_read(guest.R[0])}")
            else:
                holds = []
                for each in (0x28F51C, 0x290FDC, 0x298CAC):
                    guest.call(each, n)
                    holds.append(uc.reg_read(guest.R[0]) & 0xFF)
                out.append("holds " + " ".join(map(str, holds)))
                guest.call(0x294070, n)
            self.tell()
        else:
            return super().do(what, kind, *given)
        self.tell_node(kind)
        done = out[:]
        out.clear()
        return done


def scene(rng, attacks):
    """A path, where it and she are, and what is so, in one step."""
    a, u = rng.choice, rng.uniform
    likely = lambda chance: int(rng.random() < chance)                           # noqa: E731
    f32 = goes.f32
    x, y = u(-500, 500), u(-300, 300)
    path, at = [], (x - 400, y)
    for _ in range(a((0, 1, 2, 2, 2, 3, 4))):
        path += at
        at = (at[0] + a((500, 100, 900, 0, -200)), at[1] + a((0, 0, 50, -50, 400)))
    hers = x + a((1, -1)) * a((0, 0.0005, 0.001, 0.002, 30, 50, 100, 100, 150, 200, 200, 300, 400, 600, 1500))
    if path and rng.random() < 0.15:                 # over an end of its path, with the half of their widths or without
        hers = a(path[::2]) + a((0, 40, 60, 75, 100, 115, 135)) * a((1, -1))
    over = y + a((0, 0, 100, 300, -50))
    if path and rng.random() < 0.1:
        over = a(path[1::2])
    facing, speed = a((math.pi / 2, -math.pi / 2, 0, near(0, 1))), a((0, 0, 200, -200, near(0, 1)))
    if path and rng.random() < 0.5:                  # she jumps back over it, toward where it goes
        side = a((1, -1))
        hers, over, facing = x + side * a((50, 100, 150, 199, 201, 250, 280)), y + 50, side * math.pi / 2
        speed = -side * 200
    if path and rng.random() < 0.15:                 # just on it, at a corner
        i = 2 * rng.randrange(len(path) // 2)
        hers, over = path[i], path[i + 1]
    numbers = [x, y, facing, 0, hers, over, speed, 500, 125, 300, 5, a((-1, 0, 1, near(0, 1), math.nan)),
               a((-1, -1, 0, 50, 100, 150, 200, math.nan)), a((-1, -1, 0, 100, 200, 300, 400, math.nan))]
    numbers = [f32(each) for each in numbers]
    has = sum((likely(0.93 if name == "movement" else 0.97) or name == "animation") << i for i, name in enumerate(HAS))                      # it reads its actions through null
    chances = dict(climbing=0.05, turns=0.1, turning=0.05, frozen=0.6, reached=0.4, sees=0.5, her_in_air=0.6, floor_blocks=0, rock_blocks=0, ai=0.97, wants_to_flee=0.5, wants_a_valve=0.5)
    if attacks & 6 == 6:
        chances["ai"] = 1                           # the preset of that attack is read from it, also through null
    return has, sum(likely(chances[name]) << i for i, name in enumerate(MORE)), [bits(each) for each in numbers], [1, 1, 0, likely(0.1)], [bits(each) for each in path]


def own_numbers(rng):
    a = rng.choice
    any_of = lambda: a((-1, -1, 0, 30, 50, 100, 150, 200, 200, 300, 400, 600, math.nan, -0.0))               # noqa: E731
    some = [a((-1, -1, -1, 0, 50, 100, 200, math.nan)), a((-1, -1, -1, 0, 100, 300, 600, math.nan)), a((50, 50, 0, 100, 25, math.nan)), a((100, 100, 0, 30, -1, near(0, 1), math.nan))]
    return [*map(bits, some), a((0, 1)), a((0, 0, 0, 1)), a((0, 1, 1)), a((1, 2, 3)), bits(a((0, 50, 75))), rng.randrange(8), *(bits(any_of()) for _ in range(4))]


def walk(rng):
    a = rng.choice
    likely = lambda chance: int(rng.random() < chance)                           # noqa: E731
    sign = lambda: bits(a((0, 0, 1, -1, 0.5, near(0, 1), -near(0, 1), -0.0, math.nan)))                      # noqa: E731
    mask = lambda chance: sum(likely(chance) << i for i in range(7))             # noqa: E731
    return (likely(0.97) << HAS.index("animation"), likely(0.95) << MORE.index("frozen") | likely(0.95) << MORE.index("ai"), a((0, 1, 2, 2, 3, 3, 4)), bits(a((0, 0, 1, 0.5, -0.0, near(0, 1), math.nan))), sign(), sign(),
            mask(0.1), mask(0.7), rng.randrange(10))


def main():
    rng = random.Random("gamma_chase")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    ways = Branches(uc, *((first, first + size) for first, size in CODE.items()))
    _, _, rock, walls = goes.level(rng)
    print("level", walls.hex(), *(f"{bits(each):x}" for each in rock), file=ours.stdin, flush=True)
    ours.stdout.readline()
    theirs = Original(walls)
    count = 0

    def same(what, *given):
        nonlocal count
        line = (what, "chase", *given)
        print(*(each if isinstance(each, str) else f"{each:x}" for each in flat_line(line)), file=ours.stdin, flush=True)
        got = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            got.append(its.rstrip("\n"))
        wanted = theirs.do(*line)
        count += 1
        if wanted != got:
            told = [[real(one) for one in each] if isinstance(each, list) else each for each in given]
            raise SystemExit(f"request {count}: {what} {told}\n  original " + "\n           ".join(wanted) + "\n  ours     " + "\n           ".join(got))

    for _ in range(int(os.environ.get("ROUNDS", 7500))):
        same("new")
        same("with", *(mine := own_numbers(rng)))
        same("begin", *scene(rng, mine[9]))
        for _ in range(3):
            if rng.random() < 0.7:
                same("with", *(mine := own_numbers(rng)))
            same("only", *scene(rng, mine[9]))
        same("ends", *scene(rng, mine[9]))
        same("asks", *scene(rng, mine[9]))
        for _ in range(3):
            same("walks", *walk(rng))
    conditions = ways.check(20, NEVER)
    print(f"{count} calls alike, each of {conditions} conditions both ways")


if __name__ == "__main__":
    main()
