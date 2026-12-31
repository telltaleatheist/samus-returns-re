// Ours: the direction that is held on one of our pages, by the pad or the Circle Pad, as steps along it: one at once, and then more while it is held.
#pragma once
#include "game/input/input_source.h"

namespace msr {

class HeldWay {
public:
    struct Way {
        int across = 0, up = 0;                       // -1, 0, 1, and never both
    };
    // What is held as a page opens does nothing until it is let go.
    void begin() { waits_ = true, before_ = {}; }

    // The step to take now, if any.
    Way step(const game::PadSample& pad) {
        Way now{way_of(pad.held, game::kButtonRight, game::kButtonLeft, pad.x), way_of(pad.held, game::kButtonUp, game::kButtonDown, pad.y)};
        waits_ = waits_ && (now.across || now.up);
        if (waits_) now = {};
        if (now.up) now.across = 0;
        const bool is_new = now.across != before_.across || now.up != before_.up;
        before_ = now;
        if ((!now.across && !now.up) || (!is_new && --to_next_ > 0)) return {};
        to_next_ = is_new ? kFirstWait : kNextWait;
        return now;
    }

private:
    static constexpr int kPushed = 77;                // half of the way that a stick goes
    static constexpr int kFirstWait = 10, kNextWait = 3;   // steps
    static int way_of(uint32_t held, uint32_t up, uint32_t down, int stick) { return held & up || stick >= kPushed ? 1 : held & down || stick <= -kPushed ? -1 : 0; }

    bool waits_ = false;
    Way before_;
    int to_next_ = 0;
};

}  // namespace msr
