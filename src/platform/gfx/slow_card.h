// Whether the graphics card falls behind for good, so that less has to be asked of it. Only sums: what was late is told to it. docs/renderer.md, "How sharp".
#pragma once
#include <algorithm>
#include <cstdint>

namespace msr::gfx {

class SlowCard {
public:
    static constexpr uint64_t kLate = 1'000'000'000 / 30;    // a picture is late when the card is still at it after a step, in ns
    static constexpr uint64_t kPatience = 2'000'000'000;     // so long in all, less a fourth of the time in between that it wasn't: a picture shown twice is late once at most

    static constexpr uint64_t kSettles = 3'000'000'000;      // after the window was opened, resized or out of sight, nothing counts

    // Each time a picture is shown. True once it has been late for long enough, and then it begins anew. While faster programs are still being made for what is
    // drawn (own_programs.h), nothing counts.
    bool see(uint64_t now_ns, bool late, bool gets_faster = false) {
        if (gets_faster) return false;
        if (!counts_from_) counts_from_ = now_ns + kSettles;
        if (now_ns < counts_from_) return false;
        const uint64_t passed = last_ns_ && now_ns > last_ns_ ? std::min<uint64_t>(now_ns - last_ns_, 3 * kLate) : 0;   // a longer stop says nothing
        last_ns_ = now_ns;
        behind_ns_ = late ? behind_ns_ + passed : behind_ns_ - std::min(behind_ns_, passed / 4);
        if (behind_ns_ < kPatience) return false;
        behind_ns_ = 0;
        return true;
    }
    void begin_anew() { *this = {}; }

private:
    uint64_t counts_from_ = 0, last_ns_ = 0, behind_ns_ = 0;
};

}  // namespace msr::gfx
