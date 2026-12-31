// Our side of tests/script/credits_names.py. stdin: a command to a line, its parts separated by tabs, files in hex; stdout: what each says.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/fades.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/file/devices.h"
#include "game/file/pack_manager.h"
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/menus/display_container.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/menus/menu_manager.h"
#include "game/menus/menu_parts.h"
#include "game/reflection/class_table.h"
#include "game/script/delayed_calls.h"
#include "game/script/report.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/text/fonts.h"
#include "game/text/texts.h"
#include "game/tunables/world_tunables.h"
#include "game/world/level_loading_steps.h"

using namespace msr;
using namespace msr::game;

namespace {
unsigned bits(float x) { return std::bit_cast<unsigned>(x); }
std::vector<text::Texts::CreditsLine> the_names;
}  // namespace

// --- the fonts' measures, made up ---
namespace msr::text {
Font::Font(const resource::FontFile* file) : file_(file) { line_height_ = 13; }
uint32_t Font::width_of(char16_t c) const { return 3 + c % 9; }
uint32_t Font::bottom_of(char16_t c) const { return 11 + c % 3; }
Fonts* g_fonts;
Fonts::~Fonts() = default;
void Fonts::name(const std::string&, const Named&) {}
const Fonts::Named* Fonts::named(const std::string& name) const {
    static const std::map<std::string, Named> all{{"digital_hefty", {"", "", 2, false}}, {"digital_big", {"", "", 7, false}}, {"digital_medium", {"", "", 1, false}}};
    const auto found = all.find(name);
    return found == all.end() ? nullptr : &found->second;
}
const Font* Fonts::get(int, const std::string&) {
    static const Font font(nullptr);
    return &font;
}
}  // namespace msr::text

namespace msr::game {

// --- the scene's items, which nothing here looks at ---
struct LineItem {};
struct PictureObject {};
LineItem* put_text_on(int32_t, const text::Font&) { return new LineItem; }
void take_off(LineItem* i, int32_t) { delete i; }
PictureObject* put_picture_on(int32_t, const char*) { return new PictureObject; }
void take_off(PictureObject* i, int32_t) { delete i; }
namespace items {
void set_text(LineItem&, std::u16string_view) {}
void set_shown(LineItem&, bool) {}
void set_order(LineItem&, int32_t) {}
void set_glyphs_shown(LineItem&, int32_t) {}
void set_outline(LineItem&, uint8_t) {}
void set_blending(LineItem&, int32_t) {}
void set_place(LineItem&, const Vector2&, float, const Vector2&) {}
void set_color(LineItem&, const Color&) {}
void set_frame(PictureObject&, const SpriteFrame&) {}
void set_shown(PictureObject&, bool) {}
void set_order(PictureObject&, int32_t) {}
void set_blending(PictureObject&, int32_t) {}
void set_place(PictureObject&, const Vector2&, float) {}
void set_angle(PictureObject&, float) {}
void set_size(PictureObject&, const Vector2&) {}
void set_color(PictureObject&, const Color&) {}
int32_t stage_of(const PictureObject&) { return 2; }
Vector2 texture_size(const PictureObject&) { return {64, 32}; }
void set_turning(PictureObject&, float) {}
void set_smooth(PictureObject&, bool) {}
void set_shown_to(PictureObject&, int32_t) {}
void set_per_eye(PictureObject&, bool) {}
void set_beside(PictureObject&, Beside) {}
void set_second_color(PictureObject&, bool) {}
}  // namespace items

// --- the music, told ---
sound::MusicKeeper* g_music;
void play_music(const char* name, uint32_t importance, uint32_t way, float fade_out, float fade_in, uint32_t, int32_t) {
    std::printf("music %s %u %u %08x %08x\n", name, importance, way, bits(fade_out), bits(fade_in));
}
void stop_music(uint32_t importances, uint32_t how, float fade_out) {
    if (importances != sound::kAllMusic) std::abort();
    std::printf("music stops %u %08x\n", how, bits(fade_out));
}
void play_music_file(size_t, sound::Piece, uint32_t) { std::abort(); }
void play_effect_stream(const char*) { std::abort(); }
bool music_is_heard() { std::abort(); }
void end_all_streams_of_music() { std::abort(); }
void fade_all_streams_of_music(float) { std::abort(); }
void end_music_of_play() { std::abort(); }
void begin_music_of_her_end() { std::abort(); }
void ask_for_music(sound::MusicState, bool, float) { std::abort(); }
void keep_music(bool) { std::abort(); }
bool is_music_of(sound::MusicState) { std::abort(); }

// --- the fades, told ---
FadeRectangle::FadeRectangle() = default;
FadeRectangle::~FadeRectangle() = default;
void FadeRectangle::start(float, const FadeColor&, const FadeColor&) { std::abort(); }
void FadeRectangle::step(float) { std::abort(); }
ScreenFade::ScreenFade(int32_t, bool) : m_rectangle(nullptr) {}
ScreenFade::~ScreenFade() = default;
void tell(const ScreenFade& which, const float color[3]) {
    std::printf(" %x %08x %08x %08x", &which == &g_game->m_first_fade ? 0x75C : 0, bits(color[0]), bits(color[1]), bits(color[2]));
}
void ScreenFade::fade_out(float seconds, float alpha, const float color[3], bool holds_input) {
    std::printf("fades out %08x %08x", bits(seconds), bits(alpha)), tell(*this, color), std::printf(" %d\n", holds_input);
}
void ScreenFade::fade_in(float delay, float seconds, float alpha, const float color[3]) {
    std::printf("fades in %08x %08x %08x", bits(delay), bits(seconds), bits(alpha)), tell(*this, color), std::printf("\n");
}
void ScreenFade::begin_fade_in(float, float, const float[3]) { std::abort(); }
void ScreenFade::drop_fade_in() { std::abort(); }
void ScreenFade::step(float) { std::abort(); }
void MenuFade::fade_out(float) { std::abort(); }
void MenuFade::fade_in(float) { std::abort(); }
void MenuFade::step(float) { std::abort(); }
void TransitionFade::start() { std::abort(); }
void TransitionFade::step(float) { std::abort(); }

}  // namespace msr::game

