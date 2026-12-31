// Entering MAINMENU: the scenario behind the menu is asked for, and the menu is made; leaving it, the menu goes. docs/game-object.md, "What each one does".
#include "game/engine/fades.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/main_loop.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_manager.h"
#include "game/menus/stage.h"
#include "game/script/script_host.h"

namespace msr::game {

void MainMenuMode::enter(const String& previous) {
    tell_renderer_of_menu(true);
    call_39AEC4();
    const bool from_credits = previous == "CREDITS";
    const auto* const credits = static_cast<const CreditsMode*>(g_game->find_mode(String("CREDITS")));
    if (!from_credits)
        for (int32_t& each : m_last_pictures) each = -1;   // 0x00140934
    const bool makes_menu = !from_credits || (credits && credits->mDD);
    if (makes_menu) {
        hold_surroundings(true);
        // The room that the title is seen in front of. @ 0x007602EC, 0x007602F0
        g_game->ask_for_scenario(String("c50_gui"), String("s010_cockpit"), String(""), StringId(), 0, String(""), String(""));
        script::call("loadingscreen.HideMainMenuLoadingScreen");
    }
    GameMode::enter(previous);
    const float black[3] = {0, 0, 0};
    g_game->m_first_fade.fade_in(0.01f, 0.01f, 0.25f, black);
    g_menus->drop_input();
    if (!*previous.c_str()) read_profile();
    m_files_are_read = false;
    read_save_summaries();
    if (makes_menu) {
        make_main_camera();
        make_main_menu(m_menu, previous);
        if (MenuStage* const scene = g_menus->stage(StringId("Scene"))) {
            scene->set_on(true);
            scene->show();
        }
        script::call("msemessage.SetTextVersionEnabled", {true});
        g_menus->bring_up_to_date(false);
    }
    allow_home(true, true);
}

void MainMenuMode::leave(const String& next) {
    if (next == "CREDITS") {
        const auto* const credits = static_cast<const CreditsMode*>(g_game->find_mode(String("CREDITS")));
        if (!credits || !credits->mDD) return;
    }
    take_away_main_menu(m_menu);
    script::call("msemessage.SetTextVersionEnabled", {false});
    if (MenuStage* const scene = g_menus->stage(StringId("Scene"))) scene->set_on(false);
    hold_surroundings(false);
    g_game->m_unload = 0xB;
    unload_all(g_game->m_unload);
}

void MainMenuMode::credits_are_over() {
    auto* const menu = static_cast<CLowerScreenMenu*>(m_menu.get());
    if (!menu || menu->m_is_changing) return;
    menu->m_back.press(false);
    play_menu_sound("gui/hud_back.wav");
    menu->go_to_state(23, false, false);
}

}  // namespace msr::game
