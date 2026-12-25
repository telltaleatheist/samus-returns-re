"""Where widgets are: the arithmetic of places, turns and edges."""
import math

from harness import floats
from harness.differential import Block, Case, Object, differential
from menus.widgets import pair, placement

SOURCES = ["src/game/menus/placement.cpp", "src/game/math/vector2.cpp", "src/game/math/interpolate.cpp"]
INCLUDE = '#include "crt/arm_float.h"\n#include "game/menus/placement.h"\nusing namespace msr;\nusing namespace msr::game;\n'
# An endless angle isn't tried: the C library's remainder then sets errno, which ours doesn't keep.
ODD = [0.0, 1.0, -1.0, math.pi, 1e-40, 1e30, floats.bits(0x7FC00000)]


def number(rng, *more):
    return rng.choice([rng.choice([*ODD, *more]), rng.uniform(-10, 10)])


@differential(0x00204A8C, takes=["f32", "pointer", "pointer"], returns="void", sources=["src/game/math/vector2.cpp"], glue=INCLUDE + """
extern "C" void ours(float steps, float* sine, float* cosine) { table_sin_cos(steps, *sine, *cosine); }
""")
def table_sin_cos_00204A8C(rng):
    steps = [*ODD, *range(257), -64.0, 65535.5, 65536.0, 65536.5, -70000.25, *(rng.uniform(-300, 300) for _ in range(200))]
    for step in steps:
        yield Case(step, Block(bytes(4)), Block(bytes(4)))


@differential(0x0020153C, takes=["pointer", "f32"], returns="f32x2", sources=["src/game/math/vector2.cpp"], glue=INCLUDE + """
extern "C" Vector2 ours(const Vector2* v, float angle) { return turned(*v, angle); }
""")
def turned_0020153C(rng):
    for _ in range(200):
        yield Case(pair(number(rng, math.inf), number(rng, -math.inf)), number(rng))


def given(rng, odd=False):
    p = Object("Placement", **placement(rng))
    if odd:
        p.rows[0].update(m_angle=number(rng), m_position=[number(rng), number(rng)], m_size=[number(rng), number(rng)],
                         m_scale=[number(rng), number(rng, math.inf)])
    return p


@differential(0x001EC178, takes=["pointer", "pointer"], returns="f32x2", sources=SOURCES,
              glue=INCLUDE + 'extern "C" Vector2 ours(const Placement* p, const Vector2* v) { return p->outside(*v); }')
def placement_outside_001EC178(rng):
    for i in range(200):
        yield Case(given(rng, i % 4 == 0), pair(number(rng), number(rng)))


@differential(0x00212E00, takes=["pointer", "pointer"], returns="f32x2", sources=SOURCES,
              glue=INCLUDE + 'extern "C" Vector2 ours(const Placement* p, const Vector2* v) { return p->place_of(*v); }')
def placement_place_of_00212E00(rng):
    for i in range(200):
        yield Case(given(rng, i % 4 == 0), pair(number(rng), number(rng)))


@differential(0x001FB71C, takes=["pointer", "pointer", "pointer"], returns="void", sources=SOURCES,
              glue=INCLUDE + 'extern "C" void ours(const Placement* p, Vector2* a, Vector2* b) { p->box(*a, *b); }')
def placement_box_001FB71C(rng):
    for i in range(300):
        yield Case(given(rng, i % 4 == 0), pair(0.0, 0.0), pair(0.0, 0.0))


@differential(0x001D897C, takes=["pointer", "pointer"], returns="f32x2", sources=SOURCES, glue=INCLUDE + """
extern "C" Vector2 ours(const Placement* p, const Placement* parent) { return p->origin_in(parent->m_size); }
""")
def placement_origin_in_001D897C(rng):
    for i in range(400):
        case = given(rng, i % 4 == 0)
        if i % 20 == 7:
            case.rows[0].update(m_across=4, m_down=rng.randrange(6))      # no such edge: as the origin
        yield Case(case, given(rng, i % 8 == 0))


@differential(0x005CB160, takes=["pointer"], returns="f32x2", sources=SOURCES,
              glue=INCLUDE + 'extern "C" Vector2 ours(const Placement* p) { return p->origin_in({1, 1}); }')
def placement_origin_005CB160(rng):
    for i in range(100):
        yield Case(given(rng, i % 4 == 0))


@differential(0x001BD2D4, takes=["pointer", "u32", "u32"], returns="f32x2", sources=SOURCES, glue=INCLUDE + """
extern "C" Vector2 ours(const Placement* p, uint32_t across, uint32_t down) { return p->place_of_edge(Edge(across), Edge(down)); }
""")
def placement_place_of_edge_001BD2D4(rng):
    for i in range(300):
        yield Case(given(rng, i % 4 == 0), rng.randrange(5), rng.randrange(5))


@differential(0x001D8ACC, takes=["pointer", "pointer", "pointer", "u32", "u32"], returns="void", sources=SOURCES, glue=INCLUDE + """
extern "C" void ours(const Placement* parent, Placement* result, const Placement* own, uint32_t parent_changes, uint32_t changes) {
    combine(*parent, *result, *own, parent_changes, changes);
}
""")
def placement_combine_001D8ACC(rng):
    for i in range(400):
        yield Case(given(rng, i % 5 == 0), given(rng), given(rng, i % 7 == 0), rng.choice([0, 1, 2, 4, 0x10, 0x12, 0xFFFFFFFF]),
                   rng.choice([0, 1, 0xFE, 0xFFFFFFFF, 0xFFFFFFFF]))
