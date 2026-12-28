// Which music plays: one piece at each of two places, and what waits there for its turn. docs/audio.md, "The music's keeper".
// The object at 0x0076F2C8 (0x0015454C, vtable 0x006E7D1C).
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "game/base/string_id.h"
#include "game/data/pack_files.h"

namespace msr::sound {

class SoundPlayer;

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
    void (*when_over)(const char* file) = nullptr;   // +0x0C: when it is over or stopped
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

class MusicKeeper {
 public:
    explicit MusicKeeper(SoundPlayer& player) : m_player(player) {}

    void read(data::Bytes file);                // system/snd/scenariomusicdefs.bmdefs, its pieces. 0x00129034

    // A piece by its name in that file. Below 0 the seconds are the piece's own, and with `change` 0 so is that. False: no such piece. 0x001B5CB0
    bool play(const StringId& name, uint32_t importance, uint32_t way, float fade_out = -1, float fade_in = -1, uint32_t change = 0, int32_t from = 0);
    void play(size_t place, const Piece& piece, uint32_t way);   // 0x001E7F4C
    void stop(uint32_t importances, uint32_t how, float fade_out = -1);   // a bit for each; below 0 seconds: the piece's own. 0x00172CA4
    void step();                                // 0x0057B694
    void set_volume(float volume);              // of what plays, within half a second, and what comes. 0x0013CF08
    void enable(bool on);                       // 0x0057B8E0
    bool is_enabled() const { return m_enabled; }
    float volume_of(const StringId& file) const;   // as the pieces have it; 1 for another. 0x0057ADB4

    bool m_volume_is_kept = false;              // +0x4ED: set_volume does nothing

    struct Defined {                            // 0x2C bytes
        StringId name;                          // +0x00
        StringId file;                          // +0x04
        int32_t place = 0;                      // +0x08
        // +0x0C not kept, 8 bytes: a loop of its own
        int32_t repeats = 0;                    // +0x14
        float fade_in = 0, fade_out = 0;        // +0x18, +0x1C
        float volume = 0;                       // +0x20
        bool crosses = false;                   // +0x24
        float surroundings = 0;                 // +0x28
    };
    const std::vector<Defined>& pieces() const { return m_defined; }

 private:
    friend struct MusicKeeperLook;              // the tests'
    struct Place {
        Piece now;                              // 0x4C bytes each at +0x48. Without a file: none
        std::vector<Piece> waiting;             // a list each at +0x78, the least important first
    };

    void begin(Place& at, const Piece& piece, uint32_t way);   // 0x001B57D4
    void end(Place& at, float fade_out);        // 0x001B5A20
    void next(size_t place);                    // 0x00172A80
    static void keep_waiting(Place& at, Piece piece);   // the end of 0x001E7F4C and of 0x001E8140
    static void forget(Place& at, uint32_t importances);   // 0x001B5B3C

    SoundPlayer& m_player;
    std::array<Place, 2> m_places;              // half as many as streams of music (+0xC0)
    std::vector<Defined> m_defined;             // +0x90
    float m_volume = 1;                         // +0x40
    bool m_enabled = true;                      // +0x3B
};

}  // namespace msr::sound
