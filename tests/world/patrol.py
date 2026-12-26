#!/usr/bin/env python3
"""The nodes that turn a creature round, ours (CPatrolBlcPosAction, CWasImpacted, CTurnWhenImpacted and CCheckDamageAndTurnAction in src/game/behavior/behaviors.h) against the original's: the one
that has it go to and fro on its path along the ground (0x287FE4, 0x2876E0, 0x287E84, 0x287AFC,
0x288224, with 0x5A0714, 0x5A04F4, 0x5A5E88, 0x5A6194), and those that read when it was hit (0x27A6C0, 0x281240, 0x293BA0, with 0x5A6094, 0x29D1CC), in trees that are read from drawn files and run by the original's own code, as `ai` has it: alone, or beside a node that ends it after a time. The
paths, where the creature and its target are, how it looks, its values and how its movement's steps went are drawn, with NaNs. What the node keeps, the order that it gives, the AI's values, and
that it turns round are compared after each call, bit by bit.

Stood in for: what `ai` names, and that the movement turns round (0x2BC504), which here only says so. The tree runs by itself (0x27B414), as the AI's step doesn't know a target over the ground
(0x259580). Not in ours, and not in it: the angles of one with an interpolation part (0x5E2F40).
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ai  # noqa: E402
from ai import S0, bits, byte, guest, in_file, room, said, uc, word  # noqa: E402

KIND = "CPatrolBlcPosAction"
ai.TABLES[KIND] = (0x77D938, "CGotoAction", 0x2876A0, 0x287BC8)
ai.VTABLES[KIND] = 0x6E1D24
ai.BY_HASH[guest.hash_of(KIND.encode())] = 0x77D938
ai.NAME_AT[0x77D938] = KIND
ai.NAMES[0x708ECC] = "Turn"
for its, table, *row in (("CWasImpacted", 0x6E10A8, 0x77FFA0, "CBaseCondition", 0x27A5F4, 0x27A634), ("CTurnWhenImpacted", 0x6E18C8, 0x77E864, "CBaseAction", 0x2811F0, 0x281424),
                         ("CCheckDamageAndTurnAction", 0x6E2F74, 0x77E5A8, "CBaseAction", 0x293B24, 0x293EA4)):
    ai.TABLES[its], ai.VTABLES[its], ai.BY_HASH[guest.hash_of(its.encode())], ai.NAME_AT[row[0]] = tuple(row), table, row[0], its
TURNS = 0x2BC504
found, hears = collections.Counter(), []
nan = float("nan")


def turns():
    said.append("turns round")
    if "Can_Turn" not in ai.now["tags"]:
        return 0
    if "Turns" in ai.now["tags"]:
        ai.now["tags"].add("Turn")
    return 1


def tells():
    leaves()
    hears.append(guest.arg(1))
    return 0


def leaves():
    if guest.arg(1) in hears:
        hears.remove(guest.arg(1))
    return 0


for at, its in {TURNS: turns, 0x2B90FC: tells, 0x2BA5B8: leaves}.items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
uc.hook_del(guest.HOOKS.pop(0x1337E8))         # a node that is made gets its fields' defaults: the original's own
AT = {0x287854: "left by the place", 0x287904: "right by the place", 0x2878C8: "to it on the left", 0x287978: "to it on the right", 0x287A70: "came to the left end", 0x287ABC: "came to the right end",
      0x287E84: "ended", 0x287B80: "stopped", 0x287808: "looks to the right", 0x5A4B44: "asks a setting",
      0x27A7B0: "was hit from behind", 0x28139C: "turned by a hit at once", 0x28138C: "turned by a hit", 0x293C60: "goes by the time", 0x293DC8: "turns as it should", 0x293DFC: "damage from 0 again",
      0x293E1C: "turned for the damage at once"}
for each in AT:
    uc.hook_add(guest.UC_HOOK_CODE, lambda _uc, at, *_: found.update([AT[at]]), begin=each, end=each)


class Original(ai.Original):
    def new(self, *given):
        hears.clear()
        super().new(*given)
        guest.put(word(self.movement) + 0x118, TURNS)
        guest.put(word(self.movement) + 0x94, 0x5B26D4)
        guest.put(self.entity + 0x158, self.movement)

    def do(self, what, *given):
        if what not in ("ground", "thinks", "hears", "was_hit"):
            if what == "at":
                uc.mem_write(self.entity + 0x108, b"\0")
            return super().do(what, *given)
        said.clear()
        if what == "ground":
            reached, after, before, *place, closed, count = given[:8]
            uc.mem_write(self.ai + 0x2E, bytes([reached]))
            guest.put(self.ai + 0x2B8, after, before)
            guest.put(self.settings + 0xE0, *place)
            uc.mem_write(self.ai + 0x68, bytes([closed]))
            guest.put(self.ai + 0x4C, at := room(12 * count + 12), count, count)
            for i in range(count):
                guest.put(at + 12 * i, *given[8 + 2 * i:10 + 2 * i], 1)
        elif what == "thinks":
            uc.mem_write(self.settings + 0x99, b"\1")
            uc.reg_write(S0, given[0])
            if tree := word(self.machine()[1][1] + 0x38):
                guest.call(0x27B414, tree)
            uc.mem_write(self.settings + 0x99, b"\0")
            said.append(f"looks {word(self.entity + 0xA8):x} {byte(self.entity + 0x108)}")
        elif what == "was_hit":
            guest.put(self.ai + 0x1AC, given[0])
            guest.put(self.ai + 0x30, given[1])
        else:
            said.append(f"told {len(hears)}")
            for each in list(hears):
                guest.call(word(each + 8), word(each + 4), given[0])
        return said + list(self.state()) + list(self.goes()) + sorted(self.kept())


NAMES = ("fLeft", "fRight", "vPlace", "vCrazyFXPositionOffset", "fNowhere", "fCrazyTime", "sText")


def node(kind, fields, *below):
    return (struct.pack("<II", guest.hash_of(kind.encode()), len(fields)) + b"".join(struct.pack("<I", guest.hash_of(name.encode())) + in_file(name[0], value) for name, value in fields)
            + struct.pack("<I", len(below)) + b"".join(below))


def requests(rng):
    a = rng.choice
    number = lambda: a((0.0, 25.0, 175.0, 400.0, -1.0, -60.0, nan))           # noqa: E731
    fields = [each for each in (("bUpdateViewDirection", a((0, 1))), ("vLeftOffset", (number(), 1, 2)), ("sLeftOffset", a(("vPlace", "vCrazyFXPositionOffset", *NAMES))), ("vRightOffset", (number(), 0, 3)),
                                ("sRightOffset", a(("vPlace", "vCrazyFXPositionOffset", *NAMES))), ("fLeftPathOffset", number()), ("sLeftPathOffset", a(("fLeft", *NAMES))), ("fRightPathOffset", number()),
                                ("sRightPathOffset", a(("fRight", *NAMES)))) if rng.random() < 0.5]
    values = [each for each in (("fLeft", number()), ("fRight", number()), ("vPlace", (number(), 5, 6)), ("sText", "some"), ("fCrazyTime", 30.0)) if rng.random() < 0.7]
    patrols = node(KIND, fields)
    hit = rng.random() < 0.6
    if hit:
        seconds, some = (lambda: a((0.5, 0.5, 1.0, 5.0, 0.0, nan))), lambda *each: [one for one in each if rng.random() < 0.7]     # noqa: E731
        its = a((*[node("CCheckDamageAndTurnAction", some(("fDamage", a((0.0, 25.0))), ("fTimeToTurn", seconds()))) for _ in range(2)], node("CSequence", [], node("CWasImpacted", some(("fTime", seconds()), ("bCheckTargetInTheBack", a((0, 1, 1))))), node("CWaitAction", [("fTime", 0.05)])), node("CTurnWhenImpacted", some(("fTimeSinceLastImpact", seconds()))),
                 node("CCheckDamageAndTurnAction", some(("fDamage", number()), ("sDamage", a(("fEnough", "fCrazyTime", "", "fNowhere"))), ("fTimeToTurn", seconds()), ("sTimeToTurn", a(("fCrazyTime", "", "fNowhere")))))))
        patrols = node("CRepeat", [("bWait", 1)], its)
        values += some(("fEnough", number()), ("bDamaged", a((0, 1, 1))), ("fAccumulatedDamage", number()))
    if not hit and rng.random() < 0.4:
        patrols = node("CRepeat", [("bWait", a((0, 1)))], node("CParallel", [], *sorted((patrols, node("CWaitAction", [("fTime", a((0.05, 0.2)))])), key=lambda _: rng.random())))
    yield "new", 1, 0, 1, 1, bits(120), b"BTRE" + struct.pack("<II", 1, len(values)) + b"".join(name.encode() + b"\0" + in_file(name[0], value) for name, value in values) + patrols
    yield from (("start",), ("pre_begin_play",), ("nav_begins",))
    if rng.random() < 0.9:
        yield ("came",)

    def ground():
        left, count = rng.uniform(-300, 100), a((0, 1, 2, 2, 3, 4))
        points = [(left + i * rng.uniform(50, 300), rng.uniform(-20, 20)) for i in range(count)]
        ends = [each[0] for each in points] or [0.0]
        if points and rng.random() < 0.04:
            points[a((0, -1))] = (nan, 0)
        yield ("ground", a((0, 1, 1)), *(bits(number()) for _ in range(5)), int(count > 1 and rng.random() < 0.15), count, *(bits(each) for point in points for each in point))
        return ends

    def there(ends):
        x, hers = (a((*ends, nan if rng.random() < 0.1 else 0.0, rng.uniform(ends[0] - 80, ends[-1] + 80), rng.uniform(ends[0] - 80, ends[-1] + 80), rng.uniform(ends[0] - 80, ends[-1] + 80))) for _ in range(2))
        tags = [each for each, often in (("Turn", 0.1), ("Ignore_AI_Navigation", 0.15), ("Ignore_Rotation", 0.1), ("Can_Turn", 0.6), ("Turns", 0.6)) if rng.random() < often]
        yield ("there", 1, 1, 0, int(hit or rng.random() < 0.95), 1, 1, 1, 1, 1, 1, 0, *map(bits, (x, a((0, 7)), 0, hers, a((0, -9)), 1)), *tags)
        yield ("at", *map(bits, (x, a((0, 7)), 0, a((1.5707964, -1.5707964, 1.5707964, -1.5707964, 0.4, -0.4, 1.5, -1.5, 0.0, -0.0, nan, -nan)), 60, 0, 0, 0)))
    ends = yield from ground()
    yield from there(ends)
    yield "step", bits(1 / 30)                             # in which it comes to the state with the tree
    for _ in range(16):
        if rng.random() < 0.1:
            ends = yield from ground()
        if rng.random() < 0.7:
            yield from there(ends)
        if hit:
            yield "was_hit", bits(a((-1.0, 0.0, 0.3, 0.3, 0.7, 3.0, nan))), bits(a((0.0, 0.3, 0.7, 30.0, 40.0, nan)))
        yield "thinks", bits(1 / 30)
        if rng.random() < 0.6:
            yield "hears", a((1, 2, 3, 6, 6, 6))
    if rng.random() < 0.3:
        yield ("turned_off",)


def main():
    rng = random.Random("patrol")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    ai.theirs, count = Original(), 0
    for _ in range(1500):
        for line in requests(rng):
            wanted, got = ai.theirs.do(*line), []
            print(*(each if isinstance(each, str) else each.hex() if isinstance(each, bytes) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
            while (its := ours.stdout.readline()) not in (".\n", ""):
                got.append(its.rstrip("\n"))
            got = [each for each in got if each[:4] != "kept"] + sorted(each for each in got if each[:4] == "kept")
            count += 1
            found[line[0]] += 1
            found["turns round"] += "turns round" in wanted
            found["told"] += "told 1" in wanted
            if wanted != got:
                raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    for case in (*AT.values(), "turns round", "told", "thinks"):
        if found[case] < 100:
            raise SystemExit(f"hardly any case of {case}: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{found[case]} {case}" for case in ("thinks", *AT.values(), "turns round", "told")))


if __name__ == "__main__":
    main()
