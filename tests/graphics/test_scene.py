"""The scene against the original's: what it is made of, which passes step and draw, in which order, and what each hands to its
drawer. What isn't ported (the objects, the drawers, the test of what a camera sees) is a note of the call on both sides."""
import itertools

from engine.calls import PAGE, Calls
from harness.differential import Block, Case, Global, Object, Pointers, differential
from harness.floats import SPECIAL, bits
from harness.heap import Heap

SOURCES = ["src/game/graphics/scene.cpp", "src/game/graphics/scene_objects.cpp", "src/game/graphics/flat_objects.cpp", "src/game/graphics/camera.cpp",
           "src/game/graphics/bounds.cpp", "src/game/graphics/object_place.cpp", "src/game/math/angles.cpp", "src/game/math/matrix.cpp", "src/game/math/directions.cpp", "src/game/math/vector3.cpp", "src/crt/float_math.cpp", "src/game/base/list.cpp",
           "src/game/graphics/light_in_pass.cpp", "src/game/engine/game_clock.cpp", "src/platform/clock/system_tick.cpp", "src/crt/random.cpp"]
FUNCTION = [PAGE + 0x10 * i for i in range(16)]
BEGIN, STEP, ALL, READY, ITEM, DRAW, SET_CAMERA, GATHER, START_DRAWER, STOP_DRAWER, START_GATHERER, STOP_GATHERER = FUNCTION[:12]
OBJECTS, OBJECT, DRAWER, GATHERER = (PAGE + 0x800 + 0x100 * i for i in range(4))
SLOTS = {OBJECTS + 0x10: BEGIN, OBJECTS + 0x14: STEP, OBJECTS + 0x34: ALL, OBJECT + 0x30: READY, OBJECT + 0x44: ITEM,
         DRAWER + 0x08: START_DRAWER, DRAWER + 0x0C: STOP_DRAWER, DRAWER + 0x10: DRAW,
         GATHERER + 0x08: START_GATHERER, GATHERER + 0x0C: STOP_GATHERER, GATHERER + 0x10: SET_CAMERA, GATHERER + 0x14: GATHER}

GLUE = f"""
#include <new>
#include "game/graphics/item_pools.h"
#include "game/graphics/scene.h"
#include "game/graphics/scene_steps.h"
namespace msr::game {{
struct Drawer;
Drawer* g_drawer;
// vtable 0x{OBJECT:08X}
struct TestObject : PassObject {{
    void make_ready(bool now) override {{ note("ready %u %d", id, now); }}
    DrawnItem* item() override {{ note("item %u", id); return drawn; }}
    uint32_t id;                                            // +0xE0
    DrawnItem* drawn;                                       // +0xE4
}};
// vtable 0x{OBJECTS:08X}
struct TestObjects : PassObjects {{
    void begin_frame() override {{ note("begin %u", id); }}
    void step(float delta) override {{ note("step %u %08X", id, shown(delta)); }}
    PassObject* const* all(uint32_t* n) override {{ note("all %u", id); *n = count; return list; }}
    bool add(PassObject&) override {{ return false; }}
    bool remove(PassObject&) override {{ return false; }}
    void show(PassObject&) override {{}}
    void hide(PassObject&) override {{}}
    void start_steps(PassObject&) override {{}}
    void stop_steps(PassObject&) override {{}}
    void delete_all() override {{}}
    void leave_out(bool) override {{}}
    void order_changed() override {{}}
    uint32_t id;                                            // +0x04
    uint32_t count;                                         // +0x08
    PassObject** list;                                      // +0x0C
}};
// vtable 0x{DRAWER:08X}
struct TestDrawer : ItemDrawer {{
    void start() override {{ note("start drawer %u", id); }}
    void stop() override {{ note("stop drawer %u", id); }}
    void draw(const PassLook& l, const CameraView* view, DrawnItem* const* items, uint32_t count) override {{
        note("draw %u %08X %08X %08X %08X view %u at %u %u %u %u %08X %08X clears %d %d items %u", id, shown(l.clear_color[0]), shown(l.clear_color[1]),
             shown(l.clear_color[2]), shown(l.clear_depth), view ? view->m_kind : 0, l.view->m_x, l.view->m_y, l.view->m_width, l.view->m_height,
             shown(l.view->m_nearest), shown(l.view->m_farthest), l.clears_color, l.clears_depth, count);
        for (uint32_t i = 0; i < count; ++i) note("of %u", items[i]->m_kind);
    }}
    uint32_t id;                                            // +0x04
}};
// vtable 0x{GATHERER:08X}
struct TestGatherer : ItemGatherer {{
    void start() override {{ note("start gatherer"); }}
    void stop() override {{ note("stop gatherer"); }}
    void set_camera(const SceneCamera* camera) override {{ note("gatherer's camera %u", camera->m_view->m_kind); }}
    void gather(PassObjects& objects, List<DrawnItem*>& items, bool m141) override {{
        note("gather %u %u %d", static_cast<TestObjects&>(objects).id, items.size(), m141);
        items.append(found);
    }}
    DrawnItem* found;                                       // +0x08
}};
ItemDrawer* make_item_drawer(uint32_t screen, bool world, bool overlay) {{ note("make drawer %u %d %d", screen, world, overlay); return nullptr; }}
void find_seen_large_items(const CameraView* view) {{ note("look through the large pool %u", view->m_kind); }}
SmallItemPool* g_small_items;
LargeItemPool* g_large_items;
void SmallItemPool::find_seen(const CameraView* view) {{ note("look through the small pool %u", view->m_kind); }}
void SmallItemPool::end_layer() {{ note("small pool's end"); }}
void LargeItemPool::end_layer() {{ note("large pool's end"); }}
}}
using namespace msr::game;
void calls_during(const char*) {{}}
"""


