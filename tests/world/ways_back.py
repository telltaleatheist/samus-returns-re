#!/usr/bin/env python3
"""The nodes that bring a creature back to its path, ours (src/game/behavior/path_return_behaviors.h) against the original's: to the nearest place of it (0x288C7C, 0x288668, 0x2886B8, 0x288B58, 0x2886C4,
0x2887B4), to the end that is the farthest from its target (0x28A524, 0x28A60C), to its middle or that end (0x28F628, 0x28F764, 0x28F944); and the wait of a drawn length (0x28151C). In trees that are read
from drawn files and run by the original's own code, as `ai` has it, with the way that it finds through drawn polygons, as `ways` has it. Paths of any number of lines and corners, places, the target and the
size of the creature are drawn, and in one step of three it stands about where the node wants it. The orders, how it goes along that way, what the nodes keep and the AI's values are compared after each call, bit by bit.

Stood in for: what `crawl` names. Not in it: what the original reads through null for, which is one without a navigation, and a path of several parts whose middle would be past its last corner.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import crawl  # noqa: E402
from crawl import ai, bits, byte, found, guest, nan, node, said, uc, word  # noqa: E402

WAY = 0x28                                    # in a node: the way that it goes


def way_of(at):
    """The corners of the way there, as it is kept in the node."""
    return [f"{each:x}" for i in range(word(at + WAY + 0xC)) for each in guest.words(at + WAY + 0x18 + 0x18 * i, 2)]


goes_back = lambda at, b, text: [str(word(at + 0x18)), *(f"{each:x}" for each in guest.words(at + 0x1C, 3)), "way", *way_of(at)]          # noqa: E731
KINDS = {
    "CReturnToPathAction": (0x6E1DD4, 0x77D9C4, "CGotoAction", 0x288624, 0x2886C0, goes_back),
    "CGotoEndOfPathAction": (0x6E1E84, 0x77D608, "CReturnToPathAction", 0x28A4DC, 0x28A520, goes_back),
    "CGotoMiddleOfPathAction": (0x6E27C8, 0x77D714, "CReturnToPathAction", 0x28F570, 0x28F5B4, lambda at, b, text: [*goes_back(at, b, text), *b(0xF78)]),
    "CWaitRandomAction": (0x6E191C, 0x77EA08, "CWaitAction", 0x281488, 0x2814D8, lambda at, b, text: [
        f"{word(at + 0x18):x}", text(word(at + 0x1C)), f"{word(at + 0x20):x}", f"{word(at + 0x24):x}", *b(0x28, 0x29), f"{word(at + 0x2C):x}"]),
}
BACK = tuple(KINDS)[:3]
for its, (table, record, base, makes, declares, keeps) in KINDS.items():
    ai.TABLES[its], ai.VTABLES[its], ai.BY_HASH[guest.hash_of(its.encode())], ai.NAME_AT[record], ai.MORE[its] = (record, base, makes, declares), table, record, its, keeps
EVENTS = {0x2888FC: "to the nearest corner", 0x288944: "to a path of one corner", 0x288A34: "to a place over it", 0x288B4C: "to a corner right over it", 0x28F91C: "to the middle",
          0x28F92C: "to no middle", 0x28F9FC: "to the far end"}
for at, its in EVENTS.items():
    uc.hook_add(guest.UC_HOOK_CODE, lambda _uc, at, _size, its: found.update([its]), its, begin=at, end=at)
uc.hook_add(guest.UC_HOOK_CODE, lambda *_: found.update(["is there"] * (uc.reg_read(guest.R[0]) == 5)), begin=0x2886B0, end=0x2886B0)


class Paths(dict):
    """The level's by their names, and those of the nodes, which have none."""
    def __missing__(self, at):
        if word(at - WAY) not in [KINDS[each][0] for each in BACK]:
            raise SystemExit(f"it follows an unknown path at {at:x}")
        found["on its way"] += 1
        return ""


class Original(crawl.Original):
    def do(self, what, *given):
        self.paths = Paths(getattr(self, "paths", {}))
        return super().do(what, *given)

    def goal(self):
        """Where the first node of these wants it, or None."""
        its, states = self.machine()
        tree = word(states[1] + 0x38) if its else 0
        for at, kind in self.nodes(tree) if tree else ():
            if kind in BACK and word(at + 0x18) == 2:
                return struct.unpack("<3f", uc.mem_read(at + 0x1C, 12))
        return None


