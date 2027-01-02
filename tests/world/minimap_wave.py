#!/usr/bin/env python3
"""What the Scan Pulse lights up on the map (src/game/minimap/minimap_scenario.cpp), ours against the original's: the wave as it begins, goes along with her, is done or broken off
(0x4E802C, 0x4E9B5C, 0x4E7EA8, 0x4EB7FC, 0x4ED9F0), is left where it is as the pause menu opens and sent out anew after it (0x50867C, 0x492E30 with 0x4EBDE8), and the step of what is lit up (0x4EDA44 with 0x4EF484). After each the squares' states, the clock, and the list with its times
are compared, and after a step how far each square is.

The wave stays inside the map: outside it the original writes through null. Stood in for: what draws a square (0x1AF310, which is asked how far it is) and its signs
(0x1F5AEC), and the widgets. With it goes the square that shows how far the pulse reaches (0x508A5C, 0x508C7C, 0x18F3F0, 0x5106DC, 0x506F24): whether it is there, for how long,
how faint and where. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import random
import struct
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import minimap as base  # noqa: E402
from minimap import bits, files, guest, put, single, there, uc, word, words  # noqa: E402

COLUMNS, ROWS, S0 = 13, 12, guest.arm.UC_ARM_REG_S0
SQUARE = (0x3D000000, 0x3D2AA9F8)        # what 0x511D68 gives the map
WIDE, HIGH = (struct.unpack("<f", struct.pack("<I", each))[0] for each in SQUARE)
colored, found = {}, collections.Counter()
now = {}


def place_of():
    """0x1BD2D4: where her mark is, in the square before hers as it is three wide; the map itself lies at 0."""
    at = (0.0, 0.0)
    if guest.arg(0) == now["mark"] + 0x48:
        column, row = words(now["map"] + 0x188, 2)
        at = single(WIDE * column - WIDE), single(HIGH * (ROWS - row - 1) - HIGH)
    for i, each in enumerate(at):
        uc.reg_write(S0 + i, bits(each))
    return 0


def placed():
    now["at"] = words(guest.arg(1), 2)
    return 0


def faded():
    now["alpha"] = word(guest.arg(1) + 12)
    return 0


def colors():
    colored[(guest.arg(0) - now["cells"]) // 8] = (uc.reg_read(S0), guest.arg(2) & 0xFF)
    return 0


for at in (0x4E9B5C, 0x20FAA0, *(each for each in (0x508A5C, 0x508C7C, 0x18F3F0, 0x5106DC, 0x506F24, 0x1BD3D0, 0x1E4B7C, 0x1FE6B8) if each in guest.HOOKS)):          # the original's own here
    uc.hook_del(guest.HOOKS.pop(at))
    del guest.CALLED[at]
STANDS = {0x1AF310: colors, 0x1EC200: lambda: now["map"], 0x18CDE0: lambda: now["menu"], 0x508424: lambda: 1,
          0x1BD2D4: place_of, 0x1AF928: placed, 0x1CA2E8: faded, **dict.fromkeys((0x16B774, 0x4A8408, 0x1AF868, 0x1AE6E8, 0x1F5AEC), lambda: 0)}
for at, its in STANDS.items():
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
    guest.CALLED[at] = its


def make_map(rng):
    level = base.LEVELS[0]
    made, count = base.made_level(rng, level, COLUMNS, ROWS)
    files.clear()
    files[f"gui/minimaps/wave/{level}.bmsmsd"] = made
    files["gui/minimaps/wave.bmsmd"] = (b"MSMD\1\0\0\0" + struct.pack("<i", 1) + base.text("a group") + struct.pack("<i", 1) + base.text(level)
                                        + struct.pack("<iiffiiiiiiii", 0, 0, 0, 0, 5, 6, count, 7, 8, COLUMNS - 1, ROWS - 1, 0))


class Original:
    def __init__(self, its, states, column, row, pool):
        self.its, self.object = its, its.object
        now["map"], now["menu"], now["cells"] = guest.allocate(0x2C0), guest.allocate(0x40), word(its.object + 0x13C)
        uc.mem_write(now["map"], bytes(0x2C0))
        uc.mem_write(now["menu"] + 0x3C, b"\1")
        menus, handle = guest.allocate(0xF00), guest.allocate(12)
        uc.mem_write(menus, bytes(0xF00))
        put(word(0x4EDD98), menus)
        now["mark"], square, now["at"], now["alpha"] = guest.allocate(0x164), guest.allocate(0x164), (0, 0), 0
        for widget, offset in ((now["mark"], 0x280), (square, 0x1F0)):
            uc.mem_write(widget, bytes(0x164))
            put(now["map"] + offset, guest.allocate(12))
            put(word(now["map"] + offset), 0, 1, widget)
        put(now["map"] + 0x17C, *SQUARE)
        put(0x755E70, bits(-0.125), bits(single(-0.166666)), *SQUARE)      # 0x755E78, from a start of the program's own
        put(now["map"] + 0x1D8, self.object), put(now["map"] + 0x2B8, pool)
        put(handle, 0, 1, now["map"])
        now["hud"] = guest.allocate(0x2600)
        uc.mem_write(now["hud"], bytes(0x2600))
        put(now["hud"] + 0x550, handle)
        put(self.object + 0x154, guest.allocate(12 * 0x400), 0, 0x400, 10)
        put(self.object + 0x1EC, 1)
        put(self.object + 0x210, bits(-1))
        put(self.object + 0x218, handle)
        uc.mem_write(self.object + 0x138, b"\0")
        its.set_states(states)
        self.place(column, row)

    def place(self, column, row):
        put(now["map"] + 0x188, column, row)

    def do(self, what, *given):
        colored.clear()
        if what == "steps":
            uc.reg_write(S0, given[0])
            guest.call(0x4EDA44, self.object)
            uc.reg_write(S0, given[0])
            guest.call(0x508C7C, now["map"])
        elif what == "pauses":                   # the clock is taken before that by who opens the menu, as in 0x49EF60
            put(now["hud"] + 0x25D0, word(self.object + 0x210) if uc.mem_read(now["map"] + 700, 1)[0] else bits(-1))
            guest.call(0x50867C, now["map"])
        elif what == "clock":                    # another's than the one that the menu keeps
            put(self.object + 0x210, bits(-1))
        elif what == "resumes":
            guest.call(0x492E30, now["hud"])
        elif what in ("moves", "walks"):
            if what == "moves":
                guest.call(0x4E9B5C, self.object, *given)
            self.place(*given)
        else:
            guest.call({"begins": 0x4E802C, "done": 0x4E7EA8, "ends": 0x4EB7FC, "stops": 0x4ED9F0}[what], self.object, *given)
        first, count = words(self.object + 0x154, 2)
        lit = [((word(at) - now["cells"]) // 8, word(at + 4), uc.mem_read(at + 8, 1)[0]) for at in range(first, first + 12 * count, 12)]
        return (f"wave {uc.mem_read(now['map'] + 700, 1)[0]} {word(self.object + 0x210):x} {uc.mem_read(self.object + 0x138, 1)[0]} {self.its.states().hex()}", lit, self.pulse())


    @staticmethod
    def pulse():
        if not uc.mem_read(now["map"] + 0x1F4, 1)[0]:
            return "pulse 0"
        found["the pulse's square is there"] += 1
        return "pulse 1 " + " ".join(f"{each:x}" for each in (word(now["map"] + 0x200), now["alpha"], *now["at"]))


def compare(rng, ours, its):
    a = rng.choice
    column, row = rng.randrange(4, COLUMNS - 4), rng.randrange(4, ROWS - 4)
    if rng.random() < 0.1:
        column = a((3, COLUMNS - 4))       # too near the edge: no wave
    states = [a((0, 0, 0, 1, 2, 3)) for _ in its.states()]
    pool = a((0, 0, 1, 3))
    theirs = Original(its, states, column, row, pool)
    ours.send("lights", 0, bytes(states).hex(), column, row, pool)
    plan = ["begins"] + [a(("steps",) * 8 + ("moves",)) for _ in range(rng.randrange(3, 14))] + ["steps"] * a((0, 0, 40)) + [a(("done", "stops", "ends", "stops"))]
    if rng.random() < 0.6:             # paused while it goes, or after it
        plan[rng.randrange(1, len(plan)) if rng.random() < 0.7 else len(plan):0] = ["pauses"] + ["walks"] * a((0, 0, 1)) + ["clock"] * a((0, 1)) + ["resumes"]
    plan += [a(("steps", "walks"))] + ["steps"] * rng.randrange(2, 22) + [a(("ends", "begins", "steps"))] + ["steps"] * 3
    for what in plan:
        given = {"steps": lambda: (bits(single(a((1 / 30, 1 / 30, 0.1, 0.3)))),), "ends": lambda: (a((0, 1)),),
                 "moves": lambda: (rng.randrange(4, COLUMNS - 4), rng.randrange(4, ROWS - 4))}.get("moves" if what == "walks" else what, lambda: ())()
        head, lit, pulse = theirs.do(what, *given)
        got = ours.send("wave", what, *given)
        mine = [[int(each, 16) if i != 0 else int(each) for i, each in enumerate(line.split(" ")[1:])] for line in got[2:]]
        base.same(f"{what} {given}", [head, *map(str, lit)], [got[0], *(str(tuple(each[:3])) for each in mine)])
        found[what] += 1
        if what == "pauses":
            found["a wave is paused"] += uc.mem_read(now["map"] + 700, 1)[0]
            continue                       # it is hidden, which the widget knows (0x1AF868)
        if what == "steps" or pulse == "pulse 0":        # its color and place are there from the next step on
            base.same(f"the pulse's square after {what} {given}", [pulse], [got[1]])
        found["squares lit up"] += len(lit)
        found["squares of which nothing was known"] += sum(not steady for *_, steady in lit)
        if what == "steps":                # each square as it was colored last, of those that are there once
            for cell, _, steady, progress in mine:
                if sum(each[0] == cell for each in mine) == 1 and cell in colored:
                    base.same(f"how far square {cell} is", [colored[cell]], [(progress, steady)])
                    found["squares colored"] += 1


def main():
    rng = random.Random("minimap_wave")
    ours = base.Ours()
    there["elsewhere"] = guest.MEMORY + 0xF00000
    for _ in range(4):
        base.begin()
        make_map(rng)
        maps, _ = base.read_maps("wave")
        ours.read_maps("wave")
        for _ in range(12):
            compare(rng, ours, maps[0])
    for case in ("begins", "moves", "walks", "pauses", "resumes", "a wave is paused", "done", "ends", "stops", "squares of which nothing was known", "squares colored", "the pulse's square is there"):
        if found[case] < 4:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print("alike: " + ", ".join(f"{case} {times}" for case, times in sorted(found.items())))


if __name__ == "__main__":
    main()
