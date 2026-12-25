// Where creatures come from: an entity of the level's list that has this part. So far only what it says it makes, as a sub-area's files are chosen by
// that; it makes nothing yet. docs/sub-areas.md, "Packs and actor files".
#pragma once
#include "game/base/string_id.h"
#include "game/world/component.h"

namespace msr::game {

// vtable 0x006D538C
class CSpawnPointComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x0079A8A4
    static void declare(Declare<CSpawnPointComponent>& d);           // @ 0x0038A50C
    const CClass* get_class() const override { return &s_class; }

    void set_scenario_params(MemoryStream& given) override;          // @ 0x0038A608, only what it makes
    int32_t call(FunctionCall& given) override;                      // @ 0x0038B35C, the same
    void entered(ScenarioEntities&) override;                        // the actor file has a user more. @ 0x0038AE3C
    void left(ScenarioEntities&) override;                           // @ 0x0038AF34

    // Named in the log only, as what they start isn't ported.
    void activate();                                                 // 0x0038B2CC
    void deactivate();                                               // 0x00389D00
    const char* group() const { return ""; }                         // the name of the entity at +0x38, which nothing ported sets. @ 0x005E5A24

    StringId makes;                                                  // +0x30, an actor file
    // +0x34 not kept, 104 bytes: what it makes is called, how many, when, and those it made
};

// vtable 0x006DECBC
class CFleechSwarmSpawnPointComponent : public CSpawnPointComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x0078F1D8
    static void declare(Declare<CFleechSwarmSpawnPointComponent>&) {}
    const CClass* get_class() const override { return &s_class; }
};

}  // namespace msr::game
