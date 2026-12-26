"""A frame's start, its order and its end, the pools of the scene and the buffers of the sprites, against the original's."""
import itertools
import struct

from engine.calls import PAGE, Calls
from graphics.commands import commands_end
from graphics.no_object import NoObject
from harness.differential import Block, Case, Global, Object, Pointers, differential
from harness.floats import SPECIAL, bits, draw
from harness.heap import Heap
from harness.memory import MEMORY

FRAME = "src/game/graphics/frame_drawing.cpp"
POOLS = ["src/game/graphics/item_pools.cpp"]
NONE = (None, "")
HEADERS = """
#include "game/engine/frame_steps.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/quad_buffers.h"
#include "game/graphics/scene_steps.h"
void calls_during(const char*) {}
"""
# What frame_drawing.cpp and the headers need to link, and a frame doesn't reach.
UNUSED = """
namespace msr::game {
Scene::Scene() {}
Scene::~Scene() {}
void Scene::set_clear_color(uint32_t, float, float, float) {}
ShownRange g_shown;
DrawnItem* g_pass_items[0x400];
Drawer* g_drawer;
DrawDefaults g_draw_defaults;
QuadBuffers g_quads;
LargeItemPool* g_large_items;
SmallItemPool* g_small_items;
void show_home_sign(Drawer&) {}
}
"""


# --- a frame ---
STEPS = {0x13DCE8: ("void Scene::step(float)", "s0"), 0x13D97C: ("void Scene::draw()", ""), 0x13DB6C: ("void Scene::begin()", ""),
         0x13F084: ("void Drawer::tell_frame() const", ""), 0x13FE40: ("void free_let_go()", ""), 0x13EFFC: ("void show_pictures()", ""),
         0x13D1D8: ("void free_put_off()", ""), 0x13FDC4: ("void QuadBuffers::next_frame()", "")}   # the last: the wait, and the next frame at its end
SPEED_GOES_TO, SETTINGS = 0x0076F348, 0x230


def frame(address, call, takes=(), parameters=""):
    steps = Calls(STEPS, at=address, before=lambda calls, _case: calls.write(SPEED_GOES_TO, calls.word(calls.object + SETTINGS)))
    return differential(address, takes=["pointer", *takes], returns="void", sources=[FRAME, "src/game/graphics/color_mixing.cpp"], additions=[steps],
                        glue=HEADERS + steps.definitions + UNUSED + "void msr::game::ScenePass::step(float) {}\n" + f'extern "C" void ours(msr::game::FrameDrawing* p{parameters}) {{ p->{call}; }}')


def frames():
    for on, paused, speed in itertools.product((0, 1), (0, 1), (1.0, 0.5, bits(0x7FC00001))):
        yield Object("FrameDrawing", m_on=on, m_paused=paused, m_speed=speed, m_scene=Object("Scene"), m_drawer=Object("Drawer", m_speed=9.0))


@frame(0x0012BAB0, "prepare(a)", ["f32"], ", float a")
def frame_prepares_0012BAB0(rng):
    for it, delta in itertools.product(frames(), (0.0, 1 / 30)):
        yield Case(it, delta)


@frame(0x0012BB0C, "present()")
def frame_is_shown_0012BB0C(rng):
    for it in frames():
        yield Case(it)


@frame(0x0012BA84, "draw()")
def frame_draws_0012BA84(rng):
    for it in frames():
        yield Case(it)


@frame(0x0013EFC8, "begin()", ["u32"], ", bool")
def frame_begins_0013EFC8(rng):
    yield Case(Object("FrameDrawing", m_scene=Object("Scene")), 1)


# --- what a menu asks of the world, the scene's first pass ---
OBJECTS, STEP = PAGE + 0x800, PAGE
WORLD_CALLS = {STEP: lambda calls: calls.note(f"step {calls.word(calls.reg('r0') + 4)} {calls.reg('s0'):08X}")}
WORLD = f"""
#include "game/engine/game_steps.h"
#include "game/graphics/scene_objects.h"
namespace msr::game {{
// vtable 0x{OBJECTS:08X}
struct SteppedObjects : PassObjects {{
    void begin_frame() override {{}}
    void step(float delta) override {{ note("step %u %08X", id, shown(delta)); }}
    PassObject* const* all(uint32_t*) override {{ return nullptr; }}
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
}};
ItemDrawer* make_item_drawer(uint32_t, bool, bool) {{ return nullptr; }}
void find_seen_large_items(const CameraView*) {{}}
void SmallItemPool::find_seen(const CameraView*) {{}}
void SmallItemPool::end_layer() {{}}
void LargeItemPool::end_layer() {{}}
void Drawer::tell_frame() const {{}}
void free_let_go() {{}}
void free_put_off() {{}}
void show_pictures() {{}}
void QuadBuffers::next_frame() {{}}
}}
"""
LIGHT = [f"src/{name}.cpp" for name in ("game/graphics/light_in_pass", "game/graphics/camera", "game/graphics/bounds", "game/graphics/object_place", "game/math/angles", "game/math/matrix", "game/math/directions", "game/math/vector3", "game/engine/game_clock", "platform/clock/system_tick", "crt/float_math", "crt/random")]   # the scene's own
IN_SCENE = ("Scene::", "void Scene::", "ShownRange g_shown", "DrawnItem* g_pass_items")   # what scene.cpp has itself


