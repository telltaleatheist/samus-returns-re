// The part of an entity that shows effects: what its actions set off, and a burst when it dies. docs/effects.md, "What an action sets off".
#pragma once
#include <cstdint>

#include "game/world/component.h"

namespace msr { class NamedValues; }

namespace msr::game {

struct HeldEffect;

// vtable 0x006CC3EC
class CFXComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x108;
    static CClass s_class;   // @ 0x0079AEA8
    static void declare(Declare<CFXComponent>& d);                   // @ 0x0026787C
    const CClass* get_class() const override { return &s_class; }

    CFXComponent() = default;                                        // @ 0x0026BA44
    void put_away() override { end_dissolving(); }                 // @ 0x0026B724
    void turned_off() override { end_dissolving(); }               // @ 0x002651D8
    void set_visible(bool visible) override;                         // @ 0x00265544
    int32_t call(FunctionCall& given) override;                      // @ 0x0026A5E8
    void happened(int16_t kind, NamedValues& with);                  // vtable +0x74. @ 0x00267B7C

    // From scripts and actor files; not ported, and in the log when they are called.
    void set_all_active(MemoryStream& given);                        // @ 0x00267388
    void set_active(MemoryStream& given);                            // @ 0x00267580
    void set_enabled(MemoryStream& given);                           // @ 0x002690A0

    // +0x30 not kept, 48 bytes: the pass, which is the world's here, how large its effects are, which is 1, and those it keeps by name
    bool m_visible = true;                           // +0x60
    // +0x64 not kept, 40 bytes: how long it is lit up and dissolves, and its times
    enum class Dissolves : uint32_t { kNever, kNot, kNow };
    Dissolves m_dissolves = Dissolves::kNever;       // +0x8C, the material for it: here only whether there is one, and whether that is on
    StringId m_burst;                                // +0x94, the effect as it begins to dissolve; empty: enemydeath
    bool m_bursts = true;                            // +0x98
    float m_selected_low_radius = 1000.0f;           // +0xA8
    float m_selected_high_radius = 400.0f;           // +0xAC
    // +0xB0 not kept, 88 bytes: its action's list, and who takes its effects along

 private:
    // How an effect stands to its entity. The others go along with it.
    enum class Link : uint8_t { kNone = 0, kEntity = 1, kModel = 2, kJoint = 3, kWithEntity = 4, kWithModel = 5, kWithJoint = 6, kWithPlace = 7, kWithJointPlace = 8, kWithJointTurn = 9 };
    struct Where {
        Vector3 at{0, 0, 0}, angles{0, 0, 0};        // from what it is linked to
        Link link = Link::kNone;
        const char* joint = nullptr;                 // null: none is named
    };
    static bool goes_by_itself(Link link) { return link == Link::kWithEntity || (link >= Link::kWithPlace && link <= Link::kWithJointTurn); }   // what 0x0024A9A8 makes
    void end_dissolving() { if (m_dissolves == Dissolves::kNow) m_dissolves = Dissolves::kNot; }   // in 0x00266EB8
    void burst();                                                    // @ 0x00266F50
    void show_once(NamedValues& with);                               // in 0x00267B7C, at 0x002682A8
    void put(HeldEffect& effect, const Where& where, const char* whose);   // it stays where it is when what it is linked to isn't there. @ 0x002648FC
    void put_on_floor(HeldEffect& effect, Where where);            // @ 0x00269F7C
};

}  // namespace msr::game
