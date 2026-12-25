// The two modes of an open menu, INGAME_MENU and MAP_MENU, and what the game itself does for one: its sound fades out and its
// world stands still behind a blurred picture. docs/game-object.md, "What each one does".
#include <bit>
#include <cstdint>

#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/math/interpolate.h"
#include "game/script/script_host.h"
#include "game/tunables/world_tunables.h"

namespace msr::game {

namespace {

constexpr float kSoundFadeSeconds = 0.14f;   // at 0x00270C20
constexpr float kBlurRate = 4.0f;            // at 0x002D7280, 0x00273984

// The end of 0x002D70F4, and all of 0x00273858: the picture blurs within about a second, and is sharp under a fade.
float blur_more(float blur) {
    if (g_game->m_first_fade.m_is_out)
        blur = 0.0f;
    else
        blur = interpolate(blur, 1.0f, crt::canonical(g_clock->m_delta * kBlurRate));
    set_menu_blur(blur);
    return blur;
}

void call_leave_function(String& function) {
    if (!*function.c_str())
        return;
    script::call(function.c_str());
    function.set("");
}

// The main menu needs INGAME to unload the scenario, so it is entered, and left at once.
void pass_through_ingame(GameMode& ingame, const char* from) {
    ingame.enter(String(from));
    ingame.leave(String("MAINMENU"));
}

}  // namespace

void GameObject::fade_sound_for_menu(bool fades) {
    if (m_menu_fades_sound == fades)
        return;
    m_sound_is_paused = false;
    if (fades) {
        m_volume_before = sound_volume(kSoundGroup5);
        set_music_volume(CTunableMusicVolume::s_tunable.in_menu);
        set_sound_volume(kSoundGroup0, 0.0f, kSoundFadeSeconds);
        set_sound_volume(kSoundGroup5, 0.0f, kSoundFadeSeconds);
        pause_sound_group(kSoundGroup0);
    } else {
        set_music_volume(1.0f);
        pause_sounds(false);
        resume_sound_group(kSoundGroup5);
        resume_sound_group(kSoundGroup0);
        set_sound_volume(kSoundGroup0, 1.0f, kSoundFadeSeconds);
        set_sound_volume(kSoundGroup5, m_volume_before, kSoundFadeSeconds);
        m_volume_before = -1.0f;
    }
    m_menu_fades_sound = fades;
}

void GameObject::show_phase_displacement(bool shown) {
    if (time_is_displaced())
        show_displaced_time(shown);
}

void IngameMenuMode::step(float delta) {
    script::make_delayed_calls(delta, is_paused());
    m_blur = blur_more(m_blur);
}

// Left out: the menu's name, made and dropped at once.
void IngameMenuMode::enter(const String& previous) {
    tell_renderer_of_menu(true);
    GameMode::enter(previous);
    m_blur = 0.0f;
    call_449AE0();
    if (previous == "INGAME") {
        g_game->show_phase_displacement(false);
        g_game->fade_sound_for_menu(true);
        let_world_move(false);
    }
}

void IngameMenuMode::give_back_game() {
    if (m_closes_menus)
        script::call("menu_root.PopAllItems");
    g_game->show_phase_displacement(true);
    let_world_move(true);
    g_game->fade_sound_for_menu(false);
}

void IngameMenuMode::leave(const String& next) {
    tell_renderer_of_menu(false);
    call_leave_function(m_leave_function);
    if (next == "MAINMENU") {
        if (GameMode* const ingame = g_game->find_mode(String("INGAME"))) {
            give_back_game();
            pass_through_ingame(*ingame, "INGAME_MENU");
            m_blur = 0.0f;
            set_menu_blur(m_blur);
        }
    } else if (next == "INGAME") {
        give_back_game();
    }
    m_closes_menus = false;
}

void MapMenuMode::step(float) { m_blur = blur_more(m_blur); }

void MapMenuMode::enter(const String& previous) {
    GameMode::enter(previous);
    m_blur = 0.0f;
    call_449AE0();
    if (previous == "INGAME") {
        g_game->fade_sound_for_menu(true);
        step_world(g_clock->m_delta);
        let_world_move(false);
    }
}

void MapMenuMode::give_back_game() {
    if (m_closes_menus)
        script::call("menu_root.PopAllItems");
    let_world_move(true);
    g_game->fade_sound_for_menu(false);
}

void MapMenuMode::leave(const String& next) {
    call_leave_function(m_leave_function);
    if (next == "MAINMENU") {
        if (GameMode* const ingame = g_game->find_mode(String("INGAME"))) {
            give_back_game();
            pass_through_ingame(*ingame, "MAP_MENU");
            m_blur = 0.0f;
            set_menu_blur(m_blur);
        }
    } else if (next == "INGAME") {
        give_back_game();
    }
    m_closes_menus = false;
    close_debug_menu();
    let_music_volume_change();
}

}  // namespace msr::game
