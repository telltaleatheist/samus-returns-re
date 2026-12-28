"""A light that stands in a pass, and its item (src/game/graphics/light_in_pass.cpp), and the one the world begins with, against the original's."""
import itertools
import struct

from engine.calls import PAGE, Calls
from graphics.no_object import NoObject
from graphics.layers import GLUE as LAYERS, SOURCES, flat
from harness.differential import Case, Global, Object, differential
from harness.floats import SPECIAL
from harness.names import Names

GLUE = LAYERS + """
#include <string>
#include "game/engine/game_clock.h"
#include "game/graphics/light_in_pass.h"
namespace msr {
struct Number { float m_value; };        // +0x00
namespace game {
Lights g_lights;
MaterialLight g_material_light;
float g_falloff_values[2][256];
}
}
"""


def tested(address, call, takes=(), parameters="", thing="LightInPass"):
    return differential(address, takes=["pointer", *takes], returns="void", additions=[Calls({}), Names()], sources=SOURCES,
                        glue=f'{GLUE}extern "C" void ours({thing}* p{parameters}) {{ {call}; }}')


def vector(rng, size=500):
    return {axis: rng.uniform(-size, size) for axis in "xyz"}


def sphere(center, radius):
    return dict(m_radius=radius, m_center=center, m14=[0.0, radius, 0.0, radius], m_whole_radius=int(radius * 10000), m_whole_center=[int(center[a] * 10) for a in "xyz"], m_has_none=int(radius == 0), m_hid_by=3)


def light(rng, **more):
    return Object("SceneLight", **{**dict(m_kind=rng.randrange(5), m_place=vector(rng), m_farthest=rng.choice((0.0, 1.5, 1.6, -3.0, rng.uniform(0, 900), *SPECIAL)), m_corner_strength=4.0, m_pixel_strength=1.0,
                                          m_strength_too=1.0, m_at_corners=rng.randrange(2)), **more})


def item(rng, loaded=None, **more):
    loaded = loaded or light(rng)
    return Object("DrawnLight", **{**dict(m_kind=0x10, m_part=1, m_drawn=loaded, m_bounds=sphere(vector(rng), 25.0), m_speed=0.0, m_pulse=0, m_strength_too=None), **more}), loaded


def in_pass(rng, layer=False, **more):
    made, loaded = item(rng)
    center = vector(rng)
    thing = Object("LightInPass", **{**dict(m_item=made, m_layer=None, m_place=dict(m_matrix=dict(rows=[1.0, 0.0, 0.0, center["x"], 0.0, 1.0, 0.0, center["y"], 0.0, 0.0, 1.0, center["z"], 0.0, 0.0, 0.0, 1.0]),
                    m_angles=vector(rng), m_scale=vector(rng), m_known=7), m_bounds=sphere(center, 40.0), m_moved=0, m_on=1, m_steps=1, m_shown=1, m_seen=1, m_can_be_unseen=1, m_index=-1, m_shown_index=-1,
                    m_step_index=-1, m_order=0), **more})
    if layer:
        around = Object("SceneLayer", m_camera=None, m_pass=None)
        around.rows[0]["m_objects"] = flat([thing], around)
    return thing, made, loaded, center


@tested(0x00198330, "p->set_shape(LightInPass::Shape(shape))", ["u32"], ", uint8_t shape")
def light_shape_00198330(rng):
    for shape in range(5):
        thing, made, loaded, _ = in_pass(rng)
        yield Case(thing, shape, uses=[made, loaded])


@tested(0x00198374, "p->set_place(*to)", ["pointer"], ", const msr::Vector3* to")
def light_is_placed_00198374(rng):
    for _ in range(80):
        thing, made, loaded, center = in_pass(rng)
        yield Case(thing, Object("Vector3", **{a: x + rng.choice((0.0, 0.0005, -0.0005, 0.002, rng.uniform(-3, 3))) for a, x in center.items()}), uses=[made, loaded])


@differential(0x00154E74, takes=["f32", "pointer"], returns="void", additions=[NoObject({}), Names()], sources=SOURCES,
              glue=GLUE + 'extern "C" void ours(float distance, LightInPass* p) { p->set_farthest(distance); }')
def light_reaches_00154E74(rng):
    for i in range(60):
        thing, made, loaded, _ = in_pass(rng)
        yield Case(rng.choice((0.0, 1.5, 1.6, -3.0, rng.uniform(0, 900))) if i % 3 else rng.choice(SPECIAL), thing, uses=[made, loaded])


