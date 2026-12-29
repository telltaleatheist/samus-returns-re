// A wave that runs out from a place, or along the floor to both sides, and hurts whom it reaches once. docs/attacks.md, "A shock wave".
#pragma once
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <vector>

#include "game/base/string_id.h"
#include "game/combat/hit.h"
#include "game/math/vector3.h"
#include "game/reflection/class.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

// What one is to be. vtable 0x006CDEB4. Copied by 0x002CF3D8
struct ShockWave {                                   // @ 0x002CF2F4
    static constexpr uint32_t k3dsSize = 0xFC;
    static constexpr float kAllAround = 2 * std::numbers::pi_v<float>;

    Hit m_hit;                                       // +0x04
    bool m_reaches_all = false;                      // +0x80, whatever side they are on; without harm for another than its own
    uint32_t m_side = 0;                             // +0x84, a Side, whom it hurts; 7 for all
    // +0x88 not kept, 1 byte: nothing found reads it
    Vector3 m_at{0, 0, 0};                           // +0x8C
    bool m_on_floor = false;                         // +0x98, it is put on the ground below that place
    float m_most = 0;                                // +0x9C, how far it runs
    float m_wide = kAllAround;                       // +0xA0, half of the angle that it goes out in
    float m_tilt = 0;                                // +0xA4, how that is turned up; along the floor its sign says to which side alone
    float m_seconds = 0;                             // +0xA8, until it is there
    float m_stays = 0;                               // +0xAC, seconds then
    // +0xB0 not kept, 8 bytes: a joint of who sent it that it follows
    StringId m_effect{""};                           // +0xB8
    // +0xBC not kept, 20 bytes: a text that nothing found reads
    EntityHandle m_from;                             // +0xD0, whom it spares, and whose way it goes
    // +0xD4 not kept, 4 bytes: nothing found reads it
    StringId m_actor{"shockwave"};                   // +0xD8
    std::optional<float> m_aeion;                    // +0xDC, that the player loses, once
    std::optional<float> m_disables_for;             // +0xE4, seconds in which she can use no ability
    float m_speed = 0;                               // +0xEC, once it is there, along x
    float m_goes = 0;                                // +0xF0, to which side
    float m_right = std::numeric_limits<float>::max();    // +0xF4, it goes no farther than this
    float m_left = -std::numeric_limits<float>::max();    // +0xF8
};

// Left out: that it follows a joint of who sent it (+0xE0, in 0x00370108), for waves that nothing ported sends. vtable 0x006D43A0
class CShockWaveComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x158;
    static CClass s_class;   // @ 0x00791E7C
    static void declare(Declare<CShockWaveComponent>&) {}            // @ 0x00370104
    const CClass* get_class() const override { return &s_class; }

    CShockWaveComponent() = default;                                 // @ 0x003703C8
    void renew() override;                                           // @ 0x0036F70C
    void step(float delta) override;                                 // @ 0x00370108

    virtual void send(const ShockWave& so);                          // vtable +0x80. @ 0x0036FA54
    virtual Vector3 middle() const;                                  // which way it goes out. vtable +0x84. @ 0x0036F808
    virtual bool reaches(const CEntity& whom, const Vector3& middle) const;   // vtable +0x88. @ 0x0036FFCC

    ShockWave m_so;                                  // +0x30
    // +0x12C not kept, 4 bytes: the list's vtable
    std::vector<const CEntity*> m_hurt;              // +0x130, there a list
    float m_since = 0;                               // +0x144, seconds
    float m_far = 0;                                 // +0x148, how far it is
    float m_fast = 0;                                // +0x14C
    float m_open = 0;                                // +0x150, half of its angle
    bool m_took_aeion = false;                       // +0x154
    bool m_disabled = false;                         // +0x155

 protected:
    float side_of_sender() const;                    // in 0x0036F808 and 0x003C7E34

 private:
    void weaken(CEntity& whom);                                      // her Aeion and her abilities. In 0x0036FBBC
    void hurt_side(uint32_t side, const Vector3& middle);            // @ 0x0036FBBC
};

// Along the floor to both sides, no higher than 50. Who is in the air isn't reached. vtable 0x006D96D8
class CFloorShockWaveComponent : public CShockWaveComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x158;
    static CClass s_class;   // @ 0x0078F14C
    static void declare(Declare<CFloorShockWaveComponent>&) {}       // @ 0x003C7E30
    const CClass* get_class() const override { return &s_class; }

    CFloorShockWaveComponent() = default;                            // in 0x003C7DF0
    void send(const ShockWave& so) override;                         // @ 0x003C7EBC
    Vector3 middle() const override { return {side_of_sender(), 0, 0}; }   // @ 0x003C7E34
    bool reaches(const CEntity& whom, const Vector3& middle) const override;   // @ 0x003C7ED8
};

// It comes into being, for the one that sends it; null without such an actor. @ 0x0036F4A0
CEntity* send_shock_wave(const ShockWave& so, CEntity& sender);

}  // namespace msr::game
