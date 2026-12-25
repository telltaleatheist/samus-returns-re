"""Choosing a program and the numbers it starts with (src/game/graphics/program_choice.cpp, pixel_settings.cpp)."""
import struct

from harness.differential import Block, Case, Global, Object, differential
from harness.floats import draw, of
from graphics.chosen import Chosen
from graphics.commands import Commands, commands_end
from graphics.lights_given import lights, material_light
from graphics.settings import mixing

SOURCES = [f"src/game/graphics/{name}.cpp" for name in ("draw", "draw_state", "texture_units", "color_mixing", "fog", "lights", "vertex_numbers", "vertex_format",
                                                       "pixel_settings", "program_choice", "drawer")] + ["src/crt/float_math.cpp", "src/game/math/matrix.cpp", "tests/graphics/material_stand_in.cpp"]
CLEAR = '\nextern "C" void harness_clear() { harness_hook(); msr::game::g_told = {}; }\n'
STAND_IN = """
#include "game/graphics/lights.h"
#include "../tests/graphics/mesh_given.h"
#include "game/graphics/program_choice.h"
namespace msr::game {
struct FoundNumbers { const ProgramNumber* m_by_id[256];   // +0x00
};
struct ShadersStandIn { Shader* m_current;   // +0x04
};
extern ShadersStandIn* g_shaders;            // @ 0x0076F334
ShadersStandIn* g_shaders;
static VertexProgram* s_program;
static const FoundNumbers* s_found;
VertexProgram* program_of(const Shader&) { return s_program; }
const ProgramNumber* number_of(const Shader&, uint32_t id) { return s_found->m_by_id[id]; }
}
using namespace msr::game;
"""


# --- what a shader file says of pixels ---
def pixel_words(rng, stages):
    flag = lambda: rng.choice((0, 1, 1, 7))
    table = lambda: (lambda n: [n, *(rng.getrandbits(32) for _ in range(n))])(rng.choice((0, 1, 255, 256, 256, 300)))
    words = [rng.randrange(8)]
    for _ in range(2):
        words += [flag(), flag(), rng.randrange(8), rng.randrange(8), flag(), *table()]
    words += [flag(), flag(), rng.randrange(8), rng.randrange(8), flag(), flag(), *table(), *(rng.getrandbits(32) for _ in range(5)), stages]
    source = lambda: rng.choice((0, 1, 2, 3, 3, 4, 13, 14, 15, 15, 15))
    for _ in range(stages):
        words += [rng.randrange(10), rng.randrange(10), rng.randrange(3), rng.randrange(3), rng.randrange(6), rng.getrandbits(1), rng.getrandbits(1),
                  *(source() for _ in range(3)), *(rng.randrange(16) for _ in range(3)), *(source() for _ in range(3)), *(rng.randrange(8) for _ in range(3))]
    return Block(struct.pack(f"<{len(words)}I", *words)), len(words) * 4


@differential(0x0054B494, takes=["pointer", "pointer", "u32"], returns="bool", sources=[s for s in SOURCES if "program_choice" not in s and "stand_in" not in s],
              glue='#include "game/graphics/pixel_settings.h"\nextern "C" bool ours(msr::game::PixelSettings* p, const uint8_t* data, uint32_t size) { return msr::game::read_pixel_settings(data, size, p); }')
def read_pixel_settings_0054B494(rng):
    for i in range(300):
        data, size = pixel_words(rng, rng.randrange(7))
        yield Case(Object("PixelSettings", m_kept=None), data, size)


# --- a program becomes the one in use ---
def pixels(rng):
    stage = lambda: dict(m_color_combine=rng.randrange(10), m_color_sources=[rng.randrange(16) for _ in range(3)], m_color_operands=[rng.randrange(14) for _ in range(3)],
                         m_color_kept=rng.getrandbits(1), m_color_scale=rng.randrange(3), m_alpha_combine=rng.randrange(10), m_alpha_sources=[rng.randrange(16) for _ in range(3)],
                         m_alpha_operands=[rng.randrange(8) for _ in range(3)], m_alpha_kept=rng.getrandbits(1), m_alpha_scale=rng.randrange(3), m_color=rng.randrange(6))
    flag = lambda: rng.getrandbits(1)
    tables = {f"m_{name}_{what}": value for name in ("first", "second", "third") for what, value in
              (("on", flag()), ("flag", flag()), ("input", rng.randrange(8)), ("scale", rng.randrange(8)), ("table", [of(rng.uniform(-0.1, 1.1)) for _ in range(256)]))}
    return Object("PixelSettings", m_light_setup=rng.randrange(8), m_first_for_lights=flag(), m_second_for_lights=flag(), m_third_colors=flag(), m_third_alphas=flag(), **tables, m_kept=rng.choice((None, Object("KeptPixels"))), **{f"m_stages[{i}]": stage() for i in range(6)})


