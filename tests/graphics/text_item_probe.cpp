// Our side of tests/graphics/text_item_steps.py. stdin: a step to a line; stdout: what the drawing would read then.
#include <bit>
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>

#include "crt/arm_float.h"
#include "game/graphics/text_item.h"

using namespace msr;
using namespace msr::game;

namespace {
constexpr int kGlyphs = 7;
unsigned bits(float x) { return std::bit_cast<unsigned>(x); }
const Texture* const kSomeTexture = reinterpret_cast<const Texture*>(0x5550);   // never looked at
}  // namespace

// --- a made-up font's file ---
namespace msr::resource {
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

void show(TextItem& item) {
    FlatText& d = item.m_drawn;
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
    std::unique_ptr<TextItem> item;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        const auto number = [&words] { int64_t n = 0; words >> n; return static_cast<int32_t>(n); };
        const auto real = [&words] { uint32_t n = 0; words >> n; return std::bit_cast<float>(n); };
        if (what == "new") {
            item = std::make_unique<TextItem>();
        } else if (what == "enter") {
            item->set_width_of_screen(uint32_t(number()));
        } else if (what == "text") {
            std::string hex;
            words >> hex;
            std::u16string text;
            for (size_t i = 0; i + 3 < hex.size(); i += 4) text += static_cast<char16_t>(std::stoi(hex.substr(i + 2, 2) + hex.substr(i, 2), nullptr, 16));
            item->set_text(text);
        } else if (what == "font") {
            item->set_font(font);
        } else if (what == "scale") {
            item->set_scale({real(), real()});
        } else if (what == "place") {
            const Vector2 at{real(), real()};
            item->set_place(at, real());
        } else if (what == "color") {
            item->set_color({real(), real(), real(), real()});
        } else if (what == "glyphs") {
            item->set_glyphs_shown(number());
        } else if (what == "blending") {
            item->set_blending(number());
        } else if (what == "fill") {
            item->fill();
        }
        show(*item);
    }
    return 0;
}
