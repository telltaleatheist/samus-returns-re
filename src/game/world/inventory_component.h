// What an entity has: an amount of each item, by the item's name. Samus's follows a section of the game's blackboard.
// docs/entities.md, "What Samus has".
#pragma once
#include <cstdint>

#include "game/base/ordered_table.h"
#include "game/base/string_id.h"
#include "game/world/component.h"

namespace msr::game {

// vtable 0x006D3E2C
class CInventoryComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x64;
    static CClass s_class;   // @ 0x0079AD90
    static void declare(Declare<CInventoryComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CInventoryComponent() = default;                                 // @ 0x003690A8

    float amount(const StringId& item) const;                        // 0 for one that isn't there. @ 0x001C895C
    int32_t whole_amount(const StringId& item);                      // rounded; one that isn't there is there from then on, with 0. @ 0x00186F58
    bool knows(const StringId& item) const;                          // it is there, with whatever amount. @ 0x00368CD8
    bool has(const StringId& item) const;                            // more than 0 of it. @ 0x00368F00
    void set(const StringId& item, float amount) { put(item.hash(), amount, true, true); }   // @ 0x001A9FE0
    void add(const StringId& item, float amount);                    // @ 0x00368BB0, and 0x00368BFC for a whole number

    // A section of the blackboard, by which the amounts are set, and which hears of a change. "": none. "BindToGameBlackboard", @ 0x00368E58
    void follow(const char* section);
    void renew() override;                                           // also as she becomes the ball, or herself again. @ 0x00368CEC
    void read_section();                                             // the amounts are those of its section again. @ 0x00186FB8, with 0x001AA924

    int32_t call(FunctionCall& given) override;                      // @ 0x00368F34

    uint32_t section() const { return section_; }

    // For tests.
    const OrderedTable<uint32_t, float>& amounts() const { return amounts_; }

 private:
    // tells: who listens hears of it, if it is of the one who plays. keeps: the section gets it too. @ 0x001A9FE0
    void put(uint32_t item, float amount, bool tells, bool keeps);
    void set_named(const char* item, float amount, bool tells);      // "SetItemAmount". @ 0x00368C4C

    OrderedTable<uint32_t, float> amounts_{11};                      // +0x30, by the hash of the item's name; the original has each float in memory of its own
    uint32_t section_ = 0xFFFFFFFF;                                  // +0x60, its name's hash; this: none
};

// That of the one who plays, of Samus or of the ball. Null without any. @ 0x0027109C
const CInventoryComponent* items_of_player();
const CInventoryComponent* items_for(const CEntity& entity);         // the entity's own, or else those

}  // namespace msr::game
