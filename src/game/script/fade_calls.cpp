// The fades that scripts ask for: Game.FadeOut and the like. docs/game-object.md, "The fades".
#include "game/engine/game_object.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"

namespace msr::script {

namespace {
constexpr float kBlack[3] = {};
constexpr float kFullAlpha = 0.25f;       // at 0x00222838, 0x00221804 and in the transition's two
constexpr float kFadeInDelay = 0.1f;      // at 0x00221808, 0x002305B4
}  // namespace

int fade_out(lua_State* L) {
    float seconds;
    if (read_arguments(L, "f", &seconds))
        game::g_game->m_first_fade.fade_out(seconds, kFullAlpha, kBlack, true);
    return 0;
}

int fade_out_behind_menus(lua_State* L) {
    float seconds;
    if (read_arguments(L, "f", &seconds))
        game::g_game->m_menu_fade.fade_out(seconds);
    return 0;
}

int fade_in(lua_State* L) {
    float seconds;
    if (read_arguments(L, "f", &seconds))
        game::g_game->m_first_fade.fade_in(kFadeInDelay, seconds, kFullAlpha, kBlack);
    return 0;
}

int set_scenario_fade_in_time(lua_State* L) {
    float seconds;
    if (read_arguments(L, "f", &seconds))
        game::g_game->m_fade_in_seconds = seconds;
    return 0;
}

int transition_fade_out(lua_State*) {
    game::g_game->m_transition_fade->start();
    game::g_game->m_first_fade.fade_out(0.66f, kFullAlpha, kBlack, true);
    return 0;
}

int transition_fade_in(lua_State*) {
    game::g_game->m_first_fade.fade_in(kFadeInDelay, 0.3f, kFullAlpha, kBlack);
    return 0;
}

int step_first_fade(lua_State* L) {
    float seconds;
    if (read_arguments(L, "f", &seconds))
        game::g_game->m_first_fade.step(seconds);
    return 0;
}

int is_in_fade_out(lua_State* L) { return push_values(L, {game::g_game->m_first_fade.m_is_out}); }

}  // namespace msr::script
