// What goes on, which chooses the music of fights: a machine for the game's mode, and in play one for calm, a fight and a boss's death.
// docs/audio.md, "What goes on". In the original both are parts of the music's keeper.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

#include "game/base/string_id.h"
#include "game/sound/music_piece.h"

namespace msr::data { class FileReader; }

namespace msr::sound {

class MusicKeeper;

enum class MusicMode : uint32_t { kNoMusic = 1, kMainMenu = 2, kInGame = 3, kInGameMenu = 4, kMapMenu = 5, kCredits = 6, kNone = 7 };
enum class MusicState : uint32_t { kNothing = 0, kRelax = 1, kDeath = 2, kCombat = 3, kNone = 4 };   // the names are the scripts'; the death is a boss's

// Whom Samus fights, and where.
struct Fight {
    StringId boss;                              // +0x17F8 of the game: the kind; empty: nobody
    StringId group;                             // +0x17F4: the group that made it
    StringId level;                             // +0x0C of the level
    bool is_her_end = false;                    // +0x68 of the mode INGAME
};

class MusicStates {
 public:
    explicit MusicStates(MusicKeeper& keeper) : m_keeper(keeper) {}
    MusicStates(const MusicStates&) = delete;
    MusicStates& operator=(const MusicStates&) = delete;

    void read(data::FileReader& from);          // the second half of 0x00129034
    void set_mode(MusicMode mode);              // the end of 0x0057AEF4, 0x00159934
    void begin_level();                         // 0x001544DC
    // In so many seconds of play, unless something else is asked for before. Only in play, or `always`. 0x0057A988, 0x00172EA8
    void ask(MusicState state, float in, bool always = false);
    void step(float delta);                     // 0x006A9EFC

    MusicState state() const { return m_state; }
    MusicMode mode() const { return m_mode; }

    bool m_is_kept = false;                     // +0x44: what is asked for is refused, as after a boss's death
    std::function<Fight()> fight = [] { return Fight(); };   // ours alone: whom she fights, as the game says

    struct OfFight {                            // 0x50 bytes
        MusicState state = MusicState::kNothing;   // +0x00
        StringId boss;                          // +0x04
        StringId group;                         // +0x08, or "default"
        StringId level;                         // +0x0C, or "default"
        int32_t place = 0;                      // +0x10
        StringId file;                          // +0x14, empty: no music for that
        float fade_in = 0, fade_out = 0;        // +0x18, +0x1C
        float volume = 0;                       // +0x20
        // +0x24 not kept, 8 bytes: a loop of its own
        int32_t repeats = 0;                    // +0x2C
        bool crosses = false;                   // +0x30
        float surroundings = 0;                 // +0x34
        std::vector<std::pair<MusicState, float>> fades;   // +0x38: how fast it goes when that follows
    };
    const std::vector<OfFight>& pieces() const { return m_pieces; }

 private:
    friend struct MusicStatesLook;              // the tests'

    void change_mode();                         // 0x00159934
    void change_state();                        // 0x0017CE24
    void step_play(float delta);                // 0x0057BE7C, with 0x006AA078
    void enter(MusicState state);               // 0x0057C414, 0x0057C400, 0x0057C5D8
    void leave(MusicState state, MusicState next);   // 0x0057C184, 0x0057C520
    void begin_fight(MusicState state);         // 0x0057C028
    void is_over(MusicState state);             // 0x0057C368, 0x0057C478
    std::array<const OfFight*, 2> find(MusicState state) const;   // for each place, or null. 0x005DFF10

    MusicKeeper& m_keeper;
    std::vector<OfFight> m_pieces;              // +0xA8

    MusicMode m_mode = MusicMode::kNoMusic;     // +0x08
    MusicMode m_next_mode = MusicMode::kNone;   // +0x34
    bool m_steps = false;                       // +0x38, so the next one waits

    // Of the mode INGAME, at +0xDC.
    MusicState m_state = MusicState::kRelax;    // +0x14
    MusicState m_next_state = MusicState::kNone;   // +0x40, for the next step
    MusicState m_state_before = MusicState::kNothing;   // +0x3B8, as play was left
    MusicState m_asked = MusicState::kNothing;  // +0x3C0, until another state comes
    float m_in = -1, m_waited = -1;             // +0x3C4, +0x3C8

    // Of the state that is there.
    bool m_plays = false;                       // +0x0C
    std::vector<std::pair<MusicState, float>> m_fades;   // +0x10, of the piece at the first place
};

}  // namespace msr::sound
