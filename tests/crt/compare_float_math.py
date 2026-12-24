#!/usr/bin/env python3
"""Our float functions (src/crt/float_math.cpp) against the original's, bit for bit, in the game's float mode.

    compare_float_math.py NAME [SEED COUNT]     one function; test_float_math.py says which. A seed and a count draw other
                                                numbers, and more, than the ledger's test does

A loop in the emulator calls the original's function on a whole block of numbers, so a million cases take seconds. Reads
MSR_CODE_BIN, and our program from MSR_PROGRAM.
"""
from array import array
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from harness import floats, original  # noqa: E402

ADDRESSES = {
    'sin': 0x001ED860, 'cos': 0x001FE540, 'tan': 0x001DA0D4, 'asin': 0x001FE194, 'acos': 0x005E8BB4, 'atan': 0x001D9F64,
    'atan2': 0x001FE2CC, 'exp': 0x005E8DD8, 'log': 0x0017AE00, 'log10': 0x005E9140, 'pow': 0x0020B850, 'sinh': 0x005E9420,
    'cosh': 0x005E8D28, 'tanh': 0x005E9574,
}
TWO = {'atan2', 'pow'}
# Where the functions change their way of computing, as bits without the sign: every such compare in the disassembly.
EDGES = [
    0x33800000, 0x39800000, 0x3F490FDB, 0x46490E49, 0x39000000, 0x3F000000, 0x3F800000, 0x33000000, 0x4B800000, 0x4B000000,
    0x42D00000, 0x42AEAC4F, 0x42B17218, 0x3F7FF000, 0x3F801000, 0x3F0C9F54, 0x41102CB3, 0x3F700000, 0x3FF00000, 0x3F880000,
    0x1F000000, 0x1E800000, 0x5F000000, 0x5E800000, 0x7F000000, 0x0C000000, 0x73000000, 0x42FC0000, 0x43160000, 0x43400000,
    0x42A80000, 0x7E800000,
]
# ldr r0, [r4], #4; vmov s0, r0; cmp r8, #2; ldreq r1, [r4], #4; vmoveq s1, r1; blx r7; vmov r0, s0;
# str r0, [r5], #4; subs r6, r6, #1; bne the start; bx r9
LOOP = struct.pack('<11I', 0xE4940004, 0xEE000A10, 0xE3580002, 0x04941004, 0x0E001A90, 0xE12FFF37, 0xEE100A10, 0xE4850004,
                   0xE2566001, 0x1AFFFFF5, 0xE12FFF19)
LOOP_AT = original.RETURN + original.PAGE
BLOCK = 1 << 18   # calls


class Game:
    def __init__(self, address, arguments):
        from unicorn import arm_const as arm
        machine = original.Original()
        machine._start()
        self.uc, self.arm, self.address, self.arguments = machine._uc, arm, address, arguments
        self.uc.mem_map(LOOP_AT, original.PAGE)
        self.uc.mem_write(LOOP_AT, LOOP)

    def results(self, values):
        arm, uc = self.arm, self.uc
        given, taken = original.MEMORY, original.MEMORY + 0x800000
        uc.mem_write(given, values.tobytes())
        count = len(values) // self.arguments
        for register, value in ((arm.UC_ARM_REG_R4, given), (arm.UC_ARM_REG_R5, taken), (arm.UC_ARM_REG_R6, count),
                                (arm.UC_ARM_REG_R7, self.address), (arm.UC_ARM_REG_R8, self.arguments),
                                (arm.UC_ARM_REG_R9, original.RETURN), (arm.UC_ARM_REG_SP, original.STACK_TOP),
                                (arm.UC_ARM_REG_FPSCR, original.FPSCR)):
            uc.reg_write(register, value)
        uc.emu_start(LOOP_AT, original.RETURN)
        if uc.reg_read(arm.UC_ARM_REG_PC) != original.RETURN:
            raise RuntimeError('the original did not return')
        return array('I', bytes(uc.mem_read(taken, 4 * count)))


