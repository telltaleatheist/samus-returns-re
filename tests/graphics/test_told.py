"""What ours tells the renderer, against the commands the original writes for the same settings (commands.py)."""
from harness.differential import Block, Case, Global, Object, differential
from harness.floats import SPECIAL, draw
from graphics.commands import DRAW_STATE, TEXTURES, Blocks, Commands, commands_end
from graphics.draws import Draws
from graphics.kept_mixing import KEPT_STAGES
from graphics.lights_given import lights, material_light
from graphics.settings import mixing, stages

HEADERS = ("draw", "draw_state", "texture_units", "color_mixing", "fog", "lights", "vertex_numbers", "vertex_format", "pixel_settings")
SOURCES = [f"src/game/graphics/{name}.cpp" for name in HEADERS] + ["src/game/math/matrix.cpp", "src/crt/float_math.cpp"]


def glue(call, takes="", header="draw_state"):
    return f'#include "game/graphics/draw.h"\n#include "game/graphics/{header}.h"\nusing namespace msr::game;\nextern "C" uint32_t ours({takes}) {{ {call}; return 0; }}'


def state(rng, **more):
    """Any settings the setters can leave."""
    pick = lambda n: rng.randrange(n)
    return {**dict(m_blend=pick(2), m_color_equation=pick(5), m_alpha_equation=pick(5), m_color_source=pick(10), m_alpha_source=pick(10), m_color_target=pick(10),
                   m_alpha_target=pick(10), m_blend_color=[pick(256) for _ in range(4)], m_alpha_test=pick(2), m_alpha_reference=pick(256), m_alpha_compare=pick(8),
                   m_stencil=pick(2), m_stencil_write_mask=rng.choice((0, 255, 15)), m_stencil_compare=pick(8), m_stencil_reference=rng.choice((0, 1, 255, 0x1FF)),
                   m_stencil_mask=rng.choice((0, 255, 0xF0)), m_stencil_fail=pick(8), m_stencil_depth_fail=pick(8), m_stencil_pass=pick(8), m_color_mask=rng.choice((0, 15)),
                   m_depth_test=pick(2), m_depth_write=pick(2), m_depth_compare=pick(8), m_cull=pick(2), m_cull_face=pick(2), m_front_face=pick(2),
                   m_depth_by_w=rng.choice((0.0, 1.0, rng.uniform(0, 100))), m_depth_offset_on=pick(2), m_depth_offset=rng.choice((0.0, rng.uniform(-64, 64))),
                   m_depth_near=rng.choice((0.0, rng.random())), m_depth_far=rng.choice((1.0, rng.random())), m_depth_bits=rng.choice((16, 24))), **more}


def request(rng, **more):
    return Global("g_draw_request", **{**dict(m_viewport_changed=rng.getrandbits(1), m_state_changed=rng.getrandbits(1), m_blend_changed=rng.getrandbits(1), m_viewport=1 + rng.randrange(50)), **more})


def viewports(rng):
    size = lambda: rng.choice((0, 1, 240, 320, 400, rng.randrange(1024)))
    return Global("g_viewports", **{f"[{i}]": dict(m_y=rng.randrange(400), m_x=rng.randrange(400), m_height=size(), m_width=size()) for i in range(50)})


@differential(0x0054A180, takes=["u32"], returns="u32", glue=glue("tell_state_and_viewport()", "uint32_t", "draw_state"), sources=SOURCES, additions=[Commands(0x0054A180)])
def tell_state_and_viewport_0054A180(rng):
    for _ in range(3000):
        yield Case(0x20000000, uses=[Global("g_draw_state", **state(rng)), request(rng), viewports(rng), commands_end()])
    for value in SPECIAL[:46]:                 # not the infinities and NaNs, which the chip has no number for
        for member in ("m_depth_by_w", "m_depth_near", "m_depth_far", "m_depth_offset"):
            yield Case(0x20000000, uses=[Global("g_draw_state", **state(rng, **{member: value})), request(rng, m_state_changed=1), viewports(rng), commands_end()])


