// The statue that Samus gives the Metroids' DNA to, as a thing that she uses: it takes one after another, and with the last that it wants the pool drains. docs/seal.md
#pragma once
#include "game/base/string.h"
#include "game/sound/sound_id.h"
#include "game/world/usable_component.h"

namespace msr::game {

// vtable 0x006DFE6C
class CCharClassMetroidDNAUsableComponent : public CCharClassUsableComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xCC;
    static CClass s_class;   // @ 0x007928B4
    static void declare(Declare<CCharClassMetroidDNAUsableComponent>& d);   // @ 0x00444594
    const CClass* get_class() const override { return &s_class; }

    CCharClassMetroidDNAUsableComponent() = default;                 // @ 0x004448AC
    ~CCharClassMetroidDNAUsableComponent() override = default;      // @ 0x00444934

    StringId m_ends_with_all;                        // +0xA0, what she does once it has all; m_use_ends while it wants more
    StringId m_all_camera;                           // +0xA4, a file that moves the camera meanwhile
    StringId m_all_camera_id;                        // +0xA8
    StringId m_end_camera;                           // +0xAC, while it wants more
    StringId m_end_camera_id;                        // +0xB0
    StringId m_checking;                             // +0xB4; nothing found reads it
    StringId m_checking_camera;                      // +0xB8, while she looks where the next Metroid is
    StringId m_checking_camera_id;                   // +0xBC
    StringId m_waits_after;                          // +0xC0, what she does as it is over; m_use_idle once it has all
};

// vtable 0x006DBA7C. Left out: that the lower screen shows where the next
// Metroid is while it wants more (0x00335BF4, 0x00335B40), for which nothing is found here, as where the original has nothing left to show;
// and with that its camera meanwhile (in 0x003F488C).
class CMetroidDNAUsableComponent : public CUsableComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x270;
    static CClass s_class;   // @ 0x00792934
    static void declare(Declare<CMetroidDNAUsableComponent>& d);     // @ 0x003F4ADC
    const CClass* get_class() const override { return &s_class; }

    CMetroidDNAUsableComponent() { m_was_found = false; }             // @ 0x003F61EC
    ~CMetroidDNAUsableComponent() override = default;                // @ 0x003F627C

    void set_scenario_params(MemoryStream& given) override;          // @ 0x003F4D24
    void pre_begin_play() override;                                  // @ 0x003F3ED0
    void begin_play() override;                                      // it shows how much it has. @ 0x003F5F4C
    void renew() override;                                           // @ 0x003F4AB0
    void player_is_reset(Blackboard& kept) override;                 // @ 0x003F5878

    bool may_be_used() const override { return m_is_explained && CUsableComponent::may_be_used(); }   // @ 0x005C2B34
    bool can_be_used() const override;                               // Samus has DNA. @ 0x005C2D50
    void player_uses_it() override;                                  // she holds it out. @ 0x003F5CA4

    void explained(MemoryStream&);                   // by its script's name: Samus was shown what it is for. @ 0x003F5A44

    int32_t m_wants = 0;                             // +0x210, how much DNA in all
    bool m_is_explained = false;                     // +0x204, before that it is of no use to her
    bool m_takes = false;                            // +0x205
    bool m_has_all = false;                          // +0x206, as this use brought the last

 protected:
    StringId use_action(uint32_t state) const override;              // @ 0x005C2B70, 0x005C2B8C
    uint32_t found_section() const override;                         // @ 0x001ED404
    StringId found_name() const override;                            // @ 0x005C2BA8
    void found_begins() override;                                    // @ 0x003F4F70
    void found_steps(float delta) override;                          // what it wants lights up, one after another. @ 0x003F4FB0
    void player_comes() override;                                    // @ 0x003F5BF4
    void begin_begins() override;                                    // @ 0x003F4A68
    void use_begins() override { m_takes = true, m_since = 0; }      // @ 0x003F3DFC
    void use_steps(float delta) override;                            // @ 0x003F4024
    void end_steps(float delta) override;                            // @ 0x003F488C

 private:
    using Its = CCharClassMetroidDNAUsableComponent;
    // A file that moves the camera is played around her, unless the settings have none.
    void around_samus(StringId Its::* file, StringId Its::* camera, float exit_seconds, bool loops, const StringId& instead = StringId("")) const;
    const CCharClassMetroidDNAUsableComponent* own() const;          // its settings, or null
    int32_t has(int32_t without) const;                              // how much DNA it has; `without` when nothing is kept of it
    bool should_be_explained() const;                                // she has DNA, and wasn't shown. @ 0x005C2C30
    void show_place(int32_t which, bool open) const;                 // of a DNA: closed, or with its light and its crystal
    void fill_place(int32_t which, bool full, float seconds) const;  // at once with 0 seconds
    void glow(float how_much, float seconds) const;                  // @ 0x003F3F50
    void take_one();                                                 // in 0x003F4024
    void takes_on(float before);
    void has_all_steps(float before);
    void drain_pool();                                               // and she is filled up. @ 0x003F4DFC

 protected:
    float m_until_next = 0;                          // +0x208, seconds until the next one lights up
    float m_since = 0;                               // +0x20C, seconds
    String m_pool;                                   // +0x214, the one that it drains; "": LE_HazarousPool
    String m_other_pool;                             // +0x228, one that fills up as the first drains
    String m_own_camera;                             // +0x23C, instead of the settings' m_all_camera
    StringId m_kept_as;                              // +0x250
    StringId m_blink_effect{"blink"};                // +0x254, once she was shown what it is for
    StringId m_receive_effect{"receive"};            // +0x258
    StringId m_left_eye_glow{"liteyesa"};            // +0x25C; nothing found reads these two
    StringId m_right_eye_glow{"liteyesb"};           // +0x260
    // +0x264 not kept, 4 bytes: its settings once more
    sound::SoundId m_sound = 0;                      // +0x268, while it takes
};

// Samus came to the level's seal: that is the one she needs DNA for from now on, and so much, unless it has some or another is; and it is found. False without an entity of that name.
// Left out: the lower screen's count (0x00478138). @ 0x00235A78
bool approach_seal(const char* seal, int32_t wants);

}  // namespace msr::game
