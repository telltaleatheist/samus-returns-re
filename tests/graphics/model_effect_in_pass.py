#!/usr/bin/env python3
"""A model as an effect in a pass, ours (src/game/graphics/model_effect_in_pass.h) and the original's (0x580354 and its functions at 0x6E8508): moved, turned, switched on and off, seen and not seen, faded,
stepped, and given an alpha (0x57FBDC) or a color for all its materials (0x585F5C) while colors change. After each it compares the object, its item, its materials' three colors, which changes of colors go on and
how far the item was stepped.

Stood in for: the game's allocator, its table of names, the model itself (0x1B8E68) with the numbers that its file names, of which there are none, and the item's
step (0x1D54F4), of which the time is taken. In no layer here. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import collections
import math
import os
import random
import struct
import subprocess

import effect_in_pass as effects
import particle_files as files
from effect_in_pass import DRAWER, LATER, RESTART, SPHERE, bits, bounds, place
from harness.original import MEMORY
from particle_files import UC_HOOK_CODE, allocate, argument, arm, byte, call, uc, word, words

made, colors, wound, counts = {}, [], [0], collections.Counter()
ALPHA, MIX = 14, 15                  # after those of effect_in_pass.py
CHANGE = 0x30                        # bytes of a change of a color


def real(value):
    return struct.unpack("<f", struct.pack("<I", value))[0]


def shown():
    """0x1B8E68: a model with two materials, and the item as large as it and at its middle."""
    item, model = argument(0), allocate(0x200)
    uc.mem_write(model, bytes(0x200))
    uc.mem_write(model + 0x20, struct.pack("<I", 2))
    uc.mem_write(item + 0x40, b"\1")
    uc.mem_write(item + 0x44, struct.pack("<I", model))
    made.update(model=model, materials=[material(three) for three in colors])
    table = allocate(8)
    uc.mem_write(table, struct.pack("<2I", *made["materials"]))
    uc.mem_write(model + 0x34, struct.pack("<I", table))
    for i, number in enumerate(made["middle"]):
        uc.mem_write(item + 0x48 + 0xC + 16 * i, struct.pack("<f", number))
    return 0


def material(three):
    """One whose colors are its file's until another is set."""
    thing, at = allocate(0x114), allocate(0x120)
    uc.mem_write(thing, bytes(0x114))
    uc.mem_write(at, bytes(0x120))
    uc.mem_write(thing + 0x58, struct.pack("<12f", *sum(three, [])))
    uc.mem_write(at, struct.pack("<I", thing))
    uc.mem_write(at + 0x24, struct.pack("<3I", *(thing + 0x58 + 16 * i for i in range(3))))
    return at


def stepped():
    if argument(1):
        raise SystemExit("the original steps what is hidden")
    wound[0] = real(bits(1.0 - real(uc.reg_read(arm.UC_ARM_REG_S0))))
    return 0


for at, its in {0x1B8E68: shown, 0x5E0CB8: lambda: 0, 0x1D54F4: stepped, 0x19E928: lambda: allocate(argument(0))}.items():
    files.STOOD_IN[at] = its
    uc.hook_add(UC_HOOK_CODE, files.stand_in, begin=at, end=at)


def make(rng):
    files.room[0] = files.ROOM
    files.names.clear()
    colors[:] = [[[real(bits(rng.uniform(0, 1))) for _ in range(4)] for _ in range(3)] for _ in range(2)]
    made.update(middle=[real(bits(rng.uniform(-90, 90))) for _ in range(3)], radius=real(bits(rng.uniform(1, 90))))
    uc.mem_write(0x76F348, struct.pack("<I", DRAWER))
    uc.mem_write(DRAWER + 8, struct.pack("<f", 1.0))
    effects.name_of_radius()
    one = allocate(0x104)
    uc.mem_write(one, bytes(0x104))
    call(0x580354, one)
    item = word(one + 0xD8)
    # The item's sphere, which 0x1B8E68 would set.
    at = MEMORY + 0x3F0300
    uc.mem_write(at, struct.pack("<3f", *made["middle"]))
    call(0x1D623C, item + 8, at)
    uc.reg_write(arm.UC_ARM_REG_S0, bits(made["radius"]))
    call(0x1D62AC, item + 8)
    call(word(word(one) + 0x48), one)
    return one, struct.pack("<28f", *made["middle"], made["radius"], *sum(colors[0] + colors[1], []))


