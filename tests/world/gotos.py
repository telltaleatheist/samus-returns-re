#!/usr/bin/env python3
"""The nodes that a creature on walls and a chute leech have besides those of `crawl`, ours (src/game/behavior/goto_behaviors.h, value_behaviors.h, path_behaviors.h, CSetElectrifiedEndAnimAction in behaviors.h) against
the original's: going to its target (0x280A74, 0x2802C8, 0x280958), to its spawn point (0x28B83C, 0x28B4A4, 0x28B7A0) and to a place that a value has (0x27FFCC, 0x27F9A4, 0x27FE98), what they ask (0x27E630, 0x29B61C, 0x291270, 0x28BA44, 0x288408,
0x28BB78 with 0x5A5578, 0x2919D8, 0x297A84), doing nothing (0x27D38C, 0x27D308), and what they store, count and play (0x28C198, 0x2902F0, 0x279AB0, 0x2799E4, 0x282E74, 0x298068), in trees that are read from drawn files and run by the original's own code. The
paths and places are drawn as in `crawl`; besides them which lines of the path are blocks, how wide the two are, and the times that the AI keeps.

Stood in for: what `crawl` names. Not in it: a node that waits for the end of its action, which `frozen` has. The target has the creature's own parts, so that a home at another's place has a path to look at.
Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import crawl  # noqa: E402
from crawl import ai, bits, byte, found, guest, name, nan, node, said, uc, word  # noqa: E402

real = lambda each: struct.unpack("<f", struct.pack("<I", each))[0]              # noqa: E731
several = lambda at, *all: [f"{word(at + each):x}" for each in all]             # noqa: E731
KINDS = {
    "CGotoTargetAction": (0x6E17BC, 0x77D8AC, "CGotoAction", 0x280288, 0x2805CC, lambda at, b, text: [
        *b(0x18), *several(at, 0x1C, 0x20, 0x24), name(text, at + 0x28), *b(0x2C, 0x2D), *several(at, 0x30, 0x34), *b(0x38, 0x39), *several(at, 0x3C), *b(0x40), *several(at, *range(0x44, 0x68, 4))]),
    "CGotoSpawnPointAction": (0x6E20F8, 0x77D820, "CGotoAction", 0x28B418, 0x28B6B4, lambda at, b, text: [*b(0x18, 0x19), *several(at, 0x1C, 0x20), *b(0x24), *several(at, 0x28, 0x2C, 0x30)]),
    "CGotoBlcPosAction": (0x6E1768, 0x77D57C, "CGotoAction", 0x27F964, 0x27FC80, lambda at, b, text: [
        *b(0x18), name(text, at + 0x1C), *several(at, 0x20, 0x24, 0x28, 0x2C), name(text, at + 0x30), *b(0x34), *several(at, 0x38), name(text, at + 0x3C), *b(0x40)]),
    "CLogAction": (0x6E0D9C, 0x77DBF4, "CBaseAction", 0x279988, 0x279A28, lambda at, b, text: [str(ai.signed(at + 0x18)), text(at + 0x1C), str(word(at + 0x30))]),
    "CRandomCondition": (0x6E1600, 0x77F398, "CBaseCondition", 0x27E550, 0x27E5B4, lambda at, b, text: [*several(at, 0x1C), name(text, at + 0x20)]),
    "CElectrifiedTimeLeftLessEqualsThan": (0x6E3C24, 0x77FF14, "CBaseCondition", 0x29B554, 0x29B5A0, lambda at, b, text: [*several(at, 0x1C), name(text, at + 0x20)]),
    "CIsNavPathRegenerated": (0x6E214C, 0x77FDFC, "CBaseCondition", 0x28B9D0, 0x28BA10, lambda at, b, text: several(at, 0x1C)),
    "CIsNewHomeEstablished": (0x6E21A8, 0x77F7F8, "CBaseCondition", 0x28BA98, 0x28BAF4, lambda at, b, text: [name(text, at + 0x1C), name(text, at + 0x20)]),
    "CPosOnPathCondition": (0x6E1D78, 0x77F30C, "CBaseCondition", 0x2882C8, 0x288328, lambda at, b, text: [name(text, at + 0x1C), *several(at, 0x20)]),
    "CSetElectrifiedEndAnimAction": (0x6E3440, 0x77C900, "CSetEndAnimAction", 0x298004, 0x29808C, lambda at, b, text: b(0x18, 0x19, 0x1A, 0x1B, 0x1C)),
    "CStoreBoolInBlcAction": (0x6E2258, 0x77CD54, "CBaseAction", 0x28C13C, 0x28C1B8, lambda at, b, text: [name(text, at + 0x18), *b(0x1C)]),
    "CStoreStringInBlcAction": (0x6E2994, 0x77CF84, "CBaseAction", 0x290290, 0x290310, lambda at, b, text: [name(text, at + 0x18), text(at + 0x1C)]),
    "CDebugAttackAction": (0x6E1A18, 0x77CB24, "CBaseAction", 0x282E20, 0x282E84, lambda at, b, text: [text(at + 0x18)]),
    "CTargetDistanceCondition": (0x6E2E18, 0x780A84, "CBaseCondition", 0x29176C, 0x2917FC, lambda at, b, text: [*several(at, 0x1C), name(text, at + 0x20), *several(at, 0x24, 0x28, 0x2C), *b(0x30, 0x31, 0x32)]),
    "CTargetDistanceBoxCondition": (0x6E32E0, 0x7809F8, "CBaseCondition", 0x2977F8, 0x29789C, lambda at, b, text: [*several(at, 0x1C), name(text, at + 0x20), *several(at, 0x24), name(text, at + 0x28),
                                                                                                                *several(at, 0x2C, 0x30, 0x34), name(text, at + 0x38), *b(0x3C)]),
    "CDoNothingAction": (0x6E14A0, 0x77D09C, "CBaseAction", 0x27D2B4, 0x27D324, lambda at, b, text: b(0x18, 0x19, 0x1A)),
    "CIsTargetOnLeftCondition": (0x6E2CB0, 0x78073C, "CBaseCondition", 0x29122C, 0x29126C, lambda at, b, text: []),
    "CSetRotationAction": (0x6E1AC8, 0x77DF24, "CBaseAction", 0x283018, 0x283154, lambda at, b, text: []),
}
for its, (table, record, base, makes, declares, keeps) in KINDS.items():
    ai.TABLES[its], ai.VTABLES[its], ai.BY_HASH[guest.hash_of(its.encode())], ai.NAME_AT[record], ai.MORE[its] = (record, base, makes, declares), table, record, its, keeps
ai.NAMES[0x712B74] = "Allow Electrified End"
for at, its in {0x280420: "went to its target", 0x28B7A0: "stands at its spawn point", 0x5A58D4: "no new home", 0x5A58BC: "a new home", 0x297B80: "right of a box's left", 0x297B90: "within its width", 0x297BA0: "above its bottom"}.items():
    uc.hook_add(guest.UC_HOOK_CODE, lambda _uc, at, _size, its: found.update([its]), its, begin=at, end=at)
uc.hook_add(guest.UC_HOOK_CODE, lambda *_: found.update(["in it" if uc.reg_read(guest.R[0]) else "not in it"]), begin=0x297BB8, end=0x297BB8)


class Original(crawl.Original):
    def do(self, what, *given):
        if what not in ("lately", "speed"):
            return super().do(what, *given)
        said.clear()
        if what == "lately":
            seed, since, left, wide, hers, blocks, has_point, *point = given
            guest.call(0x101000 | 1, seed)
            guest.put(self.ai + 0x1B8, since)
            guest.put(self.ai + 0x2D4, left)
            guest.put(self.entity + 0xC0, wide)
            guest.put(self.hers + 0xC0, hers)
            first, count = guest.words(self.ai + 0x4C, 2)
            for i in range(count):
                guest.put(first + 12 * i + 8, 1 + (blocks >> i & 1))
            half, high = crawl.now["boxes"][self.shapes[0]]
            guest.put(word(self.movement + 0x1BC) + 0x78, *map(bits, (-half, 0, half, high)))
            life, handle, its, maker = (ai.room(0x80) for _ in range(4))
            guest.put(life + 0x30, handle)
            guest.put(handle + 8, its)
            guest.put(its + 8, maker)
            guest.put(maker + 0x70, *point, 0)
            guest.put(self.entity + 0x138, life if has_point else 0)
            guest.new_name(self.settings + 0xD4, b"ends")
            guest.put(self.hers + 0x16C, self.ai)
            guest.put(self.hers + 0x158, self.movement)
        else:
            said.append(f"speed {word(self.ai + 0x7F0):x} turned {' '.join(f'{each:x}' for each in guest.words(self.entity + 0xA4, 3))}")
        return said + list(self.state()) + list(self.goes()) + sorted(self.kept())


STATUSES = ("Running", "Success", "Failed", "Success")
NUMBERS = ("fLeft", "fRight", "fCrazyTime", "fNowhere", "")
PLACES = ("vPlace", "vPlace", "vPlace", "InitialPos", "fNowhere", "")


def some_node(rng, depth=0):
    a = rng.choice
    some = lambda *each: [one for one in each if rng.random() < 0.6]                # noqa: E731
    asks = lambda: some(("bNegate", a((0, 0, 1))), ("eReturnStatusSuccess", a(STATUSES))) if rng.random() < 0.4 else []     # noqa: E731
    number = lambda: a((0.0, 1.0, -1.0, 25.0, 150.0, 400.0, -60.0, nan))            # noqa: E731
    place = lambda: (a((0.0, 0.005, 60.0, 200.0, -200.0, number())), a((0.0, 0.0, 0.0, 30.0, number())), a((0.0, 0.0, 5.0)))     # noqa: E731
    if depth < 2 and rng.random() < 0.3:
        return node(a(("CSequence", "CSelector")), [], *(some_node(rng, depth + 1) for _ in range(rng.randrange(1, 4))))
    fields = {
        "CGotoTargetAction": lambda: some(("vOffset", place()), ("sOffset", a(PLACES)), ("bClampOffset", a((0, 1))), ("bUpdateViewDirection", a((0, 1))), ("bLockXPos", a((0, 0, 1))), ("bLockYPos", a((0, 1))),
                                          ("eReturnStatusOnDestinationReached", a(STATUSES)), ("fMaxDestinationDistance", a((60.0, 300.0, number()))), ("fMinDestinationDistance", a((20.0, 100.0, number()))),
                                          ("fSpeedModifier", a((0.5, 2.0)))),
        "CGotoSpawnPointAction": lambda: some(("bUpdateViewDirection", a((0, 1))), ("eReturnStatusOnDestinationReached", a(STATUSES))),
        "CGotoBlcPosAction": lambda: [("sPropName", a(PLACES))] + some(("bUpdateViewDirection", a((0, 1))), ("bLookToPlayer", a((0, 1))), ("fArriveDist", a((100.0, 300.0, number()))), ("vOffset", place()), ("sOffset", a(PLACES)),
                                                                       ("fSpeed", number()), ("sSpeed", a(NUMBERS))),
        "CLogAction": lambda: some(("iCount", a((-1, 0, 1, 2, 3))), ("sText", "some")),
        "CRandomCondition": lambda: asks() + some(("fValue", a((0.0, 0.3, 0.5, 1.0, nan))), ("sValue", a(NUMBERS))),
        "CElectrifiedTimeLeftLessEqualsThan": lambda: asks() + some(("fTime", a((0.0, 0.5, 3.0, nan))), ("sTime", a(NUMBERS))),
        "CIsNavPathRegenerated": lambda: asks() + some(("fTime", a((0.0, 0.5, 3.0, nan)))),
        "CIsNewHomeEstablished": lambda: asks() + [("sPropName", a(("vPlace", "InitialPos")))] + some(("sEntityNameBlc", a(("sText", "sText", "fNowhere", "")))),
        "CPosOnPathCondition": lambda: asks() + [("sTargetName", a(PLACES))] + some(("fMaxDist", number())),
        "CSetElectrifiedEndAnimAction": lambda: some(("bForce", a((0, 1)))),
        "CStoreBoolInBlcAction": lambda: [("sPropName", a(("bYes", "bDamaged")))] + some(("bValue", a((0, 1)))),
        "CStoreStringInBlcAction": lambda: [("sPropName", a(("sText", "sNew")))] + some(("sValue", a(("some", "other", "")))),
        "CDebugAttackAction": lambda: some(("sAttack", "some")),
        "CIsTargetOnLeftCondition": asks,
        "CSetRotationAction": lambda: some(*((name, a((0, 1))) for name in ("bSetX", "bSetY", "bSetZ")), *((name, a((-1.57, 0.5, nan))) for name in ("fXValue", "fYValue", "fZValue"))),
        "CDoNothingAction": lambda: some(("bWait", a((0, 1))), ("bWaitForever", a((0, 0, 1)))),
        "CTargetDistanceBoxCondition": lambda: asks() + [("fWidth", a((300.0, 900.0, 3000.0, number()))), ("fHeight", a((300.0, 900.0, 3000.0, number())))] + some(("vOffset", place()), ("sWidth", a(NUMBERS))) + ([] if rng.random() < 0.6 else some(("sHeight", a(NUMBERS)),
                                                             ("sOffset", a(PLACES)))) + some(("eMode", a(("IN", "OUT")))),
        "CTargetDistanceCondition": lambda: asks() + some(("fDistance", number()), ("sDistance", a(NUMBERS)), ("vOffset", place()), ("eCompareOperator", a(("<", "<=", "==", ">=", ">"))),
                                                          ("eMode", a(("ALL", "UP", "DOWN", "LEFT", "RIGHT"))), ("eAxis", a(("BOTH", "X", "Y")))),
    }
    kind = a((*KINDS, "CGotoTargetAction", "CGotoTargetAction", "CGotoSpawnPointAction", "CGotoBlcPosAction", "CGotoBlcPosAction", "CIsNewHomeEstablished", "CPosOnPathCondition"))
    found[kind] += 1
    return node(kind, fields[kind]())


def requests(rng):
    a = rng.choice
    crawl.some_node = some_node
    stands = None
    for line in crawl.requests(rng):
        if line[0] in ("asks", "side"):
            continue
        if line[0] == "at":
            stands = line
        elif line[0] == "crawls" and rng.random() < 0.3:   # it has moved
            stands = ("at", bits(real(stands[1]) + a((5.0, 40.0, -40.0, 150.0, -150.0))), *stands[2:])
            yield stands
        yield (*line, "Allow_Electrified_End") if line[0] == "there" and rng.random() < 0.6 else line
        if line[0] == "crawl":
            blocks = rng.getrandbits(8) if rng.random() < 0.2 else 0
            yield "lately", rng.randrange(1, 1 << 31), *(bits(each) for each in (a((-1.0, 0.0, 0.3, 2.0, nan)), a((0.0, 0.3, 2.0, nan)), a((0.0, 30.0, 80.0)), a((40.0, 40.0, nan)))), blocks, int(rng.random() < 0.9), bits(real(stands[1]) + a((0.0, 5.0, 60.0, -60.0, 300.0))), bits(real(stands[2]) + a((0.0, 0.0, 50.0)))
        elif line[0] == "crawls":
            yield ("speed",)


def main():
    rng = random.Random("gotos")
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    ai.theirs, count = Original(), 0
    for _ in range(400):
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
                if each[:5] in ("plays", "speed"):
                    found["plays" if each[0] == "p" else "at its speed" if each.startswith("speed 3f800000 ") else "at another speed"] += 1
            if wanted != got:
                pairs = [(a, b) for a, b in zip(wanted, got) if a != b] or [(wanted, got)]
                raise SystemExit(f"request {count}: {past[-3:]}\n  original {pairs[0][0]}\n  ours     {pairs[0][1]}")
    cases = ("right of a box's left", "within its width", "above its bottom", "in it", "not in it", "went to its target", "stands at its spawn point", "no new home", "a new home", "at its speed", "at another speed", "plays")
    if min(found[each] for each in cases) < 20 or min(found[each] for each in KINDS) < 40:
        raise SystemExit(f"hardly any of something: {found}")
    print(f"{count} requests alike: " + ", ".join(f"{found[each]} {each}" for each in cases))


if __name__ == "__main__":
    main()
