"""Layers and passes for tests. The things in a layer are the test's own: what the layer does with one is a note of the call on
both sides."""
from engine.calls import PAGE, Calls
from harness.differential import Case, Global, Object, Pointers, differential
from harness.heap import Heap
from harness.memory import ALLOCATOR
from harness.names import Names

GRAPHICS = "src/game/graphics/"
SOURCES = [*(GRAPHICS + f for f in ("scene.cpp", "scene_objects.cpp", "flat_objects.cpp", "scene_layers.cpp", "camera.cpp", "bounds.cpp", "object_place.cpp", "light_in_pass.cpp")), "src/game/math/matrix.cpp", "src/game/math/angles.cpp", "src/game/math/directions.cpp", "src/game/math/vector3.cpp", "src/crt/float_math.cpp", "src/game/graphics/color_mixing.cpp", "src/game/base/list.cpp",
           "src/game/menus/stage_camera.cpp", "src/game/engine/game_clock.cpp", "src/platform/clock/system_tick.cpp", "src/crt/random.cpp"]
OBJECT, HELD_MARKS = PAGE + 0x800, 0x09000001
DELETE, STOP, STEP, V38 = (PAGE + 0x10 * i for i in range(4))
SLOTS = {OBJECT + 0x04: DELETE, OBJECT + 0x0C: STOP, OBJECT + 0x10: STEP, OBJECT + 0x14: 0x57E948, OBJECT + 0x28: 0x154FF0, OBJECT + 0x38: V38}
RESOURCES, MANAGER = 0x76F2D8, PAGE + 0x2000
BACK, ALL_MATRICES, MATRICES = 0x779568, 0x76F338, PAGE + 0x2400   # which way a camera looks back, and the table of all cameras' matrices

GLUE = f"""
#include <new>
#include "game/graphics/flat_objects.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/scene_steps.h"
#include "game/menus/stage.h"
namespace msr::game {{
// vtable 0x{OBJECT:08X}
struct TestObject : PassObject {{
    void stop() override {{ note("stop %u", id); }}
    void step(float delta) override {{ note("step %u %08X", id, shown(delta)); }}
    void v38(bool on) override {{ note("v38 %u %d", id, on); }}
    DrawnItem* item() override {{ return nullptr; }}
    static void operator delete(TestObject* object, std::destroying_delete_t) {{ note("delete %u", object->id); }}
    uint32_t id;                                            // +0xE0
}};
struct TestHeld {{
    static void operator delete(TestHeld* held, std::destroying_delete_t) {{ note("throw away %u", held->m_object.id); }}
    uint32_t m_marks;                                       // +0x04
    TestHeld* m_self;                                       // +0x0C
    TestObject m_object;                                    // +0x10
}};
FrameDrawing* g_frame_drawing;
Drawer* g_drawer;
DrawDefaults g_draw_defaults;
SmallItemPool* g_small_items;
alignas(16) char large_items[sizeof(LargeItemPool)];
LargeItemPool* g_large_items = reinterpret_cast<LargeItemPool*>(large_items);
void SmallItemPool::find_seen(const CameraView*) {{}}
void SmallItemPool::end_layer() {{}}
void LargeItemPool::end_layer() {{}}
void find_seen_large_items(const CameraView*) {{}}
ItemDrawer* make_item_drawer(uint32_t, bool, bool) {{ return nullptr; }}
void free_put_off() {{ note("free what was put off"); }}
void show_pictures() {{ note("show"); }}
}}
using namespace msr::game;
void calls_during(const char*) {{}}
"""


def says(what, *registers):
    return lambda calls: calls.note(" ".join([what, str(calls.word(calls.reg("r0") + 0xE0)), *(f"{calls.reg(r):08X}" if r[0] == "s" else str(calls.reg(r)) for r in registers)]))


CALLED = {DELETE: says("delete"), STOP: says("stop"), STEP: says("step", "s0"), V38: says("v38", "r1"),
          0x156A1C: (None, ""), 0x18FA6C: (None, ""), 0x13D1D8: lambda calls: calls.note("free what was put off"), 0x13EFFC: lambda calls: calls.note("show"),
          0x1B974C: lambda calls: calls.note(f"large items {calls.reg('r0')}") if calls.case.given.get("pool") else 0, 0x1B7B5C: (None, ""), 0x1D44D0: (None, ""),   # the names of a layer's things
          0x172EEC: lambda calls: calls.note(f"throw away {calls.word(calls.reg('r1') + 0xF0)}")}