def flag(value):
    return int(value != 0)


def draw(calls):
    r, at = calls.reg, calls.reg("sp")
    view, look, color, depth = r("r1"), *(calls.word(at + i) for i in (0, 4, 8))
    place = [calls.word(look + 4 * i) for i in range(6)]
    calls.note("draw {} {:08X} {:08X} {:08X} {:08X} view {} at {} {} {} {} {:08X} {:08X} clears {} {} items {}".format(
        calls.word(r("r0") + 4), *(r(f"s{i}") for i in range(4)), calls.word(view) if view else 0, *place, flag(color), flag(depth), r("r3")))
    for i in range(r("r3")):
        calls.note(f"of {calls.word(calls.word(r('r2') + 4 * i))}")


def all_objects(calls):
    calls.note(f"all {calls.word(calls.reg('r0') + 4)}")
    calls.write(calls.reg("r1"), calls.word(calls.reg("r0") + 8))
    return calls.word(calls.reg("r0") + 0xC)


def item(calls):
    calls.note(f"item {calls.word(calls.reg('r0') + 0xE0)}")
    return calls.word(calls.reg("r0") + 0xE4)


def gather(calls):
    items = calls.reg("r2")
    calls.note(f"gather {calls.word(calls.reg('r1') + 4)} {calls.word(items + 4)} {flag(calls.reg('r3'))}")
    calls.write(calls.word(items), calls.word(calls.reg("r0") + 8))
    calls.write(items + 4, 1)


def says(form, *places):
    """A note of what the places hold: a register, or "*r1" for what it points to."""
    def called(calls):
        values = [calls.word(calls.reg(p[1:])) if p[0] == "*" else calls.word(calls.reg("r0") + 4) if p == "id" else calls.reg(p) for p in places]
        calls.note(form.format(*values))
    return called


CALLED = {BEGIN: says("begin {}", "id"), STEP: says("step {} {:08X}", "id", "s0"), ALL: all_objects, READY: lambda calls: calls.note(f"ready {calls.word(calls.reg('r0') + 0xE0)} {calls.reg('r1')}"), ITEM: item, DRAW: draw, GATHER: gather,
          SET_CAMERA: lambda calls: calls.note(f"gatherer's camera {calls.word(calls.word(calls.reg('r1') + 0xD8))}"),
          START_DRAWER: says("start drawer {}", "id"), STOP_DRAWER: says("stop drawer {}", "id"), START_GATHERER: says("start gatherer"),
          STOP_GATHERER: says("stop gatherer"),
          0x156578: says("make drawer {} {} {}", "r0", "r1", "r2"), 0x19AD68: says("look through the large pool {}", "*r0"),
          0x156564: says("look through the small pool {}", "*r0"), 0x19AD7C: says("small pool's end"), 0x19AD8C: says("large pool's end"),
          0x307608: lambda calls: (calls.write(0x70BFE0, 1), 1)[1]}   # the compiler's guard of a value made once


def arrange(calls, _case):
    for at, function in SLOTS.items():
        calls.write(at, function)


def tested(address, call, takes=("pointer",), parameters="", type="Scene", **more):
    return differential(address, takes=list(takes), returns="void", sources=SOURCES, additions=[Calls(CALLED, at=address, before=arrange), Heap()],
                        glue=f'{GLUE}extern "C" void ours({type}* p{parameters}) {{ {call}; }}', **more)


