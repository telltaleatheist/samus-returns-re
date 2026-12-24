#include "platform/gfx/texture_decoder.h"

#include <algorithm>

namespace msr::gfx {
namespace {

uint32_t bits_per_pixel(uint8_t format) {
    switch (format) {
        case kRgba8: return 32;
        case kRgb8: return 24;
        case kGrayAlpha8: return 16;
        case kGray8:
        case kEtc1Alpha4: return 8;
        case kEtc1: return 4;
        default: return 0;
    }
}

// ETC1, after Khronos' OES_compressed_ETC1_RGB8_texture. `block` is the 64 bits the extension describes, its bit 63 first.
class Etc1Block {
public:
    explicit Etc1Block(uint64_t block) : block_(block), side_by_side_(!bits(32, 1)) {
        const bool differential = bits(33, 1) != 0;
        for (unsigned c = 0; c < 3; ++c) {
            const unsigned top = 56 - 8 * c;   // the color's byte
            if (differential) {
                const unsigned first = bits(top + 3, 5), change = bits(top, 3);
                const unsigned second = (first + change - (change >= 4 ? 8 : 0)) & 31;   // out of range has no meaning in the extension
                base_[0][c] = widen5(first);
                base_[1][c] = widen5(second);
            } else {
                base_[0][c] = int(bits(top + 4, 4) * 17);
                base_[1][c] = int(bits(top, 4) * 17);
            }
        }
    }

    void pixel(unsigned x, unsigned y, uint8_t* rgba) const {
        static constexpr int kChanges[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
        const unsigned half = (side_by_side_ ? x : y) >= 2, at = x * 4 + y;
        const int size = kChanges[bits(half ? 34 : 37, 3)][bits(at, 1)];
        const int change = bits(at + 16, 1) ? -size : size;
        for (int c = 0; c < 3; ++c)
            rgba[c] = uint8_t(std::clamp(base_[half][c] + change, 0, 255));
        rgba[3] = 255;
    }

private:
    unsigned bits(unsigned lowest, unsigned count) const { return unsigned(block_ >> lowest) & ((1u << count) - 1); }
    static int widen5(unsigned v) { return int(v << 3 | v >> 2); }

    uint64_t block_;
    bool side_by_side_;
    int base_[2][3];
};

// Where a pixel of a tile is among its 64: the bits of x and y in turns, x's lowest first.
constexpr unsigned place_in_tile(unsigned x, unsigned y) {
    unsigned at = 0;
    for (unsigned bit = 0; bit < 3; ++bit)
        at |= (x >> bit & 1) << 2 * bit | (y >> bit & 1) << (2 * bit + 1);
    return at;
}

// 64 bits, the lowest byte first.
uint64_t number_at(const uint8_t* from) {
    uint64_t number = 0;
    for (int i = 7; i >= 0; --i)
        number = number << 8 | from[i];
    return number;
}

void read_pixel(uint8_t format, const uint8_t* tile, unsigned x, unsigned y, uint8_t* rgba) {
    if (format == kEtc1 || format == kEtc1Alpha4) {   // four blocks of 4 by 4
        const bool alpha = format == kEtc1Alpha4;     // 4 bits for each pixel, down the columns, before the block's colors
        const uint8_t* const from = tile + (alpha ? 16 : 8) * ((y / 4) * 2 + x / 4);
        Etc1Block(number_at(from + (alpha ? 8 : 0))).pixel(x % 4, y % 4, rgba);
        if (alpha)
            rgba[3] = uint8_t((number_at(from) >> 4 * (x % 4 * 4 + y % 4) & 15) * 17);
        return;
    }
    const uint8_t* const from = tile + place_in_tile(x, y) * bits_per_pixel(format) / 8;
    if (format == kRgba8) {   // the last byte is red
        for (int c = 0; c < 4; ++c)
            rgba[c] = from[3 - c];
    } else if (format == kRgb8) {
        for (int c = 0; c < 3; ++c)
            rgba[c] = from[2 - c];
        rgba[3] = 255;
    } else {
        const bool alpha = format == kGrayAlpha8;   // alpha, then gray
        rgba[0] = rgba[1] = rgba[2] = from[alpha ? 1 : 0];
        rgba[3] = alpha ? from[0] : 255;
    }
}

}  // namespace

bool can_decode(uint8_t format, uint32_t width, uint32_t height) {
    return bits_per_pixel(format) && width && height && width % 8 == 0 && height % 8 == 0;
}

uint32_t texture_bytes(uint8_t format, uint32_t width, uint32_t height) {
    return can_decode(format, width, height) ? width * height / 8 * bits_per_pixel(format) : 0;
}

std::vector<uint8_t> decode_texture(uint8_t format, uint32_t width, uint32_t height, const uint8_t* texels) {
    if (!can_decode(format, width, height))
        return {};
    std::vector<uint8_t> out(size_t(width) * height * 4);
    const size_t tile_bytes = 8 * bits_per_pixel(format);
    for (uint32_t y = 0; y < height; ++y)
        for (uint32_t x = 0; x < width; ++x)
            read_pixel(format, texels + (y / 8 * (width / 8) + x / 8) * tile_bytes, x % 8, y % 8, &out[(size_t(y) * width + x) * 4]);
    return out;
}

}  // namespace msr::gfx
