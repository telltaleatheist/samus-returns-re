#!/usr/bin/env python3
"""An effect as a thing of a pass, ours (src/game/graphics/effect_in_pass.h) and the original's (0x1E8B30 and its functions at 0x6E86C4): given its file, moved, turned, switched on and off, seen and not
seen, faded, stepped, and given a color for all its materials (0x57D8D0), from the same state of the random numbers. After each it compares the object, its item, where the effect and its sets are, the materials' colors, and all that
particle_steps.py compares.

Without an argument: drawn files. With "real": every effect of the player's dump. Stood in for: the game's allocator, its table of names, the resource, and a material at play, of which the flags and the
first color are taken. In no layer here. Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM."""
import os
import random
import struct
import subprocess
import sys
import zlib

import particle_files as files
import particle_steps as steps
from harness.original import MEMORY
from particle_files import ALLOCATE, FILE, LOADED, MANAGER, allocate, argument, byte, call, call_for, hexed, uc, word, words
from unicorn import arm_const as arm

STEP, PLACE, ANGLES, SCALE, ON, SHOWN, READY, UNSEEN, FADE, LATER, SPEED, RESTART, SPHERE, WHOLE = range(14)
MIX = 16                             # after those of model_effect_in_pass.py
DRAWER, REGISTRY, RADIUS_NAME = MEMORY + 0x40, 0x76F338, 0x7654B0
LOADED_KIND = 6


def bits(x):
    return struct.unpack("<I", struct.pack("<f", x))[0]


def material():
    """0x57A890, with the first color as it is made."""
    at = files.material()
    thing = word(at)
    uc.mem_write(at + 0x24, struct.pack("<3I", *(thing + 0x58 + 16 * i for i in range(3))))
    late.append(at)
    return at


late, RETURNS = [], ALLOCATE + 8   # a function that gives its first argument back
uc.mem_write(RETURNS, struct.pack("<I", 0xE12FFF1E))
files.fresh[0] = 0
files.STOOD_IN[0x57A890] = material


def name_of_radius():
    text = allocate(16)
    uc.mem_write(text, b"BSphereRadius\0")
    call(0x1B2D94, RADIUS_NAME, text)


def make(data):
    files.room[0] = files.ROOM
    files.names.clear()
    late.clear()
    uc.mem_write(LOADED, bytes(0x80))
    uc.mem_write(LOADED + 0x18, struct.pack("<I", FILE))
    uc.mem_write(FILE, data)
    call(0x550EEC, LOADED, 0, FILE)
    name_of_radius()
    registry, table = allocate(0x40), allocate(4)
    uc.mem_write(registry + 8, struct.pack("<5I", MANAGER, 0, 0, table, 1) + struct.pack("<I", 1))
    uc.mem_write(REGISTRY, struct.pack("<I", registry))
    uc.mem_write(0x76F348, struct.pack("<I", DRAWER))
    uc.mem_write(DRAWER + 8, struct.pack("<f", 1.0))
    resource, itself = allocate(0x40), allocate(0x14)
    uc.mem_write(itself, struct.pack("<5I", *[RETURNS] * 5))
    uc.mem_write(resource, struct.pack("<I", itself))
    uc.mem_write(resource + 0x30, struct.pack("<2I", LOADED, LOADED_KIND))
    one = allocate(0x104)
    call(0x1E8B30, one)
    uc.mem_write(one + 0x6C, struct.pack("<I", resource))
    return one


def checked(at, size):
    return f"{zlib.crc32(bytes(uc.mem_read(at, size))):x}"


scratch = MEMORY + 0x20


def place(at):
    """Its matrix, worked out in a copy."""
    copy = MEMORY + 0x3F0000
    uc.mem_write(copy, bytes(uc.mem_read(at, 0x5C)))
    return checked(call_for(0x1D91D4, copy), 64)


def bounds(at):
    radius, *center = words(at + 4, 4)
    whole = struct.unpack("<4i", uc.mem_read(at + 0x24, 16))
    return f"bounds {radius:x} {hexed(center)} {whole[0]} {whole[1]} {whole[2]} {whole[3]} {byte(at + 0x34)} {checked(at + 0x14, 16)}"


