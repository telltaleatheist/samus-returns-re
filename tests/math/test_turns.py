"""A place, a turn and a scale as one matrix, against the original's. Compared bit by bit."""
import math
import struct

from harness.differential import Case, Object, differential
from harness.floats import SPECIAL, draw


def vector(rng, value):
    return Object("Vector3", **{axis: value() for axis in "xyz"})


@differential(0x001E49E4, takes=["pointer"] * 4, returns="void", sources=["src/game/math/matrix.cpp"], glue="""
#include "game/math/matrix.h"
extern "C" void ours(msr::Matrix* out, const msr::Vector3* place, const msr::Vector3* angles, const msr::Vector3* scale) {
    *out = msr::place_turn_and_scale(*place, *angles, *scale);
}
""")
def place_turn_and_scale_001E49E4(rng):
    def angle():
        return rng.choice((0.0, -0.0, math.pi / 2, -math.pi, rng.uniform(-7, 7), rng.uniform(-7, 7), rng.uniform(-7, 7), rng.uniform(-5000, 5000), rng.uniform(-1e9, 1e9)))
    for i in range(400):
        near = i % 4 != 0
        yield Case(Object("Matrix"), vector(rng, lambda: rng.uniform(-900, 900) if near else draw(rng)), vector(rng, angle),
                   vector(rng, lambda: rng.uniform(-3, 3) if near else rng.choice(SPECIAL)))


def turned(rng, near):
    """Turned about any axis by up to all the way round, stretched, and placed."""
    x, y, z, w = (rng.gauss(0, 1) for _ in range(4))
    by = math.sqrt(x * x + y * y + z * z + w * w)
    x, y, z, w = x / by, y / by, z / by, w / by
    rows = [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), rng.uniform(-90, 90), 2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), rng.uniform(-90, 90),
            2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), rng.uniform(-90, 90), 0.0, 0.0, 0.0, 1.0]
    if not near:
        rows[rng.randrange(12)] = rng.choice(SPECIAL)
    return Object("Matrix", rows=[number * (scale if i % 4 < 3 else 1) for i, number in enumerate(rows)] if near and (scale := rng.choice((1, 1, 0.7, 3))) else rows)


@differential(0x00521CB0, takes=["f32"] + ["pointer"] * 3, returns="void", sources=["src/game/math/matrix.cpp"], glue="""
#include "game/math/matrix.h"
extern "C" void ours(float share, msr::Matrix* out, const msr::Matrix* a, const msr::Matrix* b) { *out = msr::between(*a, *b, share); }
""")
def between_00521CB0(rng):
    for i in range(400):
        near = i % 4 != 0
        yield Case(rng.choice((0.0, 1.0, 0.5, rng.random(), rng.random(), rng.uniform(-1, 2), rng.choice(SPECIAL))), Object("Matrix"), turned(rng, near), turned(rng, near))


@differential(0x0052264C, takes=["f32"] + ["pointer"] * 3, returns="void", sources=["src/game/math/quaternion.cpp", "src/crt/float_math.cpp"], glue="""
#include "game/math/quaternion.h"
extern "C" void ours(float share, msr::Matrix* out, const msr::Matrix* a, const msr::Matrix* b) { *out = msr::turned_between(*a, *b, share); }
""")
def turned_between_0052264C(rng):
    for i in range(400):
        near = i % 4 != 0
        a = turned(rng, near)
        yield Case(rng.choice((0.0, 1.0, 0.5, rng.random(), rng.random(), rng.uniform(-1, 2))), Object("Matrix"), a, a if i % 9 == 1 else turned(rng, near))


@differential(0x001B5364, takes=["f32"] * 3 + ["u32"], returns="f32", sources=["src/game/math/interpolate.cpp"], glue="""
#include "game/math/interpolate.h"
extern "C" float ours(float x, float low, float high, unsigned past_end) { return msr::held_between(x, low, high, past_end); }
""")
def held_between_001B5364(rng):
    # Not tried with a kind that goes on: what has no remainder. The original's C library then sets errno, which ours doesn't keep.
    # Nor two ends less than 1e-30 apart: its remainder is another there.
    for past_end in range(4):
        cases = [(x, 0.0, 30.0) for x in (*SPECIAL, 0.0, 30.0, 30.5, 60.0, 90.0, -0.25, -30.0, -44.0, 7.5)]
        for _ in range(60):
            low = rng.choice((0.0, rng.uniform(-9, 9)))
            cases += [(rng.uniform(-300, 300), low, low + rng.uniform(0, 40)), (rng.uniform(-9, 9), rng.choice(SPECIAL), rng.choice(SPECIAL))]
        for x, low, high in cases:
            at, start, end = (struct.unpack("<f", struct.pack("<I", v))[0] if isinstance(v, int) else v for v in (x, low, high))
            if past_end in (0, 3) or not (abs(at - start) > 3.4e38 or abs(end - start) < 1e-30):
                yield Case(x, low, high, past_end)
