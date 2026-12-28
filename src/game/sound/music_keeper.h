// Which music plays: one piece at each of two places, and what waits there for its turn. docs/audio.md, "The music's keeper".
// The object at 0x0076F2C8 (0x0015454C, vtable 0x006E7D1C).
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "game/base/string_id.h"
#include "game/data/pack_files.h"
#include "game/sound/music_piece.h"
#include "game/sound/music_states.h"

namespace msr::sound {

class SoundPlayer;

class MusicKeeper {
 public:
    explicit MusicKeeper(SoundPlayer& player) : m_player(player) {}

    void read(data::Bytes file);                // system/snd/scenariomusicdefs.bmdefs, its pieces, and which are those of the fights. 0x00129034

    // A piece by its name in that file. Below 0 the seconds are the piece's own, and with `change` 0 so is that. False: no such piece. 0x001B5CB0
    bool play(const StringId& name, uint32_t importance, uint32_t way, float fade_out = -1, float fade_in = -1, uint32_t change = 0, int32_t from = 0);
    void play(size_t place, const Piece& piece, uint32_t way);   // 0x001E7F4C
    void stop(uint32_t importances, uint32_t how, float fade_out = -1);   // a bit for each; below 0 seconds: the piece's own. 0x00172CA4
    void step(float delta);                     // 0x0057B694
    void load(bool loads);                      // while a level loads only its own music (kLoading) begins, and what else is asked for waits. 0x0015435C
    bool plays(const StringId& name, uint32_t importances) const;   // one of the piece's files, and as one of those. 0x0019E478
    MusicStates& states() { return m_states; }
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
    bool m_loads = false;                       // +0x4EC
    MusicStates m_states{*this};                // in the original it is this object itself
};

}  // namespace msr::sound