def show(one):
    item = word(one + 0xD8)
    flags = [byte(one + 0xCD), byte(one + 0xCF), byte(one + 0xD0, 3)]
    numbers = [word(one + 0xE0), word(one + 0xE8), word(one + 0xF4), bits(wound[0])]
    return [f"object {' '.join(flags)}", "numbers " + " ".join(f"{n:x}" for n in numbers), f"place {place(one + 0xC)}", bounds(one + 0x70), f"item {byte(item + 0x40)}", f"place {place(item + 0x48)}", bounds(item + 8),
            *("material" + "".join(f" {c:x}" for which in range(3) for c in words(word(m + 0x24 + 4 * which), 4)) for m in made["materials"])]


def paint(one, what, *given):
    """An alpha or a color for all, while the changes go on that the sixth number names: how many, and of each three times its material and which color."""
    item, changes = word(one + 0xD8), [given[5] >> 4 * i & 15 for i in range(1, 1 + (given[5] & 15))]
    for i, each in enumerate(changes):
        uc.mem_write(item + 0xE0 + CHANGE * i + 0x28, struct.pack("<2I", each // 3, each % 3))
        uc.mem_write(item + 0x290 + 4 * i, struct.pack("<I", item + 0xE0 + CHANGE * i))
    uc.mem_write(item + 0x2B4, struct.pack("<I", len(changes)))
    if what == ALPHA:
        uc.reg_write(arm.UC_ARM_REG_S0, given[0])
        call(0x57FBDC, one)
    else:
        uc.mem_write(effects.scratch, struct.pack("<4I", *given[1:5]))
        call(0x585F5C, one - 0x3C, given[0], effects.scratch)     # of the whole that the object is in, which looks only for its item
    left = [words(at + 0x28, 2) for at in words(item + 0x290, word(item + 0x2B4))]
    uc.mem_write(item + 0x2B4, bytes(4))
    counts["ended"] += len(changes) - len(left)
    counts["went on"] += len(left)
    return ["changes" + "".join(f" {m}:{which}" for m, which in left)]


def painted(rng):
    changes = rng.sample(range(6), rng.randrange(5))
    packed = len(changes) | sum(each << 4 * i for i, each in enumerate(changes, 1))
    if rng.random() < 0.5:
        return ALPHA, bits(rng.choice((0.0, 1.0, 0.5, -1.0, 2.0, math.nan, -math.nan, rng.random()))), 0, 0, 0, 0, packed, 0
    return MIX, rng.randrange(3), *(bits(rng.choice((0.0, 1.0, rng.random()))) for _ in range(4)), packed, 0


def main():
    rng, given, wanted, done = random.Random("model_effect_in_pass"), [], [], 0
    for number in range(400):
        wound[0] = 1.0
        one, its = make(rng)
        wanted.extend((f"model number {number}, made", line) for line in show(one))
        life = [what for what in effects.life_of(rng, 30) if what[0] not in (RESTART, SPHERE)]
        life = [each for what in life for each in ([what, painted(rng)] if rng.random() < 0.2 else [what])]
        for i, what in enumerate(life):
            wound[0] = 1.0
            if what[0] == LATER:
                what = (*what[:3], 0, bits(3e38), *what[5:])
            counts[what[0]] += 1
            said = paint(one, *what) if what[0] in (ALPHA, MIX) else effects.do(one, *what) or []
            wanted.extend((f"model number {number}, {i} {what}", line) for line in said + show(one))
        given.append(its + struct.pack("<I", len(life)) + b"".join(struct.pack("<8I", *what) for what in life))
        done += len(life)
    ours = subprocess.run([os.environ["MSR_PROGRAM"]], input=b"".join(given), stdout=subprocess.PIPE)
    answers = ours.stdout.decode().splitlines()
    for (where, line), got in zip(wanted, answers):
        if got != line:
            raise SystemExit(f"{where}:\n  the original: {line}\n  ours:         {got}")
    if ours.returncode or len(answers) != len(wanted):
        raise SystemExit(f"our program said {len(answers)} lines of {len(wanted)} and ended with {ours.returncode}")
    if min(counts[each] for each in (ALPHA, MIX, "ended", "went on")) < 500:
        raise SystemExit(f"too few of a kind: {counts}")
    print(f"{len(given)} models stand in a pass as the original's, after each of {done} things done with them, {counts[ALPHA]} alphas and {counts[MIX]} colors for all among them")


if __name__ == "__main__":
    main()
