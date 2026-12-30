// The storm over the surface when Samus comes back up: its lightning lights the level and is followed by thunder. docs/area10.md, "The storm".
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/string.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

// How strong the lightning is comes from the clouds themselves: from colors of the scenery's materials that the scenery's own animation moves. vtable 0x006D65CC
class CRidleyStormComponent : public CComponent {                   // @ 0x0039E4F0
 public:
    static constexpr uint32_t k3dsSize = 0x6C;
    static CClass s_class;   // @ 0x00791C40
    static void declare(Declare<CRidleyStormComponent>& d);          // @ 0x0039E860
    const CClass* get_class() const override { return &s_class; }

    void step(float delta) override;                                 // @ 0x0039EAB8
    void turned_on() override { m_strength = 0; }                    // @ 0x0039F430
    void turned_off() override;                                      // @ 0x0039DF48

    // A color of a material of the scenery, whose fourth number is how strong its lightning is, and the sound that stands in the level for its thunder.
    struct Lightning {
        static constexpr uint32_t k3dsSize = 0x34;
        StringId m_material;                         // +0x00
        StringId m_model;                            // +0x04
        int32_t m_color = 0;                         // +0x08
        // +0x0C not kept, 4 bytes: 0
        String m_thunder;                            // +0x10, the entity's name
        EntityHandle m_sounds;                       // +0x24, found when it first thunders
        uint32_t m_sound = 0;                        // +0x28, 8 bytes, of the last thunder
        float m_quiet_for = 0;                       // +0x30, seconds until it may thunder again
    };
    std::vector<Lightning> m_lightnings;             // +0x30
    // +0x40 not kept, 8 bytes: how that list grows
    std::vector<StringId> m_lights;                  // +0x48, of the level, that shine as strong as the lightning
    // +0x58 not kept, 8 bytes: the same of this list
    bool m_thunders = true;                          // +0x60
    float m_strength = 0;                            // +0x64, that of the strongest lightning in this step
    float m_thunders_above = 0.95f;                  // +0x68

 private:
    void add_light(MemoryStream& given);                             // "AddLight". @ 0x0039F1E4
    void remove_light(MemoryStream& given);                          // "RemoveLight". @ 0x0039E378
    void set_thunders(MemoryStream& given);                          // "SetSoundEnabled". @ 0x0039E5B0
    void add_lightning(MemoryStream& given);                         // "AddConstant". @ 0x0039E280
    void forget_lightnings(MemoryStream&) { m_lightnings.clear(); }  // "ResetConstants", which nothing calls. @ 0x0039E598
    void thunder(Lightning& which);                  // in 0x0039EAB8
    void light_up() const;                           // the whole level, without lights of its own. In 0x0039EAB8
    void be_quiet();                                 // in 0x0039E5B0 and 0x0039DF48
};

}  // namespace msr::game
