"""A place, a turn and a scale as one matrix, against the original's. Compared bit by bit."""
import math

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
