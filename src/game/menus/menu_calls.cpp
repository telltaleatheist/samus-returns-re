#include "game/menus/menu_calls.h"

#include "game/graphics/frame_drawing.h"
#include "game/menus/display_container.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite_sheet.h"

namespace msr::game {

void redraw_later(CDisplayObject&) {}
void sort_widgets() {}
void add_to_focus_list(CDisplayObject&) {}
void take_from_focus_list(CDisplayObject&) {}
void focus_number_changed(CDisplayObject&) {}
void send_event(CDisplayObject&, EventKind) {}
std::optional<int32_t> stage_called(const StringId&) { return std::nullopt; }
const char* stage_name(int32_t) { return nullptr; }
const TouchShape* touch_shape(uint32_t) { return nullptr; }

std::unique_ptr<EventHandler> script_handler(const char*) {
    struct Nothing : EventHandler {
        void handle(WidgetEvent&) override {}
    };
    return std::make_unique<Nothing>();
}

Vector2 lower_screen() { return {320, 240}; }
void picture_goes(const SpriteItem& item) {
    if (g_menus && g_menus->m_root) g_menus->m_root->v3C(&item);
}
int32_t layer_of(const PictureItem&) { return 0; }
Vector2 texture_size(const PictureItem&) { return {0, 0}; }
void set_turning(PictureItem&, float) {}
void set_smooth(PictureItem&, bool) {}
void set_shown_to(PictureItem&, int32_t) {}
void set_per_eye(PictureItem&, bool) {}
void set_second_color(PictureItem&, bool) {}
bool holds_point(const TouchShape&, const Vector2&) { return false; }

void pass_size(int32_t pass, int32_t& width, int32_t& height) { g_frame_drawing->m_scene->size_of(uint32_t(pass), width, height); }
void empty_pass(int32_t) {}
void fill_pass(int32_t) {}
void make_camera(MenuStage&) {}
void show_through(const SceneCamera*, int32_t) {}
bool sees_through(const SceneCamera*, int32_t) { return false; }
void delete_camera(const SceneCamera*, int32_t) {}

void delete_widget(CDisplayObject& widget) {
    if (widget.m_parent) widget.m_parent->remove(widget);
    widget.take_apart();
    delete &widget;
}

// Never destroyed: the sheets are the program's until its end, as the original's are.
SpriteSheets& sprite_sheets() {
    static SpriteSheets& sheets = *new SpriteSheets;
    return sheets;
}

}  // namespace msr::game
