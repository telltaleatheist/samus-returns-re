#!/usr/bin/env python3
"""The swarms of bees, ours (src/game/world/bee_swarm.h) against the original's: how the rows begin (0x409CB4, 0x5C4AC4), where they want to fly and how they get there (0x40D000, 0x40BE80, 0x40DD2C, 0x40E240, 0x40A54C,
0x5C1778, 0x5C16A4, 0x409014), how rows become one (0x40CDE4), whether she is where they fight (0x40BA10) and between their paths (0x3E2FA4, 0x3E2D2C), who begins an attack (0x408EF0, 0x4092C0, 0x40912C, 0x407C28,
0x40AEE4), its phases (0x40861C, 0x4084B4, 0x407DEC, 0x4086B0, 0x409684, 0x409580) and its end (0x408B60, 0x40B88C), who follows whom when a group dies (0x40AB68) and how many hurt her at once (0x40A790). Drawn swarms fly
along drawn paths after one who walks about, and are hit now and then. After each request all is compared that `swarm_controller` compares, and the rows and the attack. That test has the rest of the original's side.

Stood in for, besides what it says: what is on the screen (0x1D9BD0), and the spawn point as a thing of its own. Not covered: a swarm without a player or a path, where the original reads through null; a shape to fight in that isn't
polygons; how a blob thrower's bees come and go. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import subprocess
import sys

import swarm_controller as swarms
from swarm_controller import bits, byte, found, guest, hexes, now, room, uc, word

SLOTS, VTABLE = swarms.SLOTS, 0x6DCABC
for each in ("bounds", "rows", "row", "count", "each"):
    SLOTS[each] = guest.RETURN + 0x9A0 + 4 * len(SLOTS)
FIELDS = (*range(0xD4, 0x11C, 4), 0x120, 0x124)
STATES = ("none", "dives", "along the path", "returns", "joins", "over", "prepares")


def seen():
    on = swarms.real_of(word(guest.arg(1))) >= swarms.real_of(now["seen from"])
    guest.put(guest.arg(2), 0 if on else 0xFFFFFFFF), guest.put(guest.arg(3), 0)
    return int(on)


# A path as a level has it: its lines in one piece, and the places of a line, each with a table of its own.
swarms.stand_in(SLOTS["bounds"], lambda: word(guest.arg(0) + 0xC))
swarms.stand_in(SLOTS["rows"], lambda: word(guest.arg(0) + 0x1C))
swarms.stand_in(SLOTS["row"], lambda: word(guest.arg(0) + 0x18) + 0x38 * guest.arg(1))
swarms.stand_in(SLOTS["count"], lambda: word(guest.arg(0) + 8))
swarms.stand_in(SLOTS["each"], lambda: word(guest.arg(0) + 4) + 0x10 * guest.arg(1))
swarms.stand_in(0x1D9BD0, seen)


class Bees(swarms.Original):
    counts = 0x40A790

    def __init__(self, *drawn):
        super().__init__(*drawn)
        seed = drawn[0]
        its, settings = room(0x194), room(0x12C)
        uc.mem_write(settings + 0x30, bytes(uc.mem_read(self.of_controller + 0x30, 0xA4)))
        guest.call(0x40E828, its)
        guest.put(its + 8, self.swarm), guest.put(its + 0x28, settings), guest.put(its + 0x5C, settings), guest.put(its + 0x70, settings)
        self.controller, self.of_controller, self.parts["CONTROLLER"] = its, settings, its
        self.renews = word(VTABLE + next(at for at in range(0, 0x100, 4) if word(0x6DF730 + at) == swarms.Original.renews))
        guest.call(0x101000 | 1, seed)

    def way(self, lines):
        def table(slots):
            at = room(0x40)
            for offset, name in slots.items():
                guest.put(at + offset, SLOTS[name])
            return at
        of_point, of_line, rows = table({8: "point"}), table({0xC: "count", 0x10: "each", 0x14: "bounds"}), room(0x38 * len(lines))
        for i, line in enumerate(lines):
            sides = [[swarms.real_of(each[k]) for each in line] for k in range(3)]
            guest.put(around := room(0x18), *(bits(min(side)) for side in sides), *(bits(max(side)) for side in sides))
            guest.put(points := room(0x10 * len(line)), *(number for each in line for number in (of_point, *each)))
            guest.put(rows + 0x38 * i, of_line, points, len(line), around)
        guest.put(at := room(0x20), table({0x10: "rows", 0x14: "row"})), guest.put(at + 0x18, rows, len(lines))
        return at

    def do(self, what, *given):
        c = self.of_controller
        if what == "bees":
            guest.put(c + 0x30, given[0]), guest.put(c + 0x48, given[1])
            for at, value in zip(FIELDS, given[2:]):
                guest.put(c + at, value)
            which = given[2 + len(FIELDS)]
            guest.new_name(c + 0x11C, b"dives_" if which & 1 else b""), guest.new_name(c + 0x128, b"rises.wav" if which & 2 else b"")
            return []
        if what == "point":
            point, handle, maker, space, link, area = (room(size) for size in (0xA0, 0xC, 0x1C8, 0x20, 8, 0x90))
            self.put_at(maker, given[1:])
            guest.put(self.life + 0x30, handle), guest.put(handle, 0, 9, point), guest.put(point + 8, maker)
            if given[0]:
                guest.put(point + 0x78, space), guest.put(space + 0xC, link), guest.put(link, area, 0), guest.put(area + 0x74, self.shape)
            return []
        if what == "steps":
            now["seen from"] = given[5]
        return super().do(what, *given)

    def way_of(self, group):
        return ()

    def leads(self, line):
        c = self.controller
        links = [word(c + 0x74) + 0x18 * i for i in range(word(c + 0x78))]
        a, b = c + 0x100, c + 0x13C
        numbers = (byte(c + 0x8D), word(c + 0x90), byte(a), *guest.words(a + 4, 6), byte(a + 0x1C), *guest.words(a + 0x24, 3), *guest.words(b + 4, 4), *guest.words(c + 0x178, 3), byte(c + 0x184), word(c + 0x188))
        flight, name = word(c + 0x190), self.name_of
        goes = f"goes {name(word(c + 0x30))} {name(word(c + 0x34))} {flight:x}"
        if flight in (1, 2):
            goes += hexes(guest.words(c + 0x94, 13))
        if flight == 3:
            goes += "".join(f" {name(at)}" for at in guest.words(c + 0xC8, 3)) + hexes(guest.words(c + 0xD4, 11))
        return [line, *(f"link{hexes((word(at), byte(at + 4), *guest.words(at + 8, 4)))}" for at in links), f"bees{hexes(numbers)}", goes]

    def name_of(self, path):
        return next((name for name, at in self.paths.items() if at == path), "-")


def drawn_path(rng, low, high):
    """Its places from one side to the other, but for some that go back, stand over another or nearly on it."""
    places, x = [], rng.uniform(-900, -300)
    for _ in range(rng.randrange(2, 7)):
        places.append([x, rng.uniform(low, high), rng.uniform(-20, 20)])
        x += rng.choice((rng.uniform(100, 700), rng.uniform(100, 700), rng.uniform(100, 700), rng.uniform(10, 60), 0.05 if rng.random() < 0.3 else 90, rng.uniform(-90, 0) if rng.random() < 0.3 else 300))
    if rng.random() < 0.3:
        for each in places:
            each[1] = places[0][1]
    return [[bits(value) for value in each] for each in (places if rng.random() < 0.6 else places[::-1])]


def fly(course, rng, groups):
    """She walks about under them, and now and then somebody hits them."""
    a, flag = rng.choice, lambda chance=0.5: int(rng.random() < chance)
    short = flag(0.3)                                # a path that an attack flies past the end of, to come back there
    speed = rng.uniform(900 if short else 300, 1200)
    course.say("bees", bits(speed), bits(a((1, 0, 40, 150))), bits(rng.uniform(5, 60)), bits(rng.uniform(100, 250 if short else 1200)), bits(rng.uniform(150, 700)), bits(a((250, rng.uniform(0, 300)))), bits(a((0.2, 0.6, 1.5))),
               bits(rng.uniform(10, 60)), bits(rng.uniform(20, 80)), bits(a((20, rng.uniform(5, 120)))), bits(rng.uniform(0, 150)), a((1, 2, 3, 6, 6)), bits(a((0, 0.1, 0.5))), bits(rng.uniform(500, 2500)),
               *(bits(rng.uniform(-0.1, 1.2)) for _ in range(4)), bits(a((0, 0.15))), bits(a((0, 0.33))), 1, a((1, 3, 3, 4)), a((3, 3, 3, 0, 1, 2)))
    name = f"path{now['bank']}"
    for kind, low, high in ((1, 200, 420), (2, -150, 100)):
        line = drawn_path(rng, low, high)
        if short and kind == 1:
            line = [[bits(value) for value in (side * 60, 300 + side * 20, 0)] for side in (-1, 1)]
        course.ask(" ".join(["path", f"{name}_{kind}", f"{kind:x} 1 {len(line):x}", *(f"{x:x}" for point in line for x in point)]), f"{name}_{kind}", kind, [line])
    if flag(0.6):
        fights = flag(0.7)
        if fights:
            wide = rng.uniform(300, 1200)
            corners = [[[bits(x), bits(y)] for x, y in ((-wide, -300), (wide, -300 + rng.uniform(-90, 90)), (wide, 600), (-wide + 200, 600))]]
            closed = flag(0.75)
            course.ask(f"shape around{now['bank']} 2 1 {closed:x} 4 " + " ".join(f"{x:x}" for corner in corners[0] for x in corner), 2, corners, closed)
        course.say("point", fights, *(bits(rng.uniform(-400, 400)) for _ in range(3)))
    course.say("made")
    delta = 0.1 if short else a((1 / 30, 1 / 30, 1 / 60, 0.1))
    x, y, goes = 0 if short else rng.uniform(-600, 600), rng.uniform(80, 220), 0
    for _ in range(a((1, 1, 1, 2))):
        course.say("renew"), course.say("on")
        now["plays"] = course.theirs.samus
        course.say("begins")
        for i in range(rng.randrange(60, 260)):
            if i % 40 == 0 and not short:
                goes = a((0, 0, 200, 500)) * (-1 if x > 0 else 1)
                if flag(0.15):
                    x, y = rng.uniform(-1300, 1300), rng.uniform(-300, 600)
            x += goes * delta
            attack = course.theirs.controller + 0x100
            rows, before = word(attack + 0x88), byte(attack)
            way = byte(attack + 0x1C)
            course.say("steps", 1, bits(delta), bits(x), bits(y), 0, bits(a((-1e6, -1e6, -1e6, x))))
            found[f"attack {STATES[byte(attack)]}"] += 1
            found["turns back at the end"] += int((before, byte(attack)) == (3, 4) and way != byte(attack + 0x1C))
            found["an attack ends"] += int(before and not byte(attack))
            found["some stay behind"] += int(word(attack + 0x40) >> 31 == 0)
            found["she is out"] += byte(attack + 0x84)
            found["one row" if word(attack + 0x88) == 1 else "more rows"] += 1
            found["rows become one"] += int(word(attack + 0x88) < rows)
            if flag(0.04) and word(course.theirs.group() + 4):
                leads = word(attack + 4)
                course.hit("hit", groups, [0x1, 0x1, 0x2, 0x2000, 0x20, 0x4])
                found["who leads an attack dies"] += int(leads != word(attack + 4))
                course.say("touches", rng.randrange(groups + 1), bits(20), 0)
                course.say("numbers", rng.randrange(groups + 2))


def main():
    rng = random.Random("bee swarm" + os.environ.get("SEED", ""))
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"], "bees"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    course = swarms.Course(rng, ours)
    now["flocks"] = False
    turns = int(os.environ.get("TURNS", 60))
    for _ in range(turns):
        makes, groups, _ = swarms.begin(course, rng, Bees)
        if makes:
            fly(course, rng, groups)
    ours.stdin.close()
    if ours.wait():
        sys.exit(f"ours ended with {ours.returncode}")
    wanted = (*(f"attack {each}" for each in STATES if each != "over"), "an attack ends", "turns back at the end", "some stay behind", "who leads an attack dies", "she is out", "one row", "more rows", "rows become one", "dies", "once", "hurts")
    print(f"{len(course.done)} requests: " + ", ".join(f"{each}: {count}" for each, count in sorted(found.items())))
    if turns >= 60 and (few := [each for each in wanted if found[each] < 5]):
        sys.exit(f"hardly any case of {few}")


if __name__ == "__main__":
    main()
