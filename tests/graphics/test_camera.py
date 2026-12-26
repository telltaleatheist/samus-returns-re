"""The camera: where it looks, its matrices, the space it sees, and what is in it, against the original's bit by bit."""
import math

from engine.calls import Calls
from graphics.layers import BACK, pointers
from harness.differential import Case, Global, Object, differential
from harness.heap import Heap

GRAPHICS = "src/game/graphics/"
SOURCES = [GRAPHICS + "camera.cpp", GRAPHICS + "bounds.cpp", GRAPHICS + "object_place.cpp", "src/game/math/angles.cpp", GRAPHICS + "scene_objects.cpp", GRAPHICS + "flat_objects.cpp",
           "src/game/base/list.cpp", "src/game/graphics/color_mixing.cpp", "src/game/math/matrix.cpp", "src/game/math/directions.cpp", "src/game/math/vector3.cpp", "src/crt/float_math.cpp"]
GLUE = """
#include "game/graphics/drawer.h"
#include "game/graphics/flat_objects.h"
#include "game/graphics/scene.h"
void calls_during(const char*) {}
namespace msr::game {
Drawer* g_drawer;
DrawDefaults g_draw_defaults;
ShownRange g_shown;
DrawnItem* g_pass_items[0x400];
struct Items { msr::List<DrawnItem*> list; };   // +0x00
}
using msr::Vector3;
using namespace msr::game;
"""



class Back(Calls):
    def _begin(self, *_):
        self.write(BACK, 0, 0, 0xBF800000)

    def before_original(self, original, case):
        self.case, self.notes, self._asked = case, [], {}


def camera_test(address, call, takes=("pointer",), parameters="", type="CameraView", returns="void"):
    return differential(address, takes=list(takes), returns=returns, sources=SOURCES, additions=[Back({}, at=address, before=True), Heap()],
                        glue=f'{GLUE}extern "C" {returns} ours({type}* p{parameters}) {{ {call}; }}')


def point(rng, far=3000):
    return dict(zip("xyz", (rng.choice((0.0, rng.uniform(-far, far), rng.uniform(-far, far))) for _ in range(3))))


def one_long(rng, straight=False):
    if straight:
        return rng.choice((dict(x=0.0, y=0.0, z=-1.0), dict(x=0.0, y=1.0, z=0.0), dict(x=0.01, y=-0.9995, z=0.02)))
    way = [rng.uniform(-1, 1) for _ in range(3)]
    size = math.dist(way, (0, 0, 0))
    return {axis: x / size for axis, x in zip("xyz", way)}


def view(rng, i=1, **more):
    """One of the game's: by the menus' and the world's fields of view, now and then rolled, carried or straight down."""
    half = math.radians(rng.uniform(10, 45))
    return Object("CameraView", **{**dict(
        m_eye=point(rng), m_ahead=one_long(rng, i % 5 == 0), m_distance=rng.uniform(1, 4000), m_target=point(rng), m_field=math.degrees(2 * half), m_field_down=half * 1.3,
        m_width_at_1=math.tan(half), m_height_at_1=math.tan(half * 0.65), m_scale=rng.choice((15000.0, 100000.0, rng.uniform(200, 9000))), m_nearest=rng.uniform(1, 100),
        m_width_by_height=rng.choice((1.0, 5 / 3, 4 / 3)), m_roll=rng.choice((0.0, 0.0005, rng.uniform(-3, 3))), m_keeps_target=0, m_is_carried=0,
        m_carried_eye=point(rng), m_carried_target=point(rng), m_carried_roll=rng.uniform(-1, 1), m_carried_field=rng.uniform(0.1, 1.5), m_carrier=point(rng),
        m_carrier_angles=point(rng, 3), m_matrices=Object("CameraMatrices")), **more})


def slanted(by):
    return Global("g_drawer", value=Object("Drawer", m_slanted_view=by))


