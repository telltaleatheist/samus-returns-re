"""The setters of a draw's settings (src/game/graphics/), against the original's: what each leaves in the game's own data."""
import struct

from harness.differential import Block, Case, Global, Object, differential
from harness.floats import SPECIAL, bits, draw
from harness.original import code_bin
from graphics.commands import commands_end
from graphics.lights_given import lights, material_light
from graphics.no_object import NoObject
from graphics.physical import AsTheyAre, OnlyTheTextures

STATE = {"sources": ["src/game/graphics/draw_state.cpp"]}
TEXTURE = {"sources": ["src/game/graphics/texture_units.cpp"], "additions": [AsTheyAre()]}
MIXING = {"sources": ["src/game/graphics/color_mixing.cpp"]}
FOG = {"sources": ["src/game/graphics/fog.cpp"]}
INDICES = {"sources": [f"src/game/graphics/{name}.cpp" for name in ("vertex_format", "vertex_numbers")], "additions": [AsTheyAre()]}


def glue(header, call, takes="int v"):
    return f'#include "game/graphics/{header}.h"\nusing namespace msr::game;\nextern "C" void ours({takes}) {{ {call}; }}'


def state(rng, **request):
    """The two groups, each member some small number, so that a write to the wrong one shows."""
    some = lambda: rng.randrange(12)
    chip = {m: some() for m in ("m_color_equation", "m_alpha_equation", "m_color_source", "m_alpha_source", "m_color_target", "m_alpha_target", "m_alpha_reference",
                                "m_alpha_compare", "m_stencil_compare", "m_stencil_reference", "m_stencil_mask", "m_stencil_fail", "m_stencil_depth_fail",
                                "m_stencil_pass", "m_color_mask", "m_depth_compare", "m_cull_face")}
    return [Global("g_draw_state", m_cull=rng.getrandbits(1), **chip), Global("g_draw_request", **request)]


def switch(address, name, member, takes="bool v"):
    """A setter that turns something on or off."""
    def cases(rng):
        for was in (0, 1):
            for value in (0, 1):
                yield Case(value, uses=state(rng, **{member: was}))
    cases.__name__ = f"{name}_{address:08X}"
    differential(address, takes=["u32"], returns="void", glue=glue("draw_state", f"{name}(v)", takes), **STATE)(cases)


switch(0x00170884, "set_blend", "m_blend")
switch(0x001708B4, "set_color_writes", "m_color_writes")
switch(0x00170960, "set_alpha_test", "m_alpha_test")
switch(0x00170990, "set_depth_test", "m_depth_test")
switch(0x00170B1C, "set_depth_write", "m_depth_write")
switch(0x00549B20, "set_stencil", "m_stencil")


@differential(0x00192D74, takes=[], returns="void", glue=glue("draw_state", "drop_kept_state()", ""), **STATE)
def drop_kept_state_00192D74(rng):
    kept, told = Object("DrawState"), Object("DrawState")
    for changed in (0, 1):
        for now in (kept, told, None):
            yield Case(uses=state(rng, m_kept=now, m_kept_told=told, m_blend_changed=changed, m_state_changed=1))


def choice(address, name, member):
    """A setter that takes one of the game's numbers: every one it knows and some it doesn't, from every one before."""
    def cases(rng):
        numbers = (-1, *range(12), 255, 256, 0x7FFFFFFF)
        for was in numbers:
            for value in numbers:
                yield Case(value, uses=state(rng, **{member: was}))
    cases.__name__ = f"{name}_{address:08X}"
    differential(address, takes=["u32"], returns="void", glue=glue("draw_state", f"{name}(v)"), **STATE)(cases)


choice(0x001707C8, "set_blend_equation", "m_blend_equation")
choice(0x001708F0, "set_cull", "m_cull")
choice(0x00170B90, "set_depth_compare", "m_depth_compare")
choice(0x00549E6C, "set_alpha_compare", "m_alpha_compare")


