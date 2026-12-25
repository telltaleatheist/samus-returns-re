// Small pictures that something of the game has standing in a pass: made from their texture's name, and held until they are taken out again. docs/shots.md,
// "The picture of a shot".
#pragma once
#include "game/graphics/billboards.h"

namespace msr::game {

struct HeldBillboards {                                // @ 0x001733DC
    static constexpr uint32_t k3dsSize = 0xF0;

    HeldBillboards() = default;
    ~HeldBillboards();                                 // out of its pass
    HeldBillboards(const HeldBillboards&) = delete;
    HeldBillboards& operator=(const HeldBillboards&) = delete;

    void give(const Billboard* all, uint32_t count) { m_object.m_item->give(all, count), m_object.m_refilled = true; }

    resource::Resource* m_file = nullptr;              // +0x00, the texture's
    uint32_t m_marks = 0x1109F001;                     // +0x04
    // +0x08 not kept, 8 bytes: what kind it is once more, and itself
    BillboardsInPass m_object;                         // +0x10
};

// None of them yet. Null when there is no such texture; FIX (A): the original goes on with null. @ 0x00141F70
HeldBillboards* hold_billboards(const StringId& texture, int32_t pass);

}  // namespace msr::game
