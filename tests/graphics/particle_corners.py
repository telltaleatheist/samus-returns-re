#!/usr/bin/env python3
"""The corners of effects' particles as they are drawn, ours (src/game/graphics/particle_corners.h) and the original's (0x576BA8, 0x5574B4 and all 96 functions that 0x5579C4
picks from): each kind of turning to the camera, with each choice of numbers that every particle has for itself.

What a mesh is to draw, the places and the colors must be the same. What lies on the picture may differ by TEXTURE_MAY: ours adds in one order, the original's 96 in several. Stood in for: the game's allocator, and its pools of vertices, attributes and indices. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import math
import os
import random
import struct
import subprocess

from particle_files import allocate, call_for, room, uc, word, words

TEXTURE_MAY = 5e-7   # the last bits of a number about 1, or 4
BUFFERS = 0x764834
# Which numbers: where they are, how many, where the array's address is, how large they get, and the bit of 0x5579C4 for having them each: places always are.
NUMBERS = [(0x3C, 3, 0x48, 30, None), (0x54, 3, 0x60, 7, 0x40), (0x6C, 3, 0x78, 2, 0x20), (0x84, 3, 0x90, 2, 0x20), (0xB4, 3, 0xC0, 1, 0x10), (0xCC, 1, 0xD0, 1, 8), (0xDC, 2, 0xE4, 1, 4),
           (0xF0, 1, 0xF4, 7, 2), (0x100, 2, 0x108, 1, 1)]


# The pools: where their things' addresses are, where the count of those in use is, and how large each is.
POOLS = [(0x7ADDE8, 0x764738, 0x4C), (0x7B1DE8, 0x764740, 0x18), (0x7A0C18, 0x7645C8, 0x28)]


def packed(form, *what):
    return struct.pack("<" + form, *what)


def drawn_set(rng, kept):
    """A set in the original's memory, and as our program takes it."""
    most = rng.randrange(1, 9)
    alive = most if rng.random() < 0.6 else rng.randrange(most + 1)
    kind = rng.randrange(3)
    stepped, in_world, second_sizes = rng.random() < 0.95, rng.random() < 0.5, rng.randrange(4)
    pivot = rng.choice((0.0, 0.5, -1.0)), rng.choice((0.0, 0.5, 1.0))
    corners = [part for x, y in ((1, 1), (-1, 1), (1, -1), (-1, -1)) for part in ((x - pivot[0]) / 2, (y - pivot[1]) / 2)]
    if rng.random() < 0.7:
        a, b = rng.uniform(-3, 3), rng.uniform(-3, 3)
        ca, sa, cb, sb = math.cos(a), math.sin(a), math.cos(b), math.sin(b)
        back = [ca, -sa, 0, 1, sa * cb, ca * cb, -sb, 2, sa * sb, ca * sb, cb, 3, 0, 0, 0, 1]
    else:
        back = [rng.uniform(-2, 2) for _ in range(12)] + [0, 0, 0, 1]
    scale, order = [rng.choice((1.0, 1.0, rng.uniform(0, 2))) for _ in range(3)], rng.sample(range(most), most)

    at = allocate(0x31C)
    uc.mem_write(at, bytes(0x31C))
    part = allocate(0x40)
    uc.mem_write(part, bytes(0x40))
    listed = allocate(4 * most)
    uc.mem_write(listed, packed(f"{most}I", *order))
    uc.mem_write(at + 0x244, bytes([second_sizes]))
    uc.mem_write(at + 0x248, packed("8f", *corners))
    uc.mem_write(at + 0x270, packed("3f", *scale))
    uc.mem_write(at + 0x288, packed("3I", most, alive, listed))
    uc.mem_write(at + 0x2D4, packed("16f", *back))
    uc.mem_write(at + 0x318, bytes([kind != 0, kind == 2, in_world, stepped]))
    uc.mem_write(at + 0x148, packed("I", part))
    ours = [packed("8I", most, alive, 0, stepped, in_world, kind != 0, kind == 2, second_sizes), packed("3f", *scale), packed("8f", *corners), packed("16f", *back), packed(f"{most}I", *order)]

    second = rng.randrange(1, 4)   # which of the two sizes, when a size is kept for each
    for which, (same, count, each, large, bit) in enumerate(NUMBERS):
        def numbers():
            return packed(f"{count}f", *(rng.choice((0.0, 1.0, rng.uniform(-large, large), rng.uniform(-large, large))) for _ in range(count)))
        has = bit is None or bool(kept & bit) and (bit != 0x20 or bool(second & (which - 1)))
        if kept & 0x40 and bit == 0x20:
            has = rng.random() < 0.5
        everyone = numbers()
        uc.mem_write(at + same, everyone)
        ours += [everyone, packed("I", has)]
        if has:
            array = b"".join(numbers() for _ in range(most))
            place = allocate(len(array))
            uc.mem_write(place, array)
            uc.mem_write(at + each, packed("I", place))
            ours.append(array)
    call_for(0x5579C4, at)
    makers.add(word(at + 0x314))
    return at, b"".join(ours)


