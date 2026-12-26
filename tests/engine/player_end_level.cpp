// What stands around the mode in test_player_end.py: a camera, and nobody else. In a file of its own, as the test's glue would have to lay out every class of these headers.
#include <cstring>

#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/component.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"
#include "game/world/player_life.h"

void camera_steps(float delta);   // the glue's
void goes_on();

namespace {
alignas(16) char lists_room[sizeof(msr::game::EntityLists)], camera_room[sizeof(msr::game::CEntity)];
}

namespace msr::game {
GameObject* g_game;
EntityLists& game_entities() { return reinterpret_cast<EntityLists&>(lists_room); }
CEntity* EntityLists::camera() { return reinterpret_cast<CEntity*>(camera_room); }
void CEntity::step(EntityLists&, float delta) { camera_steps(delta); }
CLifeComponent* life_of(const CEntity&) { return nullptr; }
void GameObject::go_back_to_checkpoint() { goes_on(); }
void GameObject::ease_speed(float, float) {}
void CPlayerLifeComponent::revived() {}
void log_once(const std::string&) {}
// The rest of the mode, so that it can be made:
GameMode::GameMode(const char* name) : m_name(name) {}
GameMode::~GameMode() {}
void GameMode::set_up() {}
void GameMode::step(float) {}
void GameMode::enter(const String&) {}
void GameMode::leave(const String&) {}
bool GameMode::steps_while_paused() const { return false; }
void GameMode::on_start() {}
void GameMode::on_stick(float, float) {}
void GameMode::on_back() {}
void GameMode::v44() {}
IngameMode::IngameMode() : GameMode("INGAME") {}
void IngameMode::step(float) {}
void IngameMode::enter(const String&) {}
void IngameMode::leave(const String&) {}
bool IngameMode::steps_while_paused() const { return true; }
bool IngameMode::is_paused() const { return false; }
bool IngameMode::toggle_pause() { return false; }
}