class Noted(Calls):
    """For a function whose first argument is a number, too, and for layers that the original takes apart."""

    def before_original(self, original, case):
        self.case, self.notes, self._asked, self._ready = case, [], {}, False

    def _begin(self, *_):
        if self._ready:
            return
        self._ready = True
        for at, function in SLOTS.items():
            self.write(at, function)
        self.write(BACK, 0, 0, 0xBF800000)
        self.write(ALL_MATRICES, MATRICES)
        self.write(MATRICES, 0, 0, ALLOCATOR, 0, 0, MATRICES + 0x100, 1, 1, *[0] * 9)
        self.write(MATRICES + 0x100, 0)
        self.write(RESOURCES, 1)          # the resources, which only 0x18FA6C looks at
        if manager := self.case.given.get("manager"):    # the table of all things that go in passes
            self.write(self.there(manager) + 0x210, MANAGER)
            self.write(MANAGER, 0, ALLOCATOR, 0, 0, MANAGER + 0x100, 1, 1, *[0] * 9)
            self.write(MANAGER + 0x100, 0)
            self.write(0x76FFF8, 1)                   # a static of 0x173AC4 is made already
            self.write(0x76FFFC, 7)
        for layer in self.case.given.get("layers", []):
            at = self.there(layer)
            self.write(at, 0x6E8768)
            self.write(at + 0x10, *[0] * 0x38)
            for start, end in ((0xF0, 0xF4), (0xF8, 0x10C), (0x110, 0x140)):
                self.write(at + start, *[0] * ((end - start) // 4))


class Unkept(Heap):
    """Where the original also makes blocks that ours doesn't keep: that many, which nothing of ours leads to."""

    def __init__(self, count):
        super().__init__()
        self._count = count

    def key(self, case):
        return self._count, super().key(case)

    def after_original(self, original, case):
        theirs = super().after_original(original, case)
        return {**theirs, "blocks that nothing leads to": theirs["blocks that nothing leads to"] - self._count}


def tested(address, call, takes=("pointer",), parameters="", type="FlatObjects", returns="void", unkept=0):
    """`call` is C++ with the first argument as p."""
    given = f"{type}* p" if takes[0] == "pointer" else f"{type} p"
    return differential(address, takes=list(takes), returns=returns, sources=SOURCES, additions=[Noted(CALLED, at=address, before=True), Names(), Unkept(unkept)],
                        glue=f'{GLUE}extern "C" {"const void*" if returns == "pointer" else returns} ours({given}{parameters}) {{ {call}; }}')


# --- what a layer holds ---
def thing(id, **members):
    return Object("TestObject", **{**dict(id=id, m_layer=None, m_index=-1, m_order=0, m_shown_index=-1, m_step_index=-1, m_steps=1, m_shown=1, m_on=1, m_left_out=0), **members})


def flat(things, layer, changed=0, kind="FlatObjects"):
    """A list with things that say themselves which are shown and which step."""
    seen = [t for t in things if t.rows[0]["m_shown"] and t.rows[0]["m_on"]]
    steps = [t for t in things if t.rows[0]["m_steps"] and t.rows[0]["m_on"]]
    for name, those in (("m_index", things), ("m_shown_index", seen), ("m_step_index", steps)):
        for i, t in enumerate(those):
            t.rows[0].update({name: i, "m_layer": layer})
    places = {f"{name}[{i}]": t for name, those in (("m_all", things), ("m_shown", seen), ("m_steps", steps)) for i, t in enumerate(those)}
    order = dict(m_order_changed=changed) if kind == "FlatObjects" else {}
    return Object(kind, **places, m_count=len(things), m_shown_count=len(seen), m_step_count=len(steps), m_stepping_count=0, m_layer=layer, **order)


def layer_with(things, changed=0, kind="FlatObjects", **members):
    layer = Object("SceneLayer", **{**dict(m_camera=None, m_pass=None, m_only_seen=1, m141=0), **members})
    layer.rows[0]["m_objects"] = flat(things, layer, changed, kind)
    return layer


def objects_of(things, changed=0):
    return layer_with(things, changed).rows[0]["m_objects"]


def pointers(those, room=10):
    return dict(data_=Pointers([*those, *[None] * (room - len(those))]), count_=len(those), room_=room, step_=10, grows_on_access_=1)


def camera(**members):
    return Object("SceneCamera", **{**dict(m_view=Object("CameraView", m_width_by_height=9.0), m_layer=None, m_index=-1, m_order=0, m_shown_index=-1, m_step_index=-1,
                                           m_steps=1, m_shown=1, m_on=1), **members})


def scene_pass(layer=None, things=(), **members):
    made = Object("ScenePass", **{**dict(m_number=1, m_camera=None, m8=0, m_first_object=None, m_second_object=None, m_layer=layer, m_objects=pointers(things),
                                         m_view=dict(m_x=0, m_y=0, m_width=320, m_height=240, m_nearest=0.0, m_farthest=1.0), m_is_world=0, m6C=pointers([]), m_only_seen=0), **members})
    if layer:
        layer.rows[0]["m_pass"] = made
    return made


def drawn(passes, *arguments, **more):
    """A case with the program's own drawing object, whose scene has these passes."""
    made = Object("FrameDrawing", m_scene=Object("Scene", m_passes=pointers(passes)))
    return Case(made, *arguments, uses=[Global("g_frame_drawing", value=made)], **more)