def of_world(address, call, takes, parameters):
    """The original is given the pass's number too, 0."""
    others = "\n".join(line for line in UNUSED.splitlines() if not line.startswith(IN_SCENE))
    calls = Calls(WORLD_CALLS, at=address, before=lambda calls, _case: calls.write(OBJECTS + 0x14, STEP))
    return differential(address, takes=["pointer", *takes, "u32"], returns="void", additions=[calls],
                        sources=[FRAME, *LIGHT, "src/game/graphics/scene.cpp", "src/game/graphics/scene_objects.cpp", "src/game/graphics/flat_objects.cpp",
                                 "src/game/base/list.cpp", "src/game/graphics/color_mixing.cpp"],
                        glue=HEADERS + WORLD + others + f'''
extern "C" void ours(msr::game::FrameDrawing* p{parameters}, uint32_t) {{
    msr::game::g_frame_drawing = p;
    msr::game::{call};
    msr::game::g_frame_drawing = nullptr;
}}''')


def world(steps, camera=True, layer=True):
    camera = Object("SceneCamera") if camera else None
    layer = Object("SceneLayer", m_objects=Object("SteppedObjects", id=5), m_camera=camera) if layer else None
    passes = [Object("ScenePass", m_steps=steps, m_layer=layer), *(Object("ScenePass", m_steps=1) for _ in range(4))]
    return Object("FrameDrawing", m_scene=Object("Scene", m_passes=dict(data_=Pointers(passes), count_=5, room_=5, step_=10, grows_on_access_=1)))


@of_world(0x0019B2E4, "let_world_move(moves)", ["u32"], ", bool moves")
def let_world_move_0019B2E4(rng):
    for moves, was in itertools.product((0, 1), (0, 1)):
        yield Case(world(was), moves, 0)


@of_world(0x00591684, "step_world(delta)", ["f32"], ", float delta")
def step_world_00591684(rng):
    for steps, camera, delta in itertools.product((0, 1), (0, 1), (0.0, 1 / 30, bits(0x7FC00000))):
        yield Case(world(steps, camera), delta, 0)
    yield Case(world(1, layer=False), 1 / 30, 0)


# --- the settings it starts with ---
MIXING = {"sources": ["src/game/graphics/fog.cpp"], "returns": "void"}
FOG_GLUE = '#include "game/graphics/fog.h"\n'


def fog(rng):
    return Global("g_fog", m_color=[rng.randrange(3) for _ in range(3)], m_changed=rng.getrandbits(1))


@differential(0x001538BC, takes=["u32"] * 3, glue=FOG_GLUE + 'extern "C" void ours(uint8_t r, uint8_t g, uint8_t b) { msr::game::set_fog_color(r, g, b); }', **MIXING)
def set_fog_color_001538BC(rng):
    for color in itertools.product(range(3), repeat=3):
        for _ in range(4):
            yield Case(*color, uses=[fog(rng)])


def ranges(rng):
    near = [0.0, 0.0009, 0.001, 0.0010001, -0.001, 0.5, 1.0]
    yield from itertools.product(SPECIAL, SPECIAL)
    yield from itertools.product(near, near)
    yield from ((draw(rng), draw(rng)) for _ in range(100))
    yield from ((rng.uniform(-1, 3), rng.uniform(0, 3)) for _ in range(100))


@differential(0x001535D4, takes=["f32", "f32"], glue=FOG_GLUE + 'extern "C" void ours(float a, float b) { msr::game::set_fog_range(a, b); }', **MIXING)
def set_fog_range_001535D4(rng):
    for start, end in ranges(rng):
        for was in ((0.0, 1.0), (start, end), (bits(0x7FC00000), 1.0)):
            yield Case(start, end, uses=[Global("g_fog_range", m_start=was[0], m_end=was[1]), Global("g_fog_values"), fog(rng)])


