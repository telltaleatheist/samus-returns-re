#!/usr/bin/env python3
"""The nodes of what flies along a path of its level, ours (src/game/behavior/level_path_behaviors.h) against the original's: how fast it goes (0x28AA08), the turn to its target (0x27D070), whether that is
over or under its path (0x297364, 0x297714), the way to the path's far end (0x29A740, 0x29A1EC, 0x29A5F8), and staying over or under its target (0x28484C, 0x283BF4, 0x283F4C, 0x2845AC, 0x28417C, 0x284534),
in trees that are read from drawn files and run by the original's own code, as `crawl` has it. And the mode of its navigation that keeps it within a path (0x42BE34, 0x42BF3C, 0x42BF30, 0x42BF24, 0x42B93C),
by those nodes' orders and by drawn ones, with its step. Paths, places, what the settings say of turning, speeds and what stands between the two are drawn. The orders, the angles, what the mode and the nodes keep and
the AI's values are compared after each call, bit by bit.

Stood in for: what `crawl` names, where a place of the world is on the screen (0x1D9BD0), and whether an action plays that isn't to be cut short (0x1BECA4). Not in it: what the original reads through null for,
which is one without a target, a navigation or an animation, a mode without a path, and a path of one place. Its movement asks the node that stays over its target whether it may do something, and it always says yes: ours has no such question.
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
import patrol  # noqa: E402
from crawl import ai, bits, byte, found, guest, name, nan, node, said, uc, word  # noqa: E402

several = lambda at, *all: [f"{word(at + each):x}" for each in all]             # noqa: E731
STAYS = 0x6E1C20
KINDS = {
    "CSpeedModifierAction": (0x6E1F98, 0x77DA50, "CBaseAction", 0x28A954, 0x28A9B4, lambda at, b, text: several(at, 0x18)),
    "CRotateToPlayer": (0x6E143C, 0x77DE98, "CBaseAction", 0x27D024, 0x27D22C, lambda at, b, text: b(0x18)),
    "CIsTargetUnderPathCondition": (0x6E3284, 0x7808E0, "CBaseCondition", 0x2971A0, 0x2971EC, lambda at, b, text: [*several(at, 0x1C), *b(0x20), *several(at, 0x24, 0x28)]),
    "CGotoFarthestPathSideFromPlayer": (0x6E38AC, 0x77D688, "CGotoAction", 0x29A1AC, 0x29A418, lambda at, b, text: [
        *b(0x18), *several(at, 0x1C, 0x20, 0x24, 0x28), name(text, at + 0x2C), *b(0x30), *several(at, 0x34), name(text, at + 0x38), *several(at, 0x3C, 0x40, 0x44), *b(0x48)]),
    "CFollowInPathAction": (STAYS, 0x77D358, "CGotoAction", 0x283BB4, 0x2842CC, lambda at, b, text: [
        *several(at, 0x18), text(at + 0x1C), *several(at, 0x30), name(text, at + 0x34), *b(0x38), ai.theirs.paths[word(at + 0x40)], *several(at, 0x48, 0x4C, 0x50, 0x54), *b(0x58), *several(at, 0x5C, 0x60, 0x64, 0x68)]),
}
for its, (table, record, base, makes, declares, keeps) in KINDS.items():
    ai.TABLES[its], ai.VTABLES[its], ai.BY_HASH[guest.hash_of(its.encode())], ai.NAME_AT[record], ai.MORE[its] = (record, base, makes, declares), table, record, its, keeps
for at, its in {0x28A9A4: "went faster", 0x27D178: "turned to its target", 0x297714: "looked at its target", 0x29A6A0: "stopped at the far end"}.items():
    uc.hook_add(guest.UC_HOOK_CODE, lambda _uc, at, _size, its: found.update([its]), its, begin=at, end=at)
playing, FROM_NAMES = [""], ("bumped", "end", "frozen", "death", "push")
ai.NAMES.update(zip((0x707F4C, 0x708240, 0x708348, 0x708164, 0x708B3C, 0x708B78), (*FROM_NAMES, "relax")))


def on_screen():
    x, y = (100, 100) if ai.now["screen"] else random_off()
    uc.mem_write(guest.arg(2), struct.pack("<i", x))
    uc.mem_write(guest.arg(3), struct.pack("<i", y))
    return 1


def random_off():
    return ((-1, 5), (401, 5), (5, -1), (5, 241))[word(ai.theirs.hers + 0x70) >> 12 & 3]


def plays_part():
    if guest.arg(2):
        raise SystemExit("it asks in another way whether an action plays")
    return int(guest.said(guest.arg(1)) in playing[0])


for at, its in {0x1D9BD0: on_screen, 0x1D00A0: lambda: 400, 0x1D00AC: lambda: 240, 0x1BECA4: plays_part}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


class Original(crawl.Original):
    def do(self, what, *given):
        if what == "hears":                    # ours has no listener in the node that always says yes
            patrol.hears[:] = [each for each in patrol.hears if word(each - 0x6C) != STAYS]
        if what not in ("flies", "within"):
            return super().do(what, *given)
        said.clear()
        if what == "flies":                    # how it turns, how fast it is, whether its AI is ignored, and what plays
            turns, least, full, most_y, most_z, speed, factor, ignored, plays = given
            uc.mem_write(self.walks + 0xA4, bytes([turns]))
            guest.put(self.walks + 0xA8, least, full, most_y)
            guest.put(self.walks + 0xB8, most_z)
            guest.put(self.movement + 0x60, speed)
            guest.put(self.ai + 0x7F0, factor)
            uc.mem_write(self.ai + 0x21D, bytes([ignored]))
            playing[0] = plays
        else:                                  # an order: whether it is all, and what it says, each or not
            every, has_much, much, path, has_path, along, has_along, to_place, has_to, x, y, z, has_place = given
            guest.put(at := crawl.room(0x54), 0x6E4C38, 0, 0, 0, 0, much, has_much, 0, 0, 0, 3, self.by_name[path], has_path, 0, 0, along)
            uc.mem_write(at + 0x40, bytes([has_along, to_place, has_to]))
            guest.put(at + 0x44, x, y, z, has_place)
            guest.call(0x1E2360, self.navigation, at, every)
        return said + list(self.state()) + list(self.goes()) + sorted(self.kept())

    def goes(self):
        yield from super().goes()
        mode = word(self.navigation + 0x60)
        if mode and word(mode + 8) == 3:
            some = lambda at, has, show: show(at) if byte(mode + has) else "-"       # noqa: E731
            number = lambda at: f"{word(mode + at):x}"                                # noqa: E731
            yield " ".join(["within", some(0x78, 0x7C, number), some(0x90, 0x94, lambda at: self.paths[word(mode + at)]), some(0xA0, 0xA4, number), some(0xA5, 0xA6, lambda at: str(byte(mode + at))),
                            some(0xA8, 0xB4, lambda at: " ".join(map(number, (at, at + 4, at + 8))))])


STATUSES = ("Running", "Success", "Failed", "Success")
NUMBERS = ("fLeft", "fRight", "fCrazyTime", "fNowhere", "")
PLACES = ("vPlace", "vPlace", "InitialPos", "fNowhere", "")
ALONG = ("HorizontalOrientation", "VerticalOrientation", "HeuristicOrientation", "none")


def some_node(rng, depth=0):
    a = rng.choice
    some = lambda *each: [one for one in each if rng.random() < 0.6]                # noqa: E731
    number = lambda: a((0.0, 1.0, -1.0, 25.0, 150.0, 400.0, -60.0, nan))            # noqa: E731
    if depth < 2 and rng.random() < 0.25:
        return node(a(("CSequence", "CSelector")), [], *(some_node(rng, depth + 1) for _ in range(rng.randrange(1, 4))))
    kind = a((*KINDS, "CRotateToPlayer", "CSpeedModifierAction", "CFollowInPathAction", "CFollowInPathAction", "CFollowInPathAction", "CIsTargetUnderPathCondition", "CGotoFarthestPathSideFromPlayer"))
    found[kind] += 1
    if kind == "CFollowInPathAction" and rng.random() < 0.5:                        # stopped after a time, or by another node's end
        return node("CParallel", [], some_one(kind, rng, a, some, number), node("CWaitAction", [("fTime", a((0.03, 0.1)))]))
    return some_one(kind, rng, a, some, number)


def some_one(kind, rng, a, some, number):
    return node(kind, {
        "CSpeedModifierAction": lambda: some(("fSpeedModifier", a((0.5, 2.5, 0.0, nan)))),
        "CRotateToPlayer": lambda: some(("bKeepRunning", a((0, 1)))),
        "CIsTargetUnderPathCondition": lambda: some(("bNegate", a((0, 0, 1))), ("eReturnStatusSuccess", a(STATUSES)), ("eCheckDirection", a(("Below", "Above", "Both", "none"))), ("bDestinationInFrustum", a((0, 1))),
                                                    ("fXOffset", a((0.0, 50.0, number()))), ("fYOffset", a((0.0, 50.0, number())))),
        "CGotoFarthestPathSideFromPlayer": lambda: some(("bUpdateViewDirection", a((0, 1))), ("bLookToPlayer", a((0, 1))), ("fArriveDist", a((100.0, 300.0, number()))), ("vOffset", (number(), a((0.0, 30.0)), a((0.0, 5.0)))),
                                                        ("sOffset", a(PLACES)), ("fSpeed", number()), ("sSpeed", a(NUMBERS))),
        "CFollowInPathAction": lambda: some(("fTimeToChangePath", a((0.05, 0.0, 10.0, nan))), ("sPathType", "some"), ("fSpeedModifier", a((0.5, 2.5, 1.0, nan))), ("sAnimAction", "follow"), ("bGoToLastTargetPosWhenAbort", a((0, 1, 1))),
                                            ("fBrakeDistance", a((60.0, 200.0, 0.0, -1.0, nan))), ("eForceOrientation", a(ALONG))),
    }[kind]())


def requests(rng):
    a, u = rng.choice, rng.uniform
    number = lambda: a((0.0, 1.0, -1.0, 25.0, 150.0, 400.0, -60.0))                 # noqa: E731
    values = [each for each in (("fLeft", number()), ("fRight", number()), ("vPlace", (number(), 5, 6))) if rng.random() < 0.8]
    its = node("CParallel", [], *(some_node(rng) for _ in range(rng.randrange(1, 4))), *([node("CWaitAction", [("fTime", a((0.05, 0.1)))])] if rng.random() < 0.3 else []))
    tree = node("CRepeat", [("bWait", 1)], its)
    yield "new", 1, 0, 1, 1, bits(120), b"BTRE" + struct.pack("<II", 1, len(values)) + b"".join(each.encode() + b"\0" + ai.in_file(each[0], value) for each, value in values) + tree
    yield from (("start",), ("pre_begin_play",), ("nav_begins",), ("came",))
    paths, sent = {}, []
    for each in ("PATH_a", "PATH_b", "PATH_c")[:a((1, 2, 3))]:
        wide, high, x, y = a((0, 100, 400)), a((0, 100, 400)), u(-150, 150), u(-150, 150)
        paths[each] = [(x + u(-wide, wide), y + u(-high, high), a((0, 0, 5))) for _ in range(a((2, 2, 3, 4)))]
        if rng.random() < 0.5:
            paths[each].sort()
        sent += (each, 1, len(paths[each]), *(bits(one) for at in paths[each] for one in at))
    yield ("level", 1, rng.getrandbits(31), 1, len(paths), *sent)
    for each in paths:
        yield "calls", "AddPresetLogicPath", struct.pack("<f", 0) + each.encode() + b"\0"
    first = True
    for _ in range(8):
        path = paths[a(tuple(paths))]
        def beside():
            i, share, off = rng.randrange(len(path) - 1), a((0, 1, u(0, 1), u(0, 1), u(-0.5, 1.5))), a((0, 0, 20, 100, -100))
            return tuple(path[i][k] + share * (path[i + 1][k] - path[i][k]) + a((0, off)) for k in (0, 1))
        def over(x):
            return [p[1] + (q[1] - p[1]) * (x - p[0]) / (q[0] - p[0]) for each in paths.values() for p, q in zip(each, each[1:]) if p[0] != q[0] and min(p[0], q[0]) <= x <= max(p[0], q[0])]
        here = beside()
        for _ in range(3):
            there = beside()
            while True:                        # what no line begins in, nor ends beside
                wide, high = u(20, 200), u(10, 100)
                middle = (there[1] + a(over(there[0]) or [there[1]])) / 2 if rng.random() < 0.5 else u(-300, 300)     # between it and its path, or anywhere
                x, y = there[0] - wide / 2 + a((0, 0, u(-200, 200))), middle - high / 2
                if all(not (x - 1 < there[0] < x + wide + 1 and y - 1 < one < y + high + 1) for one in (there[1], *over(there[0]))):
                    break
            tags = [each for each, often in (("Refused", 0.1), ("Ignore_AI_Navigation", 0.05)) if rng.random() < often]
            yield ("there", 1, 1, 0, 1, 1, 1, a((0, 1)), 1, 1, 1, 0, *map(bits, (*here, 0, *there, a((0, 5)))), *tags)
            yield ("at", *map(bits, (*here, 0, a((math.pi / 2, -math.pi / 2, 0.0, 0.5)), 60, 0, 0, 0)))
            yield ("flies", a((0, 1, 1)), *map(bits, (a((0.0, 100.0)), a((150.0, 300.0, 100.0)), 0.5, a((0.25, nan)), a((0.0, 0.3, 1.0)), a((1.0, 2.5, nan)))), int(rng.random() < 0.15), a(("relax", "relax", "relax", *FROM_NAMES)))
            yield ("crawl", 1, 1, 0, 0, 0, 0, bits(-1.0), 0, 0, 0, 0, 0, 0, 0, 0, 0, bits(20), bits(80), bits(30), bits(100), *map(bits, (x, y, x + wide, y + high)), 0, 0, 0)
            if first:
                yield "step", bits(1 / 30)     # in which it comes to the state with the tree
                first = False
            if rng.random() < 0.3:             # an order, of which the first is whole and has a path
                mode = word(ai.theirs.navigation + 0x60)
                every = int(not (mode and word(mode + 8) == 3 and byte(mode + 0x94)) or rng.random() < 0.3)
                yield ("within", every, a((0, 1)), bits(a((0.0, 0.5, 1.0, nan))), a(tuple(paths)), 1 if every else a((0, 1)), a((0, 1, 2, 3)), a((0, 1)), a((0, 1)), a((0, 1)), *map(bits, (*beside(), a((0, 5)))), a((0, 1)))
                yield "goes", bits(1 / 30)
            for _ in range(2):
                yield "crawls", bits(a((1 / 30, 1 / 30, 1 / 60, nan)) if rng.random() < 0.1 else 1 / 30)
                yield "goes", bits(1 / 30)
                if rng.random() < 0.1:
                    yield "hears", a((1, 2, 6, 6))
            here = tuple(p + u(0, 1) * (q - p) for p, q in zip(here, beside()))


def main():
    rng = random.Random("within")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    ai.theirs, count = Original(), 0
    for _ in range(180):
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
                if each[:6] == "within":
                    found["within a path"] += 1
                    found["to a place"] += each.split()[4] == "1"
                elif each[:5] == "plays":
                    found[" ".join(each.split()[:2])] += 1
                elif each[:5] == "tasks":
                    found["goes on alone"] += " 3:" in each
            if wanted != got:
                pairs = [(a, b) for a, b in zip(wanted, got) if a != b] or [(wanted, got)]
                raise SystemExit(f"request {count}: {past[-6:]}\n  original {pairs[0][0]}\n  ours     {pairs[0][1]}" )
    cases = ("within a path", "to a place", "plays follow", "plays relax", "turned to its target", "looked at its target", "goes on alone", "a line met the wall")
    if min(found[each] for each in cases) < 20 or min(found[each] for each in KINDS) < 40:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{found[each]} {each}" for each in found))


if __name__ == "__main__":
    main()
