// Our side of tests/script/menu_scripts.py: the menus' manager started with scripts, and scripts that make and set widgets.
// stdin: a command to a line, its parts separated by tabs, files in hex; stdout: what each says.
#include <bit>
#include <cstdio>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/graphics/frame_drawing.h"
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/menus/display_container.h"
#include "game/menus/label.h"
#include "game/menus/menu_manager.h"
#include "game/menus/menu_text.h"
#include "game/menus/sprite.h"
#include "game/menus/widget_requests.h"
#include "game/reflection/class_table.h"
#include "game/script/report.h"
#include "game/script/script_host.h"
#include "game/text/fonts.h"
#include "game/text/texts.h"

using namespace msr;
using namespace msr::game;

// No font is there, as on the other side.
namespace msr::text {
Fonts* g_fonts;
Fonts::~Fonts() = default;
void Fonts::name(const std::string& name, const Named& font) {
    std::printf("font %s %s %s %u %d\n", name.c_str(), font.file.c_str(), font.other.c_str(), font.value, font.flag);
}
const Fonts::Named* Fonts::named(const std::string&) const { return nullptr; }
const Font* Fonts::get(int, const std::string&) { return nullptr; }
}  // namespace msr::text

namespace {

std::map<std::string, std::string> cartridge;

std::string from_hex(const std::string& hex) {
    std::string text;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) text += static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16));
    return text;
}

void show(float x) { std::printf(" %08x", std::bit_cast<unsigned>(x)); }

void show(const std::u16string& text) {
    std::printf(" ");
    for (const char16_t c : text) std::printf("%04x", static_cast<unsigned>(c));
}

void show_tree(const CDisplayObject& w, int depth) {
    std::printf("%*s%s %s %d %d", depth, "", w.m_name.c_str(), w.get_class()->name, int(w.m_own.m_across), int(w.m_own.m_down));
    const Placement& at = w.m_own;
    for (const float x : {at.m_position.x, at.m_position.y, at.m_angle, at.m_size.x, at.m_size.y, at.m_scale.x, at.m_scale.y, at.m_depth, at.m_color.r,
                          at.m_color.g, at.m_color.b, at.m_color.a})
        show(x);
    std::printf(" %d %d%d%d %d %d %d %d%d%d%d %u", at.m_stage, at.m_enabled, at.m_visible, at.m_in_tree, w.m_focus_number, w.m_order_in_tree, w.m_order,
                w.m_focusable, w.m_can_be_dragged, w.m_autosize, w.m_is_on_redraw_list, w.m_effect_count);
    if (const auto* const sprite = dynamic_cast<const CSprite*>(&w)) {
        std::printf(" '%s' '%s'", sprite->m_texture.c_str(), sprite->m_picture_name.c_str());
        for (const float x : {sprite->m_frame.u, sprite->m_frame.v, sprite->m_frame.width, sprite->m_frame.height, sprite->m_frame.angle, sprite->m_turning}) show(x);
        std::printf(" %d %d%d%d%d%d%d", int(sprite->m_blending), sprite->m_scale_repeats, sprite->m_flipped_across, sprite->m_flipped_down, sprite->m_smooth,
                    sprite->m_per_eye, sprite->m_second_color);
    } else if (const auto* const label = dynamic_cast<const CLabel*>(&w)) {
        show(label->m_text), show(label->m_given);
        std::printf(" '%s' %d%d", label->m_font_name.c_str(), label->m_outlined, label->m_centered);
    } else if (const auto* const text = dynamic_cast<const CText*>(&w)) {
        show(text->m_given);
        std::printf(" '%s' %d", text->m_font_name.c_str(), text->m_align);
    }
    std::printf("\n");
    if (const auto* const box = dynamic_cast<const CDisplayObjectContainer*>(&w))
        for (const WidgetNode* n = box->m_children.m_first; n; n = n->m_next) show_tree(*n->m_widget, depth + 1);
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    build_classes();
    lua::hooks.print = [](const char* text) { std::printf("%s", text); };
    script::on_report = [](const script::Report& report) {
        if (report.kind == script::Report::kLoadFailed && !report.detail.empty())
            std::printf("load error: %s\n", report.detail.c_str());
        else if (report.kind == script::Report::kCallFailed && !report.name.ends_with(".main"))
            std::printf("call error: %s\n", report.detail.c_str());
    };
    InputDevices devices;
    g_input_devices = &devices;
    g_input_queue = new InputQueue;
    g_frame_drawing = new FrameDrawing;
    g_frame_drawing->m_scene = new Scene;
    text::g_fonts = new text::Fonts(nullptr);
    text::g_texts = new text::Texts(nullptr);
    std::unique_ptr<script::ScriptHost> host;
    for (std::string line; std::getline(std::cin, line);) {
        std::vector<std::string> part;
        std::istringstream words(line);
        for (std::string word; std::getline(words, word, '\t');) part.push_back(word);
        const std::string& what = part[0];
        if (what == "file") {
            cartridge[part[1]] = from_hex(part[2]);
        } else if (what == "new") {
            if (lua::g_state) lua_close(lua::g_state);
            cartridge.clear();
            lua::g_state = lua::new_state();
            lua::open_libraries(lua::g_state);
            script::add_game_to_scripts(lua::g_state);
            const auto read_file = [](const std::string& path, std::string* data) {
                const auto found = cartridge.find(path);
                std::printf("opens %s\n", path.c_str());
                if (found == cartridge.end()) return false;
                *data = found->second;
                return true;
            };
            host = std::make_unique<script::ScriptHost>(read_file);
            script::g_script_host = host.get();
            g_menus = new MenuManager(read_file);   // left behind with its widgets, as the program does
            g_game = new GameObject;
        } else if (what == "start") {
            g_menus->start();
        } else if (what == "run") {
            std::printf("ran %d\n", host->run_file(part[1], nullptr, true));
        } else if (what == "delete") {
            delete_widget(*g_menus->m_root->find(String(part[1].c_str())));
        } else if (what == "language") {
            std::printf("language %s\n", text::language_name(std::stoi(part[1])));
        } else if (what == "tree") {
            show_tree(*g_menus->m_root, 0);
        }
        if (lua::g_state && what != "file") std::printf("stack %d\n", lua_gettop(lua::g_state));
    }
    return 0;
}
