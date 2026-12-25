// What the game's own code does again and again when it builds a menu: finds a part by name, and makes one that isn't in a
// container yet. docs/menus.md, "How the main menu is made".
#pragma once
#include "game/menus/display_container.h"
#include "game/menus/sprite.h"

namespace msr::game {

// The child of that name, if it is of that class or one derived from it; else null. Inline in 0x004B2FA0, with 0x004F1108.
template <class T>
T* find_part(const CDisplayObjectContainer& container, const StringId& name) {
    CDisplayObject* const child = container.child(name);
    return child && is_a(*child, &T::s_class) ? static_cast<T*>(child) : nullptr;
}

// Sets up a widget that was just made, and has it drawn if it needs it. Inline in every function that makes one.
void start_widget(CDisplayObject& widget, const StringId& name, NamedValues* values);

// A sprite with that picture of a sheet. Null, and nothing is made, when no sheet has it. @ 0x001AE520
CSprite* make_sprite(const StringId& name, const String& picture);
CDisplayObjectContainer* make_container(const StringId& name, NamedValues* values);   // @ 0x006ACBD4

}  // namespace msr::game
