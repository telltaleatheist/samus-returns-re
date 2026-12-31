// The widgets that can have the focus, by their focus numbers. docs/menus.md, "The focus".
#pragma once
#include <cstdint>

namespace msr::game {

class CDisplayObject;

struct FocusNode {
    static constexpr uint32_t k3dsSize = 0xC;
    CDisplayObject* m_widget;          // +0x00
    FocusNode* m_next;                 // +0x04
    FocusNode* m_before;               // +0x08
};

class FocusList {
 public:
    static constexpr uint32_t k3dsSize = 0x40;
    FocusList() = default;
    ~FocusList();                              // the nodes only: the widgets stay, as with the menus' manager
    FocusList(const FocusList&) = delete;
    FocusList& operator=(const FocusList&) = delete;

    // Behind those with a number up to its own, and before those with a higher one or one below 0; with one below 0 itself, at
    // the end. Nothing happens when it is there already.
    void add(CDisplayObject& widget);          // most of 0x001C9DDC
    void remove(const CDisplayObject& widget);   // the end of 0x00169CF0
    FocusNode* find(const CDisplayObject* widget) const;   // inline at 0x0014F514, null when it isn't there

    // +0x00 not kept, 4 bytes: its vtable
    uint32_t m_count = 0;              // +0x04
    FocusNode* m_first = nullptr;      // +0x08
    FocusNode* m_last = nullptr;       // +0x0C
    // +0x10 not kept, 1 byte: the tag its memory is counted under
    // +0x14 not kept, 4 bytes, the allocator: ours uses new
    // +0x18 not kept, 40 bytes: the original's room for its nodes
};

}  // namespace msr::game
