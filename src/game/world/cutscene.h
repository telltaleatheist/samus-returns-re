// The game's cutscenes. Nothing plays one yet: each is passed over at once, as the original does with one that the player skips, so that its scripts are called and the player can go on.
// docs/cutscenes.md
#pragma once
#include <functional>

#include "game/base/list.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/data/pack_files.h"

namespace msr::game {

// What a take says before its scene: a cutscene is one or more, each a file (.bmscu) that names the next.
struct Take {
    // False, and nothing changed, for what isn't such a file. The beginning of 0x001761BC.
    bool read(data::Bytes file);

    String m_name;                                   // +0x190, the file
    String m_next;                                   // +0x068
    String m_start_script;                           // +0x0A4, a script's function for each
    String m_end_script;                             // +0x0B8
    String m_skip_script;                            // +0x0CC
    String m_last_script;                            // +0x0E0
    bool m_can_be_skipped = false;                   // +0x109; 0x0059C40C asks
    List<StringId> m_actors;                         // of a list of the original's: whom of the game each of its actors stands for (its +0x08), without those that are made for it (its +0x30)
};

// *0x0076F320
class Cutscenes {
 public:
    using ReadTake = std::function<bool(const String& name, Take& take)>;

    void start(ReadTake read) { m_read = std::move(read); }
    // By a script, for the first take, and by the manager for each next one. False while the player is dead. @ 0x00162A1C, and with it 0x00182740
    bool launch(const String& name);
    bool plays() const { return m_plays; }           // not while the script at a take's end is called
    bool is_skipping() const { return m_is_skipping; }
    // Once in a step of the world, before the entities, while one plays. In the place of 0x002EDC8C
    void step() { pass_over(); }
    void end() { *this = {}; }                       // with the game. In 0x001204F8

 private:
    void pass_over();                                // 0x002ECAD4 with 0x0059CAC0 and 0x002ECE90
    void finish();                                   // the last take is over. @ 0x002ED96C

    ReadTake m_read;                                 // ours alone: the original has a sub-area's takes loaded before
    Take m_take;                                     // +0x00
    bool m_plays = false;                            // that there is one there
    bool m_player_told = false;                      // +0x7C
    bool m_is_skipping = false;                      // +0xC44, while the scripts of one that is skipped are called: no fade begins
};
extern Cutscenes g_cutscenes;

}  // namespace msr::game
