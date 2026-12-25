#include "game/menus/menu_parts.h"

#include "game/menus/menu_manager.h"

namespace msr::game {

void place_on_top(CDisplayObject* part, const PartPlace& place) {
    if (!part) return;
    part->set_stage(kStageUp);
    part->set_autosize(false);
    part->set_position(place.m_position, place.m_across, place.m_down);
    part->set_size(place.m_size);
    part->set_enabled(place.m_enabled);
    part->set_focusable(false);
    part->set_focus_number(-1);
}

void flip(CSprite* sprite, bool across, bool down) {
    if (!sprite) return;
    sprite->m_flipped_across = across;
    sprite->m_flipped_down = down;
    sprite->picture_changed(CSprite::kFrameChanged);
}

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
