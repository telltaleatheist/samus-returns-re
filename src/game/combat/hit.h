// What someone is hit with, as the one who is hit is told; and what comes of it. docs/life.md.
#pragma once
#include <cstdint>
#include <optional>

#include "game/base/string_id.h"
#include "game/collision/contact.h"

namespace msr::game {

class CEntity;

// What is seen of a hit. kNone: of a name that is none of these.
enum class HitEffect : int32_t { kUnknown = 0, kElectric = 1, kFire = 2, kBlood = 3, kSteam = 4, kNone = 5 };

// vtable 0x006CC0C8
struct Hit {                                         // @ 0x0020EE08, 0x00216A7C
    static constexpr uint32_t k3dsSize = 0x80;
    float m_damage = 0;                              // +0x04
    CEntity* m_by = nullptr;                         // +0x08
    bool m_always_reacts = false;                    // +0x0C, Samus does though nothing hurt her
    bool m_whatever = false;                         // +0x0D, it hurts Samus also while nothing can
    bool m_without_reaction = false;                 // +0x0E, who is hurt plays no action, and nothing keeps Samus from being hurt again at once
    bool m_without_turn = false;                     // +0x0F, who is hit doesn't turn to it
    bool m_turns_to_collider = false;                // +0x10, but to the collider that did it, not to whose it is
    bool m_turned = false;                           // +0x11, who is hit was turned to it; its action for being hurt starts with the flag 64 then
    // The angles that who is hit looks along then, whatever side it comes from. There a function that finds them, and whose it is
    std::optional<Vector3> m_turns_to;               // +0x14
    bool m_without_action = false;                   // +0x1C, who dies of it plays no action
    // +0x1D not kept, 3 bytes: nothing
    Collider* m_touched = nullptr;                   // +0x20, of who is hit
    uint32_t m_edge = ShapeListener::kNoEdge;        // +0x24
    Contact m_contact;                               // +0x28
    Collider* m_by_collider = nullptr;               // +0x54, of who hits
    StringId m_action{""};                           // +0x58, that an enemy plays when it is hurt; only the blocking plant sets it
    // +0x5C not kept, 4 bytes: nothing ported looks at it
    HitEffect m_effect = HitEffect::kUnknown;        // +0x60
    uint32_t m_kinds = 0;                            // +0x64, a DamageSource for each
    StringId m_damage_name{""};                      // +0x68, the tunable number that the damage is
    float m6C = 0;                                   // +0x6C, the shot's +0x14
    float m70 = 0;                                   // +0x70, the shot's +0x18
    int32_t m_strength = 0;                          // +0x74, of the impact, 0 to 3
    // +0x78 not kept, 8 bytes: nothing ported looks at it
};

// What comes of a hit. Others: the enemies' own.
// kSurvived: only of a blow in a spin, whoever it hurt still lives.
// Of a door: it opens, or it stays shut, but once a charged shot has opened it such a shot will do.
enum class HitResult : int32_t { kNothing = 0, kHurt = 1, kNoHarm = 2, kCountered = 3, kBlocked = 4, kShielded = 5, kCannotBeHurt = 7, kOpens = 8, kOpensLater = 9, kSurvived = 0xB, kFliesOn = 0xC };

// Whether what hits one goes on behind it.
enum class Passes : int32_t { kNo = 0, kYes = 1, kUnmet = 2 };   // kUnmet: it isn't even hit

}  // namespace msr::game
