// What an object says of its own class. docs/reflection.md has the class records and how the game fills them.
#pragma once
#include <cstdint>

namespace msr {

// The record of a class, one for each, filled at start-up by 0x005497AC. Only what ported code uses is here.
struct CClass {
    static constexpr uint32_t k3dsSize = 0x20;
    const CClass* parent;   // +0x04

    bool derives_from(const CClass* other) const;   // itself included. @ 0x001D28A0
};

// The first of the reflected classes. Its virtual functions here are those ported code calls.
// vtable 0x006CC7A8
class CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 8;
    static CClass s_class;   // @ 0x007994B0

    virtual const CClass* get_class() const;   // vtable +0x08. @ 0x005A4E58
};

// Whether an object is of a class or of one derived from it. @ 0x001EB828
bool is_a(const CTypedObject& object, const CClass* type);

}  // namespace msr
