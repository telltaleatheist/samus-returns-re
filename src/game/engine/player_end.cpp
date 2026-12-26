// What comes after the player's death: the time that it takes, and then the way back. docs/checkpoints.md, "After her death".
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/component.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"
#include "game/world/player_life.h"

namespace msr::game {
namespace {

constexpr float kSeconds[] = {0, 0.5f, 1.5f, 0.2f, 0.25f, 1.75f, 0.4f};   // of each part of the end

void let_boss_be_hurt(bool can) {
    const CEntity* const boss = game_entities().m_boss.get();
    if (CLifeComponent* const life = boss ? life_of(*boss) : nullptr) life->m_only_reacts = !can;
}

}  // namespace

// Left out: the camera's way there, the sounds and the music.
void IngameMode::begin_end() {
    if (m_end) return;
    let_boss_be_hurt(false);
    m_end = 1, m_end_seconds = kSeconds[1];
    g_game->ease_speed(1.0f, 0.0f);
}

void IngameMode::drop_end() {
    let_boss_be_hurt(true);
    m_end = 0;
}

// Left out: all that is seen, which is the colors and the fog that change and the third player in her place, whose step is among it.
// And what comes at the end of the fifth part: there the original opens a menu that asks whether to go on, and does so by its button (0x00489ABC). Ours goes on by itself.
void IngameMode::step_end(float delta) {
    if (m_end_seconds > 0) {
        m_end_seconds -= delta;
        if (m_end > 1 || m_end_seconds > 0) {        // only the first ends in the step that uses it up
            if (CEntity* const camera = m_end > 1 ? game_entities().camera() : nullptr) camera->step(game_entities(), delta);
            return;
        }
    }
    if (m_end == 5) {
        log_once("After Samus's death the game goes on at the checkpoint by itself, as the menu that asks for it isn't ported");
        return go_on();
    }
    if (m_end < 5) ++m_end, m_end_seconds = kSeconds[m_end];
    if (CEntity* const camera = game_entities().camera()) camera->step(game_entities(), delta);
}

// Left out: a room that brings her back on the spot (the game's +0x154), the sounds, and that a level's "GetOnDeathOverrides" may lead to the main menu: none of the cartridge's says so.
void IngameMode::go_on() {
    const EntityHandle player = game_entities().m_player;
    drop_end();
    g_game->go_back_to_checkpoint();
    if (auto* const life = player.get() ? static_cast<CPlayerLifeComponent*>(life_of(*player.get())) : nullptr) life->revived();
}

}  // namespace msr::game