@differential(0x001709C0, takes=["u32", "u32"], returns="void", glue=glue("draw_state", "set_blend_factors(a, b)", "int a, int b"), **STATE)
def set_blend_factors_001709C0(rng):
    for source in range(-1, 12):
        for target in range(-1, 12):
            for was in ((source, target), (source, 3), (3, target), (1, 0)):
                yield Case(source, target, uses=state(rng, m_blend_source=was[0], m_blend_target=was[1]))


@differential(0x00549E0C, takes=["f32"], returns="void", glue=glue("draw_state", "set_alpha_reference(v)", "float v"), **STATE)
def set_alpha_reference_00549E0C(rng):
    for value in (*SPECIAL, *(i / 255 for i in range(256)), *(draw(rng) for _ in range(300))):
        for was in (0, 127, 255):
            yield Case(value, uses=state(rng, m_alpha_reference=was))


@differential(0x001B4760, takes=["f32"] * 3, returns="void", glue=glue("draw_state", "set_depth_range(a, b, c)", "float a, float b, float c"), **STATE)
def set_depth_range_001B4760(rng):
    before = dict(m_depth_by_w=1.0, m_depth_near=0.25, m_depth_far=0.75)
    near = [0.0, 0.9e-5, 1e-5, 1.1e-5, 1e-4, -0.9e-5, -1e-5, -1.1e-5, bits(0x7FC00000)]
    for i in range(3):
        for d in near:
            values = [1.0, 0.25, 0.75]
            values[i] = d if isinstance(d, bits) or not isinstance(d, float) else values[i] + d
            yield Case(*values, uses=state(rng, **before))
    for value in SPECIAL:
        for i in range(3):
            values = [1.0, 0.25, 0.75]
            values[i] = value
            yield Case(*values, uses=state(rng, **before))
            yield Case(1.0, 0.25, 0.75, uses=state(rng, **{**before, list(before)[i]: value}))


@differential(0x00549B9C, takes=["u32"] * 3, returns="void", glue=glue("draw_state", "set_stencil_compare(a, b, c)", "int a, int b, int c"), **STATE)
def set_stencil_compare_00549B9C(rng):
    for compare in range(-1, 10):
        for was in range(-1, 10):
            yield Case(compare, 5, 255, uses=state(rng, m_stencil_compare=was, m_stencil_reference=5, m_stencil_mask=rng.choice((255, 1))))
    for _ in range(300):
        value = [rng.choice((0, 1, 255, rng.getrandbits(32))) for _ in range(4)]
        yield Case(1, *value[:2], uses=state(rng, m_stencil_compare=1, m_stencil_reference=value[2], m_stencil_mask=value[3]))


# 0 to 7 are the only operations there are. The table holds zeros in the game; numbers show which entry is read.
@differential(0x00549A24, takes=["u32"] * 4, returns="void", glue=glue("draw_state", "set_stencil_operations(a, b, c, d)", "int a, int b, int c, int d"), **STATE)
def set_stencil_operations_00549A24(rng):
    for _ in range(4000):
        v = [rng.randrange(8) if rng.random() < 0.7 else 0 for _ in range(4)]
        was = [v[0], v[2], v[3]] if rng.random() < 0.3 else [rng.randrange(8) for _ in range(3)]
        yield Case(*v, uses=[*state(rng, m_stencil_fail=was[0], m_stencil_depth_fail=was[1], m_stencil_pass=was[2]),
                             Global("g_stencil_operations", value=rng.choice(([0] * 8, [10, 11, 12, 13, 14, 15, 16, 17])))])


# --- textures ---
def texture_state(rng, texels=None, **more):
    unit = lambda: dict(m_texels=texels, m_width=rng.randrange(1024), m_height=rng.randrange(1024), m_format=rng.randrange(14), m_wrap_t=rng.randrange(4),
                        m_wrap_s=rng.randrange(4), m_magnify=rng.getrandbits(1), m_minify=rng.randrange(6), m_size_bias=rng.uniform(-4, 4),
                        m_first_size=rng.randrange(8), m_last_size=rng.randrange(8), m_border=[rng.randrange(256) for _ in range(4)], m_kind=rng.randrange(6))
    return Global("g_textures", m_first=unit(), m_second=unit(), m_third=unit())