# --- what it is made of ---
@tested(0x0012AF00, "new (p) Scene", takes=("pointer", "u32"), parameters=", uint32_t")
def scene_is_made_0012AF00(rng):
    for half in (0, 1):
        yield Case(Object("Scene"), half, uses=[Global("g_shown", m_scene=None, m_last_is_made=0, m_first=0, m_last=0)])


# --- a pass ---
def view(id):
    return Object("SceneCamera", m_view=Object("CameraView", m_kind=id, m_part=0))


def item_of(id):
    """An item known by its kind, which nothing here looks at."""
    return Object("DrawnItem", m_kind=id, m_part=0, m_holder=None)


def objects(id, count):
    return Object("TestObjects", id=id, count=count, list=Pointers([
        Object("TestObject", id=100 * id + i, drawn=item_of(100 * id + i + 50)) for i in range(count)]) if count else None)


def layer(id, count=2, camera=True, things=True, first=0, second=0, only_seen=0, m141=0):
    return Object("SceneLayer", m_objects=objects(id, count) if things else None, m_camera=view(id) if camera else None, m_pass=None,
                  m_first_items=first, m_second_items=second, m_only_seen=only_seen, m141=m141)


def items(room=4, count=0):
    held = [item_of(900 + i) for i in range(count)]
    return dict(data_=Pointers(held + [None] * (room - count)), count_=count, room_=room, step_=10, grows_on_access_=1)


def kind(name, id=7, screen=0, count=0):
    drawer = Object("TestDrawer", id=id)
    if name != "WorldKind":
        return Object(name, m_camera=None, m_drawer=drawer, m_screen=screen)
    return Object(name, m_camera=None, m_drawer=drawer, m_screen=screen, m_items=items(count=count),
                  m_gatherer=Object("TestGatherer", m_camera=None, found=item_of(77)))


def scene_pass(kind=None, layer=None, camera=None, **members):
    look = dict(m_view=dict(m_x=1, m_y=2, m_width=400, m_height=240, m_nearest=0.25, m_farthest=0.75), m_clear_color=[0.5, 0.25, 0.125],
                m_clear_depth=1.0, m_clears_color=1, m_clears_depth=0, m_draws=1, m_steps=1, m_only_seen=1)
    return Object("ScenePass", m_number=0, m_camera=camera, m_kind=kind, m_layer=layer, **{**look, **members})


KINDS = ("FlatKind", "OverlayKind", "WorldKind")


@tested(0x00154D9C, "p->draw()", type="ScenePass")
def pass_draws_00154D9C(rng):
    items = [Global("g_pass_items")]
    yield Case(scene_pass(kind("FlatKind")))
    yield Case(scene_pass(None, layer(1)))
    for name, count, seen, m141 in itertools.product(KINDS, (0, 1, 3), (0, 1), (0, 1)):
        yield Case(scene_pass(kind(name, count=2), layer(1, count, only_seen=seen, m141=m141)), uses=items)
    for name, draws, camera, things, seen in itertools.product(KINDS, (0, 1), (0, 1), (0, 1), (0, 1)):
        yield Case(scene_pass(kind(name), layer(1, camera=camera, things=things, only_seen=seen), m_draws=draws), uses=items)
    for first, second in itertools.product((0, 1, 5, 0xFFFFFFFF), (0, 1, 7)):      # as one sum
        yield Case(scene_pass(kind("FlatKind"), layer(1, first=first, second=second)), uses=items)
    for color, depth in itertools.product((0, 1), (0, 1)):
        for value in SPECIAL:
            yield Case(scene_pass(kind("WorldKind"), layer(1), m_clears_color=color, m_clears_depth=depth,
                                  m_clear_color=[value, 1.0, 2.0], m_clear_depth=value), uses=items)


@tested(0x00154E34, "p->step(a)", takes=("pointer", "f32"), parameters=", float a", type="ScenePass")
def pass_steps_00154E34(rng):
    yield Case(scene_pass(), 0.5)
    for steps, camera, delta in itertools.product((0, 1), (0, 1), (0.0, 0.5, bits(0x7FC00000))):
        yield Case(scene_pass(layer=layer(1, camera=camera), m_steps=steps), delta)


@tested(0x0013D678, "p->set_only_seen(a)", takes=("pointer", "u32"), parameters=", bool a", type="ScenePass")
def set_only_seen_0013D678(rng):
    for was, on, there in itertools.product((0, 1), repeat=3):
        yield Case(scene_pass(layer=layer(1, only_seen=was) if there else None, m_only_seen=was), on)


