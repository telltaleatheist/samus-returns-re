// The texture decoder on made-up textures, against values worked out by hand from the formats' descriptions; and a picture saved to a file.
#include "platform/gfx/texture_decoder.h"

#include <SDL3/SDL.h>

#include <filesystem>

#include "check.h"
#include "platform/gfx/graphics_card.h"

using namespace msr::gfx;

namespace {

// The order of a tile's pixels in memory, written out: row by row, where each one is.
constexpr int kOrder[8][8] = {{0, 1, 4, 5, 16, 17, 20, 21},     {2, 3, 6, 7, 18, 19, 22, 23},     {8, 9, 12, 13, 24, 25, 28, 29},
                              {10, 11, 14, 15, 26, 27, 30, 31}, {32, 33, 36, 37, 48, 49, 52, 53}, {34, 35, 38, 39, 50, 51, 54, 55},
                              {40, 41, 44, 45, 56, 57, 60, 61}, {42, 43, 46, 47, 58, 59, 62, 63}};

void expect(const char* what, const std::vector<uint8_t>& got, size_t pixel, Color wanted) {
    for (size_t c = 0; c < 4; ++c)
        if (got.size() <= pixel * 4 + c || got[pixel * 4 + c] != wanted[c]) {
            std::printf("%s, pixel %zu, part %zu: %d, not %d\n", what, pixel, c, got.size() > pixel * 4 + c ? got[pixel * 4 + c] : -1, wanted[c]);
            ++failures;
        }
}

// 16 by 24, so that tiles run right before they run down. A pixel's bytes are made from its place in memory.
void plain_formats() {
    const struct {
        uint8_t format;
        int bytes;
        Color (*color)(const uint8_t*);
    } kinds[] = {{kRgba8, 4, [](const uint8_t* p) { return Color{p[3], p[2], p[1], p[0]}; }},
                 {kRgb8, 3, [](const uint8_t* p) { return Color{p[2], p[1], p[0], 255}; }},
                 {kGrayAlpha8, 2, [](const uint8_t* p) { return Color{p[1], p[1], p[1], p[0]}; }},
                 {kGray8, 1, [](const uint8_t* p) { return Color{p[0], p[0], p[0], 255}; }}};
    for (const auto& kind : kinds) {
        std::vector<uint8_t> memory(size_t(16 * 24 * kind.bytes));
        for (size_t i = 0; i < memory.size(); ++i)
            memory[i] = uint8_t(i * 7 + i / 256 * 13);
        same("bytes", texture_bytes(kind.format, 16, 24), (long long)memory.size());
        const auto got = decode_texture(kind.format, 16, 24, memory.data());
        for (int y = 0; y < 24; ++y)
            for (int x = 0; x < 16; ++x) {
                const int at = ((y / 8) * 2 + x / 8) * 64 + kOrder[y % 8][x % 8];
                expect("a plain format", got, size_t(y * 16 + x), kind.color(&memory[size_t(at * kind.bytes)]));
            }
    }
}

void put(std::vector<uint8_t>& memory, uint64_t block) {
    for (int i = 0; i < 8; ++i)
        memory.push_back(uint8_t(block >> 8 * i));
}

void etc1() {
    std::vector<uint8_t> memory;
    // Two colors of 4 bits each, FF8800 and 1144CC, side by side; changes from the first table (2, 8) and the last (47, 183). The first four pixels of
    // each half's left column take the four changes in turn.
    put(memory, 0xF1840C1C'0C0C0A0A);
    // 5 bits and a difference, one above the other: 10, 31, 0 and 3, 4 less, 3 more. Tables (9, 29) and (5, 17), all the small change up.
    put(memory, 0x55FC0347'00000000);
    // White with nothing but the largest change down; and black, the same.
    put(memory, 0xFFFFFFFC'FFFFFFFF);
    put(memory, 0x000000FC'FFFFFFFF);
    const auto got = decode_texture(kEtc1, 8, 8, memory.data());
    same("ETC1's bytes", texture_bytes(kEtc1, 8, 8), 32);
    const Color left[4] = {{255, 138, 2, 255}, {255, 144, 8, 255}, {253, 134, 0, 255}, {247, 128, 0, 255}};
    const Color right[4] = {{64, 115, 251, 255}, {200, 251, 255, 255}, {0, 21, 157, 255}, {0, 0, 21, 255}};
    for (size_t y = 0; y < 4; ++y) {
        expect("ETC1, left", got, y * 8, left[y]);
        expect("ETC1, left, unchanged column", got, y * 8 + 1, left[0]);
        expect("ETC1, right", got, y * 8 + 2, right[y]);
        expect("ETC1, right, unchanged column", got, y * 8 + 3, right[0]);
        for (size_t x = 4; x < 8; ++x)
            expect("ETC1, differences", got, y * 8 + x, y < 2 ? Color{91, 255, 9, 255} : Color{62, 227, 29, 255});
        expect("ETC1, white", got, (y + 4) * 8, {72, 72, 72, 255});
        expect("ETC1, black", got, (y + 4) * 8 + 7, {0, 0, 0, 255});
    }
}

// ETC1's first block, with a different alpha for each of its pixels; the block beside it has them the other way around.
void etc1_with_alpha() {
    std::vector<uint8_t> memory, colors;
    for (int i = 0; i < 4; ++i) {
        put(colors, 0xF1840C1C'0C0C0A0A);
        put(memory, i % 2 ? 0x01234567'89ABCDEF : 0xFEDCBA98'76543210);
        put(memory, 0xF1840C1C'0C0C0A0A);
    }
    same("ETC1's bytes with alpha", texture_bytes(kEtc1Alpha4, 8, 8), 64);
    const auto got = decode_texture(kEtc1Alpha4, 8, 8, memory.data()), plain = decode_texture(kEtc1, 8, 8, colors.data());
    for (size_t y = 0; y < 8; ++y)
        for (size_t x = 0; x < 8; ++x) {
            const size_t at = y * 8 + x, place = x % 4 * 4 + y % 4;
            expect("ETC1 with alpha", got, at, {plain[at * 4], plain[at * 4 + 1], plain[at * 4 + 2], uint8_t((x < 4 ? place : 15 - place) * 17)});
        }
}

void refused() {
    const uint8_t nothing[64] = {};
    CHECK(!can_decode(kRgba8, 12, 8) && !can_decode(kRgba8, 8, 0) && !can_decode(2, 8, 8) && !can_decode(14, 8, 8) && !can_decode(200, 8, 8));
    CHECK(decode_texture(2, 8, 8, nothing).empty() && texture_bytes(2, 8, 8) == 0);
}

// The colors stay, and the alpha that the draws left goes: a screen doesn't look at it.
void saved_picture() {
    const std::string path = (std::filesystem::temp_directory_path() / ("msr_picture_" + std::to_string(SDL_GetTicksNS()) + ".png")).string();
    const Image picture{2, 1, {10, 20, 30, 0, 200, 100, 50, 128}};
    CHECK(picture.save_png(path));
    SDL_Surface* const file = SDL_LoadPNG(path.c_str());
    CHECK(file);
    std::filesystem::remove(path);
    if (!file) return;
    const uint8_t wanted[2][4] = {{10, 20, 30, 255}, {200, 100, 50, 255}};
    for (int x = 0; x < 2; ++x) {
        uint8_t got[4] = {};
        CHECK(SDL_ReadSurfacePixel(file, x, 0, &got[0], &got[1], &got[2], &got[3]));
        for (int c = 0; c < 4; ++c) same("a saved picture", got[c], wanted[x][c]);
    }
    SDL_DestroySurface(file);
}

}  // namespace

int main() {
    plain_formats();
    etc1();
    etc1_with_alpha();
    refused();
    saved_picture();
    return finish("six formats");
}
