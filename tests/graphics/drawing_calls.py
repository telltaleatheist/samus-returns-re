"""What the functions that draw call outside their files, for tests that compare the calls (engine/calls.py): ours of each, and the
original's side of the notes."""
from harness.floats import draw

HEADERS = "".join(f'#include "game/graphics/{name}.h"\n' for name in ("flat_items", "color_mixing", "draw", "draw_state", "fog", "pixel_settings", "texture_units"))
# Ours of each, and what the headers name.
STEPS = """
void calls_during(const char*) {}
namespace msr::game {
gfx::DrawSettings g_told;
DrawRequest g_draw_request;
ProgramChoice g_program_choice;
// What the headers name and neither reaches:
DrawState g_draw_state;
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
FogSettings g_fog;
FogRange g_fog_range;
float g_fog_values[128];
Drawer* g_drawer;
DrawDefaults g_draw_defaults;
bool tell_changes() { note("tell_changes"); return given("tell_changes") != 0; }
void draw(bool again) { note("draw %d", again); }
void draw_as_set() { note("draw_as_set"); }
void drop_kept_state() { note("drop_kept_state"); }
void set_blend_equation(int a) { note("blend_equation %d", a); }
void set_blend_factors(int a, int b) { note("blend_factors %d %d", a, b); }
void set_texture_magnify(int unit, int a) { note("magnify %d %d", unit, a); }
void set_texture_minify(int unit, int a) { note("minify %d %d", unit, a); }
void set_texture(int unit, const Texture* t) { note("texture %d %d", unit, t ? t->m_width : -1); }
bool set_mix_color(int which, uint8_t r, uint8_t g, uint8_t b, uint8_t a) { note("mix_color %d %d %d %d %d", which, r, g, b, a); return true; }
void set_vertex_format(VertexFormat* f) { note("vertices %d", f ? int(f->m_count) : -1); }
void set_index_buffer(IndexBuffer* i) { note("indices %d", i ? int(i->m_count) : -1); }
void tell_state_and_viewport() { note("tell_state"); }
void tell_textures(gfx::DrawSettings&) { note("tell_textures"); }
void tell_first_texture(gfx::DrawSettings&) { note("tell_first_texture"); }
void tell_mixing(gfx::DrawSettings&) { note("tell_mixing"); }
void tell_stage_colors(gfx::DrawSettings&) { note("tell_stage_colors"); }
void tell_fog(gfx::DrawSettings&) { note("tell_fog"); }
void tell_switches(gfx::DrawSettings&) { note("tell_switches"); }
void set_matrix(const ProgramNumber& number, const float (&rows)[4][4], gfx::DrawSettings&) {
    note("matrix %d", number.m_place);
    for (const auto& row : rows) note("%08X %08X %08X %08X", shown(row[0]), shown(row[1]), shown(row[2]), shown(row[3]));
}
}
"""


def said(form, *places):
    """The note of one call: its arguments from registers, or from what a register points to ("r0+4", "r0+16:2")."""
    def value(calls, place):
        if isinstance(place, int):
            return place
        register, _, offset = place.partition("+")
        if not offset:
            return calls.reg(register) & 0xFF if register.endswith("b") else calls.reg(register)
        at, _, size = offset.partition(":")
        address = calls.reg(register)
        return int.from_bytes(calls.uc.mem_read(address + int(at), int(size or 4)), "little") if address else -1

    def step(calls):
        calls.note(form % tuple(value(calls, place) for place in places))
        return calls.given("tell_changes") if form == "tell_changes" else 0
    return step


def matrix(calls):
    calls.note(f"matrix {calls.byte(calls.reg('r1') + 2)}")
    for row in range(4):
        calls.note(" ".join(f"{calls.word(calls.reg('r2') + row * 16 + i * 4):08X}" for i in range(4)))


def mix_color(calls):
    calls.note("mix_color %d %d %d %d %d" % (*(calls.reg(f"r{i}") for i in range(4)), calls.word(calls.reg("sp"))))


def rows(rng, ordinary=True):
    """The members of a Matrix."""
    return dict(rows=[rng.uniform(-3, 3) if ordinary else draw(rng) for _ in range(16)])


def vector(rng, ordinary=True):
    return {axis: rng.uniform(-2, 2) if ordinary else draw(rng) for axis in "xyz"}