EYES = {1: "left", 2: "right"}                                        # what the two eyes' pictures are known by here


def choose_eye(calls):
    calls.eye = EYES.get(calls.reg("r0"))
    if not calls.eye:                                                 # 0, once both are cleared
        for at, was in calls.kept:
            calls.write(at, was)


def cleared_to(calls):
    calls.color = calls.reg("r0")


def depth_cleared_to(calls):
    calls.depth = calls.reg("s0")


def filled(calls):
    """0x0017A320, once for each eye. Ours has the left one's picture."""
    if calls.eye == "left":
        calls.note(f"clear {calls.reg('r1')} {calls.color:08X} {calls.depth:08X}")


def two_eyes(calls, _case):
    """Which picture is each eye's, and the color, as 0x0013F254 leaves it. Ours has none of the three."""
    drawer, calls.eye = calls.reg("r0"), None
    given = {drawer + 0x8CF0: 1, drawer + 0x8CF4: 2, drawer + 0x8F00: 0}
    calls.kept = [(at, calls.word(at)) for at in given]
    for at, value in given.items():
        calls.write(at, value)


# 0x00171F40: the eyes' distance (0x0019FFCC), of 3D. 0x00152C54: there are two eyes, always (docs/graphics.md).
TOLD = Calls({0x152C54: lambda calls: 1, 0x171F40: NONE, 0x153794: ("void clear_pictures()", ""), 0x152C74: choose_eye, 0x152BB0: cleared_to,
              0x152C20: depth_cleared_to, 0x170D98: lambda calls: None, 0x17A320: filled}, at=0x0013F084, before=two_eyes)
CLEARED = """
#include "platform/gfx/draw_settings.h"
namespace msr::game {
gfx::Renderer* g_renderer;
void settle_target() {}
}
struct NotingRenderer : msr::gfx::Renderer {
    void draw(const msr::gfx::DrawSettings&, const msr::gfx::Draw&) override {}
    void clear(const msr::gfx::ScreenClear& c) override {
        uint32_t color = 0;
        for (float part : c.rgba) color = color << 8 | uint32_t(part * 255.0f);
        if (!c.touch_screen) note("clear %d %08X %08X", c.color | c.depth << 1, color, shown(c.to_depth));
    }
};
"""


@differential(0x0013F084, takes=["pointer"], returns="void", additions=[TOLD],
              sources=[f"src/game/graphics/{name}.cpp" for name in ("frame_settings", "drawer", "fog", "color_mixing", "lights")] + ["src/game/math/matrix.cpp", "src/crt/float_math.cpp"],
              glue='#include "game/graphics/fog.h"\n#include "game/graphics/frame_settings.h"\n#include "game/graphics/lights.h"\n#include "game/graphics/scene_steps.h"\n' + TOLD.definitions + CLEARED
                   + 'void calls_during(const char*) {}\nextern "C" void ours(const msr::game::Drawer* p) { NotingRenderer noting; msr::game::g_renderer = &noting; p->tell_frame(); msr::game::g_renderer = nullptr; }')
def frame_settings_0013F084(rng):
    some = lambda: rng.choice((*SPECIAL, 0.25, 0.999, 1.5)) if rng.random() < 0.5 else rng.random()
    color = lambda: dict(zip("rgba", (rng.randrange(256) for _ in range(4))))
    for i in range(300):
        yield Case(Object("Drawer", m_picture_colors=[some() for _ in range(10)], m_fog_color=[some() for _ in range(3)], m_fog_start=some(), m_fog_end=some(), m_light=[some() for _ in range(4)],
                          m_third_color=color(), m_fourth_color=color(), m_fifth_color=color()),
                   uses=[Global("g_draw_defaults", m_clears_pictures=i % 2, m_brightness=1.0 if i % 3 else some()), Global("g_lights"), Global("g_76488C"), Global("g_color_mixing"),
                         Global("g_fog"), Global("g_fog_range"), Global("g_fog_values")])



# --- the picture's two colors ---
def picture_colors(address, call, takes=(), parameters="", returns="void"):
    return differential(address, takes=["pointer", *takes], returns=returns, sources=[f"src/game/graphics/{name}.cpp" for name in ("frame_settings", "drawer", "fog", "color_mixing", "lights")] + ["src/game/math/matrix.cpp", "src/crt/float_math.cpp"],
                        additions=[TOLD], glue='#include "game/graphics/drawer.h"\n#include "game/graphics/scene_steps.h"\n' + TOLD.definitions + CLEARED + "void calls_during(const char*) {}\n"
                        + f'extern "C" {returns} ours(msr::game::Drawer* p{parameters}) {{ return p->{call}; }}')


