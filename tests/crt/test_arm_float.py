"""The float helpers of src/crt/arm_float.h, and the arithmetic C++ is left to do by itself, each against the original's own
instruction."""
import struct

from harness import floats
from harness.floats import SPECIAL, bits, draw
from harness.instructions import CONDITIONS, instructions

HEADER = """
#include "crt/arm_float.h"
using namespace msr::crt;
"""


def one(rng, count=2000):
    for value in SPECIAL:
        yield value,
    for _ in range(count):
        yield draw(rng),


def several(rng, how_many, count=3000):
    """Every special float with every other in the first two places, then drawn ones."""
    for a in SPECIAL:
        for b in SPECIAL:
            yield a, b, *(draw(rng) for _ in range(how_many - 2))
    for _ in range(count):
        yield tuple(draw(rng) for _ in range(how_many))


@instructions(0x0012EEC0, "vcvt.s32.f32 s1, s0", takes={"s0": "f32"}, gives={"s1": "u32"},
              glue=HEADER + 'extern "C" int32_t ours(float x) { return to_s32(x); }')
def float_to_s32(rng):
    yield from one(rng)


@instructions(0x0012538C, "vcvt.u32.f32 s0, s0", takes={"s0": "f32"}, gives={"s0": "u32"},
              glue=HEADER + 'extern "C" uint32_t ours(float x) { return to_u32(x); }')
def float_to_u32(rng):
    yield from one(rng)


@instructions(0x0016A050, "vcvt.f64.f32 d0, s0", takes={"s0": "f32"}, gives={"d0": "f64"},
              glue=HEADER + 'extern "C" double ours(float x) { return to_f64(x); }')
def float_to_f64(rng):
    yield from one(rng)


@instructions(0x001C4214, "vcvt.f32.f64 s0, d0", takes={"d0": "f64"}, gives={"s0": "f32"},
              glue=HEADER + 'extern "C" float ours(double x) { return to_f32(x); }')
def float_to_f32(rng):
    for value in SPECIAL:
        if value & 0x7F800000 != 0x7F800000:
            yield struct.unpack("<f", struct.pack("<I", value))[0],
    for sign in (0, 1 << 63):
        for pattern in (0, 1, 0x7FF0 << 48, 0x7FF8 << 48, 0x7FF0 << 48 | 1, 0x7FF8 << 48 | 5, 0x3810 << 48, (0x3810 << 48) - 1, (0x3810 << 48) + 1):
            yield bits(sign | pattern),
    for _ in range(3000):
        yield floats.wide(rng),


@instructions(0x0012EEC4, "vcvt.f32.s32 s1, s1", takes={"s1": "u32"}, gives={"s1": "f32"},
              glue='extern "C" float ours(int x) { return static_cast<float>(x); }')
def float_s32_to_float(rng):
    yield from integers(rng)


@instructions(0x00112C44, "vcvt.f32.u32 s0, s0", takes={"s0": "u32"}, gives={"s0": "f32"},
              glue='extern "C" float ours(unsigned x) { return static_cast<float>(x); }')
def float_u32_to_float(rng):
    yield from integers(rng)


def integers(rng):
    for power in range(33):
        for near in (-1, 0, 1):
            yield (1 << power) + near,
    for bit in range(24, 32):   # halfway between two floats, and one to each side
        for near in (-1, 0, 1):
            yield (1 << bit) + (rng.getrandbits(8) << bit - 22) + (1 << bit - 24) + near,
    for _ in range(1000):
        yield rng.getrandbits(32) >> rng.randrange(32),


@instructions(0x0010C700, "vcmpe.f32 s1, s0; vmrs apsr_nzcv, fpscr", count=2, takes={"s1": "f32", "s0": "f32"},
              gives={"cpsr": "conditions"}, glue=HEADER + """
extern "C" unsigned ours(float a, float b) {
    const bool holds[] = {a == b, a != b, ge_or_nan(a, b), a < b, a < b, ge_or_nan(a, b), a != a || b != b, a == a && b == b,
                          gt_or_nan(a, b), a <= b, a >= b, lt_or_nan(a, b), a > b, le_or_nan(a, b)};   // in CONDITIONS' order
    unsigned out = 0;
    for (int i = 0; i < 14; ++i) out |= unsigned{holds[i]} << i;
    return out;
}""")
def float_compares(rng):
    assert list(CONDITIONS) == "eq ne hs lo mi pl vs vc hi ls ge lt gt le".split()
    yield from several(rng, 2)
    for _ in range(500):
        value = draw(rng)
        yield value, bits(value ^ rng.choice((0, 1)))


