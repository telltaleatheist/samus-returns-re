// The Metroid Queen's balls of plasma: one actor whose animation flies eight at once. docs/queen.md, "Her balls".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/world/actor_class.h"
#include "game/world/attack_component.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

class CQueenAIComponent;

// vtable 0x006DB380
class CCharClassQueenPlasmaBalls : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x44;
    static CClass s_class;   // @ 0x00793EC8
    static void declare(Declare<CCharClassQueenPlasmaBalls>& d);     // @ 0x003F29A0
    const CClass* get_class() const override { return &s_class; }

    String m_camera_on_impact;                       // +0x30, which nothing found reads
};

// How long they are there. vtable 0x006D0AF4
class CQueenPlasmaBalls : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x4C;
    static CClass s_class;   // @ 0x00793F48
    static void declare(Declare<CQueenPlasmaBalls>&) {}              // @ 0x0031FD0C
    const CClass* get_class() const override { return &s_class; }

    ~CQueenPlasmaBalls() override { tell_attack(nullptr); }          // @ 0x0032008C
    void prepare() override { m_hears.m_part = this, tell_attack(&m_hears); }   // its attack part tells it of hits. @ 0x0031FBFC
    void begin_play() override;                                      // the Queen knows them. @ 0x0031FF18
    void renew() override;                                           // @ 0x0031FC28
    void put_away() override;                                        // @ 0x0031FC78
    // Once their seconds are over they go, or once the Queen plays another combo or is gone. Without seconds they stay as long as the combo. @ 0x0031FD10
    void step(float delta) override;
    void set_owner(CEntity* queen) { m_queen = EntityHandle(queen); }   // vtable +0x80. @ 0x0031FE1C

    // +0x30 not kept, 4 bytes: its settings once more (0x00320074)
    float m_lived = 0;                               // +0x34, seconds
    float m_seconds = -1.0f;                         // +0x38, 0 or below: as long as the combo
    int32_t m_combo = -1;                            // +0x3C, the number of the one that they belong to, below 0: none
    EntityHandle m_queen;                            // +0x40
    struct Hears : HearsLifeTaken {
        void hears_life_taken(float much, CEntity& of) override;     // the script makes its sound. @ 0x0031FB30
        const CQueenPlasmaBalls* m_part = nullptr;
    };
    Hears m_hears;                                   // +0x44, 8 bytes: for its attack part

 private:
    void tell_attack(HearsLifeTaken* who);
    CQueenAIComponent* queen() const;
};

}  // namespace msr::game