namespace {

void show(float x) { std::printf(" %08x", bits(x)); }

void show_widget(const CDisplayObject& w) {
    const Placement& own = w.m_own;
    std::printf("%08x %08x", unsigned(own.m_across), unsigned(own.m_down));
    for (const float x : {own.m_position.x, own.m_position.y, own.m_angle, own.m_size.x, own.m_size.y, own.m_scale.x, own.m_scale.y, own.m_depth, own.m_color.r, own.m_color.g, own.m_color.r, own.m_color.g,
                          own.m_color.b, own.m_color.a})
        show(x);
    std::printf(" %08x %02x%02x", unsigned(own.m_stage), own.m_enabled, own.m_visible);
}

void show_label(const CLabel& w) {
    show_widget(w);
    std::printf(" %u %d %d %d %s ", unsigned(w.m_order), w.m_layout.m_align, w.m_autosize, w.m_centered, w.m_font_name.c_str());
    for (const char16_t c : w.m_text) std::printf("%02x%02x", c & 0xFF, c >> 8);
}

void show_mode(const CreditsMode& mode, bool all_of_it) {
    std::printf("mode");
    for (const float x : {mode.m_seconds_left, mode.m_skip_seconds, mode.m_seconds, mode.m_cover_seconds}) show(x);
    std::printf(" %d %u %d %d%d%d%d%d%d%d%d%d%d%d\n", mode.m_scene, mode.m_next, mode.m_last ? int(mode.m_last - mode.m_lines.data()) : -1, mode.m_hears_stick, mode.m_hears_back, mode.m_is_over, mode.mDD,
                mode.m_can_be_skipped, mode.m_has_music, mode.m_names_are_over, mode.m_cover_comes, mode.m_cover_goes, mode.m_end_was_told, mode.m_shows_skip);
    std::printf("cover "), show_widget(*mode.m_cover), std::printf("\n");
    for (const CSprite* const each : {mode.m_background, mode.m_logo})
        if (each) std::printf("picture "), show_widget(*each), std::printf(" %d\n", int(each->m_blending));
    if (const auto* const skip = static_cast<const CLabel*>(static_cast<const CDisplayObject*>(mode.m_skip_text.get()))) std::printf("skip "), show_label(*skip), std::printf("\n");
    int number = 0;
    for (const CreditsMode::Line& line : mode.m_lines) {
        const int its = number++;
        if (!all_of_it && !line.m_text->m_own.m_visible) continue;
        std::printf("%d %d%d%d %08x ", its, line.m_title, line.m_after_end, line.m_subtitle, bits(line.m_stop));
        show_label(*line.m_text), std::printf(" | "), show_label(*line.m_shadow), std::printf("\n");
    }
    ScenarioRequest& asked = g_game->m_request;
    if (asked.m_asked || g_game->m_mode_is_asked_for) {
        std::printf("asked [");
        if (asked.m_asked) std::printf("'%s', '%s', '%s'", asked.m_level.c_str(), asked.m_scenario.c_str(), asked.m_start_point.c_str());
        std::printf("] %d '%s'\n", asked.m_fade_in, g_game->m_mode_asked_for.c_str());
    }
    asked.m_asked = g_game->m_mode_is_asked_for = false;
}

std::string from_hex(const std::string& hex) {
    std::string text;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) text += static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16));
    return text;
}

