// A save station as a thing that Samus uses: it saves the game while she stands on it, and she comes back there as a save is gone on with. docs/smart-objects.md
#pragma once
#include "game/world/usable_component.h"

namespace msr::game {

// vtable 0x006DFFA0
class CCharClassSaveStationUsableComponent : public CCharClassUsableComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xA4;
    static CClass s_class;   // @ 0x00792A80
    static void declare(Declare<CCharClassSaveStationUsableComponent>& d);   // @ 0x00446928
    const CClass* get_class() const override { return &s_class; }

    CCharClassSaveStationUsableComponent() = default;                // @ 0x004468DC
    ~CCharClassSaveStationUsableComponent() override = default;

    StringId m_save_effect;                          // +0xA0, one of the station's own, on while it saves
};

// vtable 0x006DC910. Left out: its sound (0x00593378, 0x005933E0), as no entity's audio part is ported, and what the lower screen's menu is told (0x00480BD8, 0x0049ADC8).
class CSaveStationUsableComponent : public CUsableComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x214;
    static CClass s_class;   // @ 0x00792B00
    static void declare(Declare<CSaveStationUsableComponent>&) {}    // @ 0x0040573C
    const CClass* get_class() const override { return &s_class; }

    CSaveStationUsableComponent() = default;                         // @ 0x00405400
    ~CSaveStationUsableComponent() override = default;               // @ 0x00405990

    bool leave(CEntity* player, const String& to) override;          // she comes from another level or from the title. @ 0x00405480
    bool can_be_used() const override;                               // and the map's legend has its sign from then on. @ 0x005C3FB4

 protected:
    void end_use(bool says_so) override;                             // @ 0x004058A4
    void use_begins() override;                                      // @ 0x004051A0
    void use_steps(float delta) override;                            // @ 0x004053E0
    void use_ends() override;                                        // @ 0x004058F0
    void leave_steps(float delta) override;                          // @ 0x00405750

    void show_saving(bool on);                                       // the settings' effect
    String start_point() const;                                      // ST_SaveStation_001 of LE_SaveStation_001. In 0x004051A0

    // +0x204 not kept, 8 bytes: the sound that plays
    bool m_has_saved = false;                        // +0x20C
    float m_leaves_for = 0;                          // +0x210, seconds
};

}  // namespace msr::game
