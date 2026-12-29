#!/usr/bin/env python3
"""The behavior of a creature that goes along walls, ours (src/game/behavior/path_behaviors.h, value_behaviors.h, CSuppressDecorator in composites.h, and what the AI knows of its path in
src/game/world/ai_component.h) against the original's. The nodes: 0x279EE4, 0x27CBBC, 0x27C830, 0x27CA98, 0x28901C with 0x2590C4, 0x27E248 with 0x2B7460, 0x296EEC, 0x28D920, 0x27C5D4, 0x27BB94,
0x2995C8, 0x29A104, 0x28335C and what goes with them, in trees that are read from drawn files and run by the original's own code, as `patrol` has it. And how far its target is along the path
(0x5A23B8, 0x5A1714 with 0x6BE890, 0x5A2BE8, 0x5A8FDC, 0x20FBF0), whether it sees it (0x5A39D4), and whether that is there and within reach (0x259580). And the side that a pushed moheek keeps in its values (0x257DD8). Paths, closed ones too, places, values and
what stands between the two are drawn. The orders, the AI's values and what the nodes keep are compared after each call, bit by bit.

Stood in for: what `patrol` names, that the path is made anew (the AI's vtable +0x10C), what a shape's box is, and what a line comes to in the level (0x20B438), which is worked out here; ours asks its own space.
Not in it: CSetFXAction with an effect, as the creature here has no effects; the sight along a curve, which `hornoad_spit` has; and what ours leaves out: one in front of which the target is by the edge that it stands on.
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
import patrol  # noqa: E402
from patrol import S0, ai, bits, byte, guest, node, room, said, uc, word  # noqa: E402

found = collections.Counter()
b_of = lambda *at: lambda its, b, text: b(*at)                                  # noqa: E731
name = lambda text, at: text(word(at))                                          # noqa: E731
KINDS = {                                                                       # its table, its record, its base, what makes it, what declares its fields, and what it keeps
    "CTurnAction": (0x6E0EF4, 0x77DCF4, "CBaseAction", 0x279E98, 0x279FD8, b_of(0x18, 0x19)),
    "CGotoSideAction": (0x6E1394, 0x77D794, "CGotoAction", 0x27C794, 0x27C948, lambda at, b, text: [*b(0x18), f"{word(at + 0x1C):x}", f"{word(at + 0x20):x}", name(text, at + 0x24), *b(0x28, 0x29)]),
    "CSetPathLimitAction": (0x6E1E30, 0x77DB68, "CBaseAction", 0x288F88, 0x289190, lambda at, b, text: [
        f"{word(at + 0x18):x}", name(text, at + 0x1C), name(text, at + 0x20), f"{word(at + 0x24):x}", name(text, at + 0x28), name(text, at + 0x2C)]),
    "CIsTargetInFront": (0x6E15A4, 0x7803F4, "CBaseCondition", 0x27E110, 0x27E15C, b_of(0x1B, 0x1C, 0x1D)),
    "CIsTargetReachableCondition": (0x6E3228, 0x780854, "CBaseCondition", 0x296B74, 0x296BF8, lambda at, b, text: [
        f"{word(at + 0x1C):x}", name(text, at + 0x20), f"{word(at + 0x24):x}", name(text, at + 0x28), *b(0x2C, 0x2D, 0x2E), str(word(at + 0x30))]),
    "CSetFXAction": (0x6E1054, 0x77D1B4, "CBaseAction", 0x27A3C4, 0x27A458, lambda at, b, text: [name(text, at + 0x18), *b(0x1C, 0x1D, 0x1E)]),
    "CStringEqualsCondition": (0x6E2564, 0x78002C, "CBaseCondition", 0x28D834, 0x28D894, lambda at, b, text: [text(at + 0x1C), name(text, at + 0x30)]),
    "CFloatCondition": (0x6E1338, 0x77EFD0, "CBaseCondition", 0x27C3E4, 0x27C468, lambda at, b, text: [
        f"{word(at + 0x1C):x}", name(text, at + 0x20), f"{word(at + 0x24):x}", name(text, at + 0x28), str(word(at + 0x2C))]),
    "CBoolCondition": (0x6E122C, 0x77EEB8, "CBaseCondition", 0x27BAB8, 0x27BB14, lambda at, b, text: [*b(0x1B), name(text, at + 0x1C)]),
    "CMultiplyBlackboardValueAction": (0x6E3754, 0x77CC3C, "CBaseAction", 0x299568, 0x299610, lambda at, b, text: [name(text, at + 0x18), f"{word(at + 0x1C):x}"]),
    "CTimeBetweenImpactsGreaterThan": (0x6E3850, 0x77FE88, "CBaseCondition", 0x29A03C, 0x29A088, lambda at, b, text: [f"{word(at + 0x1C):x}", name(text, at + 0x20)]),
    "CSuppressDecorator": (0x6E1B1C, 0x780D90, "CDecorator", 0x283308, 0x2833EC, b_of(0x1C, 0x1D)),
}
for its, (table, record, base, makes, declares, keeps) in KINDS.items():
    ai.TABLES[its], ai.VTABLES[its], ai.BY_HASH[guest.hash_of(its.encode())], ai.NAME_AT[record], ai.MORE[its] = (record, base, makes, declares), table, record, its, keeps
ai.NAMES[0x708ED8], ai.NAMES[0x7082D8] = "turn180", "fDirX"
PATH, BOX = 0x3E0040, 0x3E0044                          # stand-ins, where the original has nothing
now = {"wall": (0, 0, 0, 0), "boxes": {}}


def crosses():
    """Whether the line comes to the wall: a box, which none begins in."""
    if guest.arg(1) & 0xFFFF != 3 or guest.arg(3):
        raise SystemExit("a line is asked for in another way")
    x, y, to_x, to_y = struct.unpack("<4f", uc.mem_read(guest.arg(2), 16))
    left, down, right, up = now["wall"]
    first, last = 0.0, 1.0
    for at, to, low, high in ((x, to_x, left, right), (y, to_y, down, up)):
        if at == to:
            if not low <= at <= high:
                return 0
            continue
        a, b = sorted(((low - at) / (to - at), (high - at) / (to - at)))
        first, last = max(first, a), min(last, b)
    found["a line met the wall"] += first <= last
    return int(first <= last)


def box_of():
    half, high = now["boxes"][guest.arg(1)]
    uc.mem_write(guest.arg(0), struct.pack("<6f", -half, 0, 0, half, high, 0))
    return guest.arg(0)


for at, its in {0x20B438: crosses, PATH: lambda: said.append("path anew") or 0, BOX: box_of, 0x1EB828: lambda: int(guest.arg(0) == ai.theirs.movement), 0x1EB9D4: lambda: 0}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
real = lambda value: struct.unpack("<f", struct.pack("<I", value))[0]           # noqa: E731


class Original(patrol.Original):
    def new(self, *given):
        super().new(*given)
        m, e = self.movement, self.entity
        guest.put(word(self.ai) + 0x10C, PATH)
        guest.put(word(m) + 0x11C, 0x5A9018)
        guest.put(word(m) + 0xD8, 0x5A8FDC)
        self.walks, self.her_moves, self.touched = room(0xEC), room(0x400), room(12)
        guest.put(m + 0x28, self.walks)
        guest.put(m + 0x3E0, self.walks)
        guest.put(m + 0x1C4, 3)
        guest.put(self.touched, 0, 1000, room(0x90))
        for whose, moves in ((e, m), (self.hers, self.her_moves)):
            guest.put(moves + 0x1BC, body := room(0x90))
            guest.put(body + 0x74, shape := room(0x54))
            guest.put(shape, table := room(0x40))
            guest.put(table + 0x10, BOX)
            now["boxes"][shape] = (0, 0)
            guest.put(whose + 0x148, moves)
        self.shapes = [word(word(moves + 0x1BC) + 0x74) for moves in (m, self.her_moves)]
        guest.put(self.hers + 0x14C, self.her_moves)
        guest.put(scene := room(0x4E0))
        guest.put(scene + 0x4D8, room(4))
        guest.put(e + 0x60, scene)

    def do(self, what, *given):
        if what not in ("crawl", "crawls", "side", "asks"):
            return super().do(what, *given)
        said.clear()
        m, a = self.movement, self.ai
        if what == "crawl":
            (follows, along, reached, reached_for, side, limited, before, line, onward, back, *look, touches, x, y), rest = given[:16], given[16:]
            uc.mem_write(self.settings + 0x99, bytes([follows]))
            uc.mem_write(self.walks + 0xDB, bytes([along]))
            uc.mem_write(a + 0x2E, bytes([reached]))
            guest.put(a + 0x30, reached_for)
            guest.put(a + 0x3C, side)
            uc.mem_write(a + 0x2C0, bytes([limited]))
            guest.put(a + 0x1B0, before)
            guest.put(m + 0x274, line)
            uc.mem_write(m + 0x25C, bytes([onward]))
            uc.mem_write(m + 0x2E8, bytes([back]))
            guest.put(m + 0x48, *look)
            guest.put(self.her_moves + 0xA0, self.touched if touches else 0)
            guest.put(self.her_moves + 0xA8, x, y)
            for shape, size in zip(self.shapes, (rest[:2], rest[2:4])):
                now["boxes"][shape] = tuple(map(real, size))
            now["wall"] = tuple(map(real, rest[4:8]))
            closed, count = rest[8:10]
            points, lengths = rest[10:10 + 2 * count], rest[11 + 2 * count:]
            uc.mem_write(a + 0x68, bytes([closed]))
            guest.put(a + 0x4C, at := room(12 * count + 12), count, count)
            for i in range(count):
                guest.put(at + 12 * i, *points[2 * i:2 * i + 2], 1)
            guest.put(a + 0x7C, at := room(4 * len(lengths) + 4), len(lengths), len(lengths))
            guest.put(at, *lengths)
        elif what == "crawls":
            uc.reg_write(S0, given[0])
            if tree := word(self.machine()[1][1] + 0x38):
                guest.call(0x27B414, tree)
            said.append(f"looks {word(self.entity + 0xA8):x} {byte(self.entity + 0x108)}")
        elif what == "side":
            guest.call(0x257DD8, a)
        else:
            for only_ahead in (0, 1):
                for unreached in (0, 1):
                    uc.reg_write(S0, 0x7F7FFFFF)                     # what comes of it without a target
                    guest.call(0x5A23B8, a, only_ahead, unreached)
                    said.append(f"distance {uc.reg_read(S0):x}")
            sees = []
            for how in (1, 2):
                guest.put(zero := room(8), 0, 0)
                guest.put(guest.STACK_TOP - 64, 3)
                guest.call(0x5A39D4, a, how, zero, zero)
                sees.append(uc.reg_read(guest.R[0]) & 0xFF)
            said.append(f"sees {sees[0]} {sees[1]}")
            at = room(12)
            guest.call(0x259580, a, at, at + 4, at + 8)
            side = word(at + 8)
            said.append(f"target {byte(at)} {byte(at + 4)} {side - (side >> 31 << 32)}")
        return said + list(self.state()) + list(self.goes()) + sorted(self.kept())


VALUES = ("fLeft", "fRight", "fCrazyTime", "fEnough", "fNowhere", "")
STATUSES = ("Running", "Success", "Failed", "Success")
nan = float("nan")


def some_node(rng, depth=0):
    a = rng.choice
    some = lambda *each: [one for one in each if rng.random() < 0.7]                # noqa: E731
    asks = lambda: some(("bNegate", a((0, 0, 1))), ("eReturnStatusSuccess", a(STATUSES))) if rng.random() < 0.4 else []     # noqa: E731
    number = lambda: a((0.0, 1.0, -1.0, 1.0005, 25.0, 150.0, 400.0, -60.0, nan))    # noqa: E731
    kind = a(("CTurnAction", "CTurnAction", "CGotoSideAction", "CGotoSideAction", "CSetPathLimitAction", "CIsTargetInFront", "CIsTargetInFront", "CIsTargetReachableCondition", "CIsTargetReachableCondition", "CSetFXAction",
              "CStringEqualsCondition", "CFloatCondition", "CBoolCondition", "CMultiplyBlackboardValueAction", "CTimeBetweenImpactsGreaterThan"))
    if depth < 2 and rng.random() < 0.4:
        if rng.random() < 0.6:
            found["CSuppressDecorator"] += 1
            return node("CSuppressDecorator", some(("eReturnStatus", a(("Success", "Failed", "Running")))), some_node(rng, depth + 1))
        return node(a(("CSequence", "CSelector")), [], *(some_node(rng, depth + 1) for _ in range(rng.randrange(1, 4))))
    fields = {
        "CTurnAction": lambda: some(("bWait", a((0, 1)))),
        "CGotoSideAction": lambda: some(("fDirX", a((1.0, -1.0))), ("sDirX", a(("fLeft", "fNowhere", ""))), ("bUpdateViewDirection", a((0, 1))), ("bUseMoveDir", a((0, 1)))),
        "CSetPathLimitAction": lambda: some(("fOffsetClockwise", number()), ("sOffsetClockwise", a(VALUES)), ("sOffsetClockwise3", a(("vPlace", "fNowhere"))), ("fOffsetCounterclockwise", number()),
                                            ("sOffsetCounterclockwise", a(VALUES)), ("sOffsetCounterclockwise3", a(("vPlace", "fNowhere")))),
        "CIsTargetInFront": lambda: asks() + some(("bUseReachableDist", a((0, 0, 1))), ("bUseAINavigation", a((0, 0, 1))), ("bUseNavigablePath", a((0, 1)))),
        "CIsTargetReachableCondition": lambda: asks() + some(("fMinTime", a((-1.0, 0.0, 0.5))), ("fMaxDist", number()), ("bCheckOnlyFrontSide", a((0, 1))), ("bCheckIsInFront", a((0, 0, 1))), ("bCheckIsInRear", a((0, 0, 1))),
                                                             ("eLOSMode", a(("None", "Position", "FrontAndBack")))) + [each for each in (("sMinTime", a(VALUES)), ("sMaxDist", a(VALUES))) if rng.random() < 0.3],
        "CSetFXAction": lambda: some(("sFX", "glow"), ("bSet", a((0, 1))), ("bEnd", a((0, 1)))),
        "CStringEqualsCondition": lambda: asks() + some(("sRawValue", a(("some", "other", ""))), ("sBlackboardValue", a(("sText", "sText", "sMissing", "")))),
        "CFloatCondition": lambda: asks() + some(("fValueA", number()), ("sValueA", a(VALUES)), ("fValueB", number()), ("sValueB", a(VALUES)), ("eCompareOperator", a(("<", "<=", "==", ">=", ">", "none")))),
        "CBoolCondition": lambda: asks() + some(("bValue", a((0, 1))), ("sValue", a(("bYes", "bMissing", "")))),
        "CMultiplyBlackboardValueAction": lambda: some(("sPropName", a(("fLeft", "fRight", "fNowhere"))), ("fMultiplier", a((-1.0, 2.0)))),
        "CTimeBetweenImpactsGreaterThan": lambda: asks() + some(("fTime", a((0.5, 2.0))), ("sTime", a(("fCrazyTime", "fNowhere", "")))),
    }[kind]()
    found[kind] += 1
    return node(kind, fields)


def some_path(rng):
    """Round a rock, all the way or not, or up and down along walls; its corners are whole numbers."""
    a = rng.choice
    if rng.random() < 0.5:
        wide, high = a((200, 400)), a((200, 300))
        points = [(0, 0), (0, high), (wide, high), (wide, 0)]
        if closed := rng.random() < 0.6:
            points = points[(first := rng.randrange(4)):] + points[:first]
        else:
            points = points[:rng.randrange(2, 5)]
    else:
        closed, points, at = False, [], [0, 0]
        for _ in range(a((0, 1, 2, 3, 4, 5))):
            points.append(tuple(at))
            at = [at[0] + a((50, 100, 200)), at[1] + a((-100, 0, 0, 100))]
    count = len(points)
    return int(closed), points, [math.dist(points[i], points[(i + 1) % count]) for i in range(count if closed else max(count - 1, 0))]


def requests(rng):
    a, u = rng.choice, rng.uniform
    number = lambda: a((0.0, 1.0, -1.0, 25.0, 150.0, 400.0, -60.0))                 # noqa: E731
    values = [each for each in (("fLeft", a((1.0, -1.0))), ("fDirX", a((1.0, -1.0, 5.0))), ("fRight", number()), ("vPlace", (number(), 5, 6)), ("sText", "some"), ("fEnough", number()), ("bYes", a((0, 1)))) if rng.random() < 0.8]
    its = node("CParallel", [], *(some_node(rng) for _ in range(rng.randrange(1, 5))), *([node("CWaitAction", [("fTime", a((0.05, 0.2)))])] if rng.random() < 0.3 else []))
    tree = node("CRepeat", [("bWait", 1)], its)
    yield "new", 1, 0, 1, 1, bits(120), b"BTRE" + struct.pack("<II", 1, len(values)) + b"".join(each.encode() + b"\0" + ai.in_file(each[0], value) for each, value in values) + tree
    yield from (("start",), ("pre_begin_play",), ("nav_begins",), ("came",))
    first = True
    for _ in range(10):
        closed, points, lengths = some_path(rng)
        spots = points or [(0, 0)]
        lines = len(lengths)
        def beside():
            """At a corner, or off a line by a little."""
            if not lines or rng.random() < 0.25:
                return a(spots)
            i, share, off = rng.randrange(lines), u(0, 1), a((0, 20, 50, 120, -40))
            (x, y), (to_x, to_y) = points[i], points[(i + 1) % len(points)]
            along = (to_x - x) / lengths[i], (to_y - y) / lengths[i]
            return x + share * (to_x - x) - off * along[1], y + share * (to_y - y) + off * along[0]
        here, there, half = beside(), beside(), a((20, 40))
        ends = (here, (here[0] - half, here[1]), (here[0] + half, here[1]), (here[0], here[1] + half), (here[0], here[1] - half), there)
        while True:                                # what no line begins in, nor ends beside
            x, y, wide, high = u(-100, 400), u(-100, 400), u(20, 200), u(20, 200)
            wall = (x, y, x + wide, y + high)
            if all(not (wall[0] - 1 < at[0] < wall[2] + 1 and wall[1] - 1 < at[1] < wall[3] + 1) for at in ends):
                break
        angle = a((math.pi / 2, -math.pi / 2, math.pi / 2, -math.pi / 2, 0.5))
        tags = [each for each, often in (("Turn", 0.15), ("Ignore_AI_Navigation", 0.1), ("Refused", 0.1), ("Can_Turn", 0.6), ("Turns", 0.6)) if rng.random() < often]
        target = int(first or rng.random() < 0.93)
        yield ("there", 1, 1, 0, int(first or rng.random() < 0.95), 1, 1, 1, 1, 1, target, 0, *map(bits, (*here, 0, *there, 0)), *tags)
        yield ("at", *map(bits, (*here, 0, angle, 60, 0, 0, 0)))
        look = a(((1, 0, 0), (-1, 0, 0), (0, 0, 0), (0, 1, 0), (0.6, 0.8, 0)))
        side = a((-1, *range(lines))) & 0xFFFFFFFF
        yield ("crawl", a((1, 2, 2, 2, 0)), 1, a((0, 1, 1)), bits(a((0.0, 0.3, 0.5, 30.0))), side, a((0, 1)), bits(a((-1.0, 0.3, 1.0, 40.0))), rng.randrange(lines) if lines else 0, a((0, 1)), a((0, 0, 1)),
               *map(bits, look), int(rng.random() < 0.3), *map(bits, beside()), bits(half), bits(80), bits(30), bits(a((60, 160))), *map(bits, wall), closed, len(points), *(bits(each) for at in points for each in at), len(lengths),
               *map(bits, lengths))
        if first:
            yield "step", bits(1 / 30)             # in which it comes to the state with the tree
            first = False
            continue
        yield ("asks",)
        yield ("side",)
        for _ in range(3):
            yield "crawls", bits(1 / 30)
            if rng.random() < 0.3:
                yield "hears", a((1, 2, 6, 6))


def main():
    rng = random.Random("crawl")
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
                if each[:8] == "distance":
                    far = real(int(each[9:], 16))
                    found["ahead" if 0 < far < 1e9 else "behind" if far < 0 else "out of reach" if far else "beside"] += 1
                elif each[:4] in ("sees", "targ", "turn", "path", "play"):
                    found[" ".join(each.split()[:3]) if each[:4] != "path" else each[:9]] += 1
            if wanted != got:
                pairs = [(a, b) for a, b in zip(wanted, got) if a != b] or [(wanted, got)]
                raise SystemExit(f"request {count}: {past[-3:]}\n  original {pairs[0][0]}\n  ours     {pairs[0][1]}")
    cases = ("ahead", "behind", "out of reach", "beside", "sees 0 0", "sees 1 1", "sees 1 0", "target 0 0", "target 0 1", "target 1 1", "turns round", "path anew", "a line met the wall")
    if min(found[each] for each in cases) < 10 or min(found[each] for each in KINDS) < 40:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{found[each]} {each}" for each in cases))


if __name__ == "__main__":
    main()
