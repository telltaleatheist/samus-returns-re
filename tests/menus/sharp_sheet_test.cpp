// The finer letters, from a made-up sheet: each is where the coarse one was and as large, its lines as thick, and what Jura hasn't got stays as it was. Without a graphics card and without the game's files.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "upgrades/sharp_sheet.h"

using namespace msr;

namespace {

int failures = 0;
void check(bool good, const std::string& what) {
    if (!good && ++failures < 20) std::printf("WRONG: %s\n", what.c_str());
}

constexpr int kWidth = 128, kHeight = 64;
struct Ink {
    int x0, y0, x1, y1;   // on the sheet
};
struct Made {
    SheetLetter letter;
    Ink ink;
};

LetterSheet sheet;
std::vector<Made> made;
int across = 0, down = 0;

void fill(const Ink& ink) {
    for (int y = ink.y0; y < ink.y1; ++y)
        for (int x = ink.x0; x < ink.x1; ++x) std::fill_n(&sheet.rgba[size_t((y * kWidth + x) * 4)], 4, uint8_t(255));
}
// A letter as a block of that size, one pixel from its place's edges.
SheetLetter& add(char16_t which, int width, int height) {
    if (across + width + 2 > kWidth) across = 0, down += 20;
    const Ink ink{across + 1, down + 1, across + 1 + width, down + 1 + height};
    fill(ink);
    made.push_back({{which, across, down, width + 2, height + 2}, ink});
    across += width + 2;
    return made.back().letter;
}

const Made& find(char16_t which) { return *std::ranges::find(made, which, [](const Made& each) { return each.letter.which; }); }

struct Fine {
    std::vector<uint8_t> rgba;
    int times;
    const uint8_t* at(int x, int y) const { return &rgba[(size_t(y) * size_t(kWidth * times) + size_t(x)) * 4]; }
    // At that part of the letter, 0 to 1 across and down.
    const uint8_t* in(char16_t which, float right, float below) const {
        const Ink& its = find(which).ink;
        return at(int((float(its.x0) + right * float(its.x1 - its.x0)) * float(times)), int((float(its.y0) + below * float(its.y1 - its.y0)) * float(times)));
    }
    bool is_seen(char16_t which, float right, float below) const { return in(which, right, below)[3] > 127; }
};
Fine draw(int times) { return {draw_sharp_sheet(sheet, times), times}; }

void where_they_were(const Fine& fine) {
    for (const Made& each : made) {
        int x0 = 1 << 20, y0 = 1 << 20, x1 = -1, y1 = -1;
        for (int y = each.letter.y * fine.times; y < (each.letter.y + each.letter.height) * fine.times; ++y)
            for (int x = each.letter.x * fine.times; x < (each.letter.x + each.letter.width) * fine.times; ++x)
                if (fine.at(x, y)[3] > 127) x0 = std::min(x0, x), x1 = std::max(x1, x + 1), y0 = std::min(y0, y), y1 = std::max(y1, y + 1);
        const auto near = [&](int a, int coarse) { return std::abs(a - coarse * fine.times) <= 1 + fine.times / 5; };
        check(near(x0, each.ink.x0) && near(x1, each.ink.x1) && near(y0, each.ink.y0) && near(y1, each.ink.y1),
              "letter " + std::to_string(int(each.letter.which)) + " at " + std::to_string(fine.times) + ": " + std::to_string(x0) + " " + std::to_string(y0) + " " + std::to_string(x1) + " " + std::to_string(y1));
    }
}

}  // namespace

