#include "game/text/button_shapes.h"

#include <algorithm>
#include <cmath>

#include "game/graphics/draw.h"

namespace msr::text {
namespace {

constexpr int kGrayAlpha = 5;         // two bytes a pixel: alpha, gray
constexpr resource::FontFile::Glyph kLike{0, 0, 18, 17, -1, 13, 15};   // as the font's own A, B, X and Y

size_t byte_at(uint32_t width, uint32_t x, uint32_t y) {
    uint32_t in_tile = 0;
    for (uint32_t bit = 0; bit < 3; ++bit) in_tile |= (x >> bit & 1) << (2 * bit) | (y >> bit & 1) << (2 * bit + 1);
    return ((y / 8 * (width / 8) + x / 8) * 64 + in_tile) * 2;
}

struct Point {
    float x, y;
};
float length(float x, float y) { return std::sqrt(x * x + y * y); }
float from_line(Point p, Point a, Point b) {
    const float across = b.x - a.x, down = b.y - a.y;
    const float along = std::clamp(((p.x - a.x) * across + (p.y - a.y) * down) / (across * across + down * down), 0.0f, 1.0f);
    return length(p.x - a.x - along * across, p.y - a.y - along * down);
}

// How far it is from the shape's line, for a disc with a radius of 1.
float from_shape(Shape shape, Point p) {
    switch (shape) {
        case kCross: return std::min(from_line(p, {-0.43f, -0.43f}, {0.43f, 0.43f}), from_line(p, {-0.43f, 0.43f}, {0.43f, -0.43f}));
        case kCircle: return std::abs(length(p.x, p.y) - 0.5f);
        case kSquare: return std::abs(std::max(std::abs(p.x), std::abs(p.y)) - 0.42f);
        default: return std::min({from_line(p, {0, -0.58f}, {0.54f, 0.36f}), from_line(p, {0.54f, 0.36f}, {-0.54f, 0.36f}), from_line(p, {-0.54f, 0.36f}, {0, -0.58f})});
    }
}

}  // namespace

SheetWithShapes::SheetWithShapes(const resource::FontFile& font) {
    const game::Texture* const from = font.texture();
    if (!from || !from->m_texels || from->m_format != kGrayAlpha) return;
    const uint32_t width = from->m_width, height = from->m_height, cell = kLike.width + 2u, tall = kLike.height + 2u;
    if (width != font.texture_width() || height != font.texture_height() || width % 8 || height % 8 || width < cell * kShapeCount || height < tall) return;
    const uint32_t left = width - cell * kShapeCount, top = height - tall;
    for (uint32_t y = top; y < height; ++y)
        for (uint32_t x = left; x < width; ++x)
            if (const uint8_t* const pixel = from->m_texels + byte_at(width, x, y); pixel[0] || pixel[1]) return;

    texels_.assign(from->m_texels, from->m_texels + size_t(width) * height * 2);
    texture_ = *from;
    texture_.m_sizes = 1, texture_.m_texels = texels_.data(), texture_.m_place = -1;
    // As the font's own: a light disc, a little darker at its lower edge, with the sign in gray.
    const float radius = float(kLike.height) * 0.39f, line = 0.75f;
    for (int each = 0; each < kShapeCount; ++each) {
        glyphs_[each] = kLike;
        glyphs_[each].u = uint16_t(left + each * cell + 1), glyphs_[each].v = uint16_t(top + 1);
        for (uint32_t y = 0; y < kLike.height; ++y)
            for (uint32_t x = 0; x < kLike.width; ++x) {
                const Point p{float(x) + 1 - float(kLike.width) / 2, float(y) + 0.5f - float(kLike.height) / 2};
                const float out = length(p.x, p.y), edge = std::clamp(out - radius + 1.5f, 0.0f, 1.0f), lower = std::clamp(p.y / radius, 0.0f, 1.0f);
                const float sign = std::clamp(0.5f + line - from_shape(Shape(each), {p.x / radius, p.y / radius}) * radius, 0.0f, 1.0f);
                uint8_t* const pixel = texels_.data() + byte_at(width, glyphs_[each].u + x, glyphs_[each].v + y);
                pixel[0] = uint8_t(std::lround(255 * std::clamp(radius + 0.5f - out, 0.0f, 1.0f)));
                pixel[1] = pixel[0] ? uint8_t(std::lround(std::lerp(255 - edge * lower * 64, 88.0f, sign))) : 0;
            }
    }
}

SheetWithShapes::~SheetWithShapes() {
    if (!texels_.empty() && game::g_renderer) game::g_renderer->texture_changed(texels_.data());
}

}  // namespace msr::text
