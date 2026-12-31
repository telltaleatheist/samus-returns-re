"""What a place does to the picture (src/game/graphics/surroundings.cpp): its values on their way, and a preset applied. What
the world's pass gets and gives is noted on both sides; what lies in the drawer is compared there."""
import struct

from engine.calls import Calls
from harness.differential import Array, Case, Global, Object, differential
from harness.floats import SPECIAL, bits
from harness.names import Names

SOURCES = ["src/game/graphics/" + name for name in ("surroundings.cpp", "frame_settings.cpp", "drawer.cpp", "fog.cpp", "color_mixing.cpp", "lights.cpp", "player_light.cpp", "light_in_pass.cpp", "scene_objects.cpp", "bounds.cpp", "object_place.cpp", "flat_objects.cpp", "camera.cpp")] + ["src/game/math/interpolate.cpp", "src/game/math/matrix.cpp", "src/crt/float_math.cpp", "src/crt/random.cpp", "src/game/base/list.cpp", "src/game/math/vector3.cpp", "src/game/math/angles.cpp", "src/game/math/directions.cpp"]
COUNT = 11
SURROUNDINGS, BLOOM_NAME_IS_MADE = 0x0076F28C, 0x00759030


def bits_of(x):
    return struct.unpack("<I", struct.pack("<f", x))[0]


def note_color(calls):
    calls.note(" ".join(["fog color", *(f"{calls.word(calls.reg('r1') + 4 * i):08X}" for i in range(4))]))


def give_color(calls):
    calls.write(calls.reg("r1"), *(calls.given(f"fog{i}") for i in range(4)))


def note_effect(calls):
    calls.note(" ".join(["bloom", *(f"{calls.word(calls.reg('r2') + 4 * i):08X}" for i in range(3))]))
    return 0


CALLS = {0x13FDD4: note_color, 0x155454: lambda calls: calls.note(f"fog reach {calls.reg('s0'):08X}"), 0x1D9BAC: give_color,
         0x1D993C: lambda calls: calls.set("s0", calls.given("reach")), 0x13D93C: note_effect,
         0x1A9718: lambda calls: 0}   # finds the preset before, for nothing
GLUE = """
#include <bit>
#include <string>
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/scene.h"
#include "game/graphics/scene_steps.h"
#include "game/graphics/draw.h"
#include "game/engine/game_clock.h"
#include "game/graphics/player_light.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/surroundings.h"
namespace msr::game {
gfx::Renderer* g_renderer;
ShownRange g_shown;
DrawnItem* g_pass_items[0x400];
void clear_pictures() {}
VertexFormatChoice g_vertex_format;
IndexBufferChoice g_index_buffer;
FrameDrawing* g_frame_drawing;
void settle_target() {}
void set_world_fog_color(const float (&c)[4]) { note("fog color %08X %08X %08X %08X", shown(c[0]), shown(c[1]), shown(c[2]), shown(c[3])); }
void set_world_fog_reach(float reach) { note("fog reach %08X", shown(reach)); }
void set_world_fog_range(float, float) {}
void tell_world_effect(EffectNumber which, const float (&c)[4]) { if (which == EffectNumber::kBloomColor) note("bloom %08X %08X %08X", shown(c[0]), shown(c[1]), shown(c[2])); }
void world_fog_color(float (&c)[4]) { for (int i = 0; i < 4; ++i) c[i] = std::bit_cast<float>(given(("fog" + std::to_string(i)).c_str())); }
float world_fog_reach() { return std::bit_cast<float>(given("reach")); }
GameClock* g_clock;
uint32_t g_step_count;
bool has_pass(int32_t) { return true; }
bool put_in_pass(uint32_t&, PassObject&, int32_t) { return true; }
void take_from_pass(uint32_t&, PassObject&) {}
void turn_world_fog(bool) {}
void turn_own_light_off() {}
}
void calls_during(const char*) {}
using namespace msr::game;
"""


def with_what_is_made(calls, _case):
    if light := calls.word(calls.word(SURROUNDINGS) + 0x1DC):
        calls.write(light + 0xF4, calls.word(light + 0x14 + 0xD8), 0)      # its item once more, and it hangs on nothing
    calls.write(BLOOM_NAME_IS_MADE, 1)


def tested(address, ours, takes):
    calls = Calls(CALLS, at=address, before=with_what_is_made)
    return differential(address, takes=takes, returns="void", sources=SOURCES, additions=[calls, Names()], glue=GLUE + calls.definitions + ours)


def drawer(value):
    vector = lambda: dict(x=value(), y=value(), z=value())
    return Object("Drawer", m_light=[value() for _ in range(4)], m_depth_color=[value() for _ in range(4)], m_picture_colors=[value() for _ in range(10)], m_sky=vector(), m_ground=vector(),
                  m_third_color=dict(r=1, g=2, b=3, a=4), m_fourth_color=dict(r=1, g=2, b=3, a=4), m_fifth_color=dict(r=1, g=2, b=3, a=4))


def values(value, **members):
    vectors = ("m_depth_color_from", "m_depth_color_to", "m_sky_from", "m_sky_to", "m_ground_from", "m_ground_to", "m_bloom_from", "m_bloom_to", "m_bloom")
    fours = ("m_fog_set_off", "m_fog_from", "m_fog_to", "m_overall_from", "m_overall_to", "m_picture_from", "m_picture_to")
    ones = ("m_reach_set_off", "m_reach_from", "m_reach_to", "m_depth_from", "m_depth_to", "m_strength_from", "m_strength_to")
    return {**{name: dict(x=value(), y=value(), z=value()) for name in vectors}, **{name: [value() for _ in range(4)] for name in fours}, **{name: value() for name in ones},
            **{f"m_player_colors[{i}]": {"from": [value() for _ in range(4)], "to": [value() for _ in range(4)]} for i in range(3)},
            "m_player_range_from": [value(), value()], "m_player_range_to": [value(), value()], **members}