def edges():
    near = {int(b) for b in floats.SPECIAL}
    for edge in EDGES:
        near.update((edge + d) & 0x7FFFFFFF for d in range(-40, 41))
    near.update(1 << b for b in range(31))
    return sorted(near | {b | 0x80000000 for b in near})


def ordinary(rng):
    return floats.of(rng.uniform(-1, 1) * 2.0 ** rng.randrange(-20, 20))


def one(rng, count):
    """Every edge, a walk over every exponent and sign, whole numbers of eighth turns, then a draw."""
    yield from edges()
    step = (1 << 32) // (count // 4)
    yield from range(rng.randrange(step), 1 << 32, step)
    for i in range(count // 8):
        yield floats.of(rng.choice((1, -1)) * (rng.randrange(1, 40) if i % 2 else rng.randrange(1 << rng.randrange(1, 60))) * 0.7853981633974483
                        ) + rng.randrange(-2, 3)
    for _ in range(count // 4):
        yield rng.getrandbits(32)
    for _ in range(count * 3 // 8):
        yield ordinary(rng)


def two(rng, count, name):
    special = [int(b) for b in floats.SPECIAL]
    for a in special:
        for b in special:
            yield from (a, b)
    near = edges()
    for _ in range(count // 8):
        yield from (rng.choice(near), rng.choice(near))
    for _ in range(count // 8):
        yield from (rng.getrandbits(32), rng.getrandbits(32))
    for i in range(count * 3 // 4):
        a = ordinary(rng)
        kind = i % 6
        if kind == 0:   # nearly the same size
            b = (a + rng.randrange(-1 << rng.randrange(1, 26), 1 << 25)) & 0xFFFFFFFF
        elif kind == 1:   # small whole numbers, halves and quarters
            b = floats.of(rng.randrange(-200, 200) / rng.choice((1, 1, 2, 4)))
        elif kind == 2 and name == 'pow':   # near 1, to a large power
            a, b = 0x3F800000 + rng.randrange(-1 << 14, 1 << 14), floats.of(rng.uniform(-1, 1) * 2.0 ** rng.randrange(5, 28))
        elif kind == 3 and name == 'pow':   # around the largest and smallest results
            import math
            x = 2.0 ** rng.uniform(-30, 30)
            a, b = floats.of(x), floats.of(rng.choice((128, -126, -127, -149, 127, 150)) * rng.uniform(0.99, 1.01) / (math.log2(x) or 1))
        else:
            b = ordinary(rng)
        yield from ((a & 0x7FFFFFFF if name == 'pow' and i % 3 else a) & 0xFFFFFFFF, b & 0xFFFFFFFF)


def main():
    name = sys.argv[1]
    seed, count = (int(sys.argv[2]), int(sys.argv[3])) if len(sys.argv) > 2 else (40, 1_000_000)
    rng, arguments = random.Random(f'{name} {seed}'), 2 if name in TWO else 1
    values = array('I', (v & 0xFFFFFFFF for v in (two(rng, count, name) if arguments == 2 else one(rng, count))))
    done = subprocess.run([os.environ['MSR_PROGRAM'], name], input=values.tobytes(), capture_output=True, check=True)
    ours, game = array('I', done.stdout), Game(ADDRESSES[name], arguments)
    total = wrong = 0
    for at in range(0, len(values), BLOCK * arguments):
        given = values[at:at + BLOCK * arguments]
        theirs = game.results(given)
        mine = ours[total:total + len(theirs)]
        if mine != theirs:
            for i, (a, b) in enumerate(zip(mine, theirs)):
                if a != b:
                    wrong += 1
                    if wrong <= 8:
                        given_here = ', '.join(f'0x{v:08X}' for v in given[i * arguments:(i + 1) * arguments])
                        print(f'FAIL: {name}({given_here}): the original gives 0x{b:08X}, ours 0x{a:08X}')
        total += len(theirs)
    if len(ours) != total:
        print(f'FAIL: ours answered {len(ours)} of {total}')
        return 1
    print(f'{total} calls, {wrong} different')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
