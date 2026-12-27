#!/usr/bin/env python3
"""Which of the eight directions are open to drops, ours (src/game/world/drop_directions.cpp) against the original's (0x2B3FB4): shut into the ground that a creature walks on or touched last, and away from the side that is
asked for, as it stands (0x5E31D0). Drawn creatures, with turns, scales and NaN.

Stood in for: the parts by name (0x1E9878) and what class one is of (0x1EB828). Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import life as base  # noqa: E402, F401
from life import bits, guest, room, uc  # noqa: E402

SHUT = 0xFFFFFFFF
now = {}

for at, its in {0x1E9878: lambda: now["part"], 0x1EB828: lambda: now["shield"] if guest.arg(0) == now["life"] else 1}.items():
    if at in guest.HOOKS:
        uc.hook_del(guest.HOOKS.pop(at))
    guest.CALLED[at] = its
    guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)


def original(has, not_into, along, normal_x, normal_y, touches, says, to_x, to_y, *rest):
    place, angles, scale, (side, only) = rest[:3], rest[3:6], rest[6:9], rest[9:]
    guest.begin()
    guest.new_name(0x7081F8, b"DROP")
    part, settings, moves, its, life, entity, handle, how, out = (room(size) for size in (0xB4, 0xD4, 0x420, 0x100, 0x100, 0x1C8, 0x10, 0x78, 0x20))
    now.update(part=part if has & 1 else 0, life=life, shield=has >> 3 & 1)
    guest.put(part + 0x28, settings if has & 2 else 0)
    uc.mem_write(settings + 0x8F, bytes([not_into]))
    uc.mem_write(its + 0xDB, bytes([along]))
    guest.put(moves + 0x3E0, its)
    guest.put(moves + 0x2C0, normal_x, normal_y)
    guest.put(handle + 8, 1)
    guest.put(moves + 0xA0, handle if touches else 0)
    guest.put(moves + 0xB4, to_x, to_y)
    guest.put(moves + 0xD0, says)
    guest.put(entity + 0x158, moves if has & 4 else 0)
    guest.put(entity + 0x12C, life if has & 16 else 0)
    for i, each in enumerate(place):
        guest.put(entity + 0x70 + 0x10 * i, each)
    guest.put(entity + 0xA4, *angles, *scale, 3)
    guest.put(how + 0x50, side)
    uc.mem_write(how + 0x54, bytes([only]))
    guest.call(0x2B3FB4, entity, how, out)
    return " ".join(f"{each:x}" for each in guest.words(out, 8))


def main():
    rng, found = random.Random("drop directions"), collections.Counter()
    ours = subprocess.Popen([os.environ["MSR_PROGRAM"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    a = rng.choice
    some = lambda *of: bits(a(of) if rng.random() < 0.985 else math.nan)   # noqa: E731

    def way():
        turn, length = a((rng.uniform(0, 6.2832), 0.7853982 * rng.randrange(8))), a((1, 1, 1, 0.7, 0))
        return [some(length * math.cos(turn)), some(length * math.sin(turn))]

    for turn in range(6000):
        has = sum(1 << i for i, p in enumerate((0.93, 0.95, 0.9, 0.35, 0.8)) if rng.random() < p)
        angles = [bits(a(of)) for of in ((0, 0, rng.uniform(-3.2, 3.2)), (1.5707964, -1.5707964, 0, rng.uniform(-3.2, 3.2)), (0, 0, rng.uniform(-3.2, 3.2)))]   # with NaN the original never ends
        scale = [some(1, 1, 1, 0, rng.uniform(0.3, 2)) for _ in range(3)]
        given = [has, a((0, 1, 1)), a((0, 1)), *way(), a((0, 1, 1)), a((0, 0x20, 0x31, 0x11)), *way(), *(bits(rng.uniform(-900, 900)) for _ in range(3)), *angles, *scale, a((0, 0, *range(1, 10))), a((0, 1))]
        theirs = original(*given)
        print(*(f"{each:x}" for each in given), file=ours.stdin, flush=True)
        mine = ours.stdout.readline().strip()
        if mine != theirs:
            sys.exit(f"turn {turn}, {[hex(each) for each in given]}: differs\n  theirs {theirs}\n  ours   {mine}")
        shut = theirs.split().count(f"{SHUT:x}")
        found[f"{shut} shut"] += 1
        found[f"side {given[18]}"] += 0 < shut < 8
        found["ground alone"] += given[18] == 0 and shut > 0
    for each in ("0 shut", "8 shut", "ground alone", *(f"side {i}" for i in range(1, 9))):
        if found[each] < 40:
            sys.exit(f"hardly any case of {each}: {found}")
    print(", ".join(f"{count} {what}" for what, count in sorted(found.items())))


if __name__ == "__main__":
    main()
