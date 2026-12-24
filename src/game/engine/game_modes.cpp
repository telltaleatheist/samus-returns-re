#include "game/engine/game_modes.h"

#include <cstring>
#include <iterator>

#include "game/engine/game_steps.h"
#include "game/script/script_host.h"

namespace msr::game {

GameMode::GameMode(const char* name) : m_name(name) {}
GameMode::~GameMode() = default;
void GameMode::step(float) {}

// The number of a name that isn't among these is INGAME's.
void GameMode::enter(const String&) {
    static constexpr const char* kNames[] = {"NO_MUSIC", "MAINMENU", "INGAME", "INGAME_MENU", "MAP_MENU", "CREDITS"};
    int32_t number = 3;
    for (size_t i = 0; i < std::size(kNames); ++i)
        if (std::strcmp(m_name.c_str(), kNames[i]) == 0)
            number = static_cast<int32_t>(i) + 1;
    choose_mode_sounds(number);
}

void GameMode::leave(const String&) {}
void GameMode::set_up() {}
bool GameMode::steps_while_paused() const { return false; }
void GameMode::on_start() {}
void GameMode::on_stick(float, float) {}
void GameMode::on_accept() {}
void GameMode::v44() {}

IngameMode::IngameMode() : GameMode("INGAME") {}
bool IngameMode::steps_while_paused() const { return true; }
bool IngameMode::is_paused() const { return m_paused || menus_pause_game(); }

bool IngameMode::toggle_pause() {
    m_paused = !m_paused;
    show_main_layer(!is_paused() || free_camera_has_controls());
    return m_paused;
}

MainMenuMode::MainMenuMode() : GameMode("MAINMENU") {}
void MainMenuMode::set_up() {
    m48.set("");
    m_hears_start = false;
}
bool MainMenuMode::is_paused() const { return false; }
bool MainMenuMode::toggle_pause() { return false; }
void MainMenuMode::on_start() { script::call("Init.LoadNewGame"); }

IngameMenuMode::IngameMenuMode() : GameMode("INGAME_MENU") {}
bool IngameMenuMode::steps_while_paused() const { return true; }
bool IngameMenuMode::is_paused() const { return true; }
bool IngameMenuMode::toggle_pause() { return true; }

MapMenuMode::MapMenuMode() : GameMode("MAP_MENU") {}
bool MapMenuMode::steps_while_paused() const { return true; }
bool MapMenuMode::is_paused() const { return true; }
bool MapMenuMode::toggle_pause() { return true; }

CutsceneMode::CutsceneMode() : GameMode("CUTSCENE") {}
bool CutsceneMode::is_paused() const { return m_paused; }
bool CutsceneMode::toggle_pause() { return m_paused = !m_paused; }

void CutsceneMode::on_start() {
    if (!m20) {
        skip_cutscene();
    } else if (cutscene_is_playing() && !m21) {
        call_59CD00();
        m21 = true;
    }
}

CreditsMode::CreditsMode() : GameMode("CREDITS") {
    m_hears_stick = true;
    m_hears_accept = true;
}
void CreditsMode::set_up() { m_hears_start = true; }
bool CreditsMode::is_paused() const { return false; }
bool CreditsMode::toggle_pause() { return false; }

IntroLogosMode::IntroLogosMode() : GameMode("INTROLOGOS") {}
bool IntroLogosMode::is_paused() const { return false; }
bool IntroLogosMode::toggle_pause() { return false; }
void IntroLogosMode::on_start() { script::call("Init.LoadNewGame"); }

RecoveryMode::RecoveryMode() : GameMode("RECOVERY") {}
void RecoveryMode::leave(const String&) {}
void RecoveryMode::set_up() {}
bool RecoveryMode::is_paused() const { return false; }
bool RecoveryMode::toggle_pause() { return false; }

LoadingMode::LoadingMode() : GameMode("LOADING") {}
bool LoadingMode::is_paused() const { return m_paused; }
bool LoadingMode::toggle_pause() { return m_paused = !m_paused; }

}  // namespace msr::game