@camera_test(0x00586974, "p->work_out()")
def camera_works_out_00586974(rng):
    """Free, carried, and carried with its own target; rolled, straight down, and looking so far aslant that it sees less far."""
    for i in range(90):
        yield Case(view(rng, i, m_is_carried=i % 3 > 0, m_keeps_target=i % 3 > 1, **({"m_carrier_angles": dict(x=0.0, y=0.0, z=0.0)} if i % 7 == 0 else {})),
                   uses=[slanted((0.0, 1.0, 0.4)[i // 3 % 3])])


@camera_test(0x0017463C, "p->set_eye(*eye)", ("pointer", "pointer"), ", const Vector3* eye")
def camera_eye_0017463C(rng):
    for i in range(24):
        yield Case(view(rng, i, m_is_carried=i % 8 == 7, m_keeps_target=i % 2), Object("Vector3", **point(rng, 1 if i % 5 == 0 else 3000)))


@camera_test(0x0017478C, "p->set_target(*target)", ("pointer", "pointer"), ", const Vector3* target")
def camera_target_0017478C(rng):
    for i in range(24):
        it = view(rng, i, m_is_carried=i % 4 > 1, m_keeps_target=i % 2)
        yield Case(it, Object("Vector3", **(it.rows[0]["m_eye"] if i % 6 == 0 else point(rng))))


@camera_test(0x00199884, "p->look_back(*eye, field, farthest)", ("pointer", "f32", "f32", "f32", "pointer"), ", float field, float, float farthest, const Vector3* eye")
def camera_looks_back_00199884(rng):
    for i in range(16):
        yield Case(view(rng), rng.uniform(5, 120), 30.0, rng.uniform(500, 20000), Object("Vector3", **point(rng, 1 if i % 4 == 0 else 3000)))


@camera_test(0x0015573C, "p->look_back(field, nearest, farthest)", ("pointer", "f32", "f32", "f32"), ", float field, float nearest, float farthest")
def camera_looks_back_0015573C(rng):
    for _ in range(8):
        yield Case(view(rng), rng.uniform(5, 120), rng.uniform(1, 50), rng.uniform(500, 20000))


def held(rng, i, **more):
    """A camera with its place as the game leaves it: told, with angles of their own."""
    at = point(rng)
    rows = [1, 0, 0, at["x"], 0, 1, 0, at["y"], 0, 0, 1, at["z"], 0, 0, 0, 1]
    return Object("SceneCamera", **{**dict(m_view=view(rng, i), m_layer=None, m_place=dict(m_matrix=rows, m_angles=dict(x=0.0, y=0.0, z=0.0), m_scale=dict(x=1.0, y=1.0, z=1.0), m_known=7),
                                           m_on=1, m_moved=0, m_refilled=0), **more})


@camera_test(0x0057E82C, "p->step(delta)", ("pointer", "f32"), ", float delta", type="SceneCamera")
def camera_steps_0057E82C(rng):
    for i in range(32):
        it = held(rng, i, m_on=i % 16 > 0, m_moved=i % 2, m_refilled=i // 2 % 2)
        it.rows[0]["m_view"].rows[0].update(m_was_carried=i // 4 % 2, m_is_carried=i // 8 % 2)
        yield Case(it, 0.033, uses=[slanted(1.0)])


@camera_test(0x0012A760, "p->look_at(*target)", ("pointer", "pointer"), ", const Vector3* target", type="SceneCamera")
def camera_looks_at_0012A760(rng):
    for i in range(6):
        yield Case(held(rng, i), Object("Vector3", **point(rng)), uses=[slanted(1.0)])


@camera_test(0x001D62AC, "p->set_radius(radius)", ("pointer", "f32"), ", float radius", type="Bounds")
def bounds_radius_001D62AC(rng):
    for radius in (0.0, -1.0, 0.00001, 0.7, 1.0, 123.456, 900.0, 1e6):
        yield Case(Object("Bounds", m_radius=5.0, m_has_none=0), radius)


# --- what it sees ---
def looking(**more):
    """From 0, 0, 0 along z, half as high as wide, from 10 to 1000."""
    slope = 1 / math.sqrt(2)
    flat = 1 / math.sqrt(1.25)
    sides = [(0, flat, -flat / 2, 0), (0, -flat, -flat / 2, 0), (-slope, 0, -slope, 0), (slope, 0, -slope, 0), (0, 0, 1, -1000), (0, 0, -1, 10)]
    half = math.radians(46)
    return Object("CameraView", **{**dict(
        m_eye=dict(x=0.0, y=0.0, z=0.0), m_ahead=dict(x=0.0, y=0.0, z=1.0), m_sine=math.sin(half), m_cosine=math.cos(half), m_tangent=math.tan(half),
        m_sides=[float(x) for side in sides for x in side],
        m_whole_sides=[int(x * by) for side in sides for x, by in zip(side, (1000, 1000, 1000, 10000))]), **more})


def places(rng, count):
    """Inside, across each side, and out."""
    yield from ((0, 0, 500), (0, 0, 0), (0, 0, 1040), (0, 0, 1060), (0, 0, -30), (300, 0, 300), (320, 0, 200), (0, 200, 300), (0, -170, 300), (0, 600, 300), (-900, 0, 100))
    for _ in range(count):
        yield rng.uniform(-900, 900), rng.uniform(-500, 500), rng.uniform(-100, 1200)


@differential(0x0019E6F0, takes=["pointer", *["f32"] * 4], returns="bool", sources=SOURCES,
              glue=GLUE + 'extern "C" bool ours(const CameraView* view, float x, float y, float z, float radius) { return sphere_is_seen({x, y, z}, radius, view); }')
def sphere_is_seen_0019E6F0(rng):
    for at in places(rng, 40):
        yield Case(looking(), *at, 50.0)
    yield Case(looking(), 0, 900, 0, 0.00005)


@differential(0x001D9B1C, takes=["pointer", "pointer"], returns="bool", sources=SOURCES,
              glue=GLUE + 'extern "C" bool ours(const CameraView* view, Bounds* bounds) { return bounds->m_has_none || is_seen(*bounds, *view, false); }')
def pool_item_is_seen_001D9B1C(rng):
    for at in places(rng, 40):
        yield Case(looking(), Object("Bounds", m_whole_radius=rng.choice((5, 50, 200)) * 10000, m_whole_center=[int(10 * x) for x in at], m_has_none=int(rng.random() < 0.1), m_hid_by=rng.randrange(6)))
    for more in (-1, 0, 1):          # what only touches a side is out
        yield Case(looking(m_whole_sides=[*[0, 0, 0, -99999999] * 5, 0, 0, 1000, 0]),
                   Object("Bounds", m_whole_radius=50000 + more, m_whole_center=[0, 0, 50], m_has_none=0, m_hid_by=5))


@camera_test(0x005827F4, "p->gather(*objects, items->list, as_before)", ("pointer", "pointer", "pointer", "u32"), ", PassObjects* objects, Items* items, bool as_before",
             type="ItemGatherer")
def camera_gathers_005827F4(rng):
    """Cameras, for each has an item and the calls of any thing."""
    for i, as_before in enumerate((0, 0, 0, 1, 0)):
        things = []
        for at in places(rng, 25) if i < 4 else ():
            radius = rng.choice((5, 50, 200))
            things.append(Object("SceneCamera", m_view=Object("CameraView"), m_seen=rng.getrandbits(1), m_left_out=rng.random() < 0.2, m_can_be_unseen=rng.random() < 0.9,
                                 m_bounds=dict(m_whole_radius=radius * 10000, m_whole_center=[int(10 * x) for x in at], m_has_none=rng.random() < 0.1, m_hid_by=rng.randrange(6))))
        objects = Object("FlatObjects", **{f"m_shown[{n}]": thing for n, thing in enumerate(things)}, m_shown_count=len(things))
        yield Case(Object("ItemGatherer", m_camera=Object("SceneCamera", m_view=looking())), objects,
                   Object("Items", list=pointers([Object("CameraView")], 64)), as_before)