def requests(rng, unit, **request):
    rows = [dict(m_wrap_t=rng.randrange(4), m_wrap_s=rng.randrange(4), m_minify=rng.randrange(3), m_magnify=rng.randrange(4), m_border=rng.getrandbits(32),
                 m_kind=rng.randrange(6), m_restarted=rng.getrandbits(1), m_on=rng.getrandbits(1)) for _ in range(3)]
    rows[unit].update(request)
    return Global("g_texture_requests", **{f"[{i}]": row for i, row in enumerate(rows)})


def texture_choice(name, member, addresses, numbers):
    for unit, address in enumerate(addresses):
        def cases(rng, unit=unit):
            for was in numbers:
                for value in numbers:
                    yield Case(value, uses=[texture_state(rng), requests(rng, unit, **{member: was}), Global("g_texture_changes")])
        cases.__name__ = f"{name}_{address:08X}"
        differential(address, takes=["u32"], returns="void", glue=glue("texture_units", f"{name}({unit}, v)"), **TEXTURE)(cases)


NUMBERS = (-1, *range(7), 0x123, 0x7FFFFFFF)
texture_choice("set_texture_wrap_t", "m_wrap_t", (0x0017140C, 0x0054A874, 0x0054A944), NUMBERS)
texture_choice("set_texture_wrap_s", "m_wrap_s", (0x00171474, 0x0054A8DC, 0x0054A9AC), NUMBERS)
texture_choice("set_texture_magnify", "m_magnify", (0x001714DC, 0x0054AA14, 0x0054AAC0), NUMBERS)
texture_choice("set_texture_minify", "m_minify", (0x00171534, 0x0054AA6C, 0x0054AB18), NUMBERS)
texture_choice("set_texture_border", "m_border", (0x0054A75C, 0x0054A7B8, 0x0054A814), (0, 0x04030201, 0xFFEEDDCC))
texture_choice("set_texture_on", "m_on", (0x00171370, 0x001713A4, 0x001713D8), (0, 1))


def set_texture_cases(unit):
    def cases(rng):
        texels = Block(bytes(16))
        for format in (*range(16), 0x10, 0x20, 0x21, -1):
            for sizes in (0, 1, 7):
                texture = Object("Texture", m_format=format, m_width=rng.randrange(1024), m_height=rng.randrange(1024), m_sizes=sizes, m_texels=texels)
                yield case(rng, texture, None)
        for on in (0, 1):
            for same in (False, True):
                texture = Object("Texture", m_format=0, m_width=8, m_height=8, m_sizes=1, m_texels=texels)
                yield case(rng, None, texture, m_on=on)
                yield case(rng, None, None, m_on=on)
                if same:
                    yield case(rng, texture, texture, m_on=on)

    def case(rng, texture, current, **request):
        three = [None] * 3
        three[unit] = current
        return Case(texture, uses=[texture_state(rng), requests(rng, unit, **request), Global("g_current_textures", value=three),
                                   Global("g_texture_changes", m_size_bias=rng.uniform(-3, 3))])
    return cases


for _unit, _address in enumerate((0x0054A51C, 0x0054A5DC, 0x0054A69C)):
    _cases = set_texture_cases(_unit)
    _cases.__name__ = f"set_texture_{_address:08X}"
    differential(_address, takes=["pointer"], returns="void", glue=glue("texture_units", f"set_texture({_unit}, v)", "const Texture* v"), **TEXTURE)(_cases)


@differential(0x0054AB6C, takes=[], returns="void", glue=glue("texture_units", "restart_textures()", ""), **TEXTURE)
def restart_textures_0054AB6C(rng):
    for _ in range(20):
        texture = Object("Texture", m_texels=None)
        yield Case(uses=[requests(rng, 0), Global("g_current_textures", value=[texture, None, texture]), Global("g_texture_changes")])


