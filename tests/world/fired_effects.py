#!/usr/bin/env python3
"""The effects that blocks and missiles fire, ours against the original's: a block that breaks, is uncovered or comes back (0x180FC4; src/game/world/block_effects.cpp), and of a missile and of the plain
projectile that it derives from (src/game/world/projectile_movement.h) the effect of a hit (0x36AD98) and of one that does nothing (0x36AC98, 0x2F43F0), and which of them a wall (0x36BA68) and whoever is
hit (0x36C5AC) get, for each answer. And a thing that is shot to pieces (0x334FFC, 0x334ED8). Compared is what is fired, with which numbers, and what is changed on it afterwards (effects_noted.py); the names and numbers of the original are those that its own
start-up functions put there (0x616E78, 0x642D4C).

Stood in for in the original: what the hit does (its vtable +0xFC), which here only answers, whether the thing breaks, what deletes it, and the rumble, the blocks' neighbors and scripts. Run by the test ledger
(docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import effects_noted  # noqa: E402
from effects_noted import bits  # noqa: E402
import sounds_noted  # noqa: E402
import sub_areas as guest  # noqa: E402
from sub_areas import uc, word  # noqa: E402

MISSILE, PLAIN, HURTS, BREAKS = 0x2F405C, 0x36A780, guest.RETURN + 0xA00, guest.RETURN + 0xA04
KINDS, STATES, ANSWERS = 9, 3, (0, 1, 2, 3, 7, 8, 9, 0xC)
answer = [0]


def room(count):
    at = guest.allocate(count)
    uc.mem_write(at, bytes(count))
    return at


def hurts():
    return answer[0]


nothing = (0x1BCE0C, 0x26EFC0, 0x1C5C40, 0x26A488, 0x20F0F0, 0x523158, 0x1E1FF8, 0x1337E8, 0x107CB0, 0x1D71EC)
for at, its in ({each: lambda: 0 for each in nothing} | {HURTS: hurts, BREAKS: lambda: answer[0], 0x1BEDB4: lambda: guest.allocate(guest.arg(0)), 0x19E928: lambda: guest.allocate(guest.arg(0)), 0x1912A8: lambda: guest.arg(0)}).items():
    guest.CALLED[at] = its
    if at not in guest.HOOKS:
        guest.HOOKS[at] = uc.hook_add(guest.UC_HOOK_CODE, guest.at_call, begin=at, end=at)
effects_noted.listen()
sounds_noted.listen(0x103580, 0x307608)


def begin():
    guest.begin()
    guest.new_name(0x7049F8, b"")
    uc.mem_write(guest.GAME, bytes(0x1C00))
    guest.put(0x76F228, room(0x98))
    guest.put(0x76F300, room(0x20))
    guest.put(0x76F340, room(0x2000))
    uc.mem_write(0x76A9F0, bytes(0x30))                         # the files of its sounds, made as they are first asked for
    guest.new_name(0x708170, b"DEFAULT")
    for start_up in (0x616E78, 0x642D4C):
        guest.call(start_up)


def block(kind, was, now, quiet, seed, x, y):
    at = room(0x50)
    guest.put(at + 4, kind << 5 | 1)
    guest.put(at + 0x2C, x, y)
    guest.put(at + 0x38, now)
    guest.call(0x101000 | 1, seed)
    guest.call(0x180FC4, at, was, now, quiet)
    guest.call(0x103580 | 1)
    asked = sounds_noted.said()
    sounds_noted.asked.extend([*asked, f"draws {uc.reg_read(guest.R[0]):x}"])


def projectile(missile, own, no_harm, turn, scale, drift):
    entity, settings = room(0x1C8), room(0x74)
    guest.call(MISSILE if missile else PLAIN, 0)
    at = uc.reg_read(guest.R[0])
    uc.mem_write(table := room(0x180), bytes(uc.mem_read(word(at), 0x180)))
    guest.put(table + 0xFC, HURTS)
    guest.put(at, table)
    guest.put(at + 8, entity)
    guest.new_name(settings + 0x6C, b"")
    guest.put(at + 0x344, settings)
    guest.put(entity + 0x11C, drift)
    guest.new_name(at + 0x2B4, own.encode())
    guest.new_name(at + 0x2B8, no_harm.encode())
    guest.put(at + 0x2C0, turn, scale)
    return at, table


def thing(name, breaks, drift, *stands):
    entity, part, hit = room(0x1C8), room(0xC8), room(0x80)
    guest.call(0x3351C4, part)
    answer[0] = breaks
    guest.put(part + 8, entity)
    guest.put(part + 0x18, 1)
    guest.put(part + 0x28, settings := room(0x60))
    guest.put(part + 0xB4, 1, 0, BREAKS, settings)
    guest.new_name(part + 0xC4, name.encode())
    uc.mem_write(entity + 0x1C4, b"\1")
    guest.put(entity + 0x11C, drift)
    for i in range(3):
        guest.put(entity + 0x70 + 0x10 * i, stands[i])
        guest.put(entity + 0xA4 + 4 * i, stands[3 + i])
    guest.put(entity + 0xBC, 7)
    guest.put(hit + 4, bits(1))
    guest.put(hit + 0x64, 1)
    guest.call(word(word(part) + 0x8C), part, hit)


def numbers(*values):
    guest.put(at := room(16), *values)
    return at


def do(what, *given):
    if what in ("block", "thing"):
        return {"block": block, "thing": thing}[what](*given)
    at, table = projectile(*given[:6])
    given = given[6:]
    if what == "hit":
        name, *rest = given
        name_at = room(4)
        guest.new_name(name_at, name.encode())
        guest.put(guest.STACK_TOP - 64, name_at)
        guest.call(word(table + 0x124), at, numbers(*rest[:3]), numbers(*rest[3:6]), numbers(*rest[6:]))
    elif what == "no_harm":
        guest.call(word(table + 0x128), at, numbers(*given[:3]), numbers(*given[3:]))
    elif what == "wall":
        touch = room(0x38)
        guest.put(touch + 8, *given[:3])
        guest.put(touch + 0x20, *given[3:])
        guest.call(word(table + 0x118), at, numbers(*given[:3]), 0, touch)
    elif what == "strike":
        answer[0], kinds, minds, dead, *rest = given
        entity, life = room(0x1C8), room(0xC0)
        guest.put(entity + 0x16C, 1 if minds else 0)
        guest.put(entity + 0x12C, life)
        uc.mem_write(life + 0x51, bytes([2 if dead else 1]))
        guest.put(at + 0x22C, *rest)
        guest.put(at + 0x268, kinds)
        guest.call(word(table + 0xF8), at, entity)
        if uc.reg_read(guest.R[0]) != answer[0]:
            raise SystemExit("the original answers something else than its hit")


def requests(rng):
    f = lambda *values: bits(rng.choice(values))   # noqa: E731
    any_place = lambda: [bits(rng.uniform(-9000, 9000)), bits(rng.uniform(-9000, 9000)), f(0, 0, 35.5)]   # noqa: E731
    for kind in range(KINDS):
        for was in range(STATES):
            for now in range(STATES):
                for quiet in (0, 1):
                    yield "block", kind, was, now, quiet, rng.randrange(1, 9999), bits(100 * rng.randrange(-90, 90)), bits(rng.uniform(-9000, 9000))
    for turn in range(900):
        its = (turn % 2, rng.choice(("own", "own", "own", "-")), rng.choice(("bounces", "bounces", "-")), f(0, 0, 1.5707964, -0.3), f(1, 0.5, 2.25), f(1, 1, 0.4, 0))
        angle = rng.uniform(-math.pi, math.pi)
        way = rng.choice(((0, 1, 0), (1, 0, 0), (-1, 0, 0), (0, -1, 0), (math.cos(angle), math.sin(angle), 0), (0.3, -0.2, 0.5)))
        way = [bits(each) for each in way]
        yield "thing", rng.choice(("own", "own", "-")), rng.choice((0, 1, 1)), its[5], *any_place(), *(f(0, 1.2, -2.5) for _ in range(3))
        yield "hit", *its, rng.choice(("-", "-", "other")), *any_place(), *(f(0, 1.2, -2.5) for _ in range(3)), *(f(1, 0.5, 3) for _ in range(3))
        yield "no_harm", *its, *any_place(), *(f(0, 1.2, -2.5) for _ in range(3))
        yield "wall", *its, *any_place(), *way
        yield "strike", *its, rng.choice(ANSWERS), rng.choice((0x4, 0x8, 0xC, 0x1, 0x400)), int(rng.random() < 0.7), int(rng.random() < 0.4), *any_place(), *way


def main():
    rng = random.Random("fired effects")
    all_of_them, wanted, found = list(requests(rng)), [], collections.Counter()
    heard = collections.Counter()
    for one in all_of_them:
        begin()
        do(*("" if each == "-" else each for each in one))
        said = effects_noted.said()
        found[f"{one[0]}: {'an effect' if said else 'none'}"] += 1
        asked = sounds_noted.said()
        heard.update(each.split()[3] for each in asked if each.startswith("sound of"))
        said += asked
        wanted.append(said)
    lines = "\n".join(" ".join(each if isinstance(each, str) else f"{each:x}" for each in one) for one in all_of_them)
    ours = subprocess.run([os.environ["MSR_PROGRAM"]], input=lines + "\n", stdout=subprocess.PIPE, text=True)
    answers = [each.split("\n")[:-1] for each in ours.stdout.split(".\n")[:-1]] if ours.returncode == 0 else []
    if len(answers) != len(wanted):
        raise SystemExit(f"our program answered {len(answers)} of {len(wanted)} and ended with {ours.returncode}")
    for one, said, got in zip(all_of_them, wanted, answers):
        if said != got:
            raise SystemExit(f"{one}:\n  the original: {said}\n  ours:         {got}")
    if len(heard) != 6 or min(heard.values()) < 3:
        raise SystemExit(f"too few sounds of blocks: {dict(heard)}")
    if len(found) != 12 or min(found.values()) < 40:
        raise SystemExit(f"too few of a kind: {dict(found)}")
    print(", ".join(f"{count} {what}" for what, count in sorted(found.items())))


if __name__ == "__main__":
    main()