// The player's copy, which has the names alone.
struct NamesFile : file::File {
    std::vector<uint8_t> all = std::vector<uint8_t>(8);
    data::Bytes bytes() const override { return all; }
};
struct Copy : file::Device {
    Copy() : Device(StringId("copy")) {}
    bool open() override { return true; }
    void close() override {}
    bool is_open() const override { return true; }
    file::Status info(const StringId&, file::Info*) override { std::abort(); }
    file::Status open_file(const StringId&, file::FilePtr* out) override {
        auto its = std::make_unique<NamesFile>();
        bool is_over = false;
        for (size_t i = 0; i < the_names.size(); ++i) {
            const auto& [text, after_end, title, subtitle] = the_names[i];
            const std::string key = after_end && !is_over ? "CREDIT_END" : (title ? "CREDIT_TITLE_" : subtitle ? "CREDIT_SUBTITLE_" : "CREDIT_") + std::to_string(i);
            is_over |= after_end;
            its->all.insert(its->all.end(), key.c_str(), key.c_str() + key.size() + 1);
            for (size_t c = 0; c <= text.size(); ++c) its->all.push_back(uint8_t(text.c_str()[c])), its->all.push_back(uint8_t(text.c_str()[c] >> 8));
        }
        return *out = std::move(its), file::Status::Ok;
    }
};

}  // namespace