@differential(0x005FA448, takes=[], returns="void", glue='''#include <array>
#include "game/graphics/texture_units.h"
using namespace msr::game;
static const TextureStates kStates = g_textures;   // as the program starts, before a test puts anything there
static const TextureChanges kChanges = g_texture_changes;
static const std::array<TextureRequest, 3> kRequests = {g_texture_requests[0], g_texture_requests[1], g_texture_requests[2]};
extern "C" void ours() {
    g_textures = kStates;
    g_texture_changes = kChanges;                  // which the original has in its file, not from this function
    for (int i = 0; i < 3; ++i) g_texture_requests[i] = kRequests[i];
}''', sources=TEXTURE["sources"], additions=[OnlyTheTextures()])
def the_start_005FA448(rng):
    changes = code_bin.bytes()[0x007646E0 - 0x00100000:][:8]
    for _ in range(3):
        yield Case(uses=[texture_state(rng), requests(rng, 0),
                         Global("g_texture_changes", m_unit=list(changes[:3]), m_any=changes[3], m_size_bias=struct.unpack("<f", changes[4:])[0])])


# --- the color stages ---
def mixing(rng, changed=(0, 0, 0), **more):
    small = lambda n: [rng.randrange(16) for _ in range(n)]
    return Global("g_color_mixing", m_all=dict(m_stages=small(6 * 22), m_buffer_start=small(4)), m_colors=[rng.randrange(256) for _ in range(24)],
                  m_choices=[v for _ in range(6) for v in (rng.randrange(6), rng.getrandbits(1))], m_told_colors=small(24), m_colors_changed=changed[0],
                  m_stages_changed=changed[1], m_buffer_changed=changed[2])


def stage_value(address, name):
    def cases(rng):
        for _ in range(400):
            yield Case(rng.randrange(6), rng.randrange(16), uses=[mixing(rng)])
    cases.__name__ = f"{name}_{address:08X}"
    differential(address, takes=["u32", "u32"], returns="void", glue=glue("color_mixing", f"{name}(s, v)", "int s, uint8_t v"), **MIXING)(cases)


stage_value(0x001E587C, "set_stage_color_combine")
stage_value(0x001E5A9C, "set_stage_alpha_combine")
stage_value(0x001E58BC, "set_stage_color_scale")
stage_value(0x001E5ADC, "set_stage_alpha_scale")
stage_value(0x001E5838, "set_stage_color_kept")
stage_value(0x001E5A58, "set_stage_alpha_kept")


def stage_input(address, name, slot):
    def cases(rng):
        for _ in range(1500):
            yield Case(rng.randrange(6), rng.randrange(4), rng.randrange(4), uses=[Global("g_color_mixing", m_all=dict(m_stages=[rng.randrange(4) for _ in range(132)]))])
    cases.__name__ = f"{name}_{address:08X}"
    differential(address, takes=["u32"] * 3, returns="void", glue=glue("color_mixing", f"{name}(s, {slot}, a, b)", "int s, uint8_t a, uint8_t b"), **MIXING)(cases)


for _slot, (_color, _alpha) in enumerate(((0x001E58FC, 0x001E5B1C), (0x001E5950, 0x001E5B70), (0x001E59A4, 0x001E5BC4))):
    stage_input(_color, "set_stage_color_input", _slot)
    stage_input(_alpha, "set_stage_alpha_input", _slot)


@differential(0x001E5C48, takes=["u32"] * 3, returns="void", glue=glue("color_mixing", "choose_stage_color(a, b, c)", "int a, int b, bool c"), **MIXING)
def choose_stage_color_001E5C48(rng):
    for _ in range(500):
        yield Case(rng.randrange(6), rng.randrange(6), rng.getrandbits(1), uses=[mixing(rng)])


@differential(0x00171C8C, takes=["u32"] * 5, returns="u32", glue="""
#include "game/graphics/color_mixing.h"
extern "C" uint32_t ours(int i, uint8_t r, uint8_t g, uint8_t b, uint8_t a) { return msr::game::set_mix_color(i, r, g, b, a); }
""", **MIXING)
def set_mix_color_00171C8C(rng):
    for _ in range(1000):
        colors = [rng.randrange(2) for _ in range(24)]
        yield Case(rng.randrange(6), *(rng.randrange(2) for _ in range(4)), uses=[Global("g_color_mixing", m_colors=colors)])


