// A thing in a level that the player uses by standing in the right place: it leads to the part that can be used, its own or another entity's. docs/smart-objects.md
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

// vtable 0x006D6654
class CSmartObjectComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x108;
    static CClass s_class;   // @ 0x00791F08
    static void declare(Declare<CSmartObjectComponent>& d);          // @ 0x0039F7F4
    const CClass* get_class() const override { return &s_class; }

    CSmartObjectComponent() = default;                               // @ 0x003A05A0, 0x0039F6DC
    ~CSmartObjectComponent() override = default;                     // @ 0x003A0850

    void set_scenario_params(MemoryStream& given) override;          // @ 0x0039FB0C
    void begin_play() override { find_usable(); }                    // @ 0x0039FEB8

    // Called by name, by a level's script or by the usable part.
    void set_use_state(MemoryStream& given);                         // @ 0x0039F660
    virtual void start_use(MemoryStream& given);                     // vtable +0x88. @ 0x0039F524
    void accepted(MemoryStream&) { was_accepted(); }                 // @ 0x0039F71C
    void declined(MemoryStream&) { was_declined(); }                 // @ 0x0039F738
    void continued(MemoryStream&) { was_continued(); }               // @ 0x0039F7D8
    void refresh_usable(MemoryStream&) { find_usable(); }            // @ 0x0039FEA8

    virtual void usable_was_found() {}               // vtable +0xAC, by its usable part. @ 0x0039FEA4
    bool find_usable();                              // whether it is there; looked for only while it isn't. @ 0x0039FEBC
    void tell_script_of_all();                       // the function in m_script gets the usable entity too. @ 0x003A03CC

    float m_interpolation_time = 1.0f;               // +0x30, seconds; for the player's interpolation part
    String m_script;                                 // +0x34, a script's function, called as the use begins
    String m48;                                      // +0x48, from the level; nothing ported asks
    String m5C;                                      // +0x5C, the same
    StringId m_usable_name;                          // +0x70, the entity that has the usable part; the ship names itself
    StringId m_begin_action;                         // +0x74, what the player does as the use begins
    StringId m_abort_action;                         // +0x78, and as it ends early
    StringId m_begin_left;                           // +0x7C, the two for each side: "left" or "right" before the name
    StringId m_abort_left;                           // +0x80
    StringId m_begin_right;                          // +0x84
    StringId m_abort_right;                          // +0x88
    // +0x8C not kept, 4 bytes: a name that nothing found sets
    // +0x90 not kept, 4 bytes: the same
    EntityHandle m_usable;                           // +0x94
    // +0x98 not kept, 4 bytes: a handle to its usable part, which isn't ported
    // +0x9C not kept, 108 bytes: what it asks of the player's interpolation part, which isn't ported

 protected:
    virtual void use(const StringId& action);        // vtable +0x80; the player begins to use it. @ 0x0039F540
    virtual void was_accepted() {}                   // vtable +0xA0. @ 0x0039F734
    virtual void was_declined() {}                   // vtable +0xA4. @ 0x0039F750
    virtual void was_continued() {}                  // vtable +0xA8. @ 0x0039F7F0

 private:
    void tell_script(CEntity& player, bool usable_too);
};

// A platform that goes down under the player, as the ship's top does: its usable part is worked by what stands on it. The seven states it goes through, its lights and its dust aren't ported.
// vtable 0x006E04F8
class CWeightActivatedPlatformSmartObjectComponent : public CSmartObjectComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x254;
    static CClass s_class;   // @ 0x0079211C
    static void declare(Declare<CWeightActivatedPlatformSmartObjectComponent>& d);   // @ 0x00519960
    const CClass* get_class() const override { return &s_class; }

    CWeightActivatedPlatformSmartObjectComponent() = default;        // @ 0x0051A180, 0x00518CCC
    ~CWeightActivatedPlatformSmartObjectComponent() override = default;   // @ 0x0051A34C

    void start_use(MemoryStream& given) override;                    // @ 0x00518A80

    StringId m_dust_effect{"dust"};                  // +0x138

 protected:
    void use(const StringId& action) override;       // @ 0x00518C2C
};

}  // namespace msr::game
