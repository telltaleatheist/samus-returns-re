#!/usr/bin/env python3
"""Whom the HUD listens to, ours (src/game/menus/hud.cpp) against the original's: as it begins (0x4FB1E8) it comes into seven lists of the game, and as it goes (0x4FD694) out of them again (0x6AB4D0,
0x6AAEE0, 0x6AABE8, 0x6AB05C, 0x6AAD64, 0x6AB1D8, 0x6AB354). Each list may have others in it, before it and after it, and may be telling them something at that moment: then who comes or goes waits in a
list of its own. Compared after each step: all three lists of each of the seven, in their order, and by which function it is called. Stood in for: what the HUD is beside that (0x4F07EC, 0x4F952C), and
the menus' list of what is drawn anew (0x1C9F88). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "world"))
import sub_areas as guest  # noqa: E402
from branches import Branches  # noqa: E402
from cutscene_waits import room  # noqa: E402
from sub_areas import put, uc, word  # noqa: E402

START = 0x4FB1E8
# Where the HUD has it, where the game has the list, what it calls, and what takes it out.
LISTS = {"items": (0x13C, 0x179C, 0x4FA29C, 0x6AB354), "second gun": (0x14C, 0x15BC, 0x4F9A50, 0x6AB1D8), "gun": (0x15C, 0x160C, 0x4F888C, 0x6AAD64), "burst": (0x16C, 0x165C, 0x4F9A28, 0x6AB05C),
         "hit": (0x17C, 0x174C, 0x4F7804, 0x6AABE8), "life": (0x18C, 0x16AC, 0x4F88BC, 0x6AAEE0), "aeion": (0x19C, 0x16FC, 0x4FB15C, 0x6AB4D0)}
ALL, COME, GO, TELLS = 0x04, 0x1C, 0x34, 0x4C
NOTHING = 0x6CD2A0                                       # the table of a listener
for at in (0x4F07EC, 0x4F952C, 0x1C9F88):
    guest.CALLED[at] = lambda: 0
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original:
    def new(self, telling):
        guest.begin()
        uc.mem_write(guest.GAME + 0x1400, bytes(0x400))
        self.hud, self.who = room(0x398), {}
        for i, (at, its, *_) in enumerate(LISTS.values()):
            put(self.hud + at, NOTHING)
            for each in (ALL, COME, GO):
                put(guest.GAME + its + each + 0xC, 4, 0, guest.ALLOCATOR)   # by how many it grows, and who gives it room
            uc.mem_write(guest.GAME + its + TELLS, bytes([telling >> i & 1]))
            self.who[self.hud + at] = "the HUD"

    def other(self, which, waits, name):
        one = room(0x10)
        self.who[one] = name
        put(at := room(4), one)
        # As the HUD's own start puts itself there, each by the list's own function.
        guest.call(0x6B2DBC, guest.GAME + LISTS[which][1] + (COME if waits else ALL), at)

    def go(self):
        for at, _, _, out in reversed(LISTS.values()):
            guest.call(out, self.hud + at)

    def lists(self):
        said = []
        for name, (at, its, calls, _) in LISTS.items():
            own = word(self.hud + at + 8)
            assert own in (0, calls) and word(self.hud + at + 4) == (self.hud if own else 0), name
            rows = [[self.who[word(word(guest.GAME + its + each) + 4 * i)] for i in range(word(guest.GAME + its + each + 4))] for each in (ALL, COME, GO)]
            said.append(f"{name}: " + " | ".join(", ".join(row) for row in rows))
        return said

    def do(self, what, *given):
        if what == "new":
            self.new(*given)
        elif what == "other":
            self.other(*given)
        elif what == "start":
            guest.call(START, self.hud)
            assert uc.mem_read(self.hud + 0x1E8, 1) == b"\0" and uc.mem_read(self.hud + 0xF0, 1) == b"\1"
        elif what == "telling":
            uc.mem_write(guest.GAME + LISTS[given[0]][1] + TELLS, bytes([given[1]]))
        else:
            self.go()
        return self.lists()


def requests(rng):
    a, names = rng.choice, list(LISTS)
    yield "new", a((0, 0x7F, rng.randrange(0x80)))
    count = 0
    for what in ("start", "go", None):
        for _ in range(rng.randrange(6)):
            count += 1
            yield "other", a(names), a((0, 0, 1)), f"other {count}"
        if what == "go" and rng.random() < 0.5:
            for name in names:
                yield "telling", name, rng.randrange(2)
        if what:
            yield (what,)


# Of each of the seven lists: whether it is telling, and of those that come or go the search for the HUD among them. The rest of 0x4FB1E8 is seven times what takes a HUD out first that is there already;
# it begins only once.
BOTH_WAYS = 4 * len(LISTS)


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(*line):
        print(*line, sep="\t", file=ours.stdin, flush=True)
        said = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            said.append(its.rstrip("\n"))
        return said

    rng, original, ways, count, last = random.Random("listens"), Original(), Branches(uc, (START, START + 5268)), 0, []
    for _ in range(400):
        for line in requests(rng):
            last = [*last, line] if line[0] != "new" else [line]
            wanted, got = original.do(*line), send(*line)
            count += 1
            if wanted != got:
                raise SystemExit(f"request {count}: {last}\n  original {wanted}\n  ours     {got}")
    both = sum(min(ways.count[at, True], ways.count[at, False]) > 0 for at, _ in ways.all)
    if both != BOTH_WAYS:
        raise SystemExit(f"{both} conditions of the original go both ways, not {BOTH_WAYS}")
    print(f"{count} requests alike, {both} conditions either way")


if __name__ == "__main__":
    main()
