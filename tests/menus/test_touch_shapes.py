"""Whether a point lies in a shape of the menus, against the original's, both ways that it has of telling."""
from harness.differential import Array, Case, Object, differential

SHAPES = {
    "square": [(0.25, 0.25), (0.75, 0.25), (0.75, 0.75), (0.25, 0.75)],
    "square the other way": [(0.25, 0.75), (0.75, 0.75), (0.75, 0.25), (0.25, 0.25)],
    "bent": [(0.1, 0.1), (0.9, 0.1), (0.9, 0.9), (0.5, 0.3), (0.1, 0.9)],
    "on its corner": [(0.5, 0.1), (0.9, 0.5), (0.5, 0.9), (0.1, 0.5)],     # sides along the line that the menus look
    "large": [(10.0, 10.0), (200.0, 30.0), (180.0, 220.0), (100.0, 90.0), (20.0, 200.0)],
    "two points": [(0.2, 0.2), (0.8, 0.8)], "a point": [(0.5, 0.5)], "nothing": [],
}


GLUE = """
#include "game/menus/touch_shape.h"
namespace msr::game {
class MenuManager;
MenuManager* g_menus;
}
extern "C" uint32_t ours(const msr::game::TouchShape* shape, const msr::Vector2* at, uint32_t by) { return shape->holds(*at, by != 0); }
"""


@differential(0x006BE234, takes=["pointer", "pointer", "u32"], returns="u32", sources=["src/game/menus/touch_shape.cpp", "src/game/base/string_id.cpp"], glue=GLUE)
def shape_holds_006BE234(rng):
    for points in SHAPES.values():
        size = max((max(p) for p in points), default=1)
        at = [*points, *((x * size / 6, y * size / 6) for x in range(-1, 8) for y in range(-1, 8)), (size * 0.5, size * 0.5), (float("nan"), 0.5)]
        at += [(p[0] - size / 8, p[1] - size / 8) for p in points]          # looking right at a corner
        at += [(rng.uniform(0, size), rng.uniform(0, size)) for _ in range(12)]
        for by in (0, 1):
            for x, y in at:
                yield Case(shape(points), Object("Vector2", x=x, y=y), by)
    for more in (dict(m_is_closed=0), dict(m_box_out_of_date=0, m_least_x=0.0, m_least_y=0.0, m_most_x=0.3, m_most_y=0.3)):
        yield Case(shape(SHAPES["square"], **more), Object("Vector2", x=0.5, y=0.5), 0)


def shape(points, **members):
    rows = [dict(x=x, y=y, z=0.0) for x, y in points]
    held = {"data_": Array("Vector3", rows) if rows else None, "count_": len(rows), "room_": len(rows), "step_": 4, "grows_on_access_": True}
    return Object("TouchShape", **{**dict(m_points=held, m_is_closed=1, m_box_out_of_date=1, m_least_x=0.0, m_least_y=0.0, m_most_x=0.0, m_most_y=0.0), **members})