# --- textures ---
def texture(rng, texels, **more):
    return {**dict(m_texels=(texels, 0), m_width=rng.randrange(1, 1025), m_height=rng.randrange(1, 1025), m_format=rng.randrange(14), m_wrap_t=rng.randrange(4), m_wrap_s=rng.randrange(4),
                   m_magnify=rng.getrandbits(1), m_minify=rng.randrange(6), m_size_bias=rng.choice((0.0, rng.uniform(-20, 20), draw(rng))), m_first_size=rng.randrange(8),
                   m_last_size=rng.randrange(8), m_border=[rng.randrange(256) for _ in range(4)], m_kind=0), **more}


def textures(rng, texels, **changes):
    rows = [dict(m_kind=rng.choice((0, 2, 3)) if unit == 0 else 1, m_restarted=rng.getrandbits(1), m_on=rng.getrandbits(1)) for unit in range(3)]
    flags = dict(m_unit=[rng.getrandbits(1) for _ in range(3)], m_any=rng.random() < 0.8)
    return [Global("g_textures", m_first=texture(rng, texels), m_second=texture(rng, texels), m_third=texture(rng, texels)),
            Global("g_texture_requests", **{f"[{i}]": row for i, row in enumerate(rows)}), Global("g_texture_changes", **{**flags, **changes})]


for _address, _name in ((0x0054ABDC, "tell_textures"), (0x0054AE98, "tell_first_texture")):
    def _cases(rng):
        texels = Block(bytes(64))
        for _ in range(2000):
            yield Case(0x20000000, uses=[*textures(rng, texels), commands_end()])
    _cases.__name__ = f"{_name}_{_address:08X}"
    differential(_address, takes=["u32"], returns="u32", glue=glue(f"{_name}(g_told)", "uint32_t", "texture_units"),
                 sources=SOURCES, additions=[Commands(_address)])(_cases)


def kept_textures(image):
    """The requests from which 0x0054AD28 takes each unit's kind: on, of the kind the object has. And 0 where the third unit's
    coordinates are chosen, which nothing sets and our objects don't have."""
    return {TEXTURES + 0x7D: bytes(1), **{0x007ADC8C + unit * 0x1C + 0x18: bytes((image[at], 0, 1)) for unit, at in enumerate((0x1C, 0x58, 0x7C))}}


@differential(0x0054AD28, takes=["u32"], returns="u32", glue='#include "game/graphics/draw.h"\n#include "game/graphics/texture_units.h"\nusing namespace msr::game;\n' + """
extern "C" uint32_t ours(uint32_t) {
    const TextureChanges before = g_texture_changes;
    const auto kept = keep_textures();
    const TextureStates now = g_textures;
    g_textures = {};                             // what is kept is a copy
    use_kept_textures(*kept);
    tell_textures(g_told);
    g_textures = now;
    g_texture_changes = before;
    return 0;
}""", sources=SOURCES, additions=[Commands(0x0054AD28)])
def keep_textures_0054AD28(rng):
    texels = Block(bytes(64))
    for _ in range(200):
        yield Case(0x20000000, uses=[*textures(rng, texels), commands_end()])


# --- the stages, the fog and the switches ---
@differential(0x0054D6B8, takes=["u32"], returns="u32", glue=glue("tell_stage_colors(g_told)", "uint32_t", "color_mixing"), sources=SOURCES, additions=[Commands(0x0054D6B8)])
def tell_stage_colors_0054D6B8(rng):
    for _ in range(500):
        yield Case(0x20000000, uses=[mixing(rng), commands_end()])


@differential(0x001E5EC8, takes=["u32"], returns="u32", glue=glue("KeptPixels* const kept = keep_pixels(); tell_kept_mixing(*kept, g_told); delete kept", "uint32_t", "pixel_settings") + '\n#include "game/graphics/lights.h"', sources=SOURCES, additions=[Commands(0x001E5EC8)])
def tell_kept_mixing_001E5EC8(rng):
    for _ in range(300):                      # its tables off: a kept program's are tried in tell_changes
        yield Case(0x20000000, uses=[mixing(rng), lights(rng), Global("g_material_light"), commands_end()])


