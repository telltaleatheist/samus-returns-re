#!/usr/bin/env python3
"""The Metroid Queen's end, ours (src/game/world/queen_mouth.cpp) against the original's (0x31D924): what is noted of the hit that killed her, the ball that she lets go, what goes with her and in which order, the script's
function, and the count of Metroids. And the event 64 (0x357854, 0x35A604) of the ball in her last scene, which asks for that note. The blackboard is the original's own.

Stood in for: as in `queen_mouth`, and what any boss's death does (0x2E9274, which `boss_fight` has), the script's function (0x1DE238, 0x20D9EC, 0x1C3BAC), the items (0x368BFC) and that the menu shows the count (0x169FC0).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
import random
import subprocess

import queen_mouth
from queen_combos import bits, byte, call, host, name_at, now, put, stand_in, stands_no_more, text_at, text_in, uc, word

found, goes, more = collections.Counter(), {}, [0]
BOARD, BOSS, BY_BOMB = word(0x76F314) + 0x6A8, 0x707F30, 0x739E54


def says(text):
    host.out.append(text + "\n")
    return 0


def items():
    if name_at(host.arg(1)) != "ITEM_METROID_COUNT" or host.arg(2) != 1:
        raise SystemExit("the original counts something else")
    more[0] += 1
    return 0


def shows():
    now["seen"] = host.arg(1) & 1
    return 0


for each in (0x1C5428, 0x1DB19C, 0x1D1240, 0x1D1230, 0x1D1378):
    if each in host.CALLED:
        stands_no_more(each)
for at, does in {0x2E9274: lambda: 0, 0x1D71EC: lambda: says("deletes " + goes[host.arg(0)]), 0x1DE238: lambda: now.update(function=text_at(host.arg(1))) or 1,
                 0x20D9EC: lambda: 0, 0x1C3BAC: lambda: says(f"calls {now['function']} userdata"), 0x368BFC: items, 0x169FC0: lambda: 0, 0x1A4D30: lambda: 0, 0x1D6480: shows}.items():
    stand_in(at, does)
for at, name in {0x7086BC: b"ITEM_METROID_COUNT", BOSS: b"Boss", BY_BOMB: b"QueenDeadByBomb", 0x75D8E8: b"QueenDeadByBomb"}.items():
    call(0x1B2D94, at, text_in(host.SCRATCH, name))
host.START = host.keep()


class Original(queen_mouth.Original):
    def __init__(self):
        super().__init__()
        self.make = lambda size: (at := host.allocate(size), uc.mem_write(at, bytes(size)))[0]
        self.balls, self.items, self.hears, self.event, self.thing, self.flag, self.id = (self.make(size) for size in (0x200, 0x100, 0x40, 0x10, 0x200, 0x10, 0x10))
        self.arcs = [(self.make(0x40), self.make(0x200)) for _ in range(3)]
        goes.update({self.entity: "her", self.inside: "inside", self.balls: "balls", **{one[1]: f"arc {i}" for i, one in enumerate(self.arcs)}})
        put(self.id, word(word(BOSS) + 0x10))
        put(self.hears + 8, self.thing)
        put(self.event + 4, 64)

    def board(self, noted, locked):
        uc.mem_write(BOARD, bytes(0x80))
        call(0x114D0C, BOARD)
        if noted:
            put(self.flag, noted - 1)
            call(0x1DB19C, BOARD, self.id, BY_BOMB, self.flag)
        uc.mem_write(BOARD + 0x7C, bytes([locked]))

    def do(self, what, *given):
        if what not in ("board", "dies", "shown"):
            return super().do(what, *given)
        ai, samus = self.ai, self.samus
        host.out.clear()
        if what == "board":
            self.board(*given)
        elif what == "dies":
            kinds, has_items, has_inside, has_balls, _, *arcs = given
            put(self.hit + 0x64, kinds)
            put(samus + 0x18C, self.items if has_items else 0)
            put(ai + 0x177C, self.pointer(self.inside) if has_inside else 0)
            put(ai + 0x1514, self.pointer(self.balls) if has_balls else 0)
            first = 0
            for i, how in reversed(list(enumerate(arcs))):
                part, entity = self.arcs[i]
                put(part + 8, entity if how == 1 else 0)
                node = self.make(0x10)
                put(node, self.pointer(part) if how else 0, first)
                first = node
            put(ai + 0x14DC, first)
            more[0] = 0
            call(0x31D924, ai, self.hit)
            put(self.flag, 0)
            section = call(0x1C5428, BOARD, self.id)
            there = call(0x6C0B78, section + 4, BY_BOMB, self.flag, 0) & 0xFF
            says(f"noted {'b' if there else 'n'} {byte(self.flag)} metroids {more[0]} inside {int(word(ai + 0x177C) != 0)}")
            found[f"noted {there} {byte(self.flag)}"] += 1
            found["ball in as she dies"] += self.had_ball
            put(ai + 0x177C, self.points["inside"])
        else:
            now["seen"] = 1
            call(0x357854, self.hears, self.event)
            says(f"seen {now['seen']}")
            found[f"seen {now['seen']}"] += 1
        self.tell()
        done = "".join(host.out).splitlines()
        host.out.clear()
        return done

    def tell(self):
        super().tell()
        self.had_ball = word(self.ball_part + 0x4A8) != 0

    def stands(self, who):
        put(word(0x76F314) + 0xFC, self.points["samus"] if who & 1 else 0)


def requests(rng):
    a = rng.choice
    for _ in range(1500):
        yield ("numbers", 1, *(bits(rng.uniform(1, 9)) for _ in range(6)))
        yield ("new",)
        x, y = rng.uniform(-1200, 0), rng.uniform(11000, 12000)
        yield ("stands", bits(x), bits(y), 0, bits(x + 300), bits(11242), 0, a((3, 3, 3, 0, 1, 2)), 0, bits(50), 0, a((0, 1)), 0, a((0, 1)))
        yield "abilities", 1, rng.randrange(4), bits(30), rng.randrange(8), a((1, 2))
        if rng.random() < 0.7:
            yield ("pull",)
            yield "ends", 1
        if rng.random() < 0.7:
            yield ("takes",)
        yield "board", rng.randrange(3), int(rng.random() < 0.1)
        if rng.random() < 0.3:
            yield ("shown",)
        arcs = [a((0, 1, 1, 2)) for _ in range(rng.randrange(4))]
        yield "dies", a((0x10, 0x20, 0x30, 1, 2, 4, 8, 0x40, 0x80, 0x1000, rng.getrandbits(16))), int(rng.random() < 0.9), int(rng.random() < 0.9), a((0, 1)), len(arcs), *arcs
        yield ("shown",)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    original, asked, before = Original(), collections.Counter(), []
    for what, *given in requests(random.Random("queen_dies")):
        line = " ".join([what, *(f"{each:x}" for each in given)])
        print(line, file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        wanted = original.do(what, *given)
        if what == "stands":
            original.stands(given[6])
        before = [*before[-5:], line]
        if said != wanted:
            raise SystemExit(f"{sum(asked.values())} requests agree, after {before}:\n  the original: {wanted}\n  ours:         {said}")
        asked[what] += 1
    ours.stdin.close()
    if ours.wait():
        raise SystemExit(f"our program stopped with {ours.returncode}")
    if rare := [each for each in ("noted 0 0", "noted 1 0", "noted 1 1", "ball in as she dies", "seen 0", "seen 1") if found[each] < 20]:
        raise SystemExit(f"hardly any case of {rare}: {dict(found)}")
    print(", ".join(f"{n} {what}" for what, n in (asked + found).items()))


if __name__ == "__main__":
    main()
