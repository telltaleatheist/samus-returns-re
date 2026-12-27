// What the game's own code does again and again when it builds a menu: finds a part by name, and makes one that isn't in a
// container yet. docs/menus.md, "How the main menu is made".
#pragma once
#include <string>

#include "game/menus/display_container.h"
#include "game/menus/sprite.h"

namespace msr::game {

// The child of that name, if it is of that class or one derived from it; else null. Inline in 0x004B2FA0, with 0x004F1108.
template <class T>
T* find_part(const CDisplayObjectContainer& container, const StringId& name) {
    CDisplayObject* const child = container.child(name);
    return child && is_a(*child, &T::s_class) ? static_cast<T*>(child) : nullptr;
}

// A part that a menu keeps, null once it is gone. In the original a counted pointer for each class (0x006A605C, 0x001BFBEC,
// 0x006A60F8 and 0x0017CD88 make one).
template <class T>
class PartRef {
 public:
    PartRef& operator=(T* part) {
        m_ref = part ? ObjectRef(part) : ObjectRef();
        return *this;
    }
    T* get() const { return static_cast<T*>(static_cast<CDisplayObject*>(m_ref.get())); }

 private:
    ObjectRef m_ref;   // +0x00
};

// FIX (A), here and wherever a part is asked whether it is there: the original sets a part that the script didn't make through null.
template <class T>
T* part_of(const CDisplayObjectContainer* in, const std::string& name) {
    return in ? find_part<T>(*in, StringId(name.c_str())) : nullptr;
}

template <class T>
T* keep_part(PartRef<T>& kept, const CDisplayObjectContainer* in, const std::string& name) {
    T* const part = part_of<T>(in, name);
    kept = part;
    return part;
}

// How the main menu starts a part that it makes on the upper screen: its size its own, and no focus.
struct PartPlace {
    Vector2 m_position;
    Vector2 m_size;
    Edge m_across = Edge::kOrigin, m_down = Edge::kOrigin;
    bool m_enabled = true;
};
void place_on_top(CDisplayObject* part, const PartPlace& place);

// The picture the other way around. Inline wherever the game does it.
void flip(CSprite* sprite, bool across, bool down);

// Sets up a widget that was just made, and has it drawn if it needs it. Inline in every function that makes one.
void start_widget(CDisplayObject& widget, const StringId& name, NamedValues* values);

// A sprite with that picture of a sheet. Null, and nothing is made, when no sheet has it. @ 0x001AE520
CSprite* make_sprite(const StringId& name, const String& picture);
CDisplayObjectContainer* make_container(const StringId& name, NamedValues* values);   // @ 0x006ACBD4

}  // namespace msr::game
