#include "game/menus/menu_parts.h"

#include "game/menus/menu_manager.h"
#include "game/menus/widget_requests.h"

namespace msr::game {

void start_widget(CDisplayObject& widget, const StringId& name, NamedValues* values) {
    widget.set_up(name, values);
    if (!widget.m_is_on_redraw_list &&
        (widget.mF0 || widget.m_needs_redraw || (widget.on_stage().m_enabled && widget.has_effect_going())))
        redraw_later(widget);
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
