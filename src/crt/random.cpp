#include "crt/random.h"

namespace msr::crt {
namespace {

constexpr int kWords = 55;

struct Generator {
    uint32_t words[kWords] = {};   // 0x007CC11C
    int from = 0;                  // 0x007CC1F8, a pointer in the original
    int to = 0;                    // 0x007CC1FC, the same

    constexpr explicit Generator(uint32_t seed) { fill(seed); }

    constexpr void fill(uint32_t seed) {
        from = 31;
        to = 0;
        for (int i = kWords - 1; i >= 0; --i) {
            words[i] = (seed >> 16) + seed;
            seed = seed * 0x00010DCDu + 0x66D619E1u;
        }
    }
};

// Already filled when the program starts, whatever the order of static constructors.
constinit Generator generator(1);

}  // namespace

// @ 0x00103580
int32_t random() {
    Generator& g = generator;
    const uint32_t sum = g.words[g.to] += g.words[g.from];
    ++g.from;
    ++g.to;
    if (g.from == kWords)
        g.from = 0;
    if (g.to == kWords)
        g.to = 0;
    return static_cast<int32_t>(sum & 0x7FFFFFFFu);
}

// @ 0x00101000
void seed_random(uint32_t seed) { generator.fill(seed); }

}  // namespace msr::crt
