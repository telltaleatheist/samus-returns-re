// sha1_hex against digests from Python's hashlib, at the lengths where the last block's padding changes shape.
//   ninja -C build sha1_test && build/sha1_test
#include <cstdio>
#include <vector>

#include "platform/fs/sha1.h"

struct Case {
    size_t length;         // that many letters a
    const char* digest;
};
constexpr Case kCases[] = {
    {0, "da39a3ee5e6b4b0d3255bfef95601890afd80709"},
    {1, "86f7e437faa5a7fce15d1ddcb9eaeaea377667b8"},
    {55, "c1c8bbdc22796e28c0e15163d20899b65621d65a"},
    {56, "c2db330f6083854c99d4b5bfb6e8f29f201be699"},
    {63, "03f09f5b158a7a8cdad920bddc29b81c18a551f5"},
    {64, "0098ba824b5c16427bd7a1122a5a442a25ec644d"},
    {119, "ee971065aaa017e0632a8ca6c77bb3bf8b1dfc56"},
    {120, "f34c1488385346a55709ba056ddd08280dd4c6d6"},
    {1000, "291e9a6c66994949b57ba5e650361e98fc36b1ba"},
};

int main() {
    int failed = 0;
    for (const Case& c : kCases) {
        const std::vector<uint8_t> data(c.length, 'a');
        const std::string got = msr::sha1_hex(data.data(), data.size());
        if (got != c.digest) {
            std::printf("FAIL: %zu bytes: %s, not %s\n", c.length, got.c_str(), c.digest);
            ++failed;
        }
    }
    std::printf("%zu cases, %d failed\n", std::size(kCases), failed);
    return failed != 0;
}