def fog(rng):
    return Global("g_fog", m_on=rng.getrandbits(1), m_flipped=rng.getrandbits(1), m_color=[rng.randrange(256) for _ in range(3)], m_changed=rng.getrandbits(1))


@differential(0x0054CECC, takes=["u32"], returns="u32", glue=glue("tell_fog(g_told)", "uint32_t", "fog"), sources=SOURCES, additions=[Commands(0x0054CECC)])
def tell_fog_0054CECC(rng):
    for _ in range(200):
        yield Case(0x20000000, uses=[fog(rng), commands_end()])


# --- everything, as before a draw ---
def program(rng):
    return Object("VertexProgram", m_shader=Object("VertexShader", m_switches=rng.getrandbits(16)), m_pixels=Object("PixelSettings", m_lit=rng.getrandbits(1)))


@differential(0x005497F8, takes=[], returns="u32", glue="".join(f'#include "game/graphics/{name}.h"\n' for name in HEADERS) + 'extern "C" uint32_t ours() { return msr::game::tell_changes(); }',
              sources=SOURCES, additions=[Commands(0x005497F8, kept=[(0x0054A220, DRAW_STATE, 0x0070B110, None), (0x0054AD28, TEXTURES, 0x007646F4, kept_textures), KEPT_STAGES])])
def tell_changes_005497F8(rng):
    texels = Block(bytes(64))
    for i in range(2500):
        some = lambda: rng.choice((0, 1, 1, 1, 1, 6)) if i % 5 == 0 else 3
        kept = Object("DrawState", **state(rng)) if rng.random() < 0.5 else None
        last = rng.choice((kept, None, Object("DrawState")))
        kept_textures = Object("TextureStates", m_first=texture(rng, texels, m_kind=rng.choice((0, 5))), m_second=texture(rng, texels, m_kind=rng.getrandbits(1)),
                               m_third=texture(rng, texels, m_kind=rng.getrandbits(1))) if rng.random() < 0.5 else None
        last_textures = rng.choice((kept_textures, None))
        choice = program(rng)
        flag = lambda: rng.getrandbits(1)
        kept_tables = {f"m_tables[{n}]": dict(m_looked_up_by=rng.randrange(8), m_from_zero=flag(), m_scale=rng.randrange(8), m_on=flag(), m_values=[rng.randrange(4096) for _ in range(256)],
                                              m_steps=[rng.randrange(-2047, 2048) for _ in range(256)]) for n in range(3)}
        kept_stages = Object("KeptPixels", m_stages=stages(rng), **kept_tables) if rng.random() < 0.5 else None
        last_stages = rng.choice((kept_stages, None, Object("KeptPixels")))
        yield Case(uses=[Global("g_index_buffer", m_current=Object("IndexBuffer", m_indices=texels, m_bytes=some(), m_count=some()) if some() else None),
                         Global("g_vertex_format", m_current=Object("VertexFormat", m_bytes=some()) if some() else None), Global("g_program_choice", m_current=choice),
                         Global("g_draw_state", **state(rng)), request(rng, m_kept=kept, m_kept_told=last), viewports(rng), *textures(rng, texels, m_kept=kept_textures, m_kept_told=last_textures),
                         mixing(rng), Global("g_kept_mixing", m_current=kept_stages, m_told=last_stages, m_light_count=rng.randrange(9)), lights(rng), material_light(rng), fog(rng), commands_end()], kept=Blocks([kept, kept_textures, kept_stages]))


@differential(0x0054B044, takes=["u32"], returns="void", glue='#include "game/graphics/draw.h"\nextern "C" void ours(bool again) { msr::game::draw(again); }',
              sources=SOURCES, additions=[Draws()])
