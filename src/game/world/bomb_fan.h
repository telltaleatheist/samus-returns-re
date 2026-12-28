// The fans that draw bombs in: a bomb before one flies to it, and is gone as it gets there. docs/shots.md, "The fans".
#pragma once
#include <cstdint>

#include "game/math/vector2.h"
#include "game/sound/sound_id.h"
#include "game/world/component.h"

namespace msr::game {

class CBombMovement;

// vtable 0x006DB168
class CCharClassBombFanComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x0078E2E8
    static void declare(Declare<CCharClassBombFanComponent>& d);     // @ 0x003E7840
    const CClass* get_class() const override { return &s_class; }

    float m_length = 3.0f;                           // +0x30, how far before it a bomb is drawn in
};

// vtable 0x006D01D4
class CBombFanComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x50;
    static CClass s_class;   // @ 0x0078E23C
    static void declare(Declare<CBombFanComponent>& d);              // @ 0x0030E364
    const CClass* get_class() const override { return &s_class; }

    void pre_begin_play() override;                                  // @ 0x0030DC40
    void step(float delta) override;                                 // @ 0x0030E434

    void set_working(bool on);                                       // "SetIsWorking". @ 0x0030DE30

    Vector2 m_way{0, 0};                             // +0x30, before it
    Vector2 m_side{0, 0};                            // +0x38
    bool m_works = true;                             // +0x40
    StringId m_wind{""};                             // +0x44, the entity's effect
    sound::SoundId m_hums = 0;                       // +0x48

 private:
    void hum();                                                      // in 0x0030DE30 and 0x0030E434
    void swallow(const CBombMovement& bomb) const;                   // @ 0x0030E174
};

}  // namespace msr::game
