// What a widget asks of the menus' manager (*0x0076F32C). docs/menus.md, "What the widgets ask the manager".
#pragma once
#include <cstdint>
#include <optional>

#include "game/base/string_id.h"

namespace msr::game {

class CDisplayObject;
class SpriteItem;

// Puts it on the list of widgets to draw anew, and notes that in the widget. It isn't looked for there first.
void redraw_later(CDisplayObject& widget);             // @ 0x001C9F88
// The order of the widgets has to be worked out again.
void sort_widgets();                                   // @ 0x001C9F7C
// Takes it out of its parent, apart and off the list, and deletes it. While the manager draws widgets anew, one that is on
// the list only goes when all are done, if it is still there then.
void delete_widget(CDisplayObject& widget);            // @ 0x0018C774

// The list of the widgets that can have the focus, in the order of their focus numbers. In focus.cpp.
void add_to_focus_list(CDisplayObject& widget);        // @ 0x001C9DDC
void take_from_focus_list(CDisplayObject& widget);     // @ 0x00169CF0, which takes the focus from it too
void focus_number_changed(CDisplayObject& widget);     // @ 0x0044A53C

// The stages by name and number. None of either: nothing.
std::optional<int32_t> stage_called(const StringId& name);
const char* stage_name(int32_t stage);

// Tells every widget that this picture is about to go, through its slot +0x3C.
void picture_goes(const SpriteItem& item);             // in 0x0044B8E8

}  // namespace msr::game
