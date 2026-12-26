// Areas of a level with music or a sound of their own: triggers that do nothing else. docs/triggers.md, "Areas with music or a sound"
#pragma once
#include "game/world/sound_there.h"
#include "game/world/trigger_component.h"

namespace msr::game {

// vtable 0x006D2E30
class CAreaMusicComponent : public CColliderTriggerComponent {       // @ 0x0035559C, 0x00355878
 public:
    static constexpr uint32_t k3dsSize = 0x1F0;
    static CClass s_class;   // @ 0x0078D93C
    static void declare(Declare<CAreaMusicComponent>& d);            // @ 0x00355618
    const CClass* get_class() const override { return &s_class; }

    // The four of seconds and the change on the way out: nothing was found that reads them.
    float m_enter_fade_in = 0;                       // +0x1C4
    float m_enter_fade_out = 0;                      // +0x1C8
    float m_exit_fade_in = 0;                        // +0x1CC
    float m_exit_fade_out = 0;                       // +0x1D0
    MusicChange m_enter_change = MusicChange::kNone; // +0x1D4
    MusicChange m_exit_change = MusicChange::kNone;  // +0x1D8
    String m_preset;                                 // +0x1DC

 protected:
    void comes_in(CEntity& who, const Vector3& at) override;         // @ 0x003557F4
    void goes_out(CEntity& who, const Vector3* at) override;         // @ 0x00355780
};

// vtable 0x006D2ED8
class CAreaSoundComponent : public CColliderTriggerComponent {       // @ 0x003558EC
 public:
    static constexpr uint32_t k3dsSize = 0x1E8;
    static CClass s_class;   // @ 0x0079B974
    static void declare(Declare<CAreaSoundComponent>& d);            // @ 0x00355A88
    const CClass* get_class() const override { return &s_class; }

    float m_volume = 1;                              // +0x1C4
    float m_pitch = 1;                               // +0x1C8
    float m_fade_in = 1;                             // +0x1CC, seconds, of the one that repeats
    float m_fade_out = 1;                            // +0x1D0
    StringId m_loop_sound;                           // +0x1D4, for as long as they are in it
    StringId m_enter_sound;                          // +0x1D8
    StringId m_exit_sound;                           // +0x1DC
    uint32_t m_loop = 0;                             // +0x1E0, the handle of the one that repeats, or 0. The original's has 8 bytes

 protected:
    void comes_in(CEntity& who, const Vector3& at) override;         // @ 0x00355CD0
    void goes_out(CEntity& who, const Vector3* at) override;         // @ 0x00355BC4

 private:
    uint32_t play(const StringId& name, const Vector3& at, float near, float far, float fade_in, bool repeats) const;   // 0 for no name. @ 0x0035599C
};

}  // namespace msr::game
