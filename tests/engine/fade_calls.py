"""What the tests of the fades and of the menus' modes share: what stands for the functions that aren't ported, and the game
object around them."""
import struct

from engine.calls import PAGE
from engine.game_object_calls import BOARDS, INCLUDE, MODE_CALLS, MODE_VTABLE, SLOTS

PLAYER, HANDLE, CUTSCENES, OTHER, CAMERA, CONTROLLER, SOUND, MUSIC, POOL = (PAGE + 0x1000 * i for i in range(1, 10))
CONTROLLER_CLASS = PAGE + 0x300
SOURCES = ["src/game/engine/fades.cpp", "src/game/engine/game_modes.cpp", "src/game/base/string.cpp", "src/game/reflection/class.cpp", "src/game/math/interpolate.cpp", "src/game/math/matrix.cpp", *BOARDS]


def shown(calls, at, count=4):
    return " ".join(f"{calls.word(at + 4 * i):08X}" for i in range(count))


def script(calls):
    """0x0018406C, with nothing or one float, which comes as a double."""
    name, kinds = calls.text(calls.reg("r0")), calls.text(calls.reg("r1"))
    if kinds:
        calls.expect("kinds", kinds, "f")
        value, = struct.unpack("<d", struct.pack("<II", calls.reg("r2"), calls.reg("r3")))
        name += " 7FC00000" if value != value else f" {struct.unpack('<I', struct.pack('<f', value))[0]:08X}"
    calls.note(f"call {name}")


def picture_color(calls):
    calls.expect("which", calls.reg("r1"), 0)
    calls.note(f"set_picture_color {shown(calls, calls.reg('r2'))}")


def fill(calls):
    calls.note(f"fill_picture {calls.byte(calls.reg('r0') + 0x138)}")


def rectangle_color(calls):
    calls.note("color_picture " + " ".join(f"{calls.reg(f's{i}'):08X}" for i in range(4)))


FADES = {
    0x153AA4: rectangle_color, 0x1723A8: fill, 0x198D28: picture_color, 0x175484: ("void reset_picture_colors()", ""),
    0x133BD8: ("void hold_player_input(float)", "s0 r1=0"), 0x592FB4: ("void tell_player_of_transition(float)", "s0 r1=0"),
    0x18406C: script, 0x144CE8: lambda calls: CAMERA if calls.given("camera") else 0, 0x1826E8: lambda calls: CONTROLLER,
    CONTROLLER_CLASS: lambda calls: 0x799FFC if calls.given("camera") == 1 else 0x1234,   # what 0x00185948 answers, or another
    **MODE_CALLS,
}
OURS = """
using namespace msr;
using namespace msr::game;
void calls_during(const char*) {}
namespace msr::game {
// What the headers name:
TextureStates g_textures;
TextureRequest g_texture_requests[3];
const Texture* g_current_textures[3];
TextureChanges g_texture_changes;
IndexBufferChoice g_index_buffer;
VertexFormatChoice g_vertex_format;
ProgramChoice g_program_choice;
ColorMixing g_color_mixing;
KeptMixing g_kept_mixing;
Drawer* g_drawer;
DrawDefaults g_draw_defaults;
GameObject* g_game;
GameClock* g_clock;
uint32_t g_step_count;
std::vector<GameMode*> GameObject::s_modes;
void color_picture(ScreenPicture*, const float (&c)[4]) { note("color_picture %08X %08X %08X %08X", shown(c[0]), shown(c[1]), shown(c[2]), shown(c[3])); }
void fill_picture(ScreenPicture* p) { note("fill_picture %d", p->m_hidden); }
ScreenPicture* make_picture(const Texture*) { return nullptr; }
void free_picture(ScreenPicture*) {}
void place_picture(ScreenPicture*, const Matrix& m) {
    note("place_picture");
    for (const auto& row : m.rows) note("%08X %08X %08X %08X", shown(row[0]), shown(row[1]), shown(row[2]), shown(row[3]));
}
const Texture* fade_texture() { note("texture gui/textures/white.bctex"); return nullptr; }
void show_on_top_screen(FadeRectangle&) { note("show_on_top_screen"); }
void stop_showing(FadeRectangle&) {}
void set_picture_color(const FadeColor& c) { note("set_picture_color %08X %08X %08X %08X", shown(c.r), shown(c.g), shown(c.b), shown(c.a)); }
bool cutscene_holds_fades() { return given("cutscene_holds_fades") != 0; }
bool transition_camera_is_there() { return given("camera") == 1; }
void choose_mode_sounds(int32_t n) { note("choose_mode_sounds %d", n); }
bool menus_pause_game() { return false; }
bool free_camera_has_controls() { return false; }
bool cutscene_is_playing() { return false; }
void skip_cutscene() {}
void call_59CD00() {}
void CreditsMode::on_start() {}
void MainMenuMode::v44() {}
void CreditsMode::v44() {}
void IntroLogosMode::set_up() {}
}
namespace msr::script {
ScriptHost* g_script_host;
bool call(const char* function, std::initializer_list<ScriptValue> values) {
    if (values.size()) note("call %s %08X", function, shown(crt::canonical(std::get<float>(*values.begin()))));
    else note("call %s", function);
    return true;
}
}
"""
WORLD = "namespace msr::game { void let_world_move(bool) {} }\n"


def mode_stubs(*real):
    """The steps, enters and leaves of the modes, but of those whose own are linked."""
    out = ""
    for mode in ("IngameMode", "MainMenuMode", "IngameMenuMode", "MapMenuMode", "CutsceneMode", "CreditsMode", "IntroLogosMode",
                 "RecoveryMode", "LoadingMode"):
        if mode not in real:
            out += f"void {mode}::step(float) {{}}\nvoid {mode}::enter(const String&) {{}}\n"
            out += "" if mode == "RecoveryMode" else f"void {mode}::leave(const String&) {{}}\n"
    return f"namespace msr::game {{\n{out}}}\n"


def arrange(calls, case, game=None):
    """The original's surroundings; `game`: the case's game object, if it has one."""
    calls.write(0x76F320, CUTSCENES)
    calls.write(CUTSCENES + 0xC44, calls.given("cutscene_holds_fades"))
    calls.write(0x76F340, SOUND)
    calls.write(0x76F360, OTHER)
    calls.write(0x76F348, OTHER)
    calls.write(0x76F2C8, MUSIC)
    calls.write(HANDLE + 8, PLAYER)
    calls.write(PLAYER + 0x13C, OTHER)
    calls.write(CONTROLLER, CONTROLLER + 0x100)
    calls.write(CAMERA + 0x174, CAMERA)
    calls.write(CONTROLLER + 0x108, CONTROLLER_CLASS)
    for slot, function in zip(SLOTS, MODE_CALLS):
        calls.write(MODE_VTABLE + slot, function)
    at = calls.there(game) if game else PAGE + 0xC000
    if not game:
        calls.write(0x76F314, at)
    calls.write(at + 0xFC, HANDLE)


HEADERS = INCLUDE + '#include "crt/arm_float.h"\n#include "game/engine/fades.h"\n#include "game/graphics/screen_picture.h"\n'
