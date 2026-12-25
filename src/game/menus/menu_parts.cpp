#include "game/menus/menu_parts.h"

#include "game/menus/menu_manager.h"

namespace msr::game {

CSprite* make_sprite(const StringId& name, const String& picture) {
    SpriteItem* const item = sprite_sheets().item(picture);
    if (!item) return nullptr;
    auto* const sprite = new CSprite;
    start_widget(*sprite, name, nullptr);
    sprite->set_picture(item);
    return sprite;
}

CDisplayObjectContainer* make_container(const StringId& name, NamedValues* values) {
    auto* const container = new CDisplayObjectContainer;
    start_widget(*container, name, values);
    return container;
}

}  // namespace msr::game
