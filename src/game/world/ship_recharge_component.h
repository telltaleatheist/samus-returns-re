// Samus's ship as a thing that she uses: it fills up her energy and ammunition, and then asks whether to save. docs/smart-objects.md
#pragma once
#include "game/sound/sound_id.h"
#include "game/world/usable_component.h"

namespace msr::game {

// vtable 0x006DEB7C
class CCharClassShipRechargeComponent : public CCharClassUsableComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xC8;
    static CClass s_class;   // @ 0x00792B8C
    static void declare(Declare<CCharClassShipRechargeComponent>& d);   // @ 0x00430394
    const CClass* get_class() const override { return &s_class; }

    CCharClassShipRechargeComponent() = default;                     // @ 0x004302F4
    ~CCharClassShipRechargeComponent() override = default;           // @ 0x00430348

    String m_save_success;                           // +0xA0, the names of texts, for when it has saved
    String m_save_question;                          // +0xB4
};

// vtable 0x006D7940.
class CShipRechargeComponent : public CUsableComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x214;
    static CClass s_class;   // @ 0x00792C0C
    static void declare(Declare<CShipRechargeComponent>&) {}         // @ 0x003B03FC
    const CClass* get_class() const override { return &s_class; }

    CShipRechargeComponent() = default;                              // @ 0x003AFEF4
    ~CShipRechargeComponent() override = default;                    // @ 0x003B0834

    bool leave(CEntity* player, const String& to) override;          // to another level, or without a text: until the player walks. @ 0x003AFF80
    bool can_be_used() const override { return bool(m_player); }     // @ 0x005BCCBC

 protected:
    void player_comes() override;                                    // @ 0x003B0780
    String question() const override;                                // @ 0x003B0188
    String success_text() const override;                            // @ 0x003B0494
    void was_accepted() override;                                    // @ 0x003B01E0
    void was_declined() override { end_use(false); }                 // @ 0x003B03E0
    void was_refused() override { ask_to_save(); }                   // @ 0x003B0410
    void was_told() override { ask_to_save(); }                      // @ 0x003B04EC
    void idle_begins() override { m_asked_to_save = m_has_saved = false; }   // @ 0x003AFEAC
    void use_begins() override;                                      // @ 0x003AFC74
    void use_steps(float delta) override;                            // @ 0x003AFEBC
    void leave_steps(float delta) override;                          // @ 0x003B0570
    void use_ends() override;                                        // @ 0x003B07B0
    void end_ends() override;                                        // @ 0x003AFF58
    void goes_on_with(const StringId& sound);                        // in use_begins and was_accepted

    void ask_to_save();                                              // once in a use
    const CCharClassShipRechargeComponent* own() const;

    bool m_asked_to_save = false;                    // +0x204
    bool m_only_waits = false;                       // +0x205, no other level follows
    bool m_has_saved = false;                        // +0x206
    float m_leaves_for = 0;                          // +0x208, seconds
    sound::SoundId m_sound = 0;                      // +0x20C
};

}  // namespace msr::game
