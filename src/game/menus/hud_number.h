// A number of the HUD that doesn't jump to a new amount but counts to it, while its flare shines. docs/menus.md, "The HUD".
#pragma once
#include <cstdint>

#include "game/menus/menu_parts.h"
#include "game/menus/menu_text.h"

namespace msr::game {

struct HudNumber {
    enum Phase : int32_t { kStill, kComes, kGoes, kFull = 4 };   // the flare: comes and stays while it counts, goes, or shines once more at the most

    PartRef<CText> m_text;             // +0x00
    PartRef<CSprite> m_flare;          // +0x04
    Phase m_phase = kStill;            // +0x0C
    float m_seconds = 0.15f;           // +0x10, of the phase that are left
    float m_shown = 0;                 // +0x14
    float m_wanted = 0;                // +0x18
    float m_speed = 0;                 // +0x1C, in a 30th of a second
    float m_most = 0;                  // +0x20
    bool m_rises = false;              // +0x24
};

}  // namespace msr::game
