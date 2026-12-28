// A piece of music as it is asked for: how much it matters, how it comes and goes. docs/audio.md, "The music's keeper".
#pragma once
#include <cstdint>
#include <functional>

#include "game/base/string_id.h"

namespace msr::sound {

// The higher, the more it matters. The names are the scripts' (0x00224FAC).
enum Importance : uint32_t { kLowest = 2, kEnvironment = 3, kTrigger = 4, kNormal = 5, kEvent = 6, kState = 7, kScript = 8, kLoading = 9 };
constexpr uint32_t kAllMusic = 0x3FF;           // a bit for each

// How a piece comes, as bits.
enum MusicWay : uint32_t {
    kInstead = 0x02,                            // also of one that matters more
    kClearsWaiting = 0x04,                      // nobody waits any more
    kForgets = 0x10,                            // the one that plays doesn't wait for its turn again
    kResumes = 0x20,                            // it does, and goes on then where it was; also when both matter the same
    kNeverHeld = 0x40,                          // while the music is held it plays all the same
    kFromLoop = 0x80,                           // from where its loop begins
};
// How music is stopped, as bits.
enum MusicStop : uint32_t { kThenNext = 0x02, kStopClears = 0x04, kNorWaiting = 0x08 };   // what waits plays; nobody waits; nor does what is stopped

struct Piece {                                  // 0x4C bytes
    // +0x00 not kept, 8 bytes: a loop of its own, which the streams don't look at
    int32_t repeats = 0;                        // +0x08
    std::function<void(const char* file)> when_over;   // +0x0C: when it is over or stopped
    StringId file;                              // +0x10
    uint32_t importance = 1;                    // +0x24
    float volume = 1;                           // +0x28
    float fade_out = 0;                         // +0x2C: seconds, of what plays before it, for which it waits
    float fade_in = 0;                          // +0x30
    uint32_t change = 1;                        // +0x34. 2: it doesn't wait
    // +0x38 not kept, 1 byte: always 0
    int32_t from = 0;                           // +0x3C: the sample it begins at
    // +0x40 not kept, 4 bytes: the same, of the other side
    float surroundings = 1;                     // +0x44: how loud a level's surroundings are under it
    bool follows_volume = true;                 // +0x48: the music's volume counts for it
};

}  // namespace msr::sound
