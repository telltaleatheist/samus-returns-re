#include "upgrades/more_letters.h"

#include "upgrades/jura.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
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
#define STBTT_STATIC
#include "stb/stb_truetype.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace msr {

extern const unsigned char kJuraFont[];   // shared/letters/Jura-Medium.ttf, which the build puts into the program

namespace {

constexpr int kFine = 8;                  // so many steps to a pixel, across and down
constexpr float kMuchThinner = 0.5f;      // in pixels: then its lines are made wider; if it is less, only brighter

const stbtt_fontinfo* font() {
    static stbtt_fontinfo info;
    static const bool is_ready = stbtt_InitFont(&info, kJuraFont, stbtt_GetFontOffsetForIndex(kJuraFont, 0));
    return is_ready ? &info : nullptr;
}

struct Fine {
    int width = 0, height = 0, left = 0, top = 0;   // from the pen, downwards
    std::vector<uint8_t> covered;
};

Fine fine_of(const stbtt_fontinfo& from, int glyph, float scale) {
    Fine its;
    int right = 0, bottom = 0;
    stbtt_GetGlyphBitmapBox(&from, glyph, scale, scale, &its.left, &its.top, &right, &bottom);
    its.width = std::max(0, right - its.left), its.height = std::max(0, bottom - its.top);
    its.covered.resize(size_t(its.width) * size_t(its.height));
    if (!its.covered.empty()) stbtt_MakeGlyphBitmap(&from, its.covered.data(), its.width, its.height, its.width, scale, scale, glyph);
    return its;
}

// How thick the two lines of its H are, in pixels.
float stem_of(const stbtt_fontinfo& from, float scale) {
    const Fine its = fine_of(from, stbtt_FindGlyphIndex(&from, 'H'), scale);
    const int row = its.height / 4;
    float all = 0;
    for (int x = 0; x < its.width; ++x) all += float(its.covered[size_t(row * its.width + x)]) / 255;
    return all / 2 / kFine;
}

}  // namespace

JuraBox jura_box(char16_t which) {
    const stbtt_fontinfo* const from = font();
    const int glyph = from ? stbtt_FindGlyphIndex(from, which) : 0;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    if (!glyph || !stbtt_GetGlyphBox(from, glyph, &x0, &y0, &x1, &y1)) return {};
    return {x1 - x0, y1 - y0};
}

JuraPicture draw_jura(char16_t which, float across, float down) {
    JuraPicture out;
    const stbtt_fontinfo* const from = font();
    const int glyph = from ? stbtt_FindGlyphIndex(from, which) : 0;
    if (!glyph) return out;
    int left = 0, top = 0, right = 0, bottom = 0;
    stbtt_GetGlyphBitmapBox(from, glyph, across, down, &left, &top, &right, &bottom);
    if (right <= left || bottom <= top) return out;
    out.width = right - left, out.height = bottom - top;
    out.covered.resize(size_t(out.width) * size_t(out.height));
    stbtt_MakeGlyphBitmap(from, out.covered.data(), out.width, out.height, out.width, across, down, glyph);
    return out;
}

bool draw_more_letter(char16_t which, const text::LetterLike& like, text::DrawnLetter* out) {
    const stbtt_fontinfo* const from = font();
    const int glyph = from ? stbtt_FindGlyphIndex(from, which) : 0;
    int x0 = 0, y0 = 0, x1 = 0, capital = 0, advance = 0, bearing = 0;
    if (!glyph || !stbtt_GetCodepointBox(from, 'H', &x0, &y0, &x1, &capital) || capital <= 0) return false;
    const float scale = like.capital / float(capital), stem = stem_of(*from, scale * kFine), thinner = like.stem - stem;
    stbtt_GetGlyphHMetrics(from, glyph, &advance, &bearing);
    *out = {};
    out->advance = int(std::lround(float(advance) * scale + 0.3f));
    const Fine fine = fine_of(*from, glyph, scale * kFine);
    if (fine.covered.empty()) return true;
    const int wider = thinner > kMuchThinner ? int(std::lround(thinner * kFine)) : 0;
    const float brighter = wider || stem <= 0 ? 1 : std::max(1.0f, like.stem / stem);

    // Of the places within a pixel it gets the one where its lines fall best on whole pixels.
    const int top = int(std::floor(float(fine.top) / kFine)), bottom = int(std::ceil(float(fine.top + fine.height) / kFine));
    const int begins = fine.left - wider / 2, left = int(std::floor(float(begins - kFine / 2) / kFine)), right = int(std::ceil(float(begins + fine.width + wider + kFine / 2) / kFine));
    const int width = right - left, height = bottom - top;
    std::vector<uint8_t> wide(size_t(fine.width + wider) * size_t(fine.height));
    for (int y = 0; y < fine.height; ++y)
        for (int x = 0; x < fine.width; ++x)
            for (int i = 0; i <= wider; ++i) {
                uint8_t& to = wide[size_t(y * (fine.width + wider) + x + i)];
                to = std::max(to, fine.covered[size_t(y * fine.width + x)]);
            }
    float best = -1;
    for (int moved = -kFine / 2; moved <= kFine / 2; ++moved) {
        std::vector<float> pixels(size_t(width) * size_t(height));
        for (int y = 0; y < fine.height; ++y)
            for (int x = 0; x < fine.width + wider; ++x)
                pixels[size_t((fine.top + y - top * kFine) / kFine * width + (begins + moved + x - left * kFine) / kFine)] += float(wide[size_t(y * (fine.width + wider) + x)]) / 255 / (kFine * kFine);
        float sharp = -float(std::abs(moved)) * 0.001f;
        for (const float each : pixels) sharp += each * each;
        if (sharp <= best) continue;
        best = sharp;
        out->covered.clear();
        for (const float each : pixels) out->covered.push_back(uint8_t(std::lround(std::min(1.0f, each * brighter) * 255)));
    }
    out->width = width, out->height = height, out->left = left, out->top = -top;
    return true;
}

}  // namespace msr