def used(value, surroundings):
    it = drawer(value)
    return [Global("g_drawer", value=it), Global("g_frame_drawing", value=Object("FrameDrawing", m_drawer=it)), Global("g_surroundings", value=surroundings)]


def its_light(rng, value):
    """The player's light, or none."""
    if rng.random() < 0.3:
        return None, []
    at, reach = {a: rng.uniform(-500, 500) for a in "xyz"}, lambda: rng.choice((0.0, 1.5, 200.0, 700.0, value(), rng.uniform(0, 900)))
    light = Object("SceneLight", m_kind=3, m_place=at, m_diffuse_color=[value() for _ in range(4)], m_highlight_colors=[value() for _ in range(8)], m_nearest=reach(), m_farthest=reach(), m_strength=1.0, m_strength_too=1.0)
    item = Object("DrawnLight", m_kind=0x10, m_part=0x200, m_drawn=light, m_bounds=sphere(at, 25.0))
    room = dict(m_matrix=dict(rows=[1.0, 0.0, 0.0, at["x"], 0.0, 1.0, 0.0, at["y"], 0.0, 0.0, 1.0, at["z"], 0.0, 0.0, 0.0, 1.0]), m_known=7)
    held = Object("PlayerLight", m_marks=1, m_object=dict(m_item=item, m_layer=None, m_place=room, m_bounds=sphere(at, 25.0), m_on=1, m_shape=1))
    return held, [item, light]


def sphere(center, radius):
    return dict(m_radius=radius, m_center=center, m14=[0.0, radius, 0.0, radius], m_whole_radius=int(radius * 10000), m_whole_center=[int(center[a] * 10) for a in "xyz"], m_has_none=0, m_hid_by=3)


def mostly(rng, special=0.15):
    return lambda: rng.choice(SPECIAL) if rng.random() < special else rng.uniform(-0.2, 1.2)


@tested(0x00120C4C, 'extern "C" void ours(SurroundingValues* p, float delta) { p->step(delta); }', ["pointer", "f32"])
def surroundings_step_00120C4C(rng):
    for i in range(120):
        value = mostly(rng) if i % 2 else mostly(rng, 0)
        at = [rng.choice((0.0, 0.5, 0.95, 0.99, bits(0x3F7D70A3), rng.random())) for _ in range(COUNT)]
        speed = [rng.choice((0.0, 0.5, 2.0, 1.0)) if i % 2 else value() for _ in range(COUNT)]
        light, of_it = its_light(rng, value)
        yield Case(Object("SurroundingValues", **values(value, m_at=at, m_speed=speed, m_done=[int(rng.random() < 0.2) for _ in range(COUNT)])),
                   rng.choice((1 / 30, 1 / 30, 0.0, 0.5)), uses=used(value, Object("Surroundings", m_light=light)) + of_it)


NAMES = ("cave", "plain", "outside")


@tested(0x001D092C, 'extern "C" void ours(Surroundings* p, const SurroundingsPreset* preset, bool at_once) { p->apply(preset, at_once); }', ["pointer", "pointer", "u32"])
def surroundings_apply_001D092C(rng):
    def rows(kind, two):
        those = rng.sample(NAMES, rng.randrange(3))
        room = max(len(those), 1)
        second = (lambda: dict(m_second_speed=speed())) if two else dict
        return dict(data_=Array(kind, [dict(m_name=n, m_speed=speed(), **second()) for n in those] + [dict(m_name="", m_speed=0.0, **second())] * (room - len(those))),
                    count_=len(those), room_=room, step_=10, grows_on_access_=1)

    for i in range(120):
        value = mostly(rng, 0.1)
        speed = lambda: rng.choice((0.0, 0.0005, 0.001, 0.002, -0.0005, -0.01, 0.5, 2.0, bits(0x7FC00000), bits(0xFFC00000)))
        vector = lambda: dict(x=value(), y=value(), z=value())
        both, one = "SurroundingsPreset::FromBoth", "SurroundingsPreset::From"
        preset = Object("SurroundingsPreset", m_name=rng.choice(NAMES), m_fog_color=[value() for _ in range(4)], m_fog_reach=value(), m_overall_light=[value() for _ in range(4)],
                        m_depth_color=[value() for _ in range(3)], m_depth=value(), m_picture_color=[value() for _ in range(4)], m_picture_strength=value(),
                        m_player_colors=[value() for _ in range(12)], m_player_range=[value(), value()], m_sky=vector(), m_ground=vector(), m_bloom=vector(),
                        **{f"m_{n}_speed": speed() for n in ("fog", "fog_reach", "overall", "depth", "picture", "picture_strength", "player", "player_range", "sky", "ground", "bloom")},
                        **{f"m_{n}_from": rows(both, True) for n in ("fog", "picture", "player", "corner")}, **{f"m_{n}_from": rows(one, False) for n in ("overall", "depth", "bloom")})
        light, of_it = its_light(rng, value)
        this = Object("Surroundings", m_light=light, m_name=rng.choice(("", *NAMES)), m_values=values(value, m_at=[0.5] * COUNT, m_speed=[0.5] * COUNT, m_done=[1] * COUNT))
        yield Case(this, preset if i else None, int(rng.random() < 0.2), uses=used(value, this) + of_it,
                   answers={**{f"fog{k}": [bits_of(value())] for k in range(4)}, "reach": [bits_of(value())]})
