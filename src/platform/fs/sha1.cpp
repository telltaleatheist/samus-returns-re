#include "platform/fs/sha1.h"

#include <array>
#include <bit>

namespace msr {
namespace {

using State = std::array<uint32_t, 5>;

void add_block(State& state, const uint8_t* block) {
    std::array<uint32_t, 80> w;
    for (size_t i = 0; i < 16; ++i)
        w[i] = uint32_t{block[i * 4]} << 24 | uint32_t{block[i * 4 + 1]} << 16 | uint32_t{block[i * 4 + 2]} << 8 | block[i * 4 + 3];
    for (size_t i = 16; i < 80; ++i)
        w[i] = std::rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    auto [a, b, c, d, e] = state;
    for (size_t i = 0; i < 80; ++i) {
        uint32_t f, k;
        if (i < 20)
            f = (b & c) | (~b & d), k = 0x5A827999;
        else if (i < 40)
            f = b ^ c ^ d, k = 0x6ED9EBA1;
        else if (i < 60)
            f = (b & c) | (b & d) | (c & d), k = 0x8F1BBCDC;
        else
            f = b ^ c ^ d, k = 0xCA62C1D6;
        const uint32_t next = std::rotl(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = std::rotl(b, 30);
        b = a;
        a = next;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

}  // namespace

std::string sha1_hex(const uint8_t* data, size_t size) {
    State state = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    size_t at = 0;
    for (; size - at >= 64; at += 64)
        add_block(state, data + at);
    // The rest, a 1 bit, zeros, and the length in bits as a 64-bit big-endian number.
    std::array<uint8_t, 128> tail{};
    size_t used = 0;
    while (at < size)
        tail[used++] = data[at++];
    tail[used++] = 0x80;
    const size_t end = used <= 56 ? 64 : 128;
    const uint64_t bits = uint64_t{size} * 8;
    for (size_t i = 0; i < 8; ++i)
        tail[end - 1 - i] = static_cast<uint8_t>(bits >> (8 * i));
    for (size_t i = 0; i < end; i += 64)
        add_block(state, tail.data() + i);

    std::string hex;
    for (const uint32_t word : state)
        for (int shift = 28; shift >= 0; shift -= 4)
            hex += "0123456789abcdef"[word >> shift & 15];
    return hex;
}

}  // namespace msr