def show(one):
    item = word(one + 0xD8)
    effect = word(item + 0x44)
    out = [f"object {byte(one + 0xCD)} {byte(one + 0xCF)} {byte(one + 0xD0, 3)} {byte(one + 0xFD, 2)}",
           f"numbers {hexed((word(one + 0xDC), word(one + 0xE0), word(one + 0xE8), word(one + 0xF4)))}", f"place {place(one + 0xC)}", bounds(one + 0x70),
           f"item {byte(item + 0x40)} {byte(item + 0x48, 3)}", f"place {place(item + 0x4C)}", bounds(item + 8), f"effect at {checked(effect + 0x40, 64)}"]
    for s in words(word(effect + 0x28), word(effect + 0x14)):
        out.append(f"set at {checked(s + 0x294, 64)} {checked(s + 0x2D4, 64)} {checked(s + 0x174, 12)} {checked(word(word(s + 0x148)), 48)}")
    for m in words(word(effect + 0x2C), word(effect + 0x18)):
        out.append(f"material {hexed(uc.mem_read(m + 0x3F + 3 * i + which, 1)[0] for which in range(3) for i in range(4))}")
    return out + steps.show(effect)


def three(rng, most):
    return [bits(rng.uniform(-most, most)) for _ in range(3)]


def life_of(rng, count):
    out = [(RESTART,), (READY, 1)]
    for _ in range(count):
        chance = rng.random()
        if chance < 0.1:
            out.append((PLACE, *three(rng, 500)))
        elif chance < 0.16:
            out.append((ANGLES, *three(rng, 3)))
        elif chance < 0.2:
            out.append((SCALE, *(bits(rng.choice((1.0, 1.0004, rng.uniform(0.2, 3)))) for _ in range(3))))
        elif chance < 0.26:
            out.append((ON, rng.randrange(2)))
        elif chance < 0.29:
            out.append((SHOWN, rng.randrange(2)))
        elif chance < 0.4:
            out.append((READY, rng.randrange(2)))
        elif chance < 0.43:
            out.append((UNSEEN, rng.randrange(2)))
        elif chance < 0.48:
            out.append((FADE, bits(rng.choice((0.1, 0.5, 0.01))), bits(rng.choice((1.0, 0.7, 0.0))), bits(rng.choice((0.0, 0.3, 1.5))), rng.randrange(2)))
        elif chance < 0.52:
            out.append((LATER, bits(rng.choice((0.0, 0.05, 0.2))), rng.randrange(2), rng.randrange(2), bits(rng.choice((3e38, 3e38, 0.3)))))
        elif chance < 0.56:
            out.append((SPEED, bits(rng.choice((-1.0, -1.0, 0.0, 0.2, 0.7, 2.0))), rng.randrange(2), bits(rng.choice((1.0, 0.0, 0.995, 0.5, 1.6)))))
        elif chance < 0.6:
            out += [(RESTART,), (READY, 1)]
        elif chance < 0.62:
            out.append((SPHERE, *three(rng, 90), bits(rng.uniform(-1, 90))))
        elif chance < 0.66:
            out.append((WHOLE, *three(rng, 200), *three(rng, 3), rng.randrange(2)))
        out.append((STEP, bits(rng.choice((1 / 30, 1 / 30, 0.0, 0.07)))))
    return [tuple(one) + (0,) * (8 - len(one)) for one in out]


