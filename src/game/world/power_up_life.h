// The life part of the sphere around an ability: any hit breaks it, and what was in it lies there. docs/items.md.
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/entity.h"
#include "game/world/item_life.h"

namespace msr::game {

// vtable 0x006D62EC
class CPowerUpLifeComponent : public CItemLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xD0;
    static CClass s_class;   // @ 0x00791000
    static void declare(Declare<CPowerUpLifeComponent>& d);          // @ 0x0039C1FC
    const CClass* get_class() const override { return &s_class; }

    CPowerUpLifeComponent() = default;                               // @ 0x0039C338
    ~CPowerUpLifeComponent() override;                               // what it still holds goes with it. @ 0x0039C370
    void pre_begin_play() override;                                  // @ 0x0039BDC0
    void begin_play() override;                                      // @ 0x0039C304
    void player_is_reset(Blackboard& kept) override;                 // @ 0x0039C298
    bool breaks(Hit& hit) override;                                  // @ 0x0039BF60

    EntityHandle m_item;                             // +0xC8, what it holds: made with it, and off until it breaks
    StringId m_actor;                                // +0xCC, of that

 private:
    void take_actor(MemoryStream& given);                            // "SetCustomParams". @ 0x0039C1AC
    void make_item();                                                // vtable +0xBC. @ 0x0039BDE4
};

}  // namespace msr::game