def clock(rng):
    return Global("g_clock", value=Object("GameClock", m_delta=rng.choice((1 / 30, 1 / 30, 0.1))))


@tested(0x0057E05C, "p->step(0)")
def light_steps_0057E05C(rng):
    for on, moved in itertools.product((0, 1), repeat=2):
        for _ in range(4):
            thing, made, loaded, _ = in_pass(rng, m_on=on, m_moved=moved)
            yield Case(thing, uses=[made, loaded, clock(rng)])


@tested(0x00585974, "p->m_strength_of = nullptr, p->step()", thing="DrawnLight")   # ours alone, so the harness leaves it filled
def light_pulses_00585974(rng):
    for i in range(300):
        ends = [rng.uniform(0, 3), rng.uniform(0, 3)] if i % 5 else [rng.choice((1.0, *SPECIAL)) for _ in range(2)]
        now = rng.choice((*ends, rng.uniform(-1, 4), rng.uniform(*sorted(ends)) if i % 5 else 1.0))
        made, loaded = item(rng, light(rng, m_corner_strength=now, m_pixel_strength=now), m_pulse=rng.choice((0, 1, 1, 1, 1, 3)), m_pulse_speed=rng.choice((-5.0, 5.0, rng.uniform(-40, 40))), m_pulse_from=ends[0], m_pulse_to=ends[1],
                            m_pulse_rest=rng.uniform(0, 2), m_pulse_rest_left=rng.choice((0.0, 0.0, 0.0, -0.01, 0.01, 1.0, float("nan"))), m_strength_too=rng.choice((None, Object("Number", m_value=rng.uniform(0, 2)))))
        yield Case(made, uses=[loaded, clock(rng)])


for address, name, call in ((0x00173844, "light_is_on", "set_on"), (0x0057E01C, "light_may_step", "set_steps")):
    def cases(rng):
        for with_layer, on, steps, shown, to in itertools.product((0, 1), repeat=5):
            thing, made, loaded, _ = in_pass(rng, with_layer, m_on=on, m_steps=steps, m_shown=shown)
            yield Case(thing, to, uses=[made, loaded])
    cases.__name__ = f"{name}_{address:08X}"
    globals()[cases.__name__] = tested(address, f"p->{call}(to)", ["u32"], ", bool to")(cases)


# --- the world's own ---
SCENE, ROOM, KIND, LOADED, PASS, DOES_NOTHING = PAGE + 0x3800, PAGE + 0x4000, PAGE + 0x2000, 0x0076F338, PAGE + 0x3000, PAGE + 0x3F0


def before_start(calls, case):
    """The five that draw the passes do nothing, there is a table for loaded things, and what draws while the game loads is made already."""
    calls.write(0x0076F2D0, KIND)
    calls.object = SCENE
    calls.room = ROOM
    calls.write(KIND, KIND + 0x40)
    calls.write(KIND + 0x40, *[DOES_NOTHING] * 16)
    for at in range(0x34, 0x48, 4):
        calls.write(calls.object + at, KIND)
    calls.write(PASS, *[PASS + 0x40] * 5)
    calls.write(calls.object, PASS, 5, 5, 0, 0)
    calls.write(LOADED, KIND + 0x100)
    calls.write(KIND + 0x100, 0, 0, KIND + 0x200, 0x33, 0, KIND + 0x1F0, 1, 1, *[0] * 8)
    calls.write(KIND + 0x200, KIND + 0x240)
    calls.write(KIND + 0x240, *[PAGE + 0x3E0] * 16)


def room(calls):
    at = calls.room
    calls.room += 0x200
    return at


def as_read(calls, case):
    """The original's light, in the words of the C++ below."""
    uc, word = calls.uc, calls.word
    thing = word(calls.object + 0x30)
    held = word(thing + 0xD8)
    loaded = word(held + 0x44)
    half = lambda at: struct.unpack("<H", uc.mem_read(at, 2))[0]
    calls.note(f"first {int(word(PASS + 0x50) == thing)} second {word(PASS + 0x54)} on {calls.byte(thing + 0xD1)} shape {calls.byte(thing + 0xDC)} item {half(held)} {half(held + 2)} {int(word(held + 4) == held)}")
    calls.note(" ".join(f"{word(at):08X}" for base, first, last in ((loaded, 0x18, 0x70), (loaded, 0x7C, 0x90), (loaded, 0xBC, 0xC8), (held, 0x4C, 0x88), (thing, 0x74, 0x84)) for at in range(base + first, base + last, 4)))
    calls.note(" ".join(str(b) for b in (*uc.mem_read(loaded + 0x70, 12), calls.byte(loaded + 0x14), calls.byte(loaded + 0xC8), *uc.mem_read(thing + 0xCC, 5))))


