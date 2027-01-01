// Our side of tests/menus/label_steps.py. stdin: a step to a line; stdout: what the label tells the scene's items, and what it holds then.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>

#include "crt/arm_float.h"
#include "game/graphics/frame_drawing.h"
#include "game/menus/label.h"
#include "game/menus/menu_manager.h"
#include "game/menus/menu_text.h"
#include "game/menus/sprite_sheet.h"
#include "game/text/fonts.h"
#include "game/text/texts.h"

using namespace msr;
using namespace msr::game;

namespace {
unsigned bits(float x) { return std::bit_cast<unsigned>(x); }
int items_made;
}  // namespace

// --- the font's measures and the fonts' names, made up ---
namespace msr::text {
Font::Font(const resource::FontFile* file, const SheetWithShapes*) : file_(file) { line_height_ = 13; }
uint32_t Font::width_of(char16_t c) const { return 3 + c % 9; }
uint32_t Font::bottom_of(char16_t c) const { return 11 + c % 3; }
Fonts* g_fonts;
Fonts::~Fonts() = default;
void Fonts::name(const std::string& name, const Named& font) { names_[name] = font; }
const Fonts::Named* Fonts::named(const std::string& name) const {
    const auto found = names_.find(name);
    return found == names_.end() ? nullptr : &found->second;
}
const Font* Fonts::get(int, const std::string& name) {
    static const Font font(nullptr);
    return named(name) ? &font : nullptr;
}
}  // namespace msr::text

// --- the scene's items ---
namespace msr::game {
struct LineItem { int m_number; };
struct PictureObject { int m_number; };
LineItem* put_text_on(int32_t stage, const text::Font&) {
    std::printf("make_line %d on %d\n", items_made, stage);
    return new LineItem{items_made++};
}
void take_off(LineItem* i, int32_t stage) { std::printf("delete %d on %d\n", i->m_number, stage); delete i; }
PictureObject* put_picture_on(int32_t stage, const char* texture) {
    std::printf("make_picture %d on %d from %s\n", items_made, stage, texture);
    return new PictureObject{items_made++};
}
void take_off(PictureObject* i, int32_t stage) { std::printf("delete %d on %d\n", i->m_number, stage); delete i; }
namespace items {
void set_text(LineItem& i, std::u16string_view text) {
    std::printf("text %d ", i.m_number);
    for (const char16_t c : text) std::printf("%04x", static_cast<unsigned>(c));
    std::puts("");
}
void set_shown(LineItem& i, bool shown) { std::printf("shown %d %d\n", i.m_number, shown); }
void set_order(LineItem& i, int32_t order) { std::printf("order %d %u\n", i.m_number, static_cast<unsigned>(order)); }
void set_glyphs_shown(LineItem& i, int32_t count) { std::printf("glyphs %d %d\n", i.m_number, count); }
void set_outline(LineItem& i, uint8_t outline) { std::printf("look %d %d\n", i.m_number, outline); }
void set_blending(LineItem& i, int32_t blending) { std::printf("blending %d %d\n", i.m_number, blending); }
void set_place(LineItem& i, const Vector2& at, float depth, const Vector2& scale) {
    std::printf("place %d %08x %08x %08x %08x %08x\n", i.m_number, bits(at.x), bits(at.y), bits(depth), bits(scale.x), bits(scale.y));
}
void set_color(LineItem& i, const Color& c) { std::printf("color %d %08x %08x %08x %08x\n", i.m_number, bits(c.r), bits(c.g), bits(c.b), bits(c.a)); }

void set_frame(PictureObject& i, const SpriteFrame& f) {
    std::printf("frame %d %08x %08x %08x %08x\n", i.m_number, bits(f.u), bits(f.v), bits(f.width), bits(f.height));
}
void set_shown(PictureObject& i, bool shown) { std::printf("shown %d %d\n", i.m_number, shown); }
void set_texture(PictureObject&, const Texture&) {}   // no picture here is ours
void set_order(PictureObject& i, int32_t order) { std::printf("order %d %u\n", i.m_number, static_cast<unsigned>(order)); }
void set_blending(PictureObject& i, int32_t blending) { std::printf("blending %d %d\n", i.m_number, blending); }
void set_place(PictureObject& i, const Vector2& at, float depth) { std::printf("place %d %08x %08x %08x\n", i.m_number, bits(at.x), bits(at.y), bits(depth)); }
void set_angle(PictureObject& i, float angle) { std::printf("angle %d %08x\n", i.m_number, bits(angle)); }
void set_size(PictureObject& i, const Vector2& size) { std::printf("size %d %08x %08x\n", i.m_number, bits(size.x), bits(size.y)); }
void set_color(PictureObject& i, const Color& c) { std::printf("color %d %08x %08x %08x %08x\n", i.m_number, bits(c.r), bits(c.g), bits(c.b), bits(c.a)); }
// what only sprites ask
int32_t stage_of(const PictureObject&) { std::abort(); }
Vector2 texture_size(const PictureObject&) { std::abort(); }
void set_turning(PictureObject&, float) { std::abort(); }
void set_smooth(PictureObject&, bool) { std::abort(); }
void set_shown_to(PictureObject&, int32_t) { std::abort(); }
void set_per_eye(PictureObject&, bool) { std::abort(); }
void set_beside(PictureObject&, Beside) { std::abort(); }
void set_second_color(PictureObject&, bool) { std::abort(); }
}  // namespace items
}  // namespace msr::game

