#include "game/menus/menu_calls.h"

#include "game/graphics/frame_drawing.h"

namespace msr::game {

void send_event(CDisplayObject&, EventKind) {}
const TouchShape* touch_shape(uint32_t) { return nullptr; }

std::unique_ptr<EventHandler> script_handler(const char*) {
    struct Nothing : EventHandler {
        void handle(WidgetEvent&) override {}
    };
    return std::make_unique<Nothing>();
}

void send_focused(CDisplayObject&, bool) {}
Vector2 lower_screen() { return {320, 240}; }
int32_t layer_of(const PictureItem&) { return 0; }
Vector2 texture_size(const PictureItem&) { return {0, 0}; }
void set_turning(PictureItem&, float) {}
void set_smooth(PictureItem&, bool) {}
void set_shown_to(PictureItem&, int32_t) {}
void set_per_eye(PictureItem&, bool) {}
void set_second_color(PictureItem&, bool) {}
void take_menu_input(float) {}
bool save_is_going_on() { return false; }
bool holds_point(const TouchShape&, const Vector2&) { return false; }

void pass_size(int32_t pass, int32_t& width, int32_t& height) { g_frame_drawing->m_scene->size_of(uint32_t(pass), width, height); }
void empty_pass(int32_t) {}
void fill_pass(int32_t) {}
void make_camera(MenuStage&) {}
void show_through(const SceneCamera*, int32_t) {}
bool sees_through(const SceneCamera*, int32_t) { return false; }
void delete_camera(const SceneCamera*, int32_t) {}

}  // namespace msr::game