int main() {
    sheet.width = kWidth, sheet.height = kHeight, sheet.rgba.assign(size_t(kWidth * kHeight * 4), 0);
    add(u'H', 9, 11);
    {   // the only one whose lines are looked at: two that are two pixels thick, and one between them
        const Ink its = made[0].ink;
        for (int y = its.y0; y < its.y1; ++y)
            for (int x = its.x0 + 2; x < its.x1 - 2; ++x)
                if (y < its.y0 + 5 || y > its.y0 + 6) std::fill_n(&sheet.rgba[size_t((y * kWidth + x) * 4)], 4, uint8_t(0));
    }
    for (const char16_t each : std::u16string(u"AWOM0")) add(each, each == u'W' ? 11 : 9, 11);
    for (const char16_t each : std::u16string(u"wex")) add(each, each == u'w' ? 11 : 8, 8);
    add(u'l', 2, 11);
    add(u'.', 2, 2);
    add(0x262F, 15, 15);      // the button A
    add(0x2637, 15, 15);      // the Circle Pad: a plate alone
    add(0xE9, 8, 11);         // e with an accent: the pixel between them is empty
    {
        const Ink its = made.back().ink;
        for (int x = its.x0; x < its.x1; ++x) std::fill_n(&sheet.rgba[size_t(((its.y0 + 2) * kWidth + x) * 4)], 4, uint8_t(0));
    }
    add(0x4E00, 7, 7);        // Jura hasn't got it
    add(0xE6, 1, 1);          // a dot for a letter that the font lacks
    const Ink alone{100, 50, 103, 53};   // no letter's
    fill(alone);
    sheet.fonts.emplace_back();
    for (const Made& each : made) sheet.fonts[0].push_back(each.letter);

    check(sharp_sheet_sizes(1) == 1 && sharp_sheet_sizes(2) == 2 && sharp_sheet_sizes(3) == 2 && sharp_sheet_sizes(4) == 3 && sharp_sheet_sizes(9) == 4, "the smallest size is about the 3DS's own");
    for (const int times : {2, 3, 5, 9}) {
        for (const bool like_games : {false, true}) {
            g_letters_like_games = like_games;
            where_they_were(draw(times));
        }
        const Fine fine = draw(times);
        size_t bytes = 0;
        for (int i = 0; i < sharp_sheet_sizes(times); ++i) bytes += size_t(kWidth * times >> i) * size_t(kHeight * times >> i) * 4;
        check(fine.rgba.size() == bytes, "all sizes are there");
        int thick = 0;
        const Ink h = find(u'H').ink;
        for (int x = h.x0 * times; x < (h.x0 + 4) * times; ++x) thick += fine.at(x, (h.y0 + 2) * times)[3] > 127;
        check(std::abs(thick - 2 * times) <= 1, "the H's lines are as thick: " + std::to_string(thick) + " at " + std::to_string(times));
        bool is_same = true;
        for (const Ink& its : {alone, find(0x4E00).ink, find(0xE6).ink})
            for (int y = (its.y0 - 1) * times; y < (its.y1 + 1) * times; ++y)
                for (int x = (its.x0 - 1) * times; x < (its.x1 + 1) * times; ++x) is_same &= std::equal(fine.at(x, y), fine.at(x, y) + 4, &sheet.rgba[size_t((y / times * kWidth + x / times) * 4)]);
        check(is_same, "what Jura hasn't got, a dot for a letter, and what is no letter stay as they were");
        const int wide = kWidth * times;
        const uint8_t* const half = fine.rgba.data() + size_t(wide) * size_t(kHeight * times) * 4;
        bool is_mean = true;
        for (int y = 0; y < kHeight * times / 2; ++y)
            for (int x = 0; x < wide / 2; ++x) {
                const int four = fine.at(2 * x, 2 * y)[3] + fine.at(2 * x + 1, 2 * y)[3] + fine.at(2 * x, 2 * y + 1)[3] + fine.at(2 * x + 1, 2 * y + 1)[3];
                is_mean &= std::abs(half[(size_t(y) * size_t(wide / 2) + size_t(x)) * 4 + 3] * 4 - four) <= 4;
            }
        check(is_mean, "the next size is the mean of four pixels");
    }

    Fine fine = draw(9);
    check(fine.is_seen(u'A', 0.5f, 0.05f) && fine.is_seen(u'A', 0.05f, 0.5f) && fine.is_seen(u'A', 0.95f, 0.5f) && !fine.is_seen(u'A', 0.01f, 0.01f) && !fine.is_seen(u'A', 0.5f, 0.3f) && !fine.is_seen(u'A', 0.5f, 0.9f), "the A is flat above, with round corners");
    for (const char16_t each : {u'w', u'W'})
        check(fine.is_seen(each, 0.25f, 0.95f) && fine.is_seen(each, 0.75f, 0.95f) && fine.is_seen(each, 0.5f, 0.05f) && fine.is_seen(each, 0.05f, 0.05f) && !fine.is_seen(each, 0.01f, 0.99f) && !fine.is_seen(each, 0.28f, 0.3f), "the w stands on two round feet");
    g_letters_like_games = false;
    fine = draw(9);
    check(!fine.is_seen(u'A', 0.05f, 0.5f) && !fine.is_seen(u'w', 0.5f, 0.97f) && !fine.is_seen(u'A', 0.2f, 0.05f), "or they are Jura's");
    check(!fine.is_seen(u'0', 0.5f, 0.5f) && !fine.is_seen(u'O', 0.5f, 0.5f), "nothing is in the middle of a 0");
    check(fine.in(u'O', 0.5f, 0.5f)[0] == 255, "what is around a letter is white too, so that its edges don't darken");
    bool has_sign = false;
    for (int i = 4; i <= 16; ++i) has_sign |= fine.in(0x262F, 0.5f, float(i) / 20)[0] < 110;
    const uint8_t *const plate = fine.in(0x262F, 0.5f, 0.1f), *const empty = fine.in(0x2637, 0.5f, 0.5f);
    check(has_sign && plate[3] == 255 && plate[0] == 255 && empty[3] == 255 && empty[0] > 240, "a button is a light plate with its letter in gray");
    check(!fine.is_seen(0xE9, 0.5f, 2.5f / 11) && fine.is_seen(0xE9, 0.5f, 3.4f / 11), "an accent is above its letter and apart from it");

    const std::atomic<bool> stop = true;
    check(draw_sharp_sheet(sheet, 9, &stop).empty(), "it can be stopped");
    if (!failures) std::printf("all as it should be\n");
    return failures != 0;
}
