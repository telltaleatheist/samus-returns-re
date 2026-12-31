// The native functions that make the menus' widgets and set them.
#include "game/engine/game_object.h"
#include "game/menus/display_container.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/label.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite.h"
#include "game/menus/stage.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"
#include "game/script/object_types.h"
#include "game/text/fonts.h"
#include "game/world/tutorial_message.h"

namespace msr::script {

namespace {

using game::CDisplayObject;

// By the names from the root on, with points between them. @ 0x0044A4D8
CDisplayObject* widget_called(const char* path) {
    game::CDisplayObjectContainer* const root = game::g_menus->m_root;
    const String name(path);
    return !root || name == "[Root]" ? root : root->find(name);
}

game::CIngameMenu* menu_of_play() { return game::g_game ? static_cast<game::CIngameMenu*>(game::g_game->m_menu_of_play.get()) : nullptr; }

// The widget a script means: one of its own, or one by its path. Null when it is gone or isn't there. @ 0x00238DF0
CDisplayObject* widget_at(lua_State* L, int argument) {
    switch (lua_type(L, argument)) {
        case LUA_TSTRING: return widget_called(lua_tostring(L, argument));
        case LUA_TUSERDATA:
            return static_cast<CDisplayObject*>(static_cast<const ObjectRef*>(luaL_checkudata(L, argument, kDisplayObjectType))->get());
        default: return nullptr;
    }
}

// The first argument when it is a widget of that class.
template <class T> T* first_as(lua_State* L) {
    CDisplayObject* const widget = widget_at(L, 1);
    return widget && is_a(*widget, &T::s_class) ? static_cast<T*>(widget) : nullptr;
}

CDisplayObject* make(const char* name, const char* class_name, const Properties& given) {
    NamedValues properties;
    fill(properties, given);
    return game::g_menus->make_widget(StringId(name), String(class_name), &properties);
}

int give(lua_State* L, CDisplayObject* widget) {
    if (!widget) return 0;
    push_widget(L, *widget);
    return 1;
}

}  // namespace

int get_widget(lua_State* L) {
    const char* path = nullptr;
    return read_arguments(L, "s", &path) ? give(L, widget_called(path)) : 0;
}

int make_widget(lua_State* L) {
    const char* name = "";
    const char* class_name = "";
    Properties properties;
    return read_arguments(L, "sst", &name, &class_name, &properties) ? give(L, make(name, class_name, properties)) : 0;
}

// The new one is given even when the first widget is no container, or already has one of that name: then it is in nothing.
int make_widget_in(lua_State* L) {
    const char* name = "";
    const char* class_name = "";
    Properties properties;
    CDisplayObject* const in = widget_at(L, 1);
    if (!in || !read_arguments(L, "_sst", &name, &class_name, &properties)) return 0;
    CDisplayObject* const made = make(name, class_name, properties);
    if (made && is_a(*in, &game::CDisplayObjectContainer::s_class)) static_cast<game::CDisplayObjectContainer*>(in)->add(*made);
    return give(L, made);
}

int make_composition(lua_State* L) {
    const char* name = "";
    const char* composition = "";
    Properties properties;
    return read_arguments(L, "sst", &name, &composition, &properties)
               ? give(L, game::make_composition(String(name), String(composition), &properties))
               : 0;
}

int create_hud_root(lua_State* L) {
    Properties properties;
    properties.set(StringId("X"), 0.0f);
    properties.set(StringId("Y"), 0.0f);
    properties.set(StringId("Enabled"), false);
    properties.set(StringId("Focusable"), true);
    properties.set(StringId("FocusIdx"), int32_t{-1});
    const String name("IngameMenuComposition");
    CDisplayObject* const made = game::make_composition(name, name, &properties);
    if (made) made->set_stage(game::kStageDown);   // FIX (A): the original sets it through null
    return give(L, made);
}

int set_properties(lua_State* L) {
    Properties given;
    CDisplayObject* const widget = widget_at(L, 1);
    if (widget && read_arguments(L, "_t", &given)) {
        NamedValues properties;
        fill(properties, given);
        widget->set_properties(properties);
    }
    return 0;
}

int set_sprite_second_color(lua_State* L) {
    bool used = true;
    if (widget_at(L, 1) && read_arguments(L, "_b", &used))
        if (auto* const sprite = first_as<game::CSprite>(L)) sprite->set_second_color(used);
    return 0;
}

int set_sprite_smooth(lua_State* L) {
    bool smooth = true;
    if (widget_at(L, 1) && read_arguments(L, "_b", &smooth))
        if (auto* const sprite = first_as<game::CSprite>(L)) sprite->set_smooth(smooth);
    return 0;
}

int set_label_text(lua_State* L) {
    const char* text = "";
    if (auto* const label = first_as<game::CLabel>(L); label && read_arguments(L, "_s", &text)) label->set_text(String(text));
    return 0;
}

int add_font(lua_State* L) {
    const char* name = "";
    const char* file = "";
    const char* other = "";
    int32_t number = 0;
    bool flag = false;
    if (read_arguments(L, "sssib", &name, &file, &other, &number, &flag))
        text::g_fonts->name(name, {file, other, number >= 0 && number < 3 ? uint32_t(number) : 0, flag});
    return 0;
}

// FIX (A): of these eleven, the original reads through null when there is no such menu, as in the messages' below.
int leave_hud(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->rest();
    return 0;
}

int set_elevator(lua_State* L) {
    const char* name = "";
    bool goes_down = false;
    if (!read_arguments(L, "sb", &name, &goes_down)) return 0;
    if (game::CIngameMenu* const menu = menu_of_play()) menu->set_elevator(name, goes_down);
    return 0;
}

int show_ride(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->show_ride(false);
    return 0;
}

int show_ride_again(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->show_ride(true);
    return 0;
}

int show_new_item(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->show_new_item(false);
    return 0;
}

int show_new_ability(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->show_new_item(true);
    return 0;
}

int end_ride(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->end_ride();
    return 0;
}

int come_back_to_hud(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->play_with_hud();
    return 0;
}

int come_back_from_ride(lua_State* L) {
    come_back_to_hud(L);
    game::lock_panels();
    return 0;
}

int lock_all_panels(lua_State*) {
    game::lock_panels();
    return 0;
}

int lock_panels(lua_State* L) {
    game::LitPanels lit;
    if (read_arguments(L, "bbbb", &lit.upper, &lit.lower, &lit.side, &lit.map)) game::lock_panels(lit);
    return 0;
}

int unlock_panels(lua_State*) {
    game::unlock_panels();
    return 0;
}

int keep_lock_from_abilities(lua_State* L) {
    bool keeps = false;
    if (read_arguments(L, "b", &keeps)) game::let_abilities_unlock(!keeps);
    return 0;
}

int show_aeion_at_once(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->show_aeion_at_once();
    return 0;
}

int fill_aeion(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->fill_aeion();
    return 0;
}

int grow_aeion_as_ever(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->grow_aeion_as_ever();
    return 0;
}

int bring_aeion_back(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->bring_aeion_back();
    return 0;
}

int let_hud_follow(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->let_play_follow(true);
    return 0;
}

// The sign for a Metroid nearby. FIX (A): without the menu of play the first two write through null in the original.
int force_metroid_radar(lua_State* L) {
    int32_t finds = 0;
    float nearness = 0;
    bool is_heard = false, at_fight = false;
    game::MetroidRadar* const radar = game::metroid_radar();
    if (read_arguments(L, "ifbb", &finds, &nearness, &is_heard, &at_fight) && radar) radar->force(finds, nearness, is_heard, at_fight);
    return 0;
}

int let_metroid_radar_go(lua_State*) {
    if (game::MetroidRadar* const radar = game::metroid_radar()) radar->let_go();
    return 0;
}

int is_metroid_radar_heard(lua_State* L) {
    const game::MetroidRadar* const radar = game::metroid_radar();
    lua_pushboolean(L, radar && !radar->m_is_silent);
    return 1;
}

int let_metroid_radar_be_heard(lua_State* L) {
    bool is_heard = false;
    game::MetroidRadar* const radar = game::metroid_radar();
    if (read_arguments(L, "b", &is_heard) && radar) radar->m_is_silent = !is_heard;
    return 0;
}

int keep_hud_away(lua_State*) {
    if (game::CIngameMenu* const menu = menu_of_play()) menu->let_play_follow(false);
    return 0;
}

// A text or a question, and the functions for yes and no, "" for none.
int launch_message(lua_State* L) {
    const char *text = "", *yes = "", *no = "";
    read_arguments(L, "sss", &text, &yes, &no);
    if (game::CIngameMenu* const menu = menu_of_play()) menu->m_message.ask(String(text), String(yes), String(no));
    return 0;
}

int start_melee_tutorial(lua_State*) {
    game::show_tutorial_message(game::TutorialMessage::kMelee);
    return 0;
}

int end_melee_tutorial(lua_State*) {
    game::drop_tutorial_message(false);
    return 0;
}

int start_melee_reminder(lua_State*) {
    if (menu_of_play()) game::show_tutorial_message(game::TutorialMessage::kMeleeAgain);
    return 0;
}

int end_melee_reminder(lua_State*) {
    if (menu_of_play()) game::drop_tutorial_message();
    return 0;
}

int force_end_melee_reminder(lua_State*) {
    if (menu_of_play()) game::forget_tutorial_message();
    return 0;
}

// How these three begin: a text, and the function that is called at the end.
static bool read_message(lua_State* L, String* text, String* then) {
    const char *first = "", *second = "";
    read_arguments(L, "ss", &first, &second);
    *text = String(first), *then = String(second);
    return menu_of_play() != nullptr;
}

int launch_message_item(lua_State* L) {
    String text, then;
    if (read_message(L, &text, &then)) menu_of_play()->m_message.tell_tank(text, then);
    return 0;
}

int launch_message_power_up(lua_State* L) {
    String text, then;
    if (read_message(L, &text, &then)) menu_of_play()->m_message.tell_ability(text, then, false);
    return 0;
}

int launch_message_ability(lua_State* L) {
    String text, then;
    if (read_message(L, &text, &then)) menu_of_play()->m_message.tell_ability(text, then, true);
    if (game::g_game) game::g_game->keep(String("AfterNewAbilityAcquired"), String(""), {});
    return 0;
}

int launch_message_sequence(lua_State* L) {
    int32_t which = -1;
    read_arguments(L, "i", &which);
    if (game::CIngameMenu* const menu = menu_of_play()) menu->m_message.tell(game::MessageWindow::Kind(which));
    return 0;
}

int set_music_and_sounds_in_menu(lua_State* L) {
    bool fades = false;
    if (read_arguments(L, "b", &fades) && game::g_game) game::g_game->fade_sound_for_menu(fades);
    return 0;
}

// The menu of play is meant, whatever the name says.
int main_menu_go_to_state(lua_State* L) {
    int32_t state = -1;
    if (!read_arguments(L, "i", &state)) return 0;
    if (game::CIngameMenu* const menu = menu_of_play()) menu->go_to_state(state, true, false, true);
    return 0;
}

}  // namespace msr::script