def do(one, what, *given):
    """By the function at its place in the object's table."""
    slot = {PLACE: 0x18, ANGLES: 0x1C, SCALE: 0x20, ON: 0x28, SHOWN: 0x2C, READY: 0x30, UNSEEN: 0x34}.get(what)
    if what in (PLACE, ANGLES, SCALE):
        uc.mem_write(scratch, struct.pack("<3I", *given[:3]))
        call(word(word(one) + slot), one, scratch)
    elif slot:
        call(word(word(one) + slot), one, given[0])
    elif what == STEP:
        uc.reg_write(arm.UC_ARM_REG_S0, given[0])
        call(word(word(one) + 0x10), one)
    elif what == FADE:
        uc.mem_write(one + 0xE4, struct.pack("<4I", given[0], *given[:3]))
        uc.mem_write(one + 0xF9, bytes([given[3]]))
    elif what == LATER:
        uc.mem_write(one + 0xF4, struct.pack("<I", given[0]))
        uc.mem_write(one + 0xFA, bytes([given[1]]))
        uc.mem_write(one + 0xFE, bytes([given[2]]))
        uc.mem_write(one + 0xDC, struct.pack("<I", given[3]))
    elif what == SPEED:
        uc.mem_write(one + 0xB8, struct.pack("<I", given[0]))
        uc.mem_write(one + 0xFB, bytes([given[1]]))
        uc.mem_write(DRAWER + 8, struct.pack("<I", given[2]))
    elif what == RESTART:
        call(0x578134, word(word(one + 0xD8) + 0x44))
    elif what == SPHERE:
        other = MEMORY + 0x3F0100
        call(0x1D6310, other)
        uc.mem_write(scratch, struct.pack("<3I", *given[:3]))
        call(0x1D623C, other, scratch)
        uc.reg_write(arm.UC_ARM_REG_S0, given[3])
        call(0x1D62AC, other)
        call(word(word(one) + 0x40), one, other)
    elif what == MIX:
        uc.mem_write(scratch, struct.pack("<4I", *given[1:5]))
        call(0x57D8D0, one - 0x3C, given[0], scratch)     # of the whole that the object is in, which looks only for its item
    else:
        other = MEMORY + 0x3F0200
        a, b, c = given[:3]
        o = bits(1.0)
        uc.mem_write(other, struct.pack("<23I", o, 0, 0, a, 0, o, 0, b, 0, 0, o, c, 0, 0, 0, o, *given[3:6], o, o, o, 3))
        if given[6]:
            call(0x1D91D4, other)
        call(word(word(one) + 0x4C), one, other)


def mixed(rng):
    return MIX, rng.randrange(3), *(bits(rng.choice((0.0, 1.0, rng.random()))) for _ in range(4)), 0, 0


def main():
    rng, real = random.Random("effect_in_pass"), sys.argv[1:] == ["real"]
    wanted, given, done = [], [], 0
    for data in files.of_the_dump() if real else (files.drawn_effect(rng, goes_on=True) for _ in range(200)):
        seed = rng.randrange(1 << 32)
        one = make(data)
        call_for(0x101001, seed)
        call(word(word(one) + 0x48), one)
        # The original's materials get their bytes as they are made.
        for m in late:
            for which in range(3):
                call(0x1BE018, m, which)
        effect = word(word(one + 0xD8) + 0x44)
        sets = words(word(effect + 0x28), word(effect + 0x14))
        wanted.extend((f"effect number {len(given)}, made", line) for line in show(one))
        life = [each for what in life_of(rng, 25 if real else 30) for each in ([what, mixed(rng)] if rng.random() < 0.1 else [what])]
        for i, what in enumerate(life):
            do(one, *what)
            wanted.extend((f"effect number {len(given)}, {i} {what}", line) for line in show(one))
        given.append(struct.pack("<I", len(data)) + data + struct.pack("<2I", seed, len(life)) + struct.pack(f"<{len(sets)}I", *sets) + b"".join(struct.pack("<8I", *what) for what in life))
        done += len(life)
    ours = subprocess.run([os.environ["MSR_PROGRAM"]], input=b"".join(given), stdout=subprocess.PIPE)
    answers = ours.stdout.decode().splitlines()
    for (where, line), got in zip(wanted, answers):
        if got != line:
            raise SystemExit(f"{where}:\n  the original: {line}\n  ours:         {got}")
    if ours.returncode or len(answers) != len(wanted):
        raise SystemExit(f"our program said {len(answers)} lines of {len(wanted)} and ended with {ours.returncode}")
    print(f"{len(given)} effects stand in a pass as the original's, after each of {done} things done with them")


if __name__ == "__main__":
    main()