namespace {

void add_stage(int32_t number, float across, float down) {
    MenuStage& s = g_menus->m_stages.append(StringId(), MenuStage());
    const float shape = across / down;
    s.m_number = number;
    s.m_width = across;
    s.m_pixel_width = 1.0f / across;
    s.m_height = down;
    s.m_pixel_height = 1.0f / down;
    s.m_width_by_height = shape;
    s.m_height_by_width = static_cast<float>(1.0 / (double(across) / double(down)));
    s.m_twice_height_by_width = static_cast<float>(2.0 / (double(across) / double(down)));
    s.m_rest_of_height = static_cast<float>((2.0 - 2.0 / (double(across) / double(down))) / 2.0);
    std::printf("stage");
    for (const float x : {s.m_width, s.m_pixel_width, s.m_height, s.m_pixel_height, s.m_width_by_height, s.m_height_by_width, s.m_twice_height_by_width, s.m_rest_of_height})
        std::printf(" %08x", bits(x));
    std::puts("");
}

void add_picture(const char* name, const SpriteFrame& frame, uint32_t across, uint32_t down) {
    SpriteSheets& all = sprite_sheets();
    const String sheet((std::string("sheet_") + name).c_str());
    NamedValues none;
    all.add_sheet(sheet, across, down);
    all.add_item(sheet, String(name), none)->m_frames[0] = frame;
}

void show(const std::u16string& text) {
    for (const char16_t c : text) std::printf("%02x%02x", c & 0xFF, c >> 8);
    std::printf(" ");
}

void hold(const CText& w) {
    std::printf("holds ");
    show(w.m_text);
    show(w.m_given);
    std::printf("item %d %d text_size %08x %08x shift %08x %08x align %d font %d size %08x %08x redraw %d changes %x order_new %d\n", w.m_needs_item, w.m_item != nullptr,
                bits(w.m_text_size.x), bits(w.m_text_size.y), bits(w.m_shift), bits(w.m_down), w.m_align, w.m_font != nullptr, bits(w.m_own.m_size.x),
                bits(w.m_own.m_size.y), w.m_needs_redraw, w.m_changes, w.m_order_is_new);
}

void hold(const CLabel& w) {
    std::printf("holds ");
    show(w.m_text);
    show(w.m_given);
    const Vector2 first = w.first_page_size();
    std::printf("layout %d page %u glyphs %u %u size %08x %08x redraw %d changes %x order_new %d font %d height %u first %08x %08x %u\n", w.m_needs_layout,
                static_cast<unsigned>(w.m_page), static_cast<unsigned>(w.m_glyphs), static_cast<unsigned>(w.m_glyphs_shown), bits(w.m_own.m_size.x), bits(w.m_own.m_size.y),
                w.m_needs_redraw, w.m_changes, w.m_order_is_new, w.m_font != nullptr, static_cast<unsigned>(w.m_layout.m_line_height), bits(first.x), bits(first.y),
                w.first_page_lines());
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    g_frame_drawing = new FrameDrawing;   // where stages look for their passes: there are none
    g_frame_drawing->m_scene = new Scene;
    text::g_fonts = new text::Fonts(nullptr);
    text::g_fonts->name("digital_medium", {"", "", 1, false});
    text::g_fonts->name("digital_hefty", {"", "_end", 2, false});
    text::g_fonts->name("digital_big", {"", "", 7, false});
    text::g_fonts->name("other", {"", "", 0, false});
    text::g_texts = new text::Texts(nullptr);
    CLabel* label = nullptr;
    CText* one_line = nullptr;
    CDisplayObject* widget = nullptr;
    alignas(WidgetEvent) unsigned char room[sizeof(WidgetEvent)] = {};   // one of no widget
    auto& event = *reinterpret_cast<WidgetEvent*>(room);
    event.m_phase = EventPhase::kAtWidget;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        const auto number = [&words] { int64_t n = 0; words >> n; return static_cast<int32_t>(n); };
        const auto real = [&words] { uint32_t n = 0; words >> n; return std::bit_cast<float>(n); };
        const auto word = [&words] { std::string s; words >> s; return s == "-" ? std::string() : s; };
        const auto utf16 = [](const std::string& hex) {
            std::u16string text;
            for (size_t i = 0; i + 3 < hex.size(); i += 4)
                text += static_cast<char16_t>(std::stoi(hex.substr(i + 2, 2) + hex.substr(i, 2), nullptr, 16));
            return text;
        };
        const auto given_text = [&] {
            const std::u16string wide = utf16(word());
            return std::string(wide.begin(), wide.end());
        };
        if (what == "new") {   // the last one is left, as is its manager
            items_made = 0;
            g_menus = new MenuManager;
            add_picture("A", {0.0f, 0.25f, 0.125f, 0.0625f, 0.0f}, 128, 256);
            add_picture("A_end", {0.5f, 0.0f, 0.25f, 0.125f, 0.5f}, 128, 64);
            add_picture("none", {0.0f, 0.0f, 1.0f, 1.0f, 0.0f}, 0, 64);
            add_stage(2, 400, 240);
            add_stage(1, 320, 240);
            g_menus->m_screen_scale = {1.0f, 1.5f};
            label = nullptr;
            one_line = nullptr;
            if (word() == "text")
                widget = one_line = new CText;
            else
                widget = label = new CLabel;
            widget->start();
        } else if (what == "named") {
            const std::string kind = word(), name = word();
            const uint32_t id = name_hash(name.c_str());
            const bool knows = kind == "b"   ? widget->set_property(id, number() != 0)
                               : kind == "i" ? widget->set_property(id, number())
                               : kind == "f" ? widget->set_property(id, real())
                                             : widget->set_property(id, String(given_text().c_str()));
            std::printf("knows %d\n", knows);
        } else if (what == "called") {
            const std::string name = word(), letters = word();
            CallArguments arguments;
            if (letters == "b") arguments.values.emplace_back(number() != 0);
            const CallAnswer answer = widget->call(name_hash(name.c_str()), letters == "null" ? nullptr : &arguments);
            if (const auto* it = std::get_if<int32_t>(&answer)) std::printf("gives %u\n", static_cast<unsigned>(*it));
            std::printf("answers %d\n", !std::holds_alternative<NoAnswer>(answer));
        } else if (what == "own") {
            Placement& own = widget->m_own;
            own.m_position = {real(), real()};
            own.m_angle = real();
            own.m_size = {real(), real()};
            own.m_scale = {real(), real()};
            own.m_depth = real();
            own.m_color = {real(), real(), real(), real()};
            own.m_stage = number();
            own.m_enabled = number() != 0;
            own.m_visible = number() != 0;
            own.m_in_tree = number() != 0;
            widget->m_autosize = number() != 0;
            widget->changed(kAllChanged);
        } else if (what == "settings") {
            text::LabelSettings& to = label->m_layout;
            to.m_width = real();
            to.m_lines_per_page = static_cast<uint32_t>(number());
            to.m_line_height = number();
            to.m_lines_shown = number();
            to.m_least_width = number();
            label->m_keeps_width = number() != 0;
            label->m_blending = number();
            label->set_centered(number() != 0);
            to.m_pictures_end = word();
            label->stage_changed();
        } else if (what == "text") {
            label->set_text(utf16(word()));
        } else if (what == "narrow") {
            label->set_text(String(word().c_str()));
        } else if (what == "font") {
            label->set_font(String(word().c_str()));
        } else if (what == "page") {
            label->set_page(number());
        } else if (what == "glyphs") {
            label->set_glyphs_shown(number());
        } else if (what == "look") {
            label->set_outlined(number() != 0);
        } else if (what == "align") {
            label->set_align(number());
        } else if (what == "centered") {
            label->set_centered(number() != 0);
        } else if (what == "marks") {
            label->set_marks(number() != 0);
        } else if (what == "show_now") {
            label->show_now(number() != 0);
        } else if (what == "redraw") {
            widget->redraw();
        } else if (what == "again") {
            widget->v3C(nullptr);
        } else if (what == "order") {
            widget->set_order(number(), false);
            widget->order_is_known();
        } else if (what == "entered") {
            widget->on_entered(event);
        } else if (what == "left") {
            widget->on_left(event);
        } else if (what == "apart") {
            widget->on_take_apart();
        }
        if (label) hold(*label);
        else hold(*one_line);
    }
    return 0;
}
