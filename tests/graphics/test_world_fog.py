"""The fog's way to the world's pass and back (src/game/graphics/surroundings_drawing.cpp), against the original's through the pass, its
kind and its drawer. Nothing on the way is replaced."""
import struct

from engine.calls import Calls
from harness.differential import Block, Case, Object, Pointers, differential
from harness.floats import SPECIAL, bits, of

SOURCES = ["src/game/graphics/" + name for name in ("surroundings_drawing.cpp", "world_drawer.cpp", "color_mixing.cpp", "scene.cpp", "scene_objects.cpp",
                                                    "flat_objects.cpp", "camera.cpp", "bounds.cpp", "object_place.cpp", "light_in_pass.cpp")]
SOURCES += ["src/game/math/matrix.cpp", "src/game/math/angles.cpp", "src/game/math/directions.cpp", "src/game/engine/game_clock.cpp", "src/platform/clock/system_tick.cpp", "src/crt/random.cpp", "src/game/math/vector3.cpp", "src/crt/float_math.cpp", "src/game/base/list.cpp"]
# What scene.cpp and world_drawer.cpp name and nothing here reaches.
GLUE = """
#include "game/graphics/draw_state.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/mesh_drawing.h"
#include "game/graphics/scene.h"
#include "game/graphics/scene_steps.h"
#include "game/graphics/surroundings.h"
#include "game/graphics/world_drawer.h"
#include "game/graphics/world_entries.h"
using namespace msr::game;
namespace msr::game {
FrameDrawing* g_frame_drawing;
Drawer* g_drawer;
PictureEffects g_picture_effects;
bool PictureEffects::draw_bloom(Drawer&, const Vector3&, const Vector3&) { return false; }
bool PictureEffects::draw_phase_drift(Drawer&) { return false; }
SmallItemPool* g_small_items;
LargeItemPool* g_large_items;
DrawDefaults g_draw_defaults;
Surroundings* g_surroundings;
DrawRequest g_draw_request;
DrawState g_draw_state;
DrawTarget g_targets[2];
ViewportRequest g_viewports[50];
uint8_t g_stencil_operations[8];
void set_camera(Drawer&, const CameraView&) {}
void clear_screen(Drawer&) {}
void set_clear_color(Drawer&, const float (&)[3]) {}
void choose_screen(uint32_t) {}
void draw_world(Drawer&, const CameraView&, const PassView&, const msr::List<DrawnLight*>&, const msr::List<DrawnItem*>&, DrawnItem* const*, uint32_t) {}
void find_seen_large_items(const CameraView*) {}
void SmallItemPool::find_seen(const CameraView*) {}
void SmallItemPool::end_layer() {}
void LargeItemPool::end_layer() {}
void FlatItemDrawer::draw(const PassLook&, const CameraView*, DrawnItem* const*, uint32_t) {}
}
"""
CALLS_GLUE = "void calls_during(const char*) {}\n"


def of_world(address, call, takes, returns="void", parameters=""):
    """`call` on the drawing given; the number of the pass comes last, and ours knows it."""
    return differential(address, takes=["pointer", *takes, "u32"], returns=returns, sources=SOURCES, glue=GLUE + f"""
extern "C" {'float' if returns == 'f32' else 'void'} ours(FrameDrawing* p{parameters}, uint32_t) {{
    g_frame_drawing = p;
    {'const float answer = ' if returns == 'f32' else ''}{call};
    g_frame_drawing = nullptr;
    {'return answer;' if returns == 'f32' else ''}
}}""")


def drawings(rng):
    """With a world's pass, with a flat one in its place, and without any."""
    value = lambda: rng.choice(SPECIAL) if rng.random() < 0.3 else rng.uniform(-2, 5000)
    for i in range(16):
        drawer = Object("WorldItemDrawer", m_drawer=None, m_camera=None, m_fog_color=[value() for _ in range(4)], m_fog_start=value(), m_fog_end=value(), m_fog_reach=value(), m_fog=rng.getrandbits(1),
                        m_bloom_color=dict(x=value(), y=value(), z=value()), m_color_factor=dict(x=value(), y=value(), z=value()), m_effects_on=rng.getrandbits(1), m_bloom_on=rng.getrandbits(1), m_phase_drift_on=rng.getrandbits(1))
        kind = Object("FlatKind", m_camera=None, m_drawer=Object("FlatItemDrawer")) if i == 14 else Object("WorldKind", m_camera=None, m_gatherer=None, m_drawer=drawer)
        one = Object("ScenePass", m_kind=kind, m_layer=None, m_camera=None)
        yield Object("FrameDrawing", m_scene=Object("Scene", m_passes=dict(data_=Pointers([one]), count_=int(i != 15), room_=1, step_=10, grows_on_access_=0))), value


