#include "game/reflection/class.h"

namespace msr {

CClass CTypedObject::s_class;

const CClass* CTypedObject::get_class() const { return &s_class; }

// @ 0x001D28A0
bool CClass::derives_from(const CClass* other) const {
    for (const CClass* c = this; c; c = c->parent)
        if (c == other)
            return true;
    return false;
}

// @ 0x001EB828
bool is_a(const CTypedObject& object, const CClass* type) {
    const CClass* own = object.get_class();
    return own && own->derives_from(type);
}

}  // namespace msr
