"""A flat pass (src/game/graphics/flat_pass.cpp, item_drawer.cpp) against the original's: every setting it makes, the clear, and
its items, in order, with what it leaves in memory. Its items' own functions are test_flat_items.py's."""
import itertools
import struct

from engine.calls import Calls
from harness.differential import Case, Global, Object, Pointers, differential
from harness.floats import bits

SOURCES = [f"src/game/graphics/{name}.cpp" for name in ("flat_pass", "item_drawer", "drawer")] + ["src/game/base/string_id.cpp"]
HEADERS = "".join(f'#include "game/graphics/{name}.h"\n' for name in (
    "color_mixing", "draw", "draw_state", "flat_items", "flat_pass", "fog", "item_drawer", "pixel_settings", "program_choice", "shader_list", "texture_units"))

SWITCHES = {0x170884: "blend", 0x170960: "alpha_test", 0x1708F0: "cull", 0x170990: "depth_test", 0x170B90: "depth_compare", 0x170B1C: "depth_write",
            0x1707C8: "blend_equation", 0x1708B4: "color_writes", 0x193AB8: "fog"}
NUMBERS = {"cull", "depth_compare", "blend_equation"}     # the others are on or off
UNITS = {0x17140C: "wrap_t", 0x171474: "wrap_s", 0x1714DC: "magnify", 0x171534: "minify"}
PLAIN = {0x1934F8: "drop_kept_textures", 0x192D74: "drop_kept_state", 0x170D98: "settle_target", 0x152B50: "take_viewport", 0x54A10C: "restart_settings"}

