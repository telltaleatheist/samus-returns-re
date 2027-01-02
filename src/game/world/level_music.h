// The music that a level has by itself, by sub-area (.bmsem), and whom the music is told that Samus fights. docs/audio.md, "A level's own music".
// A part of the object at 0x0076F28C, whose look is in graphics/surroundings.h.
#pragma once
#include "game/base/string_id.h"
#include "game/data/pack_files.h"
#include "game/sound/music_states.h"
#include "game/world/sub_areas.h"

namespace msr::game {

class CEntity;

struct LevelMusic {
    List<MusicOfKind> all;                           // of the level's part, at its +0x30
    const MusicOfArea* now = nullptr;                // +0x1D8, what was begun last
    bool is_held = false;                            // +0x1E5: what is chosen waits
    const MusicOfArea* waits = nullptr;              // +0x1F0
};
extern LevelMusic g_level_music;

void forget_level_music();                           // another level's files are read. In 0x0014B4CC
bool read_level_music(data::Bytes file);             // false for a damaged one, of which nothing stays. 0x00164B60
// The sub-area's own, else the setup's. Nothing when it is in use already, but for `again`, or when the level has none there. 0x001646B0
void choose_level_music(const StringId& area, const StringId& setup, bool again);
bool begin_level_music_again();                      // false: none was chosen. In 0x00365CF4
void hold_level_music(bool held);                    // in 0x00365BCC
void drop_hold_of_level_music();                     // and what waits isn't begun. In 0x00145B90
void end_music_before(const StringId& area, const StringId& setup);   // the picture goes dark on the way there: the level's own ends now, unless it is the same there. In 0x0015E008

// It is this one's kind and group that say which music a fight has. In 0x002D2D9C, 0x002E7E78, 0x002E8EAC
void fights_boss(const CEntity& boss);
void fights_nobody();                                // in 0x002D2ED4
void set_fought_kind(const StringId& kind);          // the kinds of Gammas are one, and so are those of Zetas and Omegas. 0x0026DAE0
sound::Fight fight_now();                            // for the player of music

}  // namespace msr::game