int main() {
    crt::set_game_float_mode();
    build_classes();
    CLowerScreenMenu::s_stays_out_of_unported_states = false;   // that it is asked to go back is what is compared
    lua::hooks.print = [](const char* text) { std::printf("%s", text); };
    script::on_report = [](const script::Report& report) {
        if (report.kind == script::Report::kCallFailed) std::printf("call error: %s\n", report.detail.c_str());
    };
    InputDevices devices;
    g_input_devices = &devices;
    static GameClock clock;
    g_clock = &clock;
    g_input_queue = new InputQueue;
    g_frame_drawing = new FrameDrawing;
    g_frame_drawing->m_scene = new Scene;
    text::g_fonts = new text::Fonts(nullptr);
    static file::Files files;
    file::Device* const copy = files.devices.add(std::make_unique<Copy>());
    files.devices.set_default(StringId("copy"));
    file::PackDevice no_packs(StringId("packs"), copy);
    files.manager = std::make_unique<file::PackManager>(&no_packs);
    script::DelayedCalls delayed;
    script::g_delayed_calls = &delayed;
    std::map<std::string, std::string> cartridge;
    std::unique_ptr<script::ScriptHost> host;
    CreditsMode* mode = nullptr;
    std::string level, scenario;
    for (std::string line; std::getline(std::cin, line);) {
        std::vector<std::string> part;
        for (size_t at = 0; at <= line.size();) {
            const size_t end = std::min(line.find('\t', at), line.size());
            part.push_back(line.substr(at, end - at)), at = end + 1;
        }
        const std::string& what = part[0];
        const auto number = [&part](size_t i) { return std::stoi(part[i]); };
        const auto run = [&](const std::string& path) { std::printf("ran %d\n", host->run_file(path, nullptr, true)); };
        if (what == "file") {
            cartridge[part[1]] = from_hex(part[2]);
        } else if (what == "new") {
            crt::seed_random(1);
            lua::g_state = lua::new_state();
            lua::open_libraries(lua::g_state);
            script::add_game_to_scripts(lua::g_state);
            const auto read_file = [&cartridge](const std::string& path, std::string* data) {
                const auto found = cartridge.find(path);
                std::printf("opens %s\n", path.c_str());
                if (found == cartridge.end()) return false;
                *data = found->second;
                return true;
            };
            host = std::make_unique<script::ScriptHost>(read_file);
            script::g_script_host = host.get();
            g_drawer = new Drawer;                   // the menus' cameras ask it how far they see
            g_menus = new MenuManager(read_file);
            g_game = new GameObject;
            begin_level_loading(files);
            GameObject::s_modes.assign({new CreditsMode, new MainMenuMode});
            mode = static_cast<CreditsMode*>(GameObject::s_modes[0]);
        } else if (what == "start") {
            g_menus->start();
        } else if (what == "run") {
            run(part[1]);
        } else if (what == "credits") {
            *mode = CreditsMode();
            g_game->m_mode_asked_for = String();
            level = part[1], scenario = part[2];
            std::istringstream colors(part[3]);
            CTunableCredits& to = CTunableCredits::s_tunable;
            for (Vector3* const each : {&to.title_color, &to.subtitle_color, &to.entry_color}) colors >> each->x >> each->y >> each->z;
            to.diorama_fade_out_time = std::stof(part[4]);
            the_names.clear();
            for (size_t i = 6; i + 1 < part.size(); i += 2) {
                const std::string bytes = from_hex(part[i]);
                std::u16string name;
                for (size_t at = 0; at + 1 < bytes.size(); at += 2) name += char16_t(uint8_t(bytes[at]) | uint8_t(bytes[at + 1]) << 8);
                the_names.push_back({name, part[i + 1][0] == '1', part[i + 1][1] == '1', part[i + 1][2] == '1'});
            }
            delete text::g_texts;
            text::g_texts = new text::Texts(&files.devices);
            text::g_texts->use(number(5) ? text::kFrench : text::kEnglish);
        } else if (what == "credits_enter") {
            const bool at_end = number(1);
            mode->mDD = at_end, mode->m_can_be_skipped = number(2), mode->m_shows_picture = false;
            mode->enter(String(at_end ? "INGAME" : "MAINMENU"));
            if (at_end) mode->m_level_before = StringId(level.c_str()), mode->m_scenario_before = StringId(scenario.c_str());
            show_mode(*mode, true);
        } else if (what == "credits_leave") {
            mode->leave(String("INGAME"));
            int left = 0;
            for (const WidgetNode* n = g_menus->m_root->m_children.m_first; n; n = n->m_next) {
                const std::string name = n->m_widget->m_name.c_str();
                left += name.starts_with("Header") || name == "BACKGROUND" || name == "Background_Lower" || name == "Logo_Lower" || name == "PressStartToSkip";
            }
            std::printf("left %d\n", left);
        } else if (what == "credits_step") {
            const int count = number(1);
            const bool all_of_it = part.size() > 3 && number(3);
            for (int i = 0; i < count; ++i) {
                CLowerScreenMenu menu;               // the main menu's, as it is while the credits go by over it
                menu.m_back.m_colors = kHintButton;
                ObjectRef& its = static_cast<MainMenuMode*>(GameObject::s_modes[1])->m_menu;
                its = ObjectRef(&menu);
                mode->step(std::stof(part[2]));
                if (menu.m_is_changing && menu.m_next_state == 23) std::printf("the menu's way back\n");
                its = ObjectRef();
                g_menus->bring_up_to_date(false);
                show_mode(*mode, all_of_it && i == count - 1);
            }
        } else if (what == "credits_start") {
            mode->on_start();
            show_mode(*mode, false);
        } else if (what == "credits_stop") {
            if (mode->m_last) mode->m_last->m_stop = std::stof(part[1]);
        } else if (what == "credits_cover") {
            mode->m_cover_comes = true, mode->m_cover_goes = false, mode->m_cover_seconds = 0;
        } else if (what == "credits_script") {
            g_game->m_was_finished_before = number(1);
            cartridge["s.lc"] = from_hex(part[2]);
            run("s.lua");
            std::printf("asks %d '%s' %d%d%d\n", g_game->m_mode_is_asked_for, g_game->m_mode_asked_for.c_str(), mode->mDD, mode->m_can_be_skipped, mode->m_shows_picture);
            g_game->m_mode_is_asked_for = false;
        } else if (what == "credits_loading") {
            g_game->m_scenario_is_loading = number(1);
        }
        if (lua::g_state && what != "file") std::printf("stack %d\n", lua_gettop(lua::g_state));
    }
    return 0;
}
