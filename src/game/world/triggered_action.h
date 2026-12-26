// What a condition of a trigger does: it calls a script's function, shows a camera of the level's, loads another scenario or harms. docs/triggers.md
#pragma once
#include <cstdint>

#include "game/base/string.h"

namespace msr {
class MemoryStream;
}

namespace msr::game {

class CEntity;

struct TriggeredAction {                               // @ 0x0027321C
    static constexpr uint32_t k3dsSize = 0xD4;

    // "bssbsbsss", then as much as there is of "fbbs", "b", "b", "b", "s", "b" and "ff". @ 0x00272C50
    void read(MemoryStream& given);

    // Left out: another entity's function (0x0020F0F0) and another scenario (0x00203D84), which no level asks for. @ 0x00202CF0
    void carry_out(CEntity& on);

    CEntity* m_of = nullptr;                           // +0x00, the trigger's
    // +0x04 not kept, 4 bytes: that one's script part
    bool m_calls_another = false;                      // +0x08, the function is the one of the entity below, not one of the level's
    String m_whose;                                    // +0x0C, that entity
    String m_function;                                 // +0x20
    bool m_m34 = false;                                // +0x34, given to that function
    String m_camera;                                   // +0x38, one of the level's that it shows; the names that the levels give are of none
    bool m_camera_at_once = true;                      // +0x4C
    String m_level;                                    // +0x50, the level of the scenario below
    String m_scenario;                                 // +0x64, one that it loads
    String m_start_point;                              // +0x78, there
    float m_damage = 0;                                // +0x8C
    bool m_kills = false;                              // +0x90
    bool m_m91 = false;                                // +0x91, not known
    bool m_no_impact = false;                          // +0x92, the impact is "None"
    String m_impact;                                   // +0x94, "None" or "Low" in the levels
    bool m_dies_by_action = true;                      // +0xA8, one that it kills plays the action for it
    bool m_keeps_speed = false;                        // +0xA9, and goes on as fast as before, without that action
    bool m_whatever = false;                           // +0xAA, it hurts also while nothing can
    String m_kind;                                     // +0xAC, of the damage
    uint32_t m_kinds = 0;                              // +0xC0, that one as a DamageSource
    bool m_grows = false;                              // +0xC4, the damage begins at the next and becomes m_damage
    float m_first_damage = 0;                          // +0xC8
    float m_grows_for = 0;                             // +0xCC, seconds
    float m_since = -1;                                // +0xD0, when it began to, the game's time; -1: not begun
};

}  // namespace msr::game
