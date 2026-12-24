// What the nine modes do in a step, on entering and on leaving, and three functions more of theirs: not ported, so they do
// nothing. Their addresses are in game_modes.h.
#include "game/engine/game_modes.h"

namespace msr::game {

void IngameMode::step(float) {}
void IngameMode::enter(const String&) {}
void IngameMode::leave(const String&) {}

void MainMenuMode::step(float) {}
void MainMenuMode::enter(const String&) {}
void MainMenuMode::leave(const String&) {}
void MainMenuMode::v44() {}

void IngameMenuMode::step(float) {}
void IngameMenuMode::enter(const String&) {}
void IngameMenuMode::leave(const String&) {}

void MapMenuMode::step(float) {}
void MapMenuMode::enter(const String&) {}
void MapMenuMode::leave(const String&) {}

void CutsceneMode::step(float) {}
void CutsceneMode::enter(const String&) {}
void CutsceneMode::leave(const String&) {}

void CreditsMode::step(float) {}
void CreditsMode::enter(const String&) {}
void CreditsMode::leave(const String&) {}
void CreditsMode::on_start() {}
void CreditsMode::v44() {}

void IntroLogosMode::step(float) {}
void IntroLogosMode::enter(const String&) {}
void IntroLogosMode::leave(const String&) {}
void IntroLogosMode::set_up() {}

void RecoveryMode::step(float) {}
void RecoveryMode::enter(const String&) {}

void LoadingMode::step(float) {}
void LoadingMode::enter(const String&) {}
void LoadingMode::leave(const String&) {}

}  // namespace msr::game