def drawers(rng):
    some = lambda: rng.choice((*SPECIAL, -0.5, 1.0, 1.5)) if rng.random() < 0.4 else rng.random()
    drawer = lambda: Object("Drawer", m_picture_colors=[rng.random() for _ in range(10)])
    return some, drawer


@picture_colors(0x00175484, "reset_picture_colors()")
def reset_picture_colors_00175484(rng):
    yield Case(drawers(rng)[1]())


@picture_colors(0x001D5994, "set_picture_color(which, *color)", ["u32", "pointer"], ", uint32_t which, const float (*color)[4]", "bool")
def set_picture_color_001D5994(rng):
    some, drawer = drawers(rng)
    for i in range(60):
        yield Case(drawer(), i % 3, Block(struct.pack("<4f", *(some() for _ in range(4)))))


@picture_colors(0x0019A628, "set_picture_strength(which, strength)", ["u32", "f32"], ", uint32_t which, float strength", "bool")
def set_picture_strength_0019A628(rng):
    some, drawer = drawers(rng)
    for i in range(60):
        yield Case(drawer(), i % 3, some())


# --- the screens ---
@differential(0x00549DA8, takes=["u32"], returns="void", sources=["src/game/graphics/draw_state.cpp"],
              additions=[NoObject({0x18B778: lambda calls: calls.reg("r0"), 0x19DFE0: lambda calls: calls.reg("r1")})],
              glue='''#include "game/graphics/draw_state.h"
namespace msr {
extern uint32_t g_commands_end;   // @ 0x0076CA5C
uint32_t g_commands_end;
}
void calls_during(const char*) {}
extern "C" void ours(uint32_t screen) { msr::game::choose_screen(screen); }''')
def choose_screen_00549DA8(rng):
    for screen, was, changed in itertools.product(range(4), (0, 1), (0, 1)):
        yield Case(screen, uses=[Global("g_draw_request", m_target=was, m_target_changed=changed, m_screen=3, m_target_now=Object("DrawTarget")), Global("g_targets"), commands_end()])


# --- the buffers of the sprites ---
@differential(0x00154228, takes=[], returns="void", sources=["src/game/graphics/quad_buffers.cpp"], additions=[Heap()],
              glue='#include "game/graphics/quad_buffers.h"\nextern "C" void ours() { msr::game::g_quads.start(); }')
def quad_buffers_00154228(rng):
    for used in (0, 1):
        yield Case(uses=[Global("g_quads", m_in_use=used, m_first=5, m_used=6)])


@differential(0x00172950, takes=[], returns="void", sources=["src/game/graphics/quad_buffers.cpp"], additions=[Heap()],
              glue='#include "game/graphics/quad_buffers.h"\nextern "C" void ours() { msr::game::g_quads.next_frame(); }')
def next_quads_00172950(rng):
    for used, frame in itertools.product((0, 1), (1, 77, 0xFFFFFFFF)):
        corners = [Block(bytes(8)), Block(bytes(8))]
        yield Case(uses=[Global("g_quads", m_indices=None, m_corners=corners[used], m_all_indices=Block(bytes(8)), m_all_corners=Pointers(corners), m_in_use=used, m_first=5, m_used=6,
                                m_frame=frame)])


# --- the pools ---
POOL_GLUE = """#include <new>
#include "game/graphics/item_pools.h"
#include "game/graphics/scene_steps.h"
void calls_during(const char*) {}
namespace msr::game {
struct CameraView { uint32_t id; };       // +0x00
struct TestOwner { uint32_t id; };        // +0x44
bool sphere_is_seen(const Vector3& c, float r, const CameraView* view) {
    note("seen? %08X %08X %08X %08X %u", shown(c.x), shown(c.y), shown(c.z), shown(r), view->id);
    return given("seen");
}
void owner_is_seen(void* owner) { note("owner %u", static_cast<TestOwner*>(owner)->id); }
}
"""


def seen(calls):
    calls.note("seen? {:08X} {:08X} {:08X} {:08X} {}".format(*(calls.reg(f"s{i}") for i in range(4)), calls.word(calls.reg("r0"))))
    return calls.given("seen")


POOL_CALLS = {0x19E6F0: seen, 0x194B1C: lambda calls: calls.note(f"owner {calls.reg('r0')}")}