def program(rng):
    name = rng.choice(("shader_hud_ctr", "pp_mixer_ctr"))
    made = Object("VertexProgram", m_shader=Object("VertexShader", m_file=Block(name.encode() + b"\0"), m_switches=rng.getrandbits(32)), m_pixels=pixels(rng))
    return made, name


def around(rng, current):
    """What the choice reaches besides."""
    kept = rng.choice((None, Object("KeptPixels")))
    return [Global("g_program_choice", m_changed=rng.getrandbits(1), m_current=current), mixing(rng), Global("g_kept_mixing", m_current=kept, m_told=kept),
            lights(rng), material_light(rng), Global("g_vertex_format", m_current=rng.choice((None, Object("VertexFormat")))), Global("g_index_buffer", m_current=rng.choice((None, Object("IndexBuffer"))))]


@differential(0x0019391C, takes=["pointer"], returns="void", sources=SOURCES, additions=[Commands(0x0019391C), Chosen()], glue=STAND_IN + CLEAR + '''
extern "C" void ours(VertexProgram* program) {
    const KeptPixels* const before = program ? program->m_pixels->m_kept : nullptr;
    set_program(program, g_told);
    harness_unkeep(program, before);
}''')
def set_program_0019391C(rng):
    for _ in range(400):
        made, name = program(rng) if rng.random() < 0.9 else (None, "none")
        current = rng.choice((None, made, program(rng)[0]))
        yield Case(made, uses=[*around(rng, current), commands_end()], program=made, tells=None if current is made else name)


# --- a shader is chosen for a draw ---
IDS = [0, 1, 2, 3, 4, 5, 6, 0x57, 0x7A, 0x7B, 0x8A, 0x8B, *range(0x8D, 0x99), 0xC8, 0xC9, *range(0xD5, 0xE0), 0xE6]
MEMBERS = {1: "m_projection", 0: "m_view", 6: "m_world", 0x57: "m_texture_places", 0x7A: "m_texture_moves[0]", 0x7B: "m_texture_moves[1]", 5: "m_flat_place", 4: "m_flat_info",
           2: "m_joints", 3: "m_joint_use", 0x8A: "m_depth_color", 0x8B: "m_light_strength", 0xC8: "m_sky", 0xC9: "m_ground", 0xD8: "m_with_normals", 0xD9: "m_with_lights",
           0xDA: "m_with_sky", 0xDB: "m_with_depth_color", 0xDC: "m_with_texture_moves[0]", 0xDD: "m_with_texture_moves[1]", 0xDE: "m_with_depth_offset",
           0xDF: "m_lit_by_corner", 0xE6: "m_light_count", **{0xD5 + i: f"m_with_joints[{i}]" for i in range(3)},
           **{0x8D + i * 2: f"m_light_colors[{i}]" for i in range(6)}, **{0x8E + i * 2: f"m_light_places[{i}]" for i in range(6)}}


TOGETHER = {0xD6: 0xD5, 0xD7: 0xD5, **{id: 0x8D for id in range(0x8E, 0x99)}}


def found(rng, share):
    """The numbers a program has, by id: rows from 0x00 on, switches below 16, a loop. The switches for joints come together, and so do the lights at the corners."""
    out, row = {}, 0
    for id in IDS:
        if rng.random() < share if id not in TOGETHER else TOGETHER[id] in out:
            size = 4 if id in (0, 1, 5, 6) else 2 if id in (0x7A, 0x7B) else 1
            out[id] = Object("ProgramNumber", m_place=1 if id == 0xE6 else id % 16 if 0xD5 <= id <= 0xDF else row)
            row += 0 if id >= 0xD5 else size
    if 0xD5 not in out:
        out.pop(0xD6, None), out.pop(0xD7, None)
    return out