GLUE = HEADERS + """#include "game/engine/game_clock.h"

void calls_during(const char*) {}
namespace msr::game {
gfx::Draw g_last_draw;
gfx::DrawSettings g_told;
gfx::Renderer* g_renderer;
DrawState g_draw_state;
DrawRequest g_draw_request;
DrawTarget g_targets[2];
ViewportRequest g_viewports[50];
uint8_t g_stencil_operations[8];
TextureStates g_textures;
TextureRequest g_texture_requests[3];
const Texture* g_current_textures[3];
TextureChanges g_texture_changes;
ColorMixing g_color_mixing;
KeptMixing g_kept_mixing;
IndexBufferChoice g_index_buffer;
VertexFormatChoice g_vertex_format;
ProgramChoice g_program_choice;
FogSettings g_fog;
FogRange g_fog_range;
float g_fog_values[128];
ShaderList* g_shader_list;
struct ShadersStandIn { Shader* m_current;    // +0x04
    Shader* m_found;                          // +0x30
};
struct FrameStandIn { Drawer* m_drawer; };    // +0x230
extern ShadersStandIn* g_shaders;             // @ 0x0076F334
ShadersStandIn* g_shaders;
Shader* ShaderList::find(const StringId& name) const { note("find %s", name.c_str()); return g_shaders->m_found; }
bool choose_shader(Drawer&, Shader*& current, Shader* shader, gfx::DrawSettings&) {
    current = shader;
    note("shader %d", shader ? shader->m_number : -1);
    return true;
}
void choose_screen(uint32_t screen) { note("screen %u", screen); }
GameClock* g_clock;
uint32_t g_step_count;
// The one after it reads a later time.
uint32_t GameClock::ms_since_start() const { note("clock"); return static_cast<uint32_t>(g_clock->m_start += 5); }
void set_texture(int unit, const Texture* t) { note("texture %d %d", unit, t ? t->m_width : -1); }
const Matrix& settle(ScreenPicture& p, const Drawer& d) { note("settle %d %08X", p.m_look, shown(d.m_view_width)); return p.m_on_screen; }
void set_matrix(const ProgramNumber& n, const float (&m)[4][4], gfx::DrawSettings&) { note("matrix %d %08X", n.m_place, shown(m[0][0])); }
void set_vertex_format(VertexFormat* v) { note("vertices %u", v->m_count); }
void set_index_buffer(IndexBuffer* i) { note("indices %u", i->m_count); }
void draw_item(Drawer&, bool told) { note("draw_item %d", told); }
void add_viewport(const ViewportRequest& v) { note("viewport %u %u %u %u", shown(v.m_y), shown(v.m_x), shown(v.m_height), shown(v.m_width)); }
void set_depth_range(float w, float n, float f) { note("depth_range %08X %08X %08X", shown(w), shown(n), shown(f)); }
void set_texture_on(int unit, bool on) { note("texture_on %d %d", unit, on); }
void set_blend_factors(int a, int b) { note("blend_factors %d %d", a, b); }
bool set_mix_color(int which, uint8_t r, uint8_t g, uint8_t b, uint8_t a) { note("mix_color %d %d %d %d %d", which, r, g, b, a); return true; }
void set_row(const ProgramNumber& n, const float (&r)[4], gfx::DrawSettings&) { note("row %d %08X %08X %08X %08X", n.m_place, shown(r[0]), shown(r[1]), shown(r[2]), shown(r[3])); }
void draw_screen_picture(Drawer&, ScreenPicture& p) { note("picture %d", p.m_look); }
void draw_sprite(Drawer&, FlatSprite& p) { note("sprite %d", p.m_look); }
void draw_text(Drawer&, FlatText& p) { note("text %d", p.m_look); }
""" + "".join(f"void set_{name}({'int' if name in NUMBERS else 'bool'} a) {{ note(\"{name} %d\", a); }}\n" for name in SWITCHES.values()) \
    + "".join(f"void set_texture_{name}(int unit, int a) {{ note(\"{name} %d %d\", unit, a); }}\n" for name in UNITS.values()) \
    + "".join(f"void {name}() {{ note(\"{name}\"); }}\n" for name in PLAIN.values()) + """
}
namespace {
using namespace msr::game;
struct NotingRenderer : msr::gfx::Renderer {
    void draw(const msr::gfx::DrawSettings&, const msr::gfx::Draw&) override {}
    void clear(const msr::gfx::ScreenClear& c) override {
        note("clear %d %d%d %08X %08X %08X %08X %08X", c.touch_screen, c.color, c.depth, shown(c.rgba[0]), shown(c.rgba[1]), shown(c.rgba[2]), shown(c.rgba[3]), shown(c.to_depth));
    }
};
// What the list of shaders has for the call.
struct Shaders {
    NotingRenderer renderer;
    alignas(ShaderList) unsigned char room[sizeof(ShaderList)];
    Shaders() {
        g_renderer = &renderer;
        g_shader_list = reinterpret_cast<ShaderList*>(room);
        g_shader_list->m_current = g_shaders->m_current;
    }
    ~Shaders() {
        g_shaders->m_current = g_shader_list->m_current;
        g_shader_list = nullptr;
        g_renderer = nullptr;
    }
};
}
"""


def said(form, *registers):
    def step(calls):
        calls.note(form % tuple(calls.reg(r) for r in registers))
        return 0
    return step


def shader(calls):
    """0x001750BC keeps the shader in the list first."""
    calls.write(calls.word(0x0076F334) + 4, calls.reg("r1"))
    calls.note(f"shader {calls.word(calls.reg('r1') + 0x28) if calls.reg('r1') else -1}")
    return 0


def found(calls):
    """The name is made at the start of the program, from the text beside its address."""
    name = calls.reg("r1")
    calls.note("find " + (calls.text(HUD_TEXT) if name == HUD_NAME == calls.word(HUD_TEXT + 12) else f"{name:08X}"))
    return calls.word(calls.reg("r0") + 0x30)