# --- fog ---
for _address, _name, _member in ((0x00193AB8, "set_fog", "m_on"), (0x00193A94, "set_fog_flipped", "m_flipped")):
    def _fog(rng, member=_member):
        for was in (0, 1):
            for value in (0, 1):
                yield Case(value, uses=[Global("g_fog", **{member: was})])
    _fog.__name__ = f"{_name}_{_address:08X}"
    differential(_address, takes=["u32"], returns="void", glue=glue("fog", f"{_name}(v)", "bool v"), **FOG)(_fog)


# The original writes the table as commands: 8 bytes it leaves alone, the first command's two words, 128 numbers with a second
# header after the first of them, and a zero.
@differential(0x001AD820, takes=["pointer", "pointer", "f32"], returns="void", glue="""
#include "game/graphics/fog.h"
extern "C" void ours(uint32_t* to, const float (*values)[128], float last_step) {
    msr::gfx::FogStep table[128];
    msr::game::make_fog_table(last_step, *values, table);
    uint32_t words[128];
    for (int i = 0; i < 128; ++i) words[i] = static_cast<uint32_t>(table[i].value) << 13 | (static_cast<uint32_t>(table[i].step) & 0x1FFF);
    to[2] = 0; to[3] = 0x000F00E6; to[4] = words[0]; to[5] = 0x07FF00E8;
    for (int i = 1; i < 128; ++i) to[5 + i] = words[i];
    to[133] = 0;
}
""", **FOG)
def make_fog_table_001AD820(rng):
    import struct
    from harness.floats import of
    def block(values):
        return Block(struct.pack("<128I", *(of(v) for v in values)))
    out = lambda: Block(bytes(0x218))
    for _ in range(60):
        yield Case(out(), block([rng.uniform(-0.2, 1.2) for _ in range(128)]), rng.uniform(-1, 1))
        yield Case(out(), block(sorted(rng.random() for _ in range(128))), 0.0)
        yield Case(out(), block([rng.choice((*SPECIAL, 0.5, 1.0)) for _ in range(128)]), rng.choice(SPECIAL))
        yield Case(out(), block([0.5 + rng.randrange(-3, 4) * 2.0 ** -24 for _ in range(128)]), -(2.0 ** -24))


# The table itself is make_fog_table's.
@differential(0x00193B04, takes=["pointer"], returns="void", glue=glue("fog", "set_fog_table(*v)", "const float (*v)[128]"), **FOG)
def set_fog_table_00193B04(rng):
    yield Case(Block(bytes(512)), uses=[Global("g_fog", m_on=1)])


# --- the index buffer ---
@differential(0x001B4830, takes=["pointer"], returns="void", glue=glue("draw", "set_index_buffer(v)", "IndexBuffer* v"), **INDICES)
def set_index_buffer_001B4830(rng):
    for _ in range(100):
        buffer = Object("IndexBuffer", m_indices=Block(bytes(8)), m_bytes=rng.randrange(1000), m_count=3)
        for new, current in ((buffer, None), (buffer, buffer), (None, buffer), (None, None)):
            yield Case(new, uses=[buffer, Global("g_index_buffer", m_current=current, m_bytes_used=rng.randrange(5000), m_most_bytes_used=rng.randrange(5000))])


@differential(0x0054A460, takes=[], returns="void", glue=glue("draw", "restart_index_buffer()", ""), **INDICES)
def restart_index_buffer_0054A460(rng):
    yield Case(uses=[Global("g_index_buffer", m_current=Object("IndexBuffer"), m_bytes_used=5, m_most_bytes_used=9)])


# --- the target, the part of it drawn in, and a start over ---
SDK = {0x18B778: lambda calls: calls.reg("r0"), 0x19DFE0: lambda calls: calls.reg("r1")}


def drawn_in(address, call, takes=(), parameters="", additions=()):
    return differential(address, takes=list(takes), returns="void", additions=list(additions),
                        glue=glue("draw_state", call, parameters) + COMMANDS_GLUE, **STATE)


