// What the widgets call that isn't ported, most of it the manager's (the object at *0x0076F32C): each a function with the
// original's address, that does nothing or as little as the widgets can't do without. One that is ported moves to its own
// file, and its line goes. docs/menus.md, "What the widgets ask the manager".
#pragma once
#include <memory>

#include "game/base/string_id.h"
#include "game/math/vector2.h"
#include "game/menus/event_handlers.h"

namespace msr::text {
class Font;
}

namespace msr::game {

class CDisplayObject;
struct LineItem;
struct PictureObject;
struct TouchShape;

// Tells the widget and its parents, and gives back whether one of them stopped the event. In send_event.cpp.
// @ 0x0018C52C, with 0x0018E2B8 and 0x0018E3D4
bool send_event(CDisplayObject& widget, EventKind kind, NamedValues* values = nullptr);
// The same for kSelected, with its value "SelectedBackwards". In 0x00169A98
void send_focused(CDisplayObject& widget, bool backwards);

const TouchShape* touch_shape(uint32_t name);                // TouchShapes::find

// A handler that calls a script's function of that name. 0x00316968, 0x004F3C74; ours does nothing when it is called
std::unique_ptr<EventHandler> script_handler(const char* function);

// The stage "Down" in pixels. The original has the numbers written in where it needs them (0x00516BB4).
Vector2 lower_screen();

// The size of a pass's part of the screen in pixels, from the scene; left alone past the last pass.
void pass_size(int32_t pass, int32_t& width, int32_t& height);

// The input of a step of the menus: the pad's, as events for the widgets. It sets the manager's sticks. The touch screen's
// (the start, up to 0x00138698) isn't there yet. In menu_input.cpp. @ 0x001381B0
void take_menu_input(float seconds);
// Whether the game is being saved. The state of the save data object (*0x0076F258) is 1 then.
bool save_is_going_on();                                           // 0x001348F0

// A text or a picture of a label's in the layer that a stage shows, and out of it again, with nothing left of it. Null when it
// can't be made; taking off null does nothing. In line_items.cpp and label_items.cpp
LineItem* put_text_on(int32_t stage, const text::Font& font);         // 0x00449774
void take_off(LineItem* item, int32_t stage);                         // 0x00449AD0
PictureObject* put_picture_on(int32_t stage, const char* texture);      // make_picture_object
void take_off(PictureObject* item, int32_t stage);                      // delete_object

bool holds_point(const TouchShape& shape, const Vector2& point);   // TouchShape::holds

}  // namespace msr::game
