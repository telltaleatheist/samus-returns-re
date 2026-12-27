// The first Metroid's fight with all that Samus does done by keys: what `alpha_rams` and `alpha_grip` share. She is put before the passage to it and given the Morph Ball. The test says its parts.
#pragma once
#include "alpha_in_play.h"

#include <map>
#include <span>
#include <utility>

#include "game/engine/game_modes.h"
#include "game/menus/ingame_menu.h"
#include "game/world/player_movement.h"

namespace {

using State = CAerialRammingAttack::State;
constexpr float kPassageEnds = -4400, kInside = -3900;

CEntity& her() { return *game_entities().m_player.get(); }
Vector3 here() { return her().place.place(); }
[[maybe_unused]] float energy() { return life_of(her())->life(); }
CPlayerMovement& movement() { return dynamic_cast<CPlayerMovement&>(*her().way(Way::kMovement)); }
bool is_ball() { return &her() == game_entities().m_second_player.get(); }
[[maybe_unused]] bool is_ignored() { return dynamic_cast<const CInputComponent*>(her().way(Way::kInput))->is_input_ignored(); }
[[maybe_unused]] CIngameMenu* play_menu() { return static_cast<CIngameMenu*>(static_cast<IngameMode*>(g_game->find_mode(String("INGAME")))->m_menu.get()); }

// The keys as the game has them from the start: these are down in this step, and all the others up.
constexpr SDL_Scancode kUp = SDL_SCANCODE_W, kDown = SDL_SCANCODE_S, kLeft = SDL_SCANCODE_A, kRight = SDL_SCANCODE_D, kFreely = SDL_SCANCODE_Q, kMissiles = SDL_SCANCODE_E, kFires = SDL_SCANCODE_J, kJumps = SDL_SCANCODE_K, kStrikes = SDL_SCANCODE_I;
void press(const std::vector<SDL_Scancode>& keys) {
    static std::map<SDL_Scancode, bool> is_down;
    for (const SDL_Scancode each : {kUp, kDown, kLeft, kRight, kFreely, kMissiles, kFires, kJumps, kStrikes}) {
        const bool down = std::find(keys.begin(), keys.end(), each) != keys.end();
        if (std::exchange(is_down[each], down) == down) continue;
        SDL_Event event{};
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.scancode = each, event.key.down = down;
        keyboard->handle_event(event);
    }
}

// One after another; each is over when it says so.
struct Part {
    const char* name;
    uint32_t most;                                   // steps
    bool (*step)(uint32_t since);
};

// To the passage before its place, through that as the ball, and on to where it is.
bool goes_in(uint32_t since, const std::string& when) {
    static uint32_t stood = 0;
    if (since == 0) stood = 0;
    if (since < 20) return press({}), false;
    const Alpha it = alpha();
    if (it && it.ai->m_fights && here().x > kInside) {
        press({});
        check(fight_is_on(it) && it.life->life() == 700, when + ": she goes to it, and the fight is on");
        return true;
    }
    const float x = here().x;
    if (is_ball()) return x < kPassageEnds ? press({kRight}) : press({kUp}), false;
    if (x > kPassageEnds - 50) return press({kRight}), false;
    if (!stood && since > 30 && std::fabs(movement().real_speed.x) < 1) stood = since;
    if (!stood) return press({kRight}), false;
    const uint32_t crouches = since - stood;         // and breaks the missile's block in it
    if (crouches < 6 || (crouches > 60 && crouches % 16 < 8)) press({kDown});
    else if (crouches > 16 && crouches < 40) crouches < 30 || crouches > 33 ? press({kMissiles}) : press({kMissiles, kFires});
    else press({});
    return false;
}

extern const std::span<const Part> parts;             // the test's own

bool she_comes_to_it(uint32_t since) {
    if (since == 0) her().put_at(ground_under(her(), thing("TG_SetCheckpoint_001_Alpha_001")->place.place()));
    return goes_in(since, "first");
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper, script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", 1.0f});
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (wrong) return;
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    const bool over = late || part.step(frame - began);
    if (!over) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace
