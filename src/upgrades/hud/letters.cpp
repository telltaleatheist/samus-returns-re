#include "upgrades/hud/letters.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wfloat-conversion"
#endif
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC   // the setup kit has its own
#include "stb/stb_truetype.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace msr::hud {

namespace {

constexpr int kFirstSide = 512, kLargestSide = 4096;
constexpr int kTried = 12;    // any size: whether `more` has a letter
constexpr int kApart = 1;   // empty pixels around each letter, so that none shows its neighbor's edge

}  // namespace

struct Letters::Font {
    std::vector<uint8_t> bytes;
    stbtt_fontinfo info{};
    bool is_ready = false;
    float capital = 0;      // how high an H is, in the font's units
    float stem = 0;         // how thick its first line is, in heights of it

    explicit Font(std::vector<uint8_t> file) : bytes(std::move(file)) {
        const int at = bytes.empty() ? -1 : stbtt_GetFontOffsetForIndex(bytes.data(), 0);
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        is_ready = at >= 0 && stbtt_InitFont(&info, bytes.data(), at) && stbtt_GetCodepointBox(&info, 'H', &x0, &y0, &x1, &y1) && y1 > 0;
        capital = float(y1);
        if (!is_ready) return;
        constexpr int kHigh = 200;
        int width = 0, height = 0;
        uint8_t* const h = stbtt_GetCodepointBitmap(&info, kHigh / capital, kHigh / capital, 'H', &width, &height, nullptr, nullptr);
        if (!h) return;
        const uint8_t* const row = h + height / 4 * width;
        stem = float(std::find_if(row, row + width, [](uint8_t each) { return each < 128; }) - row) / kHigh;
        stbtt_FreeBitmap(h, nullptr);
    }
    float scale(int size) const { return stbtt_ScaleForMappingEmToPixels(&info, float(size)); }
};

Letters::Letters(FontFiles files) : more_(std::move(files.more)) {
    fonts_[0] = std::make_unique<Font>(std::move(files.bold));
    fonts_[1] = std::make_unique<Font>(std::move(files.medium));
    clear(kFirstSide);
}
Letters::~Letters() = default;

bool Letters::is_ready() const { return fonts_[0]->is_ready && fonts_[1]->is_ready; }

bool Letters::has(char32_t which) const {
    if (is_in_fonts(which) || !more_) return is_in_fonts(which);
    const auto [at, is_new] = has_more_.try_emplace(which);
    if (text::DrawnLetter tried; is_new) at->second = draw_more(*fonts_[0], kTried, which, &tried);
    return at->second;
}

bool Letters::is_in_fonts(char32_t which) const { return stbtt_FindGlyphIndex(&fonts_[0]->info, int(which)) > 0 && stbtt_FindGlyphIndex(&fonts_[1]->info, int(which)) > 0; }

bool Letters::draw_more(const Font& font, int size, char32_t which, text::DrawnLetter* out) const {
    const float capital = font.capital * font.scale(size);
    return more_ && which <= 0xFFFF && more_(char16_t(which), {capital, font.stem * capital}, out);
}

void Letters::clear(int side) {
    made_.clear();
    side_ = side;
    sheet_.assign(size_t(side) * size_t(side) * 4, 0);
    for (size_t i = 0; i < size_t(side) * size_t(side); ++i) sheet_[i * 4] = sheet_[i * 4 + 1] = sheet_[i * 4 + 2] = 255;
    const int spot = int(kSpot) * 2;
    for (int y = 0; y < spot; ++y)
        for (int x = 0; x < spot; ++x) sheet_[size_t((y * side + x) * 4 + 3)] = 255;
    row_x_ = spot + kApart, row_y_ = 0, row_height_ = spot + kApart;
    is_full_ = false;
    ++serial_;
}

void Letters::begin_picture(int height) {
    if (is_full_) clear(std::min(side_ * 2, kLargestSide));
    else if (height != picture_height_ && !made_.empty()) clear(side_);
    picture_height_ = height;
}

int Letters::size_for(Weight weight, float capital) const {
    const Font& font = *fonts_[size_t(weight)];
    return std::max(1, int(std::lround(capital / (font.capital * font.scale(1)))));
}

float Letters::kerning(Weight weight, int size, char32_t a, char32_t b) const {
    const Font& font = *fonts_[size_t(weight)];
    return float(stbtt_GetCodepointKernAdvance(&font.info, int(a), int(b))) * font.scale(size);
}

bool Letters::find_room(int width, int height, int* x, int* y) {
    if (row_x_ + width + kApart > side_) row_y_ += row_height_ + kApart, row_x_ = 0, row_height_ = 0;
    if (width + 2 * kApart > side_ || row_y_ + height + 2 * kApart > side_) return false;
    *x = row_x_ + kApart, *y = row_y_ + kApart;
    row_x_ += width + 2 * kApart;
    row_height_ = std::max(row_height_, height + kApart);
    return true;
}

const Letter& Letters::letter(Weight weight, int size, char32_t which) {
    const auto [at, fresh] = made_.try_emplace({weight, size, which});
    Letter& its = at->second;
    if (!fresh) return its;
    const Font& font = *fonts_[size_t(weight)];
    if (text::DrawnLetter drawn; !is_in_fonts(which) && draw_more(font, size, which, &drawn)) {
        its.advance = float(drawn.advance), its.left = drawn.left, its.top = -drawn.top;
        keep(its, drawn.width, drawn.height, drawn.covered);
        return its;
    }
    const int glyph = stbtt_FindGlyphIndex(&font.info, int(which));   // 0, the font's box, for one that it lacks
    const float scale = font.scale(size);
    int advance = 0, bearing = 0, x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetGlyphHMetrics(&font.info, glyph, &advance, &bearing);
    stbtt_GetGlyphBitmapBox(&font.info, glyph, scale, scale, &x0, &y0, &x1, &y1);
    its.advance = float(advance) * scale;
    its.left = x0, its.top = y0;
    const int width = x1 - x0, height = y1 - y0;
    if (width <= 0 || height <= 0) return its;
    std::vector<uint8_t> covered(size_t(width) * size_t(height));
    stbtt_MakeGlyphBitmap(&font.info, covered.data(), width, height, width, scale, scale, glyph);
    keep(its, width, height, covered);
    return its;
}

void Letters::keep(Letter& its, int width, int height, const std::vector<uint8_t>& covered) {
    if (width <= 0 || height <= 0) return;
    if (!find_room(width, height, &its.x, &its.y)) {
        is_full_ = true;       // the next picture has it
        return;
    }
    its.width = width, its.height = height;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) sheet_[size_t(((its.y + y) * side_ + its.x + x) * 4 + 3)] = covered[size_t(y * width + x)];
    ++serial_;
}

}  // namespace msr::hud
