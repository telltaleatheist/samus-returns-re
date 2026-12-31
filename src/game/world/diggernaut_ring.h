// The ring that turns around the Diggernaut's head while it is stunned in the last stage. docs/diggernaut.md, "The ring".
#pragma once
#include <vector>

#include "game/math/vector3.h"
#include "game/sound/sound_id.h"

namespace msr::game {

class CEntity;

inline constexpr float kDiggernautLit[4] = {0, 0.9f, 1, 1};   // the light of its head while there is lightning. 0x00787D00

// Fields of CManicMinerBotAIComponent. Two rings, the small one within the big one, turn against each other. Each has three contacts, and a bomb counts at one of the big ring's while one of the small ring's stands behind it.
struct DiggernautRing {
    // Of one of the two: what is left of it, and where it is.
    struct Part {
        bool m_there[3] = {true, true, true};        // +0xB31 and +0xB34. The constructor alone sets them
        Vector3 m_at{0, 0, 0};                       // +0xB38 and +0xB68
        Vector3 m_toward[3]{};                       // +0xB44 and +0xB74, from there to each contact, one long
        float m_darkens_in[3] = {0, 0, 0};           // +0xC1C, +0xC24, +0xC20 and +0xC28, +0xC30, +0xC2C, seconds until that contact's light is off
    };

    void renew();                                    // all but what is left and where it is. In 0x003DA038
    bool all_gone() const;

    bool m_camera_began = false;                     // +0xB24, its action's event 69 came
    float m_lightning_clock = 0;                     // +0xB2C, seconds
    // +0xB30 not kept, 1 byte: whether there is lightning, which nothing found reads
    Part m_small;                                    // +0xB31, +0xB38
    Part m_big;                                      // +0xB34, +0xB68
    float m_angle = 0;                               // +0xB98, how far it has turned, below a whole turn
    float m_rests_for = 0;                           // +0xB9C, seconds
    bool m_is_stopped = false;                       // +0xBA0, by its action
    int32_t m_lightning_step = -1;                   // +0xBA4, of the eight that go round
    std::vector<const CEntity*> m_bombs;             // +0xBAC, which it drew in. Only compared
    float m_dies_in = 0;                             // +0xC10, seconds, above 0: all contacts are gone
    // +0xC14 not kept, 4 bytes: seconds until it flashes as what was struck, which nothing sets (0x003DCF90)
    float m_bursts_in = 0;                           // +0xC18, seconds until the contact's explosion is seen
    sound::SoundId m_sound = 0;                      // +0xC3C, as it turns
};

}  // namespace msr::game
