#include "game/text/button_shapes.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "game/graphics/draw.h"
#include "game/text/more_letters.h"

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

constexpr uint32_t kFonts = 4, kLetterRoom = 26 * 26;   // that share a texture, and more than any letter takes, in pixels
constexpr uint32_t kHighest = 4096;
constexpr int kAround = 1;                // empty pixels around a letter, as the font's own have them, so that its edges are as soft

// What that font's letters are like, and the lowest row of its H within that glyph.
LetterLike like_of(const resource::FontFile& font, const uint8_t* texels, uint32_t width, int* lowest) {
    const resource::FontFile::Glyph its = font.glyphs()[font.glyph(u'H')];
    std::vector<float> rows(its.height), columns(its.width);
    for (uint32_t y = 0; y < its.height; ++y)
        for (uint32_t x = 0; x < its.width; ++x) {
            const float part = float(texels[byte_at(width, its.u + x, its.v + y)]) / 255;
            rows[y] += part, columns[x] += part;
        }
    LetterLike like;
    std::vector<float> seen;
    for (size_t y = 0; y < rows.size(); ++y)
        if (rows[y] > 0.5f) seen.push_back(rows[y]), *lowest = int(y);
    if (seen.empty()) return like;
    std::ranges::sort(seen);
    like.capital = *std::ranges::max_element(columns), like.stem = seen[seen.size() / 2] / 2;
    return like;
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

    uint32_t high = height;
    const uint32_t wanted = height + uint32_t(g_draw_letter ? g_more_letters.size() : 0) * kFonts * kLetterRoom / width;
    while (high < wanted && high < kHighest) high *= 2;
    texels_.assign(size_t(width) * high * 2, 0);
    std::copy_n(from->m_texels, size_t(width) * height * 2, texels_.begin());
    texture_ = *from;
    texture_.m_height = decltype(texture_.m_height)(high), down_ = height;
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

void SheetWithShapes::add_letters(const resource::FontFile& font) {
    if (texels_.empty() || !g_draw_letter || g_more_letters.empty() || font.glyph(u'H') == 0 || font.glyph(u'H') >= font.glyphs().size()) return;
    const auto [at, is_new] = letters_.try_emplace(&font);
    if (!is_new) return;
    const uint32_t width = texture_.m_width, high = texture_.m_height;
    int lowest = 0;
    const LetterLike like = like_of(font, texels_.data(), width, &lowest);
    const resource::FontFile::Glyph capital = font.glyphs()[font.glyph(u'H')];
    std::u16string wanted = g_more_letters;
    std::ranges::sort(wanted);
    wanted.erase(std::ranges::unique(wanted).begin(), wanted.end());
    for (const char16_t each : wanted) {
        if (font.glyph(each) || (each >= kShapes && each < kShapes + kShapeCount)) continue;
        DrawnLetter drawn;
        const bool is_drawn = like.capital > 0 && g_draw_letter(each, like, &drawn);
        const bool is_seen = is_drawn && drawn.width > 0 && drawn.height > 0;
        const uint32_t wide = is_seen ? uint32_t(drawn.width + 2 * kAround) : 0, tall = is_seen ? uint32_t(drawn.height + 2 * kAround) : 0;
        if (across_ + wide > width) across_ = 0, down_ += row_, row_ = 0;
        if (!is_drawn || wide > width || down_ + tall > high) {
            if (lacking_.find(each) == lacking_.npos) lacking_ += each;
            continue;
        }
        resource::FontFile::Glyph glyph{uint16_t(across_), uint16_t(down_), uint16_t(wide), uint16_t(tall), int16_t(drawn.left - kAround), int16_t(capital.y - (lowest + 1 - drawn.top) + kAround), uint16_t(std::max(drawn.advance, 0))};
        for (int y = 0; is_seen && y < drawn.height; ++y)
            for (int x = 0; x < drawn.width; ++x) {
                const uint8_t covered = drawn.covered[size_t(y * drawn.width + x)];
                uint8_t* const pixel = texels_.data() + byte_at(width, across_ + uint32_t(x + kAround), down_ + uint32_t(y + kAround));
                pixel[0] = covered, pixel[1] = covered ? 255 : 0;
            }
        across_ += wide, row_ = std::max(row_, tall);
        at->second.emplace_back(each, glyph);
    }
    if (game::g_renderer) game::g_renderer->texture_changed(texels_.data());
}

const SheetWithShapes::Letters& SheetWithShapes::letters_of(const resource::FontFile& font) const {
    static const Letters kNone;
    const auto found = letters_.find(&font);
    return found == letters_.end() ? kNone : found->second;
}

SheetWithShapes::~SheetWithShapes() {
    if (!texels_.empty() && game::g_renderer) game::g_renderer->texture_changed(texels_.data());
}

}  // namespace msr::text