def numbers(of_program):
    given = {member: of_program.get(id) for id, member in MEMBERS.items()}
    return {**given, "m_light_strength_too": of_program.get(0x8B)}


def drawer(rng, of_program, **more):
    near = lambda: rng.choice((0.0, 1.0, rng.uniform(-2, 2)))
    row = lambda n: [near() for _ in range(n)]
    return Object("Drawer", **{**dict(m_camera=Object("CameraView", m_scale=rng.uniform(0, 100)), m_depth_color=[0.0, 0.0, 0.0, rng.uniform(0, 4)], m_view=row(16), m_projection=row(16),
                  m_numbers=numbers(of_program), m_light_strength=near(), m_light_strength_row=row(4), m_texture_places=row(4), m_offsets=row(4), m_scales=row(4), m_angles=row(2),
                  m_joint_use=rng.randrange(3), m_sky=point(rng), m_ground=point(rng), **corner_lights(rng)), **more})


def point(rng):
    return dict(zip("xyz", (rng.uniform(-500, 500) for _ in range(3))))


def corner_lights(rng):
    """Those that the pass chose, some with the two distances the wrong way round."""
    count = rng.randrange(7)
    lights = [Object("SceneLight", m_place=point(rng), m_diffuse_color=[rng.uniform(0, 2) for _ in range(4)], m_nearest=rng.uniform(0, 900), m_farthest=rng.uniform(0, 900), m_corner_strength=rng.uniform(0, 5),
                     m_strength_too=rng.uniform(0, 2)) for _ in range(count)]
    return dict(m_found_corner_lights=count, m_corner_lights=9, m_most_corner_lights=rng.choice((6, 6, 6, 3)), m_shift=point(rng) if rng.random() < 0.3 else dict(x=0.0, y=0.0, z=0.0),
                **{f"m_for_corners[{i}]": dict(m_light=light, m_strength=rng.uniform(0, 2)) for i, light in enumerate(lights)})


def defaults(rng=None):
    share = lambda: rng.uniform(0, 2) if rng else 1.0
    return Global("g_draw_defaults", m_depth_offset=1, m_light_scale=0.01014, m_sky_share=share(), m_ground_share=share(), m_corner_lights=share())


@differential(0x001750BC, takes=["pointer"] * 4, returns="bool", sources=SOURCES, additions=[Commands(0x001750BC), Chosen()], glue=STAND_IN + CLEAR + '''
extern "C" bool ours(Drawer* drawer, Shader* shader, VertexProgram* program, const FoundNumbers* found) {
    s_program = program;
    s_found = found;
    const KeptPixels* const before = program ? program->m_pixels->m_kept : nullptr;
    const bool changed = choose_shader(*drawer, g_shaders->m_current, shader, g_told);
    harness_unkeep(program, before);
    return changed;
}''')
def choose_shader_001750BC(rng):
    file = Block(bytes(16))
    for i in range(400):
        made, name = program(rng)
        chosen = found(rng, rng.choice((0.3, 0.9, 1)))
        table = Object("FoundNumbers", m_by_id=[chosen.get(id) for id in range(256)])
        current = rng.choice((None, made, *[program(rng)[0]] * 6))
        kept = Object("DrawerNumbers", **numbers(chosen)) if rng.random() < 0.3 else None
        shader = Object("Shader", m_file=file, m_program=0, m_numbers=kept) if rng.random() < 0.9 else None
        tells = (None if current is made else name) if shader else "none" if current else None
        more = {} if rng.random() < 0.9 or 0x8B in chosen else dict(m_camera=None)
        yield Case(drawer(rng, found(rng, 0.5), m_found_count=rng.randrange(4), m_program=None, m_shader=None, **more), shader, made, table,
                   uses=[*around(rng, current), commands_end(), defaults(rng), Global("g_shaders", value=Object("ShadersStandIn"))], program=made, found=table, tells=tells)


# --- the numbers by themselves ---
def number_glue(call, takes):
    return STAND_IN + f'extern "C" void ours({takes}) {{ {call}; }}'


