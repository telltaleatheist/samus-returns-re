// What the modes do in a step, on entering and on leaving, and three functions more of theirs; those of the two menus are in
// menu_modes.cpp, and the enter and leave of MAINMENU in main_menu_mode.cpp. Of all that only the calls that scripts have put off are
// ported, which five of these make, the entities' step in two, what INGAME's enter and leave do to the camera and the menu, and that each mode but RECOVERY says its music as it is entered; the rest does nothing. Their addresses are in
// game_modes.h.
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/ingame_menu.h"
#include "game/script/script_host.h"
#include "game/world/level_loading_steps.h"

namespace msr::game {

void IngameMode::step(float delta) {
    script::make_delayed_calls(delta, is_paused());
    // Left out: a cutscene that this goes on in (0x0059C40C, 0x0059CCC8).
    if (const auto* const menu = static_cast<const CIngameMenu*>(m_menu.get()); menu && !menu->m_message.m_is_open && menu->m_state == CIngameMenu::kPlay && !cutscene_is_playing()) count_time_played();
    if (is_paused()) return;
    if (m_end < 2) {                                               // then the world stands still
        step_attack_turns(delta);
        if (cutscene_is_playing()) step_played_cutscene(delta);
        if (!cutscene_is_playing()) step_entities(delta);
        step_shots(delta);
        step_pooled_pictures(delta);
    }
    if (m_end) step_end(delta);
}
void IngameMode::enter(const String& previous) {                    // only what it does to the music, the camera and the menu
    GameMode::enter(previous);                                     // out of a menu too, or no fight would have its music until the next level
    if (previous == "LOADING") return let_camera_go();
    const bool comes_back = previous == "INGAME_MENU" || previous == "MAP_MENU", is_after_credits = previous == "CREDITS";
    if (!comes_back && !is_after_credits) make_main_camera();
    if (!comes_back) make_menu_of_play(m_menu);
    if (comes_back || is_after_credits) tell_of_metroids();
}
void IngameMode::leave(const String& next) {                        // only what it does to the menu
    if (!(next == "LOADING" || next == "INGAME_MENU" || next == "MAP_MENU")) take_away_menu_of_play(m_menu);
}

void MainMenuMode::step(float delta) {
    script::make_delayed_calls(delta, is_paused());
    if (cutscene_is_playing()) step_played_cutscene(delta);
    if (!cutscene_is_playing()) step_entities(delta);
}
void MainMenuMode::v44() {}

void CutsceneMode::step(float delta) {
    script::make_delayed_calls(delta, is_paused());
    if (cutscene_is_playing()) step_played_cutscene(delta);
    count_time_played();                                           // left out: unless the cutscenes' +0x7D is set, here and in LOADING
}
void CutsceneMode::enter(const String& previous) { GameMode::enter(previous); }
void CutsceneMode::leave(const String&) {}

void CreditsMode::step(float delta) {
    if (!scenario_is_loading())
        script::make_delayed_calls(delta, is_paused());
}
void CreditsMode::enter(const String& previous) { GameMode::enter(previous); }
void CreditsMode::leave(const String&) {}
void CreditsMode::on_start() {}
void CreditsMode::v44() {}

void IntroLogosMode::step(float) {}
void IntroLogosMode::enter(const String& previous) { GameMode::enter(previous); }
void IntroLogosMode::leave(const String&) {}
void IntroLogosMode::set_up() {}

void RecoveryMode::step(float) {}
void RecoveryMode::enter(const String&) {}

void LoadingMode::step(float delta) {
    script::make_delayed_calls(delta, is_paused());
    count_time_played();
}
void LoadingMode::enter(const String& previous) { GameMode::enter(previous); }
void LoadingMode::leave(const String&) {}

}  // namespace msr::game