def shown(at):
    vertices, indices, frame = word(at + 0x13C), word(word(at + 0x148) + 4), word(at + 0x268)
    if not vertices or not indices:
        return [f"none {int(vertices != 0)} {int(indices != 0)} {frame}"]
    base = word(word(BUFFERS + 0x18) + 4 * word(BUFFERS + 0x1C))
    data, count = word(vertices), word(indices + 0xC)
    listed = struct.unpack(f"<{count}H", uc.mem_read(word(indices), 2 * count))
    places = [word(word(vertices + 0x18 + 4 * use) + 4) - data for use in (0, 2, 5)]
    out = [" ".join(map(str, ("set", frame, word(vertices + 0x14), data - base, count, word(at + 0x13C + FIRST_USE), *places, *listed)))]
    for i in range(word(at + 0x28C) * 4):
        out.append(struct.unpack("<9f", uc.mem_read(data + (listed[0] + i) * 36, 36)))
    return out


FIRST_USE = 4
makers, largest = set(), [0.0]


def main():
    rng = random.Random("particle_corners")
    call_for(0x154228)
    for listed, _, size in POOLS:
        things = [allocate(size) for _ in range(40)]
        uc.mem_write(listed, packed("40I", *things))
        for one in things:
            uc.mem_write(one, bytes(size))
    start = room[0]
    wanted, given = [], []
    choices = [group | rest for group in (0, 0x20, 0x60) for rest in range(32)] * 20
    rng.shuffle(choices)
    while choices:
        room[0] = start
        for _, used, _ in POOLS:
            uc.mem_write(used, bytes(4))
        # Against z is where the camera of the game looks; beside it, all ways, about the bound of 0.8 too.
        z = rng.choice((-1.0, -1.0, -0.8001, -0.7999, rng.uniform(-1, 1)))
        angle = rng.uniform(-math.pi, math.pi)
        flat = math.sqrt(1 - z * z)
        ahead = flat * math.cos(angle), flat * math.sin(angle), z
        call_for(0x172950)
        given.append(packed("3f", *ahead))
        effects = rng.randrange(1, 4)
        given.append(packed("I", effects))
        for _ in range(effects):
            alive, seen, sets = rng.random() < 0.95, rng.random() < 0.95, []
            for _ in range(rng.randrange(1, 4)):
                if choices:
                    sets.append(drawn_set(rng, choices.pop()))
            given.append(packed("3I", alive, seen, len(sets)) + b"".join(ours for _, ours in sets))
            one, listed = allocate(0xE8), allocate(4 * len(sets) + 4)
            uc.mem_write(one, bytes(0xE8))
            uc.mem_write(listed, packed(f"{len(sets)}I", *(at for at, _ in sets)))
            uc.mem_write(one + 0x14, packed("I", len(sets)))
            uc.mem_write(one + 0x28, packed("I", listed))
            uc.mem_write(one + 0xE5, bytes([alive, seen]))
            looks = allocate(12)
            uc.mem_write(looks, packed("3f", *ahead))
            for _ in range(2):
                call_for(0x576BA8, one, looks)
            for at, _ in sets:
                wanted.extend(shown(at))
        first, used, frame = words(BUFFERS + 8, 3)
        wanted.append(f"buffers {first} {used} {frame} {word(BUFFERS + 0x1C)}")
    if len(makers) != 96:
        raise SystemExit(f"{len(makers)} of the original's 96 functions")

    ours = subprocess.run([os.environ["MSR_PROGRAM"]], input=b"".join(given), stdout=subprocess.PIPE)
    answers = ours.stdout.decode().splitlines()
    corners = 0
    for number, (line, got) in enumerate(zip(wanted, answers)):
        if isinstance(line, str):
            same = line == got
        else:
            numbers = struct.unpack("<9f", packed("9f", *map(float, got.split())))
            apart = [abs(a - b) for a, b in zip(line, numbers)]
            largest[0] = max(largest[0], *apart[3:5])
            same = line[:3] == numbers[:3] and max(apart[3:5]) <= TEXTURE_MAY and line[5:] == numbers[5:]
            corners += 1
        if not same:
            raise SystemExit(f"line {number}:\n  the original: {line}\n  ours:         {got}")
    if ours.returncode or len(answers) != len(wanted):
        raise SystemExit(f"our program said {len(answers)} lines of {len(wanted)} and ended with {ours.returncode}")
    print(f"{corners} corners as the original's 96 functions make them; on the picture at most {largest[0]:.2g} apart")


if __name__ == "__main__":
    main()
