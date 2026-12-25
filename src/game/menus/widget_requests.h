// What a widget asks of the menus' manager (*0x0076F32C). In menu_manager.cpp. docs/menus.md, "What the widgets ask the manager".
#pragma once

namespace msr::game {

class CDisplayObject;

// Puts it on the list of widgets to draw anew, and notes that in the widget. It isn't looked for there first.
void redraw_later(CDisplayObject& widget);             // @ 0x001C9F88
// The order of the widgets has to be worked out again.
void sort_widgets();                                   // @ 0x001C9F7C
// Takes it out of its parent, apart and off the list, and deletes it. While the manager draws widgets anew, one that is on
// the list only goes when all are done, if it is still there then.
void delete_widget(CDisplayObject& widget);            // @ 0x0018C774

}  // namespace msr::game
