// The Phase Drift: while it is on, time goes slowly for all but Samus, and her Aeion runs out. docs/abilities.md.
#pragma once
#include "game/sound/sound_id.h"
#include "game/world/ability.h"
#include "game/world/component.h"

namespace msr::game {

// What is seen while time is slowed, or the bloom again. @ 0x00403E9C, less the model that no one sees (docs/abilities.md)
void show_drift(bool shown);

// Her part "PHASEDISPLACEMENT", which has how slowly time goes and how low all sounds are. vtable 0x006DC7F8
class CPhaseDisplacementComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x64;
    static CClass s_class;   // @ 0x0077B344
    static void declare(Declare<CPhaseDisplacementComponent>& d);    // @ 0x00403D54
    const CClass* get_class() const override { return &s_class; }

    CPhaseDisplacementComponent() = default;                         // inline at 0x0040352C
    ~CPhaseDisplacementComponent() override;                         // @ 0x00403FE0

    void mode_changed(const String& previous, const String& next) override;   // @ 0x00403D14

    void begin();                                                    // @ 0x00403E14
    void go_on(float delta);                                         // @ 0x00403474
    void end();                                                      // time and sounds are as usual at once. @ 0x00403DB4
    bool is_as_slow_as_it_gets() const;                              // in 0x003CB958

    // A number that goes from one value to another.
    struct Change {
        float now = 0, from = 0, to = 0, whole = 0, passed = 0;      // seconds, the last two
        void step(float delta);
    };
    float m_factor = 0.25f;                          // +0x30, how fast time goes then
    float m_pitch = 0.7f;                            // +0x34, of all sounds but those that keep theirs
    Change m_speed;                                  // +0x38; over no time at all, so it is there at once
    Change m_sounds;                                 // +0x4C
    // +0x60 not kept, 4 bytes: "fsclock", a model that is made and never shown (0x004035CC)
};

// Vtable 0x006D9BD0, class record 0x0077B060.
class CAbilityPhaseDisplacement : public CAbility {
 public:
    static constexpr uint32_t k3dsSize = 0x150;

    explicit CAbilityPhaseDisplacement(const AbilityKind& kind) ;   // inline at 0x003CBBB0

    void prepare() override;                                         // @ 0x003CBCA0
    void step(float delta) override;                                 // @ 0x003CC3A0
    void renew() override;                                           // @ 0x003CBDFC
    Color color() const override;                                    // @ 0x005BFB78

    CPhaseDisplacementComponent* m_slows = nullptr;  // +0x13C, hers
    sound::SoundId m_hum = 0;                        // +0x140
    bool m_has_begun = false;                        // +0x148, a moment after it is on
    float m_price = 0;                               // +0x14C, Aeion a second

 protected:
    void begin_unavailable() override;                               // @ 0x003CBC78
    void begin_active() override;                                    // @ 0x003CBC24
    void end_active() override;                                      // @ 0x003CB8A4
    void step_active(float delta) override;                          // @ 0x003CB958

 private:
    static float price_now();                                        // greater in a fight with a boss. @ 0x005BFBC4
};

}  // namespace msr::game
