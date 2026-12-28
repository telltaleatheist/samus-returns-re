// The ball of lightning that a Gamma Metroid's pulse leaves where it was: it waits, then grows until it has hurt who is near. docs/gamma.md, "Its lightning".
#pragma once
#include <cstdint>

#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/item_life.h"

namespace msr::game {

struct HeldEffect;

// vtable 0x006D36F0
class CGammaElectricPulse : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x58;
    static CClass s_class;   // @ 0x007936B8
    static void declare(Declare<CGammaElectricPulse>& d);            // @ 0x003663A4
    const CClass* get_class() const override { return &s_class; }

    CGammaElectricPulse() = default;                                 // @ 0x00366B18
    void pre_begin_play() override;                                  // a life part of its own asks it from now on; the game's has none. @ 0x003662C4
    void begin_play() override;                                      // whose it is knows of it from now on. @ 0x003669C0
    void renew() override;                                           // @ 0x00366378
    void step(float delta) override;                                 // @ 0x003665F0
    bool breaks(const Hit& hit);                                     // once no life is left. @ 0x00366320

    EntityHandle m_whose;                            // +0x30, the Gamma's
    float m_waits = 2.0f;                            // +0x34, seconds
    float m_reach = 800.0f;                          // +0x38
    float m_goes_out_for = 0.15f;                    // +0x3C, seconds after those
    StringId m_damage{""};                           // +0x40, a tunable number's name
    float m_for = 0;                                 // +0x44, seconds
    StringId m_model_name;                           // +0x48, of its effect
    StringId m_particles_name;                       // +0x4C
    HeldEffect* m_model = nullptr;                   // +0x50, null once it is over
    HeldEffect* m_particles = nullptr;               // +0x54

 private:
    // In the original its life part keeps the object and the function.
    struct Rule : BreakRule {
        CGammaElectricPulse* its;
        explicit Rule(CGammaElectricPulse* its) : its(its) {}
        bool breaks(Hit& hit) override { return its->breaks(hit); }
    };
    Rule m_rule{this};                               // ours alone: what its life part asks

    void begin_effects();                            // both on, and the model without size. @ 0x00366780
    void hurt_within(float radius);                  // the first of Samus's colliders that it does anything to. @ 0x00366434
    void show(float share);                          // of its reach; the particles until four fifths. @ 0x00366898
    void end_effect(const StringId& name, HeldEffect*& its);
};

}  // namespace msr::game
