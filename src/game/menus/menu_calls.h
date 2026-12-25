// What the widgets call that isn't ported, most of it the manager's (the object at *0x0076F32C): each a function with the
// original's address, that does nothing or as little as the widgets can't do without. One that is ported moves to its own
// file, and its line goes. docs/menus.md, "What the widgets ask the manager".
#pragma once
#include <memory>
#include <optional>

#include "game/base/string_id.h"
#include "game/math/vector2.h"
#include "game/menus/event_handlers.h"

namespace msr::text {
class Font;
}

namespace msr::game {

class CDisplayObject;
struct LineItem;
struct MenuStage;
struct PictureItem;
struct SceneCamera;
class SpriteItem;
struct TouchShape;

// Puts it on the list of widgets to draw anew, and notes that in the widget (+0xEF). 0x001C9F88
void redraw_later(CDisplayObject& widget);
// The order of the widgets has to be worked out again. 0x001C9F7C
void sort_widgets();

// The list of the widgets that can have the focus, in the order of their focus numbers.
void add_to_focus_list(CDisplayObject& widget);        // 0x001C9DDC
void take_from_focus_list(CDisplayObject& widget);     // 0x00169CF0, which takes the focus from it too
void focus_number_changed(CDisplayObject& widget);     // 0x0044A53C

// Takes it out of its parent and deletes it, or puts that off when it is on the redraw list and the manager is at work on
// it. 0x0018C774; ours always does it at once
void delete_widget(CDisplayObject& widget);

// Tells the widget and its parents. 0x0018E2B8, 0x0018C52C, 0x0018E3D4
void send_event(CDisplayObject& widget, EventKind kind);

// The stages by name and number. None of either: nothing.
std::optional<int32_t> stage_called(const StringId& name);   // 0x0044C880
const char* stage_name(int32_t stage);                       // 0x0018C730

const TouchShape* touch_shape(uint32_t name);                // by its name's hash, or null. 0x0044BB80

// A handler that calls a script's function of that name. 0x00316968, 0x004F3C74; ours does nothing when it is called
std::unique_ptr<EventHandler> script_handler(const char* function);

// The stage "Down" in pixels. The original has the numbers written in where it needs them (0x00516BB4).
Vector2 lower_screen();

// The size of a pass's part of the screen in pixels, from the scene; left alone past the last pass.
void pass_size(int32_t pass, int32_t& width, int32_t& height);

// What a stage asks of the scene that isn't ported: what its pass shows, and the camera it is seen by.
void empty_pass(int32_t pass);                                     // 0x00175A28
void fill_pass(int32_t pass);                                      // 0x00175B10: a new layer without objects
void make_camera(MenuStage& stage);                                // 0x00150770: one of the stage's own, in place of the last
void show_through(const SceneCamera* camera, int32_t pass);        // 0x0015548C
bool sees_through(const SceneCamera* camera, int32_t pass);        // 0x00158FFC
void delete_camera(const SceneCamera* camera, int32_t pass);       // 0x0019B120
// A text or a picture of a label's in the layer that a stage shows, and out of it again, with nothing left of it. Null when it
// can't be made; taking off null does nothing. In label_items.cpp
LineItem* put_text_on(int32_t stage, const text::Font& font);         // 0x00449774
void take_off(LineItem* item, int32_t stage);                         // 0x00449AD0
PictureItem* put_picture_on(int32_t stage, const char* texture);      // 0x00449964
void take_off(PictureItem* item, int32_t stage);                      // 0x001F451C
// Tells every widget that this picture is about to go: the root's slot +0x3C, which CDisplayObject::v3C is.
void picture_goes(const SpriteItem& item);

// What a sprite asks of the picture that is drawn for it, besides what a label does (label_items.h).
int32_t layer_of(const PictureItem& item);                         // the pass it was put on: +0x04, bits 12 to 15
Vector2 texture_size(const PictureItem& item);                     // in pixels: +0x48 and +0x4C of what is at +0x138
void set_turning(PictureItem& item, float turning);                // +0x50 of what is at +0x138
void set_smooth(PictureItem& item, bool smooth);                   // ScreenPicture::m_smooth, and 0x005546A4
void set_shown_to(PictureItem& item, int32_t shown_to);            // ScreenPicture::m_shown_to
void set_per_eye(PictureItem& item, bool per_eye);                 // ScreenPicture::m_per_eye
void set_second_color(PictureItem& item, bool used);               // 0x00153A88, with 0 when it is used

bool holds_point(const TouchShape& shape, const Vector2& point);   // 0x006BE234, with 0 as its third argument

}  // namespace msr::game
