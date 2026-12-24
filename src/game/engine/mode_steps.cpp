// What the nine modes do in a step, on entering and on leaving, and three functions more of theirs. Of all that only the
// calls that scripts have put off are ported, which six modes make; the rest does nothing. Their addresses are in game_modes.h.
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/script/script_host.h"

namespace msr::game {

void IngameMode::step(float delta) { script::make_delayed_calls(delta, is_paused()); }
void IngameMode::enter(const String&) {}
void IngameMode::leave(const String&) {}

void MainMenuMode::step(float delta) { script::make_delayed_calls(delta, is_paused()); }
void MainMenuMode::enter(const String&) {}
void MainMenuMode::leave(const String&) {}
void MainMenuMode::v44() {}

void IngameMenuMode::step(float delta) { script::make_delayed_calls(delta, is_paused()); }
void IngameMenuMode::enter(const String&) {}
void IngameMenuMode::leave(const String&) {}

void MapMenuMode::step(float) {}
void MapMenuMode::enter(const String&) {}
void MapMenuMode::leave(const String&) {}

void CutsceneMode::step(float delta) { script::make_delayed_calls(delta, is_paused()); }
void CutsceneMode::enter(const String&) {}
void CutsceneMode::leave(const String&) {}

void CreditsMode::step(float delta) {
    if (!scenario_is_loading())
        script::make_delayed_calls(delta, is_paused());
}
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

void LoadingMode::step(float delta) { script::make_delayed_calls(delta, is_paused()); }
void LoadingMode::enter(const String&) {}
void LoadingMode::leave(const String&) {}

}  // namespace msr::game
