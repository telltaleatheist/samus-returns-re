// Our side of tests/graphics/text_item_steps.py. stdin: a step to a line; stdout: what the drawing would read then.
#include <bit>
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>

#include "crt/arm_float.h"
#include "game/graphics/scene.h"
#include "game/graphics/scene_steps.h"
#include "game/graphics/text_object.h"
#include "game/menus/label_items.h"

using namespace msr;
using namespace msr::game;

namespace {
constexpr int kGlyphs = 7;
unsigned bits(float x) { return std::bit_cast<unsigned>(x); }
const Texture* const kSomeTexture = reinterpret_cast<const Texture*>(0x5550);   // never looked at
}  // namespace

void msr::game::find_seen_large_items(const CameraView*) {}   // the texts' stage has no scenery; the real one brings in the font's file

// --- a made-up font's file: all that src/game/resource/font_file.cpp has ---
namespace msr::resource {
GlyphTable::GlyphTable(file::Bytes) {}
uint32_t GlyphTable::glyph(char16_t c) const { return c % (kGlyphs + 2); }
FontFile::FontFile(GraphicsResource*) {
    texture_ = kSomeTexture;
    texture_width_ = 128;
    texture_height_ = 64;
    size_ = 11;
    line_height_ = 13;
    for (int i = 0; i < kGlyphs; ++i)
        glyphs_.push_back({uint16_t(5 * i), uint16_t(3 * i + 1), uint16_t(i + 3), uint16_t(2 * i + 1), int16_t(i - 2), int16_t(4 - i), uint16_t(i + 4)});
    table_ = reinterpret_cast<const GlyphTable*>(this);   // the function above looks at nothing in it
}
}  // namespace msr::resource

namespace {

// What a text tells its layer of itself.
struct Told : PassObjects {
    void begin_frame() override {}
    void step(float) override {}
    bool add(PassObject&) override { return true; }
    bool remove(PassObject&) override { return true; }
    void show(PassObject&) override { std::puts("shown 1"); }
    void hide(PassObject&) override { std::puts("shown 0"); }
    void start_steps(PassObject&) override { std::puts("steps 1"); }
    void stop_steps(PassObject&) override { std::puts("steps 0"); }
    PassObject* const* all(uint32_t* count) override { *count = 0; return nullptr; }
    void delete_all() override {}
    void leave_out(bool) override {}
    void order_changed() override { std::puts("order changed"); }
};

struct NoDrawing : PassKind {
    void start() override {}
    void stop() override {}
    void set_camera(const SceneCamera*) override {}
    void draw(PassObjects*, const PassLook&, bool, bool) override {}
    bool is_world() const override { return false; }
    uint32_t screen() const override { return 0; }
};

void show(LineItem& line) {
    TextItem& item = line.m_object.m_text;
    FlatText& d = item.m_drawn;
    std::printf("held %x on %d order %d hidden by the camera %d\n", line.m_marks, line.m_object.m_on, line.m_object.m_order, line.m_object.m_can_be_unseen);
    std::printf("drawn %x %d place %08x %08x %08x %08x %08x %08x settled %d blend %d %d %d look %d color %02x%02x%02x%02x texture %d\n", unsigned(item.m_item.m_kind), item.m_item.m_part,
                bits(d.m_place.x), bits(d.m_place.y), bits(d.m_place.z), bits(d.m_scale.x), bits(d.m_scale.y), bits(d.m_scale.z), d.m_settled, d.m_blend_equation, d.m_blend_source,
                d.m_blend_target, d.m_look, unsigned(d.m_color[0]), unsigned(d.m_color[1]), unsigned(d.m_color[2]), unsigned(d.m_color[3]), d.m_texture != nullptr);
    d.m_settled = true;
    if (const IndexBuffer* const i = d.m_indices) {
        std::printf("indices %u flags %u %u %u ", i->m_bytes, i->m_flags, i->m_count, unsigned(i->m_limit));
        for (uint32_t at = 0; at < i->m_bytes; ++at) std::printf("%02x", unsigned(static_cast<const uint8_t*>(i->m_indices)[at]));
        std::puts("");
    }
    if (const VertexFormat* const v = d.m_vertices[d.m_vertices_now]) {
        std::printf("vertices %u flags %u\n", v->m_bytes, v->m_flags);
        for (const VertexAttribute* const part : v->m_attributes) {
            if (!part) continue;
            std::printf("part %u %d %u ", part->m_use, (part->m_numbers >> 2) + 1, part->m_bytes);
            for (uint32_t at = 0; at < part->m_bytes; at += 4) std::printf("%08x", *reinterpret_cast<const uint32_t*>(part->m_data + at));
            std::puts("");
        }
    }
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    const resource::FontFile file(nullptr);
    const text::Font font(&file);
    NoDrawing kind;
    ScenePass pass(1, &kind, 1);
    SceneLayer layer;
    delete layer.m_objects;
    layer.m_objects = new Told;
    layer.m_pass = &pass;
    std::unique_ptr<LineItem> item;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        const auto number = [&words] { int64_t n = 0; words >> n; return static_cast<int32_t>(n); };
        const auto real = [&words] { uint32_t n = 0; words >> n; return std::bit_cast<float>(n); };
        if (what == "new") {
            item = std::make_unique<LineItem>();
        } else if (what == "enter") {
            pass.m_view.m_width = uint32_t(number());
            item->m_object.enter(layer);
        } else if (what == "text") {
            std::string hex;
            words >> hex;
            std::u16string text;
            for (size_t i = 0; i + 3 < hex.size(); i += 4) text += static_cast<char16_t>(std::stoi(hex.substr(i + 2, 2) + hex.substr(i, 2), nullptr, 16));
            items::set_text(*item, text);
        } else if (what == "font") {
            item->m_object.m_text.set_font(font);
        } else if (what == "scale") {
            item->m_object.m_text.set_scale({real(), real()});
        } else if (what == "place") {
            const Vector2 at{real(), real()};
            item->m_object.m_text.set_place(at, real());
        } else if (what == "color") {
            items::set_color(*item, {real(), real(), real(), real()});
        } else if (what == "glyphs") {
            items::set_glyphs_shown(*item, number());
        } else if (what == "blending") {
            items::set_blending(*item, number());
        } else if (what == "fill") {
            item->m_object.step(0);
        } else if (what == "on") {
            items::set_shown(*item, number() != 0);
        } else if (what == "order") {
            items::set_order(*item, number());
        }
        show(*item);
    }
    return 0;
}
