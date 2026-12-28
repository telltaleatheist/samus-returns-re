// The shield of the stronger machines and plants: nothing hurts them until shots have heated it through. docs/life.md, "The shield".
#pragma once
#include <cstdint>

#include "game/combat/hit.h"
#include "game/sound/sound_id.h"
#include "game/world/component.h"

namespace msr::game {

// vtable 0x006D5DC0
class CEnemyShieldComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x54;
    static CClass s_class;   // @ 0x00790DD0
    static void declare(Declare<CEnemyShieldComponent>& d);          // @ 0x00396348
    const CClass* get_class() const override { return &s_class; }

    void renew() override { m_heat = 0; }                            // @ 0x00396338
    void step(float delta) override;                                 // it glows by its heat, and cools. @ 0x00396750
    // What its creature's life asks before it loses any: kNoHarm until it is hot through. vtable +0x80. @ 0x00396A24
    virtual HitResult hit(const Hit& hit);

    float m_heat = 0;                                // +0x30, from 0 to 1
    float m_most = 0;                                // +0x34, that the last hit could heat it to
    bool m_was_hit = false;                          // +0x38, since its last step
    bool m_is_through = false;                       // +0x39
    float m_factor = 1.0f;                           // +0x3C
    sound::SoundId m_hums = 0;                       // +0x40, and +0x44
    sound::SoundId m_breaks = 0;                     // +0x48, and +0x4C
    // +0x50 not kept, 4 bytes: a handle to its creature's life: life_of

 private:
    void glow(float share);
    void end_hum();                                  // @ 0x00396BA4
};

CEnemyShieldComponent* shield_of(const CEntity& entity);             // or null

}  // namespace msr::game
