#!/usr/bin/env python3
"""The burst of a glowfly itself, ours (src/game/world/glowfly_ai.cpp) against the original's (0x3670EC): the wave it sends, with its damage (0x5C4DA8) and how far it runs, and the light where its bomb
is, with and without a model, a light and a joint of that name; how that light grows and when it goes out (0x367DB0), and that it goes as the glowfly is put away (0x367944). Then what it begins with: its settings
(0x36802C), its light (0x368000) and, of the one of the puzzle, which of its two holes are there and where (0x3D8CC4).

Stood in for: what `glowfly` names, a number by its name (0x3D2264), who takes the wave (0x36F4A0, which `shock_wave` has), the joint (0x1BD000), the light's file and what the light is told, and what every AI does as it
takes its settings, begins and is put away (0x25C2B4, 0x25C1AC, 0x256BD8). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import glowfly  # noqa: E402
from branches import Branches  # noqa: E402
from glowfly import S0, STEP, bits, byte, guest, now, out, room, uc, word  # noqa: E402

BURST, DAMAGE, AWAY, BEGIN = 0x3670EC, 0x5C4DA8, 0x367944, 0x3D8CC4
HOLES = {b"sBurrowName": 0, b"sBurrowName_B": 1}
SLOTS = {at: guest.RETURN + 0xA00 + at for at in (8, 0x10, 0x1C, 0x20, 0x2C, 0x4C, 0x50)}
MADE = ((0x3671B8, 0x3671D4), (0x3672D4, 0x3672E4), (0x3672EC, 0x36730C), (0x367340, 0x367350), (0x367354, 0x367374), (0x3673A0, 0x3673C0), (0x367400, 0x367610), (0x367614, 0x367694), (0x367764, 0x3677A0), (0x367968, 0x367980), (0x367EA0, 0x367EB8))
NEVER = {(0x3671F0, 0x367250): "the table of the pools, which the game looks up everywhere", (0x367294, 0x3672A0): "the name of its file is no empty one", **{each: "the makers of what all share, and counts of names" for each in MADE}}
found = collections.Counter()
told, state = {}, {}


def real(i):
    return uc.reg_read(S0 + i)


def wave():
    at, x = guest.arg(0), lambda *all: " ".join(f"{word(at + each):x}" for each in all)     # noqa: E731
    out.append(f"wave '{guest.said(at + 0xD8)}' {x(8)} all {byte(at + 0x80)} side {word(at + 0x84)} at {x(0x8C, 0x90, 0x94)} {byte(at + 0x98)} {x(0x9C, 0xA0, 0xA4, 0xA8, 0xAC)} effect '{guest.said(at + 0xB8)}' "
               f"{x(0xEC, 0xF0, 0xF4, 0xF8)} from {word(at + 0xD0)} aeion {byte(at + 0xDC)} off {byte(at + 0xE4)}")
    return 0


def joint():
    if state["joint"] and guest.said(guest.arg(1)) == "C01_Bomb_Ch":
        guest.put(guest.arg(2), *state["joint"])
    return 0


def damage():
    uc.reg_write(S0, state["damage"] if guest.text_at(guest.arg(0)) == b"fDamageRidleyTailPricksAdvancedShockwave" else 0)
    return 0


def size():
    for i, each in enumerate(told["size"]):
        uc.reg_write(S0 + i, each)
    return 0


def section():
    return state["section"]


def puts(what, value):
    told[what] = value()
    return 0


def taken():
    return state["light"]


STANDS = {0x36F4A0: wave, 0x1BD000: joint, 0x3D2264: damage, 0x1D7510: taken, 0x19E928: lambda: 0, 0x16C8BC: lambda: 0, 0x16C864: lambda: 0, 0x19B1B4: lambda: 0, 0x1B28A0: lambda: 0, 0x1BD478: lambda: 0, 0x1B2828: lambda: 0,
          0x1B2950: lambda: 0, 0x1D0200: lambda: guest.arg(0), 0x1D019C: lambda: 0, 0x1B28E8: lambda: 0, 0x20EE90: lambda: 0, 0x1912A8: lambda: guest.arg(0), 0x256BD8: lambda: 0, 0x25C1AC: lambda: 0, 0x25C2B4: lambda: 77,
          0x142AA4: lambda: out.append(f"given back {int(guest.arg(1) == state['held'])}") or 0, 0x1C5428: section,
          0x1D1240: guest.seek_to, 0x1D1318: lambda: uc.mem_write(guest.arg(1), guest.kept[guest.seek] + b"\0") or 0,
          0x1C5E0C: lambda: state["entities"].get(guest.said(guest.arg(1)), 0),
          SLOTS[8]: lambda: puts("at", lambda: guest.words(guest.arg(1), 3)), SLOTS[0x10]: lambda: puts("size", lambda: guest.words(guest.arg(1), 3)), SLOTS[0x1C]: size,
          SLOTS[0x20]: lambda: puts("on", lambda: guest.arg(1)), SLOTS[0x2C]: lambda: puts("shown", lambda: guest.arg(1)), SLOTS[0x4C]: lambda: puts("with scene", lambda: guest.arg(1)),
          SLOTS[0x50]: lambda: puts("speed", lambda: real(0))}


def stand(stands):
    for each, its in stands.items():
        if each in guest.HOOKS:
            uc.hook_del(guest.HOOKS.pop(each))
        guest.CALLED[each] = its
        guest.HOOKS[each] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=each, end=each)


class Original(glowfly.Original):
    def __init__(self):
        super().__init__()
        uc.hook_del(guest.HOOKS.pop(BURST))
        stand(STANDS)
        for at, text in ((0x708D18, b"shockwave"), (0x72DADC, b"C01_Bomb_Ch"), (0x72E08C, b"sBurrowName"), (0x72E090, b"sBurrowName_B"), (0x718D20, b"Params"), (0x72DAE4, b"light")):
            guest.new_name(at, text)
        self.light, slots = room(0x1D8), room(0x100)
        guest.put(self.light, slots)
        for at, its in SLOTS.items():
            guest.put(slots + at, its)
        state["held"] = self.light
        pools, pool = room(0x80), room(0x20)
        guest.put(0x76F218, pools)
        guest.put(pools + 0x6C, buckets := room(4), 1, 1)
        guest.put(buckets, pool)
        guest.put(pool, word(word(0x72DAE4) + 0x10), room(0x24))
        for at in (0x76F2D8, 0x76F360):
            guest.put(at, its := room(0x220))
            guest.put(its + 0x210, room(0x40))
        for at in (0x760C78, 0x760C7C):
            guest.new_name(at, b"textures/")
        guest.put(self.settings + 0x140, 0)

    def lights(self):
        at = self.ai
        its = "" if not told else f" at {' '.join(f'{x:x}' for x in told['at'])} size {' '.join(f'{x:x}' for x in told['size'])} on {told['on']} {told['shown']} by {told['with scene']} {told['speed']:x}"
        return f"light {int(word(at + 0x930) != 0)} {word(at + 0x92C):x} {word(at + 0x934):x}{its}"

    def do(self, what, *given):
        ai, entity, its = self.ai, self.entity, self.settings
        if what == "settings":
            guest.put(its + 0x124, given[0])
            guest.put(ai + 0x818, 0)
            guest.put(self.explode + 0xC, 0)
            guest.call(0x36802C, ai)
            out.append(f"grows {word(ai + 0x928):x} attacks {word(ai + 0x818)} {int(word(ai + 0x81C) == self.explode)} its {int(word(self.explode + 0xC) == self.explode_so)} {uc.reg_read(guest.R[0]) == 77:d}")
        elif what == "burst":
            radius, how, state["damage"], drift, *places = given
            told.clear()
            state["light"], state["joint"] = self.light if how & 1 else 0, places[3:] if how & 2 else None
            guest.put(its + 0x124, radius)
            guest.put(its + 0x140, self.letters("fDamageRidleyTailPricksAdvancedShockwave") if how & 8 else 0)
            guest.put(entity + 0x160, self.moves if how & 4 else 0)
            guest.put(entity + 0x11C, drift)
            for at, each in zip((0x70, 0x80, 0x90), places):
                guest.put(entity + at, each)
            guest.put(ai + 0x92C, 7, 0, 9)
            uc.mem_write(ai + 0x8E0, b"\0")
            guest.call(BURST, ai)
            out.append(f"bursts {byte(ai + 0x8E0)} {self.lights() if how & 1 else int(word(ai + 0x930) != 0)}")
        elif what == "light":
            how, size_, grows, left, delta = given
            told.update(at=(bits(1000.0),) * 3, size=(bits(1.0),) * 3, on=1, shown=1, speed=0)
            told["with scene"] = 1
            guest.put(ai + 0x928, grows, size_, self.light if how & 1 else 0, left)
            guest.put(entity + 0x194, self.moves if how & 2 else 0)
            guest.put(entity + 0x12C, self.life2)
            uc.mem_write(self.life2 + 0x51, b"\2")       # dead: its touch is no matter here
            uc.reg_write(S0, delta)
            guest.call(STEP, ai)
            if not how & 1:
                told.clear()
            out.append(self.lights())
            guest.put(ai + 0x930, 0)
        elif what == "away":
            guest.put(ai + 0x930, self.light if given[0] else 0)
            guest.call(AWAY, ai)
            out.append(f"light {word(ai + 0x930)}")
        elif what == "begin":
            how, *places = given
            self.values, state["entities"] = {}, {}
            entries = [word(word(guest.new_name(room(4), b"other")) + 0x10), 0, 0x66] * (how >> 8 & 1)
            guest.kept[:] = b"hole0", b"hole1"
            for i, name in enumerate(HOLES):
                hole = how >> 4 * i & 15                 # 1: a value of that name, 2: it is a text, 4: that is there
                if hole & 1:
                    entries += [word(word(guest.new_name(room(4), name)) + 0x10), i, 0x73 if hole & 2 else 0x66]
                if hole & 4:
                    state["entities"][f"hole{i}"] = there = room(0x1C8)
                    for at, each in zip((0x70, 0x80, 0x90), places[3 * i:]):
                        guest.put(there + at, each)
            guest.put(list_ := room(0x40), *entries)
            state["section"] = guest.SECTION if entries or how >> 9 else 0
            guest.put(guest.SECTION + 4, list_, len(entries) // 3)
            for at in (0x97C, 0x98C):
                guest.put(ai + at, 0, 0, 0)
            guest.put(ai + 0x92C, 5, 0, 5)
            guest.call(BEGIN, ai)
            out.append(f"begins {word(ai + 0x92C):x} {word(ai + 0x934):x} at {' '.join(f'{x:x}' for x in guest.words(ai + 0x97C, 3))} second {byte(ai + 0x988)}"
                       + (f" at {' '.join(f'{x:x}' for x in guest.words(ai + 0x98C, 3))}" if byte(ai + 0x988) else ""))
        done = out[:]
        out.clear()
        return done


def requests(rng):
    a = rng.choice
    number = lambda *of: bits(a((*of, rng.uniform(-900, 900))))      # noqa: E731
    place = lambda: [number(0.0, 1e-3) for _ in range(3)]      # noqa: E731
    for _ in range(1500):
        yield "settings", bits(a((500.0, 0.0, 144.0, math.nan, rng.uniform(0, 2000))))
        yield "burst", bits(a((500.0, 0.0, rng.uniform(0, 900)))), rng.randrange(16), bits(a((0.0, 50.0, rng.uniform(0, 90)))), bits(a((1.0, 1.0, 0.5, 0.99999994, 0.0, 2.0))), *place(), *place()
        yield "light", a((3, 3, 3, 1, 0, 2)), bits(a((0.0, 0.4, 3.0))), bits(a((3.4722, 1.0, 0.0))), bits(a((-1.0, 0.0, -0.0, 0.19, 1 / 30, 0.02, 1 / 60, math.nan, -0.001))), bits(a((1 / 30, 1 / 60, 0.0)))
        yield "away", a((0, 1))
        yield "light", 1, 0, 0, bits(1.0), 0
        yield "begin", a((7, 7, 7, 3, 5, 6, 0)) | a((7, 7, 7, 3, 5, 6, 0)) << 4 | a((0, 0, 0x100, 0x200)), *place(), *place()


def main():
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    theirs = Original()
    ways = Branches(uc, (BURST, BURST + 1772), (DAMAGE, DAMAGE + 16), (AWAY, AWAY + 88), (BEGIN, BEGIN + 552), (STEP + 24, 0x367ED0))
    count = 0
    for line in requests(random.Random("glowfly burst")):
        print("of_burst", *(each if isinstance(each, str) else f"{each:x}" for each in line), file=ours.stdin, flush=True)
        got = []
        while (its := ours.stdout.readline()) not in (".\n", ""):
            got.append(its.rstrip("\n"))
        wanted = theirs.do(*line)
        count += 1
        found[line[0]] += 1
        found["the light goes out"] += line[0] == "light" and "given back 1" in wanted
        if wanted != got:
            raise SystemExit(f"request {count}: {line}\n  original {wanted}\n  ours     {got}")
    if found["the light goes out"] < 100:
        raise SystemExit(f"its light hardly goes out: {found}")
    print(f"{count} requests alike, its light goes out {found['the light goes out']} times; each of {ways.check(20, NEVER)} conditions both ways")


if __name__ == "__main__":
    main()