def filled(calls):
    """0x0017A320, the 3DS's own way to fill a target. It cuts the depth to a whole number first, and to 1 at most."""
    target, what = calls.reg("r0"), calls.reg("r1")
    depth = 0 if bits_as_float(calls.word(target + 0x34)) < 1 or calls.word(target + 0x34) & 0x7FFFFFFF > 0x7F800000 else 0x3F800000
    calls.note(f"clear {int(calls.byte(REQUEST + 7) == 2)} {what & 1}{what >> 1 & 1} " + " ".join(f"{calls.word(target + 0x10 + 4 * i):08X}" for i in range(4)) + f" {depth:08X}")
    return 0


def bits_as_float(word):
    return struct.unpack("<f", word.to_bytes(4, "little"))[0]


def item(name):
    look = {"picture": 0x12C, "sprite": 0xF8, "text": 0x140}[name]

    def step(calls):
        calls.note(f"{name} {calls.word(calls.word(calls.reg('r1') + 4) + look)}")
        return 0
    return step


def mix_color(calls):
    calls.note("mix_color %d %d %d %d %d" % (*(calls.reg(f"r{i}") for i in range(4)), calls.word(calls.reg("sp"))))
    return 1


def row(calls):
    calls.note(f"row {calls.byte(calls.reg('r1') + 2)} " + " ".join(f"{calls.word(calls.reg('r2') + 4 * i):08X}" for i in range(4)))
    return 0


def camera(calls):
    """0x0058A758 keeps the camera; the matrices it makes of it aren't ported."""
    calls.write(calls.reg("r0") + 4, calls.reg("r1"))
    return 0


def clock(calls):
    at = calls.reg("r0")
    calls.write(at, calls.word(at) + 5 & 0xFFFFFFFF)
    calls.note("clock")
    return calls.word(at)


def settled(calls):
    picture = calls.reg("r0")
    calls.note(f"settle {calls.word(picture + 0x12C)} {calls.word(calls.reg('r1') + 8):08X}")
    return picture + 0xE8


REQUEST = 0x0070B094
HUD_NAME, HUD_TEXT = 0x0070AEB4, 0x00615130
NOTHING = lambda calls: 0
ORIGINAL = {
    **{address: said(f"{name} %d", "r0") for address, name in SWITCHES.items()}, **{address: said(f"{name} 0 %d", "r0") for address, name in UNITS.items()},
    **{address: said(name) for address, name in PLAIN.items()},
    0x171370: said("texture_on 0 %d", "r0"), 0x1713A4: said("texture_on 1 %d", "r0"), 0x1713D8: said("texture_on 2 %d", "r0"),
    0x1709C0: said("blend_factors %d %d", "r0", "r1"), 0x171C8C: mix_color, 0x1B4D24: row, 0x1D95E4: found, 0x1750BC: shader, 0x1BDC8C: NOTHING,
    0x549DA8: said("screen %d", "r0"), 0x152B78: said("viewport %u %u %u %u", "r0", "r1", "r2", "r3"), 0x1B4760: said("depth_range %08X %08X %08X", "s0", "s1", "s2"),
    0x17AB90: clock, 0x5DF478: settled, 0x5899DC: said("draw_item %d", "r1"),
    0x54A51C: lambda calls: calls.note(f"texture 0 {calls.word(calls.reg('r0') + 0x10) & 0xFFFF if calls.reg('r0') else -1}") or 1,
    0x19395C: lambda calls: calls.note(f"matrix {calls.byte(calls.reg('r1') + 2)} {calls.word(calls.reg('r2')):08X}") or 0,
    0x1B49C4: lambda calls: calls.note(f"vertices {calls.word(calls.reg('r0') + 4)}") or 0, 0x1B4830: lambda calls: calls.note(f"indices {calls.word(calls.reg('r0') + 12)}") or 0,
    0x58BFA0: item("picture"), 0x58B3E0: item("sprite"), 0x58B7D0: item("text"), 0x17A320: filled,
    0x58A758: camera, 0x58C608: NOTHING,          # what isn't ported: docs/graphics.md, "The flat pass"
    0x152C54: NOTHING,                                               # 3D is off
    0x549F04: NOTHING, 0x549F0C: NOTHING, 0x54D8A4: NOTHING, 0x54D81C: NOTHING,   # 3D's, and the 3DS's copies of its pictures
}