def close(rng, value):
    """Around the 0.001 within which a number counts as the same."""
    return rng.choice((value, value, value + rng.uniform(-0.002, 0.002), rng.uniform(-3, 3), draw(rng)))


def switches(rng):
    return [commands_end(), defaults(), Global("g_program_choice", m_current=program(rng)[0])]


@differential(0x0019A560, takes=["f32", "pointer", "u32"], returns="void", sources=SOURCES, additions=[Commands(0x0019A560)],
              glue=number_glue("set_light_strength(*drawer, strength, always, g_told)", "float strength, Drawer* drawer, bool always"))
def set_light_strength_0019A560(rng):
    for _ in range(700):
        had = rng.choice((0.0, 1.0, draw(rng)))
        yield Case(close(rng, had) if isinstance(had, float) else draw(rng), drawer(rng, found(rng, 0.8), m_light_strength=had), rng.random() < 0.2, uses=switches(rng))


@differential(0x0019AC0C, takes=["pointer", "pointer"], returns="void", sources=SOURCES, additions=[Commands(0x0019AC0C)],
              glue=number_glue("set_texture_places(*drawer, msr::material_that_moves(material), g_told)", "Drawer* drawer, const msr::MaterialGiven* material"))
def set_texture_places_0019AC0C(rng):
    for _ in range(700):
        had = [rng.uniform(-2, 2) for _ in range(4)]
        material = Object("MaterialGiven", m_texture_places=[close(rng, v) if rng.random() < 0.3 else v for v in had[:3]], m_textures=[None] * 3)
        yield Case(drawer(rng, found(rng, 0.8), m_texture_places=had), rng.choice((None, *[material] * 6)), uses=switches(rng))


@differential(0x0019A7A8, takes=["pointer", "pointer"], returns="void", sources=SOURCES, additions=[Commands(0x0019A7A8)],
              glue=number_glue("set_texture_moves(*drawer, msr::material_that_moves(material), g_told)", "Drawer* drawer, const msr::MaterialGiven* material"))
def set_texture_moves_0019A7A8(rng):
    for _ in range(700):
        had = [rng.uniform(-2, 2) for _ in range(10)]
        now = [close(rng, v) if rng.random() < 0.12 else v for v in had]
        move = lambda i: Object("TextureGiven", m_offset=now[i * 2:i * 2 + 2], m_scale=now[4 + i * 2:6 + i * 2], m_angle=now[8 + i]) if rng.random() < 0.85 else None
        material = Object("MaterialGiven", m_textures=[move(0), move(1), None])
        yield Case(drawer(rng, found(rng, 0.9), m_offsets=had[:4], m_scales=had[4:8], m_angles=had[8:]), rng.choice((None, *[material] * 8)), uses=switches(rng))


@differential(0x0019A6FC, takes=["pointer", "u32", "u32"], returns="void", sources=SOURCES, additions=[Commands(0x0019A6FC)],
              glue=number_glue("set_joint_use(*drawer, static_cast<uint8_t>(use), always, g_told)", "Drawer* drawer, uint32_t use, bool always"))
def set_joint_use_0019A6FC(rng):
    for _ in range(300):
        yield Case(drawer(rng, found(rng, 0.8)), rng.randrange(3), rng.getrandbits(1), uses=switches(rng))


@differential(0x001B46B4, takes=["f32", "pointer", "pointer", "pointer"], returns="void", sources=SOURCES,
              glue=number_glue("texture_move_rows(angle, *rows, *offset, *scale)", "float angle, float (*rows)[2][4], const float (*offset)[2], const float (*scale)[2]"))
def texture_move_rows_001B46B4(rng):
    def scale(pick):         # not one near the smallest normal float: such a product is docs/arm-arithmetic.md's "One difference we accept"
        value = pick()
        return 0.0 if 0 < of(value) >> 23 & 0xFF < 3 else value
    pair = lambda pick, one=lambda pick: pick(): Block(struct.pack("<2I", of(one(pick)), of(one(pick))))
    for i in range(3000):
        pick = (lambda: rng.uniform(-10, 10)) if i % 3 else lambda: draw(rng)
        angle = pick()
        if of(angle) & 0x7FFFFFFF != 0x7F800000:       # the original's sine reports an infinity to its C library
            yield Case(angle, Block(bytes(32)), pair(pick), pair(pick, scale))