def color(value):
    return Block(struct.pack("<4f", *(value() for _ in range(4))))


@of_world(0x0013FDD4, "set_world_fog_color(*reinterpret_cast<const float (*)[4]>(color))", ["pointer"], parameters=", const float* color")
def set_world_fog_color_0013FDD4(rng):
    for drawing, value in drawings(rng):
        yield Case(drawing, color(value), 0)


@of_world(0x001D9BAC, "world_fog_color(*reinterpret_cast<float (*)[4]>(color))", ["pointer"], parameters=", float* color")
def world_fog_color_001D9BAC(rng):
    for drawing, value in drawings(rng):
        yield Case(drawing, color(value), 0)


@of_world(0x00155454, "set_world_fog_reach(reach)", ["f32"], parameters=", float reach")
def set_world_fog_reach_00155454(rng):
    for drawing, value in drawings(rng):
        yield Case(drawing, value(), 0)


@of_world(0x001D993C, "world_fog_reach()", [], "f32")
def world_fog_reach_001D993C(rng):
    for drawing, _ in drawings(rng):
        yield Case(drawing, 0)


@of_world(0x001B73A8, "turn_world_fog(on != 0)", ["u32"], parameters=", uint32_t on")
def turn_world_fog_001B73A8(rng):
    for i, (drawing, _) in enumerate(drawings(rng)):
        yield Case(drawing, i // 2 % 2, 0)


@of_world(0x0012BB44, "set_world_fog_range(start, end)", ["f32", "f32"], parameters=", float start, float end")
def set_world_fog_range_0012BB44(rng):
    for drawing, value in drawings(rng):
        yield Case(drawing, value(), value(), 0)


# --- the effects on the finished picture ---
# The names are made as the original starts; here each is only another number. What tells has its own of two of them.
NAMES = {0x765FEC: 1, 0x765FF0: 2, 0x765FF4: 3, 0x765FF8: 4, 0x765FFC: 5, 0x704B50: 2, 0x704B58: 3}
OF_THE_PASS = (0x765FF0, 0x765FF4, 0x765FF8, 0x765FFC)   # EffectNumber's order


def with_names(calls, _case):
    for at, name in NAMES.items():
        calls.write(at, name)


def effect_drawer(rng, value):
    return Object("WorldItemDrawer", m_drawer=None, m_camera=None, m_bloom_color=dict(x=value(), y=value(), z=value()), m_color_factor=dict(x=value(), y=value(), z=value()),
                  m_effects_on=rng.getrandbits(1), m_bloom_on=rng.getrandbits(1), m_phase_drift_on=rng.getrandbits(1))


def named(calls, case):
    with_names(calls, case)
    calls.set("r1", OF_THE_PASS[case.given["which"]])


@differential(0x00590788, takes=["pointer", "u32", "pointer"], returns="void", sources=SOURCES, additions=[Calls({}, at=0x00590788, before=named)], glue=GLUE + CALLS_GLUE + """
extern "C" void ours(WorldItemDrawer* p, uint32_t which, const float* value) { p->tell_effect(EffectNumber(which), *reinterpret_cast<const float (*)[4]>(value)); }""")
def tell_effect_00590788(rng):
    ones = (0.0, 0.1, bits(0x3DCCCCCE), 0.5, bits(0x3F000001), 1.0, bits(0x3FBFFFFF), 1.5, bits(0x3FC00001), 2.0, bits(0x401FFFFF), 2.5, 3.0, -1.0, -0.0, *SPECIAL)
    for which in range(4):
        for first in ones:
            value = lambda: rng.choice(ones)
            yield Case(effect_drawer(rng, value), which, Block(struct.pack("<4I", of(first), of(value()), of(value()), of(value()))), which=which)


@differential(0x0012B8B4, takes=["pointer", "u32"], returns="void", sources=SOURCES, additions=[Calls({}, at=0x0012B8B4, before=with_names)], glue=GLUE + CALLS_GLUE + """
extern "C" void ours(FrameDrawing* p, uint32_t which) {
    g_frame_drawing = p;
    choose_picture_effect(PictureEffect(which));
    g_frame_drawing = nullptr;
}""")
def choose_picture_effect_0012B8B4(rng):
    for now in range(3):
        for to in range(3):
            for _ in range(4):
                world = Object("WorldKind", m_camera=None, m_gatherer=None, m_drawer=effect_drawer(rng, lambda: rng.random()))
                one = Object("ScenePass", m_kind=world, m_layer=None, m_camera=None)
                scene = Object("Scene", m_passes=dict(data_=Pointers([one]), count_=1, room_=1, step_=10, grows_on_access_=0))
                yield Case(Object("FrameDrawing", m_scene=scene, m_effect=now), to)
