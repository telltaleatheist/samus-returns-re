#include "upgrades/hud/words.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace msr::hud {

namespace {

// The characters that the game's font has pictures for, and the four shapes of ours (src/game/text/button_shapes.h).
enum Sign : char16_t {
    kSignR = 0x26AD, kSignL = 0x262E, kSignA, kSignB, kSignUp, kSignDown, kSignRight, kSignLeft, kSignY, kSignX, kSignStick,
    kCross = 0xE040, kCircle, kSquare, kTriangle,
};

// In heights of a capital.
constexpr float kRadius = 0.72f, kShoulder = 2.1f, kBeside = 0.1f;

// Of the letters of Europe's languages. Greek capitals have no accents.
char32_t capital(char16_t c) {
    const auto in = [c](char16_t first, char16_t last) { return c >= first && c <= last; };
    // of y with two dots, dotless i, final sigma and the Greek vowels with an accent
    static constexpr std::u16string_view kSmall = u"\u00FF\u0131\u03C2\u03AC\u03AD\u03AE\u03AF\u03CC\u03CD\u03CE", kLarge = u"\u0178I\u03A3\u0391\u0395\u0397\u0399\u039F\u03A5\u03A9";
    if (const size_t at = kSmall.find(c); at != kSmall.npos) return kLarge[at];
    if (in(u'a', u'z') || (in(0xE0, 0xFE) && c != 0xF7) || in(0x3B1, 0x3CB) || in(0x430, 0x44F)) return c - 0x20;
    if (in(0x450, 0x45F)) return c - 0x50;
    if (in(0x139, 0x148) || in(0x179, 0x17E)) return c % 2 ? c : c - 1;          // in pairs, the capital first
    if (in(0x100, 0x137) || in(0x14A, 0x177) || in(0x218, 0x21B) || in(0x48A, 0x4BF) || in(0x4D0, 0x52F) || in(0x1EA0, 0x1EFF)) return c & ~1;
    return c;
}

bool is_sign(char16_t c) { return c == kSignR || (c >= kSignL && c <= kSignStick) || (c >= kCross && c <= kTriangle); }
float width_of_sign(char16_t c) { return (c == kSignL || c == kSignR ? kShoulder : 2 * kRadius) + 2 * kBeside; }

void draw_sign(Canvas& canvas, char16_t which, float x, float y, float capital, const Tint& color, const Tint& on_sign) {
    const float radius = kRadius * capital, line = 0.17f * capital;
    const Point middle{x + width_of_sign(which) / 2 * capital, y - capital / 2};
    const auto at = [&](float across, float down) { return Point{middle.x + across * radius, middle.y + down * radius}; };
    if (which == kSignL || which == kSignR) {
        const float half = (kShoulder / 2 - kRadius) * capital;
        canvas.stroke({{middle.x - half, middle.y}, {middle.x + half, middle.y}}, 2 * radius, color, false, true);
        return canvas.letter(middle, 0.85f * capital, which == kSignL ? U'L' : U'R', on_sign);
    }
    if (which >= kSignUp && which <= kSignLeft) {
        constexpr float kArm = 0.36f;
        canvas.fill({at(-kArm, -1), at(kArm, -1), at(kArm, -kArm), at(1, -kArm), at(1, kArm), at(kArm, kArm), at(kArm, 1), at(-kArm, 1), at(-kArm, kArm), at(-1, kArm), at(-1, -kArm), at(-kArm, -kArm)}, color);
        const float across = which == kSignRight ? 1 : which == kSignLeft ? -1 : 0, down = which == kSignDown ? 1 : which == kSignUp ? -1 : 0;
        return canvas.disc(at(across * 0.62f, down * 0.62f), 0.25f * radius, on_sign);
    }
    canvas.disc(middle, radius, color);
    switch (which) {
        case kSignStick:   // not a ring, which would look like the circle
            for (const auto& [across, down] : {Point{0, -1}, {1, 0}, {0, 1}, {-1, 0}}) canvas.fill({at(0.8f * across, 0.8f * down), at(0.5f * across - 0.3f * down, 0.5f * down + 0.3f * across), at(0.5f * across + 0.3f * down, 0.5f * down - 0.3f * across)}, on_sign);
            return;
        case kCross: return canvas.stroke({at(-0.42f, -0.42f), at(0.42f, 0.42f)}, line, on_sign, false, true), canvas.stroke({at(-0.42f, 0.42f), at(0.42f, -0.42f)}, line, on_sign, false, true);
        case kCircle: return canvas.ring(middle, 0.5f * radius, line, on_sign);
        case kSquare: return canvas.stroke({at(-0.42f, -0.42f), at(0.42f, -0.42f), at(0.42f, 0.42f), at(-0.42f, 0.42f)}, line, on_sign, true);
        case kTriangle: return canvas.stroke({at(0, -0.58f), at(0.54f, 0.36f), at(-0.54f, 0.36f)}, line, on_sign, true);
        default: return canvas.letter(middle, 0.9f * capital, which == kSignA ? U'A' : which == kSignB ? U'B' : which == kSignX ? U'X' : U'Y', on_sign);
    }
}

// The letters between two signs are one piece.
float go_along(std::u16string_view line, float x, float capital, const auto& sign, const auto& letters) {
    for (size_t i = 0; i < line.size();) {
        if (is_sign(line[i])) {
            sign(line[i], x);
            x += width_of_sign(line[i++]) * capital;
            continue;
        }
        std::u32string piece;
        for (; i < line.size() && !is_sign(line[i]); ++i) piece += char32_t(line[i]);
        x = letters(piece, x);
    }
    return x;
}

}  // namespace

bool can_write(const Letters& letters, std::u16string_view line) {
    return std::ranges::all_of(line, [&](char16_t c) { return is_sign(c) || letters.has(c); });
}

float write_line(Canvas& canvas, float x, float y, float capital, std::u16string_view line, const Tint& color, const Tint& on_sign, Weight weight) {
    return go_along(line, x, capital, [&](char16_t sign, float at) { draw_sign(canvas, sign, at, y, capital, color, on_sign); },
                    [&](const std::u32string& piece, float at) { return canvas.text(at, y, capital, piece, color, weight); });
}

float width_of_line(Canvas& canvas, float capital, std::u16string_view line, Weight weight) {
    return go_along(line, 0, capital, [](char16_t, float) {}, [&](const std::u32string& piece, float at) { return at + canvas.width_of(capital, piece, weight); });
}

std::u32string name_in_capitals(std::u16string_view name) {
    std::u32string all;
    for (size_t i = 0; i < name.size(); ++i) {
        if (const size_t end = name[i] == u'#' ? name.find(u'#', i + 1) : name.npos; end != name.npos) i = end;
        else all += capital(name[i]);
    }
    while (all.ends_with(U' ')) all.pop_back();
    return all;
}

}  // namespace msr::hud
