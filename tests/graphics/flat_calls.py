"""What a flat pass and the effects on the finished picture call: noted on both sides, ours in GLUE and the original's in ORIGINAL."""
import struct

SOURCES = [f"src/game/graphics/{name}.cpp" for name in ("flat_pass", "item_drawer", "drawer")] + ["src/game/base/string_id.cpp"]
HEADERS = "".join(f'#include "game/graphics/{name}.h"\n' for name in (
    "color_mixing", "draw", "draw_state", "flat_items", "flat_pass", "fog", "item_drawer", "pixel_settings", "program_choice", "shader_list", "texture_units"))

SWITCHES = {0x170884: "blend", 0x170960: "alpha_test", 0x1708F0: "cull", 0x170990: "depth_test", 0x170B90: "depth_compare", 0x170B1C: "depth_write", 0x549B20: "stencil", 0x549E6C: "alpha_compare",
            0x1707C8: "blend_equation", 0x1708B4: "color_writes", 0x193AB8: "fog"}
NUMBERS = {"cull", "alpha_compare", "depth_compare", "blend_equation"}     # the others are on or off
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


def texture(unit):
    return lambda calls: calls.note(f"texture {unit} {calls.word(calls.reg('r0') + 0x10) & 0xFFFF if calls.reg('r0') else -1}") or 1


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
    0x54A51C: texture(0), 0x54A5DC: texture(1), 0x54A69C: texture(2),
    0x19395C: lambda calls: calls.note(f"matrix {calls.byte(calls.reg('r1') + 2)} {calls.word(calls.reg('r2')):08X}") or 0,
    0x1B49C4: lambda calls: calls.note(f"vertices {calls.word(calls.reg('r0') + 4)}") or 0, 0x1B4830: lambda calls: calls.note(f"indices {calls.word(calls.reg('r0') + 12)}") or 0,
    0x58BFA0: item("picture"), 0x58B3E0: item("sprite"), 0x58B7D0: item("text"), 0x17A320: filled,
    0x58A758: camera, 0x58C608: NOTHING,          # what isn't ported: docs/graphics.md, "The flat pass"
    0x152C54: NOTHING,                                               # 3D is off
    0x549F04: NOTHING, 0x549F0C: NOTHING, 0x54D8A4: NOTHING, 0x54D81C: NOTHING,   # 3D's, and the 3DS's copies of its pictures
}