@differential(0x0012AAB4, takes=["u32"], returns="void", sources=SOURCES,
              additions=[NoObject({0x13FBEC: lambda calls: calls.reg("r0"), 0x13FAE4: (None, ""), 0x1B2D94: lambda calls: calls.reg("r0"), 0x1B2FE0: lambda calls: calls.reg("r0"), 0x1B3180: lambda calls: calls.reg("r0"),
                                0x1D0DD4: (None, ""), 0x19E928: room, PAGE + 0x3E0: room, 0x307608: (None, "")}, at=0x0012AAB4, before=before_start, after=as_read)], glue=GLUE + """
extern "C" void ours(uint32_t) {
    struct Nothing : PassKind {
        void start() override {}
        void stop() override {}
        void set_camera(const SceneCamera*) override {}
        void draw(PassObjects*, const PassLook&, bool, bool) override {}
        bool is_world() const override { return true; }
        uint32_t screen() const override { return 0; }
    };
    Scene scene;
    for (PassKind** kind : {&scene.m_overlay_top, &scene.m_overlay_touch, &scene.m_flat_top, &scene.m_flat_touch, &scene.m_world}) delete *kind, *kind = new Nothing;
    calls_start("");
    scene.start();
    const ScenePass& world = *scene.m_passes[kPassWorld];
    const LightInPass& thing = *scene.m_own_light;
    const DrawnLight& held = *thing.m_item;
    const SceneLight& light = *held.light();
    note("first %d second %u on %d shape %d item %d %d %d", world.m_first_object == &thing, world.m_second_object != nullptr, thing.m_on, thing.m_shape, held.m_kind, held.m_part, static_cast<const void*>(held.m_holder) == &held);
    std::string words;
    const auto say = [&](const void* from, int count) {
        for (int i = 0; i < count; ++i) {
            char word[12];
            uint32_t bits;
            std::memcpy(&bits, static_cast<const char*>(from) + 4 * i, 4);
            std::snprintf(word, sizeof word, "%08X ", bits);
            words += word;
        }
    };
    say(&light.m_place, 3), say(&light.m_direction, 3), say(light.m_diffuse_color, 4), say(light.m_ambient_color, 4), say(light.m_highlight_colors, 8);
    say(&light.m_nearest, 1), say(&light.m_farthest, 1), say(light.m_angles, 2), say(&light.m_strength, 1), say(&light.m_corner_strength, 1), say(&light.m_pixel_strength, 1), say(&light.m_strength_too, 1);
    const uint32_t no_strength = held.m_strength_too != nullptr;
    say(&held.m_time, 1), say(&held.m_speed, 1), say(&held.m_corner_strength_first, 1), say(&held.m_pixel_strength_first, 1), say(held.m5C, 4), say(&held.m_pulse, 1), say(&held.m_pulse_speed, 1);
    say(&held.m_pulse_from, 1), say(&held.m_pulse_to, 1), say(&held.m_pulse_rest, 1), say(&held.m_pulse_rest_left, 1), say(&no_strength, 1);
    say(&thing.m_bounds.m_radius, 1), say(&thing.m_bounds.m_center, 3);
    words.pop_back();
    note("%s", words.c_str());
    note("%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", light.m_diffuse[0], light.m_diffuse[1], light.m_diffuse[2], light.m_ambient[0], light.m_ambient[1], light.m_ambient[2],
         light.m_highlights[0][0], light.m_highlights[0][1], light.m_highlights[0][2], light.m_highlights[1][0], light.m_highlights[1][1], light.m_highlights[1][2], light.m_kind, light.m_at_corners,
         thing.m_left_out, thing.m_seen, thing.m_steps, thing.m_can_be_unseen, thing.m_shown);
}""")
def world_begins_with_a_light_0012AAB4(rng):
    yield Case(SCENE)