def flat(address, call, takes=(), parameters=""):
    return differential(address, takes=["pointer", *takes], returns="void", sources=SOURCES, additions=[Calls(ORIGINAL)],
                        glue=GLUE + f'extern "C" void ours({parameters}) {{ Shaders shaders; {call}; }}')


def around(rng, screen=0, defaults=None):
    shaders = Object("ShadersStandIn", m_current=Object("Shader", m_number=3), m_found=rng.choice((None, Object("Shader", m_number=7))))
    return [Global("g_shaders", value=shaders), Global("g_draw_request", m_screen=screen, m_target_now=Object("DrawTarget")), defaults or Global("g_draw_defaults")]


def drawer(rng, **more):
    """One with a program that has the row 0x155A08 clears, or without."""
    info = rng.choice((None, Object("ProgramNumber", m_place=rng.randrange(96))))
    return Object("Drawer", **{**dict(m_numbers=dict(m_flat_info=info), m_flat=rng.getrandbits(1), m_look=5, m_eye=1, m_draws=7, m_camera=Object("CameraView"), m_clear_stencil=0,
                                      m_clear_color=rng.getrandbits(32), m_clear_depth=1.0, m_shows_home_sign=0, m_fog=0, m_fog_end=0.5, m8C54=1.0), **more})


@flat(0x00155A08, "set_flat(*p, on, always)", ["u32", "u32"], "Drawer* p, bool on, bool always")
def set_flat_00155A08(rng):
    for on, always, was, _ in itertools.product((0, 1), (0, 1), (0, 1), range(4)):
        yield Case(drawer(rng, m_flat=was), on, always, uses=around(rng))


@flat(0x0058D224, "begin_view(*p, *view)", ["pointer"], "Drawer* p, const PassView* view")
def begin_view_0058D224(rng):
    for fog, end, scale in ((0, 0.5, 1.0), (1, 0.5, 1.0), (1, 0.3, 0.7), (1, 0.0, 1.0), (1, -0.0, 3.0), (1, bits(0x7FC00001), 1.0)):
        for was in (0, 1):
            view = Object("PassView", m_x=3, m_y=5, m_width=rng.choice((400, 320, 0xFFFFFFFF)), m_height=240, m_nearest=0.25, m_farthest=0.75)
            yield Case(drawer(rng, m_fog=fog, m_fog_end=end, m8C54=scale, m_flat=was), view, uses=around(rng))


@flat(0x001536BC, "clear_screen(*p)", parameters="Drawer* p")
def clear_screen_001536BC(rng):
    for screen, color, depth, stencil in itertools.product((0, 2), (0, 1), (0, 1), (0, 1, 0x1FF)):
        for to in (0.0, 0.5, 0.99999994, 1.0, 1.5):
            yield Case(drawer(rng, m_clears_color=color, m_clears_depth=depth, m_clear_stencil=stencil, m_clear_depth=to), uses=around(rng, screen))


@flat(0x0058CDB0, "reset_drawing(*p)", parameters="Drawer* p")
def reset_drawing_0058CDB0(rng):
    for flat_now in (0, 1):
        yield Case(drawer(rng, m_flat=flat_now), uses=around(rng))


def home_sign(rng, shown, since, ms=0):
    """A drawer that shows the sign since then, and the clock that says `ms` have passed when it is read once."""
    look = Object("ScreenPicture", m_look=9, m_texture=rng.choice((None, Object("Texture", m_width=64))), m_vertices=[Object("VertexFormat", m_count=1), Object("VertexFormat", m_count=2)],
                  m_vertices_now=rng.getrandbits(1), m_indices=Object("IndexBuffer", m_count=6), m_on_screen=dict(rows=[rng.random()] * 16))
    numbers = dict(m_flat_info=None, m_flat_place=Object("ProgramNumber", m_place=rng.randrange(96)))
    return drawer(rng, m_home_sign=look, m_shows_home_sign=shown, m_home_sign_since=since, m_numbers=numbers), Global("g_clock", value=Object("GameClock", m_start=(since + ms - 5) & 0xFFFFFFFF))