@tested(0x00582DEC, "p->start()", type="WorldKind")
def world_starts_00582DEC(rng):
    yield Case(kind("WorldKind"))


@tested(0x00582C10, "p->stop()", type="WorldKind")
def world_stops_00582C10(rng):
    yield Case(kind("WorldKind"))


# --- the scene ---
def pointers(passes, room=10):
    return dict(data_=Pointers([*passes, *[None] * (room - len(passes))]), count_=len(passes), room_=room, step_=10, grows_on_access_=1)


def scene(shown, first=None, passes=5):
    first = first or scene_pass()
    return Object("Scene", m_passes=pointers([first] + [scene_pass() for _ in range(passes - 1)]), m_shown=pointers(shown))


def shown(at, made=0, first=0, last=0):
    return [Global("g_shown", m_scene=at, m_last_is_made=made, m_first=first, m_last=last), Global("g_pass_items")]


def three(rng, some=lambda: True):
    return [scene_pass(kind(rng.choice(KINDS), id=i, screen=int(i == 3)), layer(i, rng.randrange(3), only_seen=rng.getrandbits(1)),
                       m_draws=int(some()), m_steps=int(some())) if some() else None for i in (1, 2, 3)]


@tested(0x0013DCE8, "p->step(a)", takes=("pointer", "f32"), parameters=", float a")
def scene_steps_0013DCE8(rng):
    around = [bits(0x358637BD + i) for i in (-1, 0, 1)]
    for delta in (*SPECIAL, *around, 1 / 30, -1 / 30, bits(0xFFC00000), bits(0x7FC00000)):
        yield Case(scene(three(rng)), delta)
    for _ in range(60):
        yield Case(scene(three(rng, lambda: rng.random() < 0.7)[:rng.randrange(4)]), 1 / 30)


@tested(0x0013DB6C, "p->begin()")
def scene_begins_0013DB6C(rng):
    for count in (0, 1, 3):
        it = Object("Scene", m_passes=pointers([scene_pass(layer=layer(i, 0)) if i != 1 else rng.choice((None, scene_pass())) for i in range(count)]))
        yield Case(it)


@tested(0x0013D97C, "p->draw()")
def scene_draws_0013D97C(rng):
    for _ in range(80):
        passes = three(rng, lambda: rng.random() < 0.8)
        first = scene_pass(camera=view(33) if rng.random() < 0.5 else None)
        it = scene(passes, first)
        yield Case(it, uses=shown(it))
    for made, start, last in itertools.product((1, 3), range(3), range(3)):      # settled before: that range, whatever the list holds
        it = scene(three(rng))
        yield Case(it, uses=shown(it, made, start, last))
    for start in (1, 2, 3, 5):
        it = scene(three(rng))
        yield Case(it, uses=shown(it, 0, start))


@differential(0x0012A7C4, takes=["pointer", "u32", "f32", "f32", "f32"], returns="void", sources=SOURCES, additions=[Calls(CALLED), Heap()],
              glue=f"""{GLUE}
namespace msr::test {{ struct Renderer {{ msr::game::Scene* scene; }}; }}   // +0x214
extern "C" void ours(msr::test::Renderer* p, uint32_t pass, float r, float g, float b) {{ p->scene->set_clear_color(pass, r, g, b); }}""")
def set_clear_color_0012A7C4(rng):
    for number in range(8):
        yield Case(Object("msr::test::Renderer", scene=scene([])), number, 0.5, -1.0, bits(0x7FC00000))


@differential(0x0017AC0C, takes=["pointer", "pointer", "pointer", "u32"], returns="u32", sources=SOURCES, additions=[Calls(CALLED), Heap()],
              glue=f"""{GLUE}
namespace msr::test {{ struct Renderer {{ msr::game::Scene* scene; }}; }}   // +0x214
extern "C" uint32_t ours(msr::test::Renderer* p, int32_t* width, int32_t* height, uint32_t pass) {{ return p->scene->size_of(pass, *width, *height); }}""")
def scene_size_of_0017AC0C(rng):
    for number in (0, 1, 2, 3, 0xFFFFFFFF):
        for _ in range(4):
            passes = [scene_pass(m_view=dict(m_x=1, m_y=2, m_width=rng.randrange(4000), m_height=rng.randrange(1 << 32), m_nearest=0.25, m_farthest=0.75))
                      for _ in range(3)]
            yield Case(Object("msr::test::Renderer", scene=scene(passes)), Block(b"\x11" * 4), Block(b"\x22" * 4), number)