def pool(address, type, call, **more):
    return differential(address, takes=["pointer"], returns="void", sources=POOLS, additions=[Calls(POOL_CALLS), Heap()],
                        glue=POOL_GLUE + f'extern "C" void ours(msr::game::{type}* p) {{ using namespace msr::game; {call}; }}', **more)


@pool(0x001568D8, "SmallItemPool", "new (p) SmallItemPool")
def small_pool_is_made_001568D8(rng):
    yield Case(Object("SmallItemPool"))


@pool(0x00156990, "LargeItemPool", "new (p) LargeItemPool")
def large_pool_is_made_00156990(rng):
    yield Case(Object("LargeItemPool"))


@pool(0x0015688C, "SmallItemPool", "p->reset()")
def small_pool_empties_0015688C(rng):
    yield Case(Object("SmallItemPool", m_taken=1, m_seen_count=2, m_used_count=3))


class FreeItems(Calls):
    """What a large pool holds after, in few words: 10,000 pointers into it take minutes to compare one by one."""
    def read_original(self, original, case, value, after):
        free_items(self)
        return value, {**after, MEMORY: case.memory.start[MEMORY]}


def free_items(calls):
    at, room = calls.object, 10000
    free = struct.unpack(f"<{room}I", bytes(calls.uc.mem_read(at + 4, 4 * room)))
    calls.note(f"in order {sum(p == at + 0x9C44 + 0x84 * i for i, p in enumerate(free))}")
    calls.note("counts {} {} {}".format(*(calls.word(at + o) for o in (0x155D1C, 0x155D20, 0x155D24))))


@differential(0x00156930, takes=["pointer"], returns="void", sources=POOLS, additions=[FreeItems({})],
              glue=POOL_GLUE + """#include <memory>
extern "C" void ours(void*) {
    const auto p = std::make_unique<msr::game::LargeItemPool>();
    p->m_taken = p->m_seen_count = p->m_used_count = 5;
    p->reset();
    uint32_t in_order = 0;
    for (uint32_t i = 0; i < p->kRoom; ++i) in_order += p->m_free[i] == &p->m_items[i];
    note("in order %u", in_order);
    note("counts %u %u %u", p->m_taken, p->m_seen_count, p->m_used_count);
}""")
def large_pool_empties_00156930(rng):
    yield Case(Block(b"\x05" * 0x155D2C))


@pool(0x001B9864, "LargeItemPool", "p->end_layer()")
def large_pool_ends_layer_001B9864(rng):
    for held in (0, 1):
        yield Case(Object("LargeItemPool", m_seen_count=4, m_held=held))


def owners(count):
    return [Object("TestOwner", id=i) for i in range(count)]


def padded(things, room):
    return things + [None] * (room - len(things))


@pool(0x001B97E4, "SmallItemPool", "p->end_layer()")
def small_pool_ends_layer_001B97E4(rng):
    for held, count in itertools.product((0, 1), (0, 1, 2, 5, 100)):
        yield Case(Object("SmallItemPool", m_seen_count=4, m_held=held, m_seen_owners=padded(owners(count), 100), m_seen_owner_count=count))


@differential(0x00156564, takes=["pointer"], returns="void", sources=POOLS, additions=[Calls(POOL_CALLS), Heap()],
              glue=POOL_GLUE + 'extern "C" void ours(const msr::game::CameraView* view) { msr::game::g_small_items->find_seen(view); }')
def small_pool_finds_seen_00156564(rng):
    def case(count, some, on=1, held=0, answers=None):
        its = owners(some)
        used = [Object("PoolItem", m_owner=rng.choice(its) if its and rng.random() < 0.9 else None,
                       m_bounds=dict(m_radius=rng.random(), m_center=dict(x=rng.random(), y=rng.random(), z=rng.random()))) for _ in range(count)]
        it = Object("SmallItemPool", m_on=on, m_held=held, m_used=padded(used, 256), m_used_count=count, m_seen_count=9, m_seen_owners=padded(owners(3), 100), m_seen_owner_count=3)
        return Case(Object("CameraView", id=5), uses=[Global("g_small_items", value=it), it],
                    answers={"seen": answers or [rng.getrandbits(1) for _ in range(count or 1)]})
    for on, held in itertools.product((0, 1), (0, 1)):
        yield case(6, 3, on, held)
    for _ in range(30):
        yield case(rng.randrange(20), rng.randrange(8))
    yield case(256, 200, answers=[1])      # more owners than there is room for