@flat(0x0013E628, "show_home_sign(*p->m_drawer)", parameters="FrameStandIn* p")
def show_home_sign_0013E628(rng):
    for shown, since in itertools.product((0, 1), (0, 77)):
        yield Case(Object("FrameStandIn", m_drawer=home_sign(rng, shown, since)[0]), uses=around(rng))


@flat(0x0058C820, "draw_home_sign(*p)", parameters="Drawer* p")
def draw_home_sign_0058C820(rng):
    for shown, since, ms in [(0, 0, 9), (0, 50, 9), (1, 0, 9), *((1, 1000, ms) for ms in (*range(0, 90), 1083, *range(1084, 1420), 5000, 0xFFFFFFF0))]:
        who, now = home_sign(rng, shown, since, ms)
        yield Case(who, uses=[*around(rng, 2), now])


KINDS = {0x80: ("ScreenPicture", 0x44), 0x100: ("FlatSprite", 0x44), 0x200: ("FlatText", 0x44)}


def items(rng, count, kinds):
    out = []
    for i in range(count):
        kind = rng.choice(kinds)
        thing = Object(KINDS.get(kind, KINDS[0x80])[0], m_look=100 + i)
        out.append(Object("DrawnItem", m_kind=kind, m_part=rng.choice((1, 1, 1, 0x8000, 0)), m_holder=Object("ItemHolder", m_drawn=thing)))
    return Pointers(out)


@differential(0x0058F2C4, takes=["pointer", "pointer", "pointer", "u32", "f32", "f32", "f32", "f32", "pointer", "u32", "u32"], returns="void", sources=SOURCES,
              additions=[Calls(ORIGINAL)], glue=GLUE + """
extern "C" void ours(FlatItemDrawer* p, const CameraView* camera, DrawnItem* const* items, uint32_t count, float r, float g, float b, float depth, const PassView* view, uint32_t color,
                     uint32_t clears_depth) {
    Shaders shaders;
    p->FlatItemDrawer::draw({{r, g, b}, depth, view, color != 0, clears_depth != 0}, camera, items, count);
}""")
def flat_pass_0058F2C4(rng):
    def case(count, kinds, screen=None, resets=None, off=0, colors=None):
        pick = lambda: rng.getrandbits(1)
        screen, resets = pick() if screen is None else screen, pick() if resets is None else resets
        color = colors or [rng.choice((0.0, 0.5, 1.0, rng.random())) for _ in range(3)]
        view = Object("PassView", m_x=0, m_y=0, m_width=rng.choice((400, 320)), m_height=240)
        who, now = home_sign(rng, rng.getrandbits(1), 0, 300)
        return Case(Object("FlatItemDrawer", m_screen=screen, m_resets_after=resets), Object("CameraView"), items(rng, max(count, 1), kinds), count, *color, rng.choice((0.0, 1.0)), view,
                    pick(), pick(), uses=[*around(rng, 2 if screen else 0, Global("g_draw_defaults", m_off=off)), Global("g_drawer", value=who), now])
    drawn, others = (0x80, 0x100, 0x200), (0x40, 0x400, 0x4000)
    for count, off in itertools.product((0, 1, 2), (0, 1)):
        yield case(count, drawn, off=off)
    for screen, resets in itertools.product((0, 1, 2), (0, 1)):
        yield case(5, drawn, screen, resets)
        yield case(4, others, screen, resets)
    for _ in range(80):
        yield case(rng.randrange(2, 12), drawn + others)
    for red in (1.5, 2.0, -1.0, 300.0, bits(0x7FC00001)):
        yield case(2, drawn, colors=[0.5, red, 0.25])
        yield case(2, drawn, colors=[red, red, red])
