"""The game's small float functions."""
from harness.differential import Case, Object, differential
from harness.floats import SPECIAL, bits, draw, of


# 621 callers, every one a bl; they pass vectors of objects or of their own stack.
@differential(0x001B280C, takes=["pointer", "f32"], returns="f32x3", sources=["src/game/math/vector3.cpp"], glue="""
#include "game/math/vector3.h"
extern "C" msr::Vector3 ours(const msr::Vector3* v, float by) { return msr::scaled(*v, by); }
""")
def vector3_scaled_001B280C(rng):
    for x in SPECIAL:
        yield Case(Object("Vector3", x=x, y=1.5, z=rng.choice(SPECIAL)), rng.choice(SPECIAL))
    for _ in range(400):
        yield Case(Object("Vector3", x=draw(rng), y=draw(rng), z=draw(rng)), draw(rng))


# 353 callers, every one a bl.
@differential(0x00522904, takes=["f32", "f32", "f32"], returns="f32", sources=["src/game/math/interpolate.cpp"], glue="""
#include "game/math/interpolate.h"
extern "C" float ours(float a, float b, float t) { return msr::interpolate(a, b, t); }
""")
def interpolate_00522904(rng):
    for t in SPECIAL:
        yield Case(1.25, -3.0, t)
        yield Case(rng.choice(SPECIAL), rng.choice(SPECIAL), t)
    for _ in range(1500):
        yield Case(draw(rng, "ordinary"), draw(rng, "ordinary"), bits(of(rng.random())))
    for _ in range(500):
        yield Case(draw(rng), draw(rng), draw(rng))