def draw_0054B044(rng):
    data, other = Block(bytes(64)), Block(bytes(64))
    for _ in range(500):
        make = lambda: Object("IndexBuffer", m_indices=data, m_bytes=64, m_count=rng.choice((0, 3, 6, 32)), m_narrow=rng.getrandbits(1))
        buffer, format = make(), Object("VertexFormat", m_bytes=8, m_program=rng.choice((None, Object("VertexProgram"))), m_kept=None)
        last = rng.choice((buffer, buffer, make(), None))
        yield Case(rng.getrandbits(1), uses=[other, Global("g_index_buffer", m_current=buffer), commands_end(), Global("g_last_words"),
                                             Global("g_vertex_format", m_changed=rng.getrandbits(1), m_current=format, m_last_indices=last,
                                                    m_last_drawn=rng.choice((format, format, None)))], format=Blocks([format]), last=(Blocks([other]), rng.randrange(1, 99), rng.getrandbits(1)))


# --- a program's numbers ---
def number_glue(call, takes):
    return f'#include "game/graphics/draw.h"\n#include "game/graphics/vertex_numbers.h"\nusing namespace msr::game;\nextern "C" uint32_t ours(void*, const ProgramNumber* n, {takes}) {{ {call}; return 0; }}'


def rows(rng, count):
    import struct
    from harness.floats import of
    return Block(struct.pack(f"<{count * 4}I", *(of(draw(rng)) for _ in range(count * 4))))


@differential(0x0019395C, takes=["pointer"] * 3, returns="u32", glue=number_glue("set_matrix(*n, *m, g_told)", "const float (*m)[4][4]"), sources=SOURCES, additions=[Commands(0x0019395C)])
def set_matrix_0019395C(rng):
    for place in range(93):
        yield Case(None, Object("ProgramNumber", m_place=place), rows(rng, 4), uses=[commands_end()])


@differential(0x001B4D24, takes=["pointer"] * 3, returns="u32", glue=number_glue("set_row(*n, *m, g_told)", "const float (*m)[4]"), sources=SOURCES, additions=[Commands(0x001B4D24)])
def set_row_001B4D24(rng):
    for place in (*range(96), 96, 127):
        yield Case(None, Object("ProgramNumber", m_place=place), rows(rng, 1), uses=[commands_end()])


@differential(0x001B4DB8, takes=["pointer", "pointer", "u32", "pointer"], returns="u32", glue=number_glue("set_rows(*n, count, m, g_told)", "int count, const float (*m)[4]"),
              sources=SOURCES, additions=[Commands(0x001B4DB8)])
def set_rows_001B4DB8(rng):
    for count in range(1, 65):
        yield Case(None, Object("ProgramNumber", m_place=rng.randrange(97 - count)), count, rows(rng, count), uses=[commands_end()])


@differential(0x001B4D6C, takes=["pointer"] * 5, returns="u32", glue=number_glue("set_loop(*n, *a, *b, *c, g_told)", "const uint8_t* a, const uint8_t* b, const uint8_t* c"),
              sources=SOURCES, additions=[Commands(0x001B4D6C)])
def set_loop_001B4D6C(rng):
    for place in range(4):
        for _ in range(20):
            yield Case(None, Object("ProgramNumber", m_place=place), *(Block(rng.randbytes(1)) for _ in range(3)), uses=[commands_end()])


@differential(0x001B4CF0, takes=["pointer", "pointer", "u32"], returns="void", sources=SOURCES,
              glue='#include "game/graphics/pixel_settings.h"\n#include "game/graphics/vertex_numbers.h"\nextern "C" void ours(void*, const msr::game::ProgramNumber* n, bool on) { msr::game::set_switch(*n, on); }')
def set_switch_001B4CF0(rng):
    for place in range(16):
        for on in (0, 1):
            yield Case(None, Object("ProgramNumber", m_place=place), on, uses=[Global("g_program_choice", m_current=program(rng))])
