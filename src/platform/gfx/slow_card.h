// Whether the graphics card falls behind for good, so that less has to be asked of it, or has so much time to spare that it can be asked for more. Only sums: what was late,
// and how long it took, is told to them. docs/renderer.md, "How sharp".
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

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

// How many times as fine as now the game could be drawn. The card's time is taken to grow as the number of pixels does, which is more than it does.
class SpareTime {
public:
    static constexpr uint64_t kRoom = SlowCard::kLate / 3;   // what a picture may take of the card at the finer size, in ns
    static constexpr int kPictures = 60, kOver = 6;          // so many are timed, and so many of them may take longer
    static constexpr uint64_t kFirstRest = 10'000'000'000;   // after that it isn't asked again for so long, and twice as long each time

    // What a picture may take at `times` for one that is `finer` to fit.
    static constexpr uint64_t allowed(int times, int finer) { return kRoom * uint64_t(times * times) / uint64_t(finer * finer); }

    // Whether the next picture is to be timed.
    bool wants(uint64_t now_ns) {
        if (!counts_from_) counts_from_ = now_ns + SlowCard::kSettles;
        return now_ns >= counts_from_;
    }
    // How long it took; allowed(times, times + 1) or more: too long for any. The size that fits, `most` at most, once enough are timed, else `times`.
    int see(uint64_t now_ns, uint64_t took_ns, int times, int most) {
        took_.push_back(took_ns);
        const bool is_over = std::count_if(took_.begin(), took_.end(), [&](uint64_t t) { return t > allowed(times, times + 1); }) > kOver;
        if (!is_over && int(took_.size()) < kPictures) return times;
        int fits = times;
        if (!is_over) {
            std::sort(took_.begin(), took_.end());
            const uint64_t usual = took_[size_t(kPictures - 1 - kOver)];
            while (fits < most && usual <= allowed(times, fits + 1)) ++fits;
        }
        took_.clear();
        if (fits > times) {
            counts_from_ = 0;
        } else {
            counts_from_ = now_ns + rest_;
            rest_ *= 2;
        }
        return fits;
    }
    // The window is another: what was timed says nothing.
    void begin_anew() { took_.clear(), counts_from_ = 0; }

private:
    std::vector<uint64_t> took_;
    uint64_t counts_from_ = 0, rest_ = kFirstRest;
};

}  // namespace msr::gfx
