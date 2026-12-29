// The Beam Burst: while it is on, a held fire button lets Samus's beam fire one shot after the other, each for Aeion. docs/abilities.md.
#pragma once
#include "game/world/ability.h"

namespace msr::game {

class CFXComponent;
class CGun;

// Vtable 0x006D11F4, class record 0x0077AE38.
class CAbilityEnergyWave : public CAbility {
 public:
    static constexpr uint32_t k3dsSize = 0x154;

    explicit CAbilityEnergyWave(const AbilityKind& kind) : CAbility(kind) {}   // @ 0x00326E94

    void stops_playing(CEntity* next) override;                       // @ 0x00326FB0
    void renew() override;                                            // @ 0x00328670
    bool take_arguments(FunctionCall& given) override;                // @ 0x00328A4C
    Color color() const override;                                     // @ 0x005AF438

    void gun_taken(const CGun& gun);                                  // she fires with that one from now on. @ 0x00327028
    void pay_for_shot(const CGun& gun);                               // @ 0x00328988

    StringId m_particles_name;                       // +0x13C, by which her effects part has them
    StringId m_model_name;                           // +0x140
    StringId m_fire_name;                            // +0x144
    HeldEffect* m_model = nullptr;                   // +0x148, those three; null before they were shown first
    HeldEffect* m_particles = nullptr;               // +0x14C
    HeldEffect* m_fire = nullptr;                    // +0x150

 protected:
    void begin_active() override;                                     // @ 0x00326F04
    void end_active() override;                                       // @ 0x00326DA8

 private:
    void show(CEntity* who);                                          // on Samus, with a gun that it works with; else hide(). @ 0x0032873C
    void hide(const CEntity* who, bool at_once);                      // @ 0x00328680
    void put_out(CFXComponent& effects, const StringId& name) const;  // it fades. @ 0x00300D34
    void color_by(const CGun& gun);                                   // @ 0x00327054
};

// Of who plays now; null: they have no such ability. @ 0x00271014
CAbilityEnergyWave* beam_burst_of_player();
bool beam_burst_is_on();

}  // namespace msr::game