COMMANDS_GLUE = """
void calls_during(const char*) {}
namespace msr {
extern uint32_t g_commands_end;   // @ 0x0076CA5C
uint32_t g_commands_end;
}"""


@drawn_in(0x00170D98, "settle_target()", additions=[NoObject(SDK)])
def settle_target_00170D98(rng):
    for changed in (0, 1):
        for which in (0, 1):
            yield Case(uses=[Global("g_draw_request", m_target=which, m_target_changed=changed, m_viewport_changed=0, m_target_now=Object("DrawTarget")), Global("g_targets"), commands_end()])


@drawn_in(0x00152B78, "add_viewport({a, b, c, d})", ["u32"] * 4, "int a, int b, int c, int d", [NoObject({})])
def add_viewport_00152B78(rng):
    for count in (0, 1, 2, 49):
        yield Case(1, 2, 400, 240, uses=[Global("g_draw_request", m_viewport=count, m_viewport_changed=0), Global("g_viewports")])


@drawn_in(0x00152B50, "take_viewport()", additions=[NoObject({})])
def take_viewport_00152B50(rng):
    for count in (0, 1, 2, 3, 4, 50, -1):
        yield Case(uses=[Global("g_draw_request", m_viewport=count, m_viewport_changed=0)])


@differential(0x001934F8, takes=[], returns="void", glue=glue("texture_units", "drop_kept_textures()", ""), **TEXTURE)
def drop_kept_textures_001934F8(rng):
    for kept in (None, Object("TextureStates")):
        yield Case(uses=[Global("g_texture_changes", m_kept=kept, m_kept_told=Object("TextureStates"))])


# What it does besides is not ported: the screen again in place of a picture the game draws into.
EVERYTHING = [f"src/game/graphics/{name}.cpp" for name in ("draw", "draw_state", "texture_units", "color_mixing", "fog", "lights", "vertex_numbers", "vertex_format", "pixel_settings")] + ["src/game/math/matrix.cpp", "src/crt/float_math.cpp"]
ANYTHING = {0x1694B4: lambda calls: calls.reg("r0"), 0x51DEBC: lambda calls: 0, 0x51DEAC: lambda calls: 0, 0x42AF80: lambda calls: 0}


@differential(0x0054A10C, takes=[], returns="void", sources=EVERYTHING, additions=[NoObject({**SDK, **ANYTHING})], glue="".join(
    f'#include "game/graphics/{name}.h"\n' for name in ("draw", "draw_state", "texture_units", "color_mixing", "fog", "lights", "vertex_numbers", "vertex_format", "pixel_settings"))
    + "#include <initializer_list>\n" + COMMANDS_GLUE + """
namespace msr::game {
struct OtherTarget { bool m_changed;              // +0x00
    void* m_now;                                  // +0x08
};
extern OtherTarget g_other_target;                // @ 0x00764650
OtherTarget g_other_target;
}
extern "C" void ours() {
    using namespace msr::game;
    restart_settings();
    g_other_target.m_changed = true;
}""")
def restart_settings_0054A10C(rng):
    for vertices in (None, Object("VertexFormat")):
        yield Case(uses=[Global("g_draw_request", m_target=1, m_target_changed=0, m_viewport_changed=0, m_kept_told=Object("DrawState"), m_target_now=Object("DrawTarget")),
                         Global("g_targets"), commands_end(), Global("g_index_buffer", m_current=Object("IndexBuffer"), m_bytes_used=5),
                         Global("g_vertex_format", m_current=vertices, m_changed=0), Global("g_texture_changes", m_unit=[0, 0, 0], m_any=0, m_kept_told=Object("TextureStates")),
                         Global("g_current_textures"), Global("g_texture_requests"), Global("g_program_choice", m_changed=0, m_current=Object("VertexProgram")),
                         Global("g_color_mixing"), Global("g_kept_mixing", m_told=Object("KeptPixels"), m_current=Object("KeptPixels"), m_light_count=5),
                         Global("g_fog", m_changed=0, m_table_changed=0), lights(rng), material_light(rng), Global("g_other_target", m_now=None)])