def some_node(rng):
    a = rng.choice
    kind = a((*BACK, *BACK, "CWaitRandomAction"))
    found[kind] += 1
    fields = {"CGotoMiddleOfPathAction": [("bGotoFarEnd", 0)] * (rng.random() < 0.7),
              "CWaitRandomAction": [each for each in (("fTime", a((0.0, 0.1, 0.02, nan))), ("fRandomOffset", a((0.0, 0.05, 0.1, -0.05, nan))), ("sTime", a(("fLeft", "fNowhere", ""))), ("bWaitTick", a((0, 1)))) if rng.random() < 0.7]}
    its = node(kind, fields.get(kind, []))
    if rng.random() < 0.3:                     # ended by another
        return node("CParallel", [], its, node("CWaitAction", [("fTime", a((0.03, 0.1)))]))
    return its


def requests(rng):
    a, u = rng.choice, rng.uniform
    its = node("CSequence", [], *(some_node(rng) for _ in range(rng.randrange(1, 4))))
    tree = node("CRepeat", [("bWait", 1)], its)
    yield "new", 1, 0, 1, a((0, 1)), bits(a((1, 120, 300))), b"BTRE" + struct.pack("<II", 1, 1) + b"fLeft\0" + ai.in_file("f", 0.05) + tree
    yield from (("start",), ("pre_begin_play",), ("nav_begins",), ("came",))
    paths, sent = {}, []
    for each in ("PATH_a", "PATH_b", "PATH_c")[:a((0, 1, 1, 2, 3))]:
        lines = paths[each] = []
        for _ in range(a((0, 1, 1, 1, 1, 1, 2, 3))):
            wide, high, x, y = a((0, 100, 300)), a((0, 0, 100, 300)), u(-100, 100), u(-100, 100)
            line = [(x + u(-wide, wide), y + u(-high, high), a((0, 0, 5))) for _ in range(a((0, 1, 2, 2, 2, 3, 4)))]
            if rng.random() < 0.2 and len(line) > 1:
                line[1] = line[0]
            lines.append(line)
        sent += (each, len(lines), *(one for line in lines for one in (len(line), *(bits(value) for at in line for value in at))))
    yield ("level", 1, rng.getrandbits(31), 1, len(paths), *sent)
    for each in paths:
        yield "calls", "AddPresetLogicPath", struct.pack("<f", 0) + each.encode() + b"\0"
    ways = ai.some_ways(rng)
    yield (*ways[:3], 1, *ways[4:])
    corners = [at for lines in paths.values() for line in lines for at in line]
    here = there = (0.0, 0.0)
    for _ in range(24):
        if rng.random() < 0.4:
            here = a(corners)[:2] if corners and rng.random() < 0.4 else (u(-300, 300), u(-300, 300))
        if rng.random() < 0.3:
            there = a(corners)[:2] if corners and rng.random() < 0.4 else (u(-300, 300), u(-300, 300))
        if (goal := ai.theirs.goal()) and rng.random() < 0.33:
            far, way = a((0, 30, 49.99, 50, 50.01, 70)), u(0, math.tau)
            here = goal[0] + far * math.cos(way), goal[1] + far * math.sin(way)
        tags = ["Ignore_AI_Navigation"] * (rng.random() < 0.05)
        yield ("there", 1, 1, 0, 1, 1, 1, 1, 1, 1, a((0, 1, 1, 1, 1)), 0, *map(bits, (*here, 0, *there, a((0, 5)))), *tags)
        yield ("at", *map(bits, (*here, 0, a((math.pi / 2, -math.pi / 2, 0.0, nan)), a((0, 60)), 0, 0, 0)))
        yield "step", bits(1 / 30)
        yield "goes", bits(1 / 30)
        if rng.random() < 0.03:
            yield "renew",


def main():
    rng = random.Random("ways back")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    ai.theirs, count = Original(), 0
    for _ in range(300):
        past = []
        for line in requests(rng):
            past.append(line)
            wanted, got = ai.theirs.do(*line), []
            print(*(each if isinstance(each, str) else each.hex() if isinstance(each, bytes) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
            while (its := ours.stdout.readline()) not in (".\n", ""):
                got.append(its.rstrip("\n"))
            got = [each for each in got if each[:4] != "kept"] + sorted(each for each in got if each[:4] == "kept")
            count += 1
            for each in wanted:
                if each[:5] == "node " and (kind := each.split()[2]) in BACK and line[0] == "step":
                    how, corners = each.split()[3], len(each.split(" way ")[1].split()) // 2 if " way " in each else 0
                    found["finds no way"] += how == "6"
                    found["goes there"] += how == "2"
                    found["goes there around corners"] += how == "2" and corners > 2
            if wanted != got:
                pairs = [(a, b) for a, b in zip(wanted, got) if a != b] or [(wanted, got)]
                raise SystemExit(f"request {count}: {past[-6:]}\n  original {pairs[0][0]}\n  ours     {pairs[0][1]}")
    if min(found[each] for each in ("finds no way", "goes there", "goes there around corners", "on its way", "is there", *EVENTS.values())) < 30 or min(found[each] for each in KINDS) < 40:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{found[each]} {each}" for each in found))


if __name__ == "__main__":
    main()