# The original tests a float for zero by its bits in 35 places, so a denormal isn't one. shared/game_flags.txt keeps clang
# from making a float compare of it.
@instructions(0x001FB3A0, "vmov r3, s0; bics sb, r3, #0x80000000", count=2, takes={"s0": "f32"}, gives={"cpsr": "zero"},
              glue='#include <bit>\n' + HEADER + """
extern "C" unsigned ours(float x) { return (std::bit_cast<uint32_t>(x) & 0x7FFFFFFF) == 0; }""")
def float_bits_are_zero(rng):
    yield from one(rng)


# What needs no helper once the thread is in the game's mode, but canonical() where a NaN's bits can be seen.
@instructions(0x001FE6DC, "vadd.f32 s1, s0, s1", takes={"s0": "f32", "s1": "f32"}, gives={"s1": "f32"},
              glue=HEADER + 'extern "C" float ours(float a, float b) { return canonical(a + b); }')
def float_add(rng):
    yield from several(rng, 2)


@instructions(0x001B2818, "vmul.f32 s0, s0, s2", takes={"s0": "f32", "s2": "f32"}, gives={"s0": "f32"},
              glue=HEADER + 'extern "C" float ours(float a, float b) { return canonical(a * b); }')
def float_multiply(rng):
    yield from several(rng, 2)


@instructions(0x00112CD0, "vdiv.f32 s3, s2, s0", takes={"s2": "f32", "s0": "f32"}, gives={"s3": "f32"},
              glue=HEADER + 'extern "C" float ours(float a, float b) { return canonical(a / b); }')
def float_divide(rng):
    yield from several(rng, 2)


@instructions(0x00136E08, "vsqrt.f32 s6, s2", takes={"s2": "f32"}, gives={"s6": "f32"},
              glue='#include <cmath>\n' + HEADER + 'extern "C" float ours(float x) { return canonical(std::sqrt(x)); }')
def float_square_root(rng):
    yield from one(rng)


def sums(rng):
    """Three floats, the sum often close to the product, where one rounding instead of two shows."""
    yield from several(rng, 3)
    for _ in range(3000):
        n, m = draw(rng, "ordinary"), draw(rng, "ordinary")
        product = floats.of(struct.unpack("<f", n.to_bytes(4, "little"))[0] * struct.unpack("<f", m.to_bytes(4, "little"))[0])
        yield n, m, bits(product + rng.randrange(-2, 3) ^ rng.getrandbits(1) << 31)


@instructions(0x0010C960, "vmla.f32 s2, s1, s3", takes={"s1": "f32", "s3": "f32", "s2": "f32"}, gives={"s2": "f32"},
              glue=HEADER + 'extern "C" float ours(float n, float m, float d) { return canonical(d + n * m); }')
def float_multiply_add(rng):
    yield from sums(rng)


@instructions(0x00137048, "vmls.f32 s0, s18, s1", takes={"s18": "f32", "s1": "f32", "s0": "f32"}, gives={"s0": "f32"},
              glue=HEADER + 'extern "C" float ours(float n, float m, float d) { return canonical(d - n * m); }')
def float_multiply_subtract(rng):
    yield from sums(rng)


@instructions(0x0013C334, "vnmls.f32 s16, s0, s17", takes={"s0": "f32", "s17": "f32", "s16": "f32"}, gives={"s16": "f32"},
              glue=HEADER + 'extern "C" float ours(float n, float m, float d) { return canonical(n * m - d); }')
def float_multiply_subtract_from(rng):
    yield from sums(rng)


@instructions(0x001B4714, "vnmul.f32 s5, s5, s0", takes={"s5": "f32", "s0": "f32"}, gives={"s5": "f32"},
              glue=HEADER + 'extern "C" float ours(float a, float b) { return -canonical(a * b); }')
def float_multiply_negate(rng):
    yield from several(rng, 2)
