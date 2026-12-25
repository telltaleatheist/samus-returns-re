#include "game/graphics/text_item.h"

#include "crt/arm_float.h"
#include "game/math/unit.h"
#include "game/text/label_layout.h"

namespace msr::game {

namespace {

constexpr uint32_t kCorners = 4, kIndices = 6;

constexpr uint32_t floats(uint32_t count) { return count << 16 | 3; }

bool near(const Vector3& a, const Vector3& b) {
    constexpr float kNear = 0.001f;   // at 0x00556138, 0x005561E8, 0x006C85A0
    const auto one = [](float x, float y) { return x - kNear <= y && y <= x + kNear; };
    return one(a.x, b.x) && one(a.y, b.y) && one(a.z, b.z);
}

// @ 0x0054A444
void limit(IndexBuffer* indices, int32_t glyphs) {
    if (!indices) return;
    indices->m_limit = glyphs < 0 ? -1 : glyphs * int32_t(kIndices);
    indices->m_count = glyphs < 0 ? indices->m_held : uint32_t(indices->m_limit);
}

}  // namespace

TextItem::TextItem() : m_item{kTextItem, 1, &m_holder}, m_drawn{}, m_holder{&m_drawn} {
    m_drawn.m_scale = {1, 1, 1};
    set_blending(0);
    set_color({1, 1, 1, 1});
}

TextItem::~TextItem() {
    free_vertices(m_drawn.m_vertices[0]);
    free_indices(m_drawn.m_indices);
}

void TextItem::set_font(const text::Font& font) {
    m_font = &font;
    m_new_font = m_changed = true;
}

void TextItem::set_text(std::u16string_view text) {
    m_text = text;
    m_new_text = m_changed = true;
}

void TextItem::set_glyphs_shown(int32_t count) {
    if (m_glyphs_shown == count) return;
    m_glyphs_shown = count;
    limit(m_drawn.m_indices, count);
}

void TextItem::set_blending(int32_t blending) {
    if (blending != 0 && blending != 1) return;
    m_drawn.m_blend_equation = 0;
    m_drawn.m_blend_source = 6;
    m_drawn.m_blend_target = blending ? 1 : 7;
    m_drawn.m_look = (m_drawn.m_smooth ? 0 : 2) + (blending ? 0 : 1);   // 0x00555FD0
}

void TextItem::set_place(const Vector2& at, float depth) {
    const Vector3 place{at.x, at.y, depth};
    if (near(m_place, place)) return;
    m_place = place;
    m_changed = true;
}

void TextItem::set_scale(const Vector2& scale) {
    m_scale.x = scale.x;
    m_scale.y = scale.y;
    m_changed = true;
}

void TextItem::set_color(const Color& color) {
    const auto byte = [](float part) { return static_cast<uint8_t>(crt::to_u32(unit(part) * 255.0f)); };
    m_drawn.m_color[0] = byte(color.r);
    m_drawn.m_color[1] = byte(color.g);
    m_drawn.m_color[2] = byte(color.b);
    m_drawn.m_color[3] = byte(color.a);
}

void TextItem::set_width_of_screen(uint32_t pixels) { m_pixel = 2.0f / float(pixels); }

void TextItem::fill() {
    if (!m_changed) return;
    m_changed = false;
    if (!m_font) return;
    if (!near(m_drawn.m_place, m_place)) {   // 0x00556070
        m_drawn.m_settled = false;
        m_drawn.m_place = {half_a_point_left(m_place.x), half_a_point_up(m_place.y), 0};
    }
    if (!near(m_drawn.m_scale, m_scale)) {   // 0x00556140
        m_drawn.m_settled = false;
        m_drawn.m_scale = m_scale;
    }
    if (m_new_text) make_room();
    if (m_new_text || m_new_font) lay();
    if (m_new_font) m_drawn.m_texture = m_font->texture();
    m_new_text = m_new_font = false;
}

void TextItem::make_room() {
    m_count = uint32_t(text::glyphs_in(m_text));
    if (m_has_room && m_count <= m_room) return;
    m_has_room = true;
    m_room = m_count;
    m_corners.assign(size_t(m_room) * kCorners * 2, 0.0f);
    m_on_texture.assign(size_t(m_room) * kCorners * 2, 0.0f);
    m_colors.assign(size_t(m_room) * kCorners * 4, 0.25f);
    if (!m_room) return;
    std::vector<uint16_t> indices;
    for (uint32_t i = 0; i < m_room; ++i)
        for (const uint32_t corner : {0, 2, 1, 1, 2, 3}) indices.push_back(uint16_t(i * kCorners + corner));
    const auto bytes = uint32_t(indices.size() * sizeof indices[0]);
    free_indices(m_drawn.m_indices);
    m_drawn.m_indices = make_indices(bytes, nullptr, kNotKept | kOwnsData);
    set_indices(m_drawn.m_indices, uint32_t(indices.size()), 1 << 16 | 2, indices.data());
    limit(m_drawn.m_indices, m_glyphs_shown);
    free_vertices(m_drawn.m_vertices[0]);
    m_drawn.m_vertices[0] = make_vertices(m_room * 0x80, nullptr, kNotKept | kOwnsData);
}

void TextItem::lay() {
    if (!m_has_room) return;
    const float line_height = m_font->line_height() * m_pixel;
    // The half points are the wrong way around here and right below: across and down have each other's.
    const float line = half_a_point_left(float(m_font->size()) * m_pixel * 2.0f);
    float pen = half_a_point_up(-0.0f);
    uint32_t count = 0;
    text::for_each_glyph(m_text, [&](char16_t before, char16_t c) {
        Glyph glyph{};
        Vector2 on_texture{0, 0}, part{0, 0};
        if (before == 9) {
            glyph.m_advance = float(c);
        } else {
            glyph.m_size.y = m_font->line_height();
            if (const text::Font::Glyph* const of = m_font->glyph(m_font->glyph_of(c))) {
                glyph = {{of->width, of->height}, {of->x, of->y}, of->advance};
                on_texture = {of->u, of->v};
                part = {of->width / float(m_font->texture_width()), of->height / float(m_font->texture_height())};
            }
        }
        const float left = glyph.m_from_pen.x * m_pixel + pen, top = line - (line_height - glyph.m_from_pen.y * m_pixel);
        const float right = glyph.m_size.x * m_pixel + left, bottom = top - glyph.m_size.y * m_pixel;
        float* const corners = &m_corners[size_t(count) * kCorners * 2];
        float* const places = &m_on_texture[size_t(count) * kCorners * 2];
        for (uint32_t i = 0; i < kCorners; ++i) {
            corners[i * 2] = half_a_point_left(i & 1 ? right : left);
            corners[i * 2 + 1] = half_a_point_up(i < 2 ? top : bottom);
            places[i * 2] = i & 1 ? on_texture.x + part.x : on_texture.x;
            places[i * 2 + 1] = i < 2 ? on_texture.y : on_texture.y + part.y;
        }
        pen += glyph.m_advance * m_pixel;
        ++count;
    });
    // In 0x00555EC0. The three lie one after another, for as many glyphs as there are now.
    VertexFormat* const vertices = m_drawn.m_vertices[0];
    const uint32_t bytes = count * 0x20;
    set_attribute(vertices, kPlace, 0, floats(2), m_corners.data(), bytes);
    set_attribute(vertices, kTexture0, bytes, floats(2), m_on_texture.data(), bytes);
    set_attribute(vertices, kColor, bytes * 2, floats(4), m_colors.data(), bytes * 2);
    settle_vertices(vertices);
}

}  // namespace msr::game
