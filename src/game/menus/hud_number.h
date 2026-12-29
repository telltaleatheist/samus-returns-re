// A number of the HUD that doesn't jump to a new amount but counts to it, while its flare shines. docs/menus.md, "The HUD".
#pragma once
#include <array>
#include <cstdint>

#include "game/menus/menu_parts.h"
#include "game/menus/menu_text.h"

namespace msr::game {

struct HudNumber {
    enum Phase : int32_t { kStill, kComes, kGoes, kFull = 4 };   // the flare: comes and stays while it counts, goes, or shines once more at the most

    PartRef<CText> m_text;             // +0x00
    PartRef<CSprite> m_flare;          // +0x04
    PartRef<CSprite> m_icon;           // +0x08, of what is fired
    Phase m_phase = kStill;            // +0x0C
    float m_seconds = 0.15f;           // +0x10, of the phase that are left
    float m_shown = 0;                 // +0x14
    float m_wanted = 0;                // +0x18
    float m_speed = 0;                 // +0x1C, in a 30th of a second
    float m_most = 0;                  // +0x20
    bool m_rises = false;              // +0x24
};

// Of what is fired, and of the DNA. Both that answer say whether the number is to be written now.
bool count_to(HudNumber& its, float has, float most);   // @ 0x00478E98, 0x00471798
bool step_count(HudNumber& its, float seconds, bool shines_at_most = false);   // @ 0x0047FBC4, 0x004787D8
void settle_count(HudNumber& its);                      // it stands still at what it was to count to. In 0x0047A188, 0x004743A4

// What is fired and counted, in the HUD's order.
struct AmmoKind {
    const char* m_gun;                 // by its name in Samus's gun part
    const char *m_has, *m_most;        // in her inventory
    const char *m_counter, *m_flare, *m_icon, *m_selection;   // the parts
    const char *m_picture, *m_full_picture;                   // of the icon
};
inline constexpr std::array<AmmoKind, 3> kAmmo{{
    {"Missile", "ITEM_WEAPON_MISSILE_CURRENT", "ITEM_WEAPON_MISSILE_MAX", "SGC_Missile", "MissilesFlare", "SGI_Missile", "MissilesSelection", "Icon_Missiles", "Icon_MissilesFull"},
    {"SuperMissile", "ITEM_WEAPON_SUPER_MISSILE_CURRENT", "ITEM_WEAPON_SUPER_MISSILE_MAX", "SGC_SuperMissile", "SuperMissilesFlare", "SGI_SuperMissile", "SuperMissilesSelection", "Icon_SuperMissiles", "Icon_SuperMissilesFull"},
    {"PowerBomb", "ITEM_WEAPON_POWER_BOMB_CURRENT", "ITEM_WEAPON_POWER_BOMB_MAX", "SGC_PowerBomb", "PowerBombsFlare", "SGI_PowerBomb", "PowerBombsSelection", "Icon_PowerBombs", "Icon_PowerBombsFull"},
}};

}  // namespace msr::game
