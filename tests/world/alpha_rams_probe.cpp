// The game itself, without a window, with the first Metroid's ram, and all that Samus does comes from the keyboard. She is put before the passage to it and given the Morph Ball. She breaks the block in the passage with a
// missile, goes through as the ball, and the fight begins. It warns, rams her as she stands there, and takes her energy; as she runs from it and jumps, it misses. Then she stands still with little energy left until it kills
// her, and is back at the start point before the fight. She goes in again, jumps over its rams, kills it with the missiles that she fires at it, and goes out through its door, which she shoots open.
#include "alpha_in_play.h"

#include <map>
#include <utility>

#include "game/engine/game_modes.h"
#include "game/menus/ingame_menu.h"
#include "game/world/animation_component.h"
#include "game/world/player_life.h"
#include "game/world/player_movement.h"

namespace {

using State = CAerialRammingAttack::State;
constexpr float kPassageEnds = -4400, kInside = -3900;

CEntity& her() { return *game_entities().m_player.get(); }
Vector3 here() { return her().place.place(); }
float energy() { return life_of(her())->life(); }
CPlayerMovement& movement() { return dynamic_cast<CPlayerMovement&>(*her().way(Way::kMovement)); }
bool is_ball() { return &her() == game_entities().m_second_player.get(); }
bool is_ignored() { return dynamic_cast<const CInputComponent*>(her().way(Way::kInput))->is_input_ignored(); }
CIngameMenu* play_menu() { return static_cast<CIngameMenu*>(static_cast<IngameMode*>(g_game->find_mode(String("INGAME")))->m_menu.get()); }

// The keys as the game has them from the start: these are down in this step, and all the others up.
constexpr SDL_Scancode kUp = SDL_SCANCODE_W, kDown = SDL_SCANCODE_S, kLeft = SDL_SCANCODE_A, kRight = SDL_SCANCODE_D, kFreely = SDL_SCANCODE_Q, kMissiles = SDL_SCANCODE_E, kFires = SDL_SCANCODE_J, kJumps = SDL_SCANCODE_K;
void press(const std::vector<SDL_Scancode>& keys) {
    static std::map<SDL_Scancode, bool> is_down;
    for (const SDL_Scancode each : {kUp, kDown, kLeft, kRight, kFreely, kMissiles, kFires, kJumps}) {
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

const Part kParts[] = {
    {"she comes to it", 400, [](uint32_t since) {
        if (since == 0) her().put_at(ground_under(her(), thing("TG_SetCheckpoint_001_Alpha_001")->place.place()));
        return goes_in(since, "first");
    }},
    {"it rams her", 600, [](uint32_t) {
        static uint32_t warned = 0, rammed = 0;
        static float fastest = 0, before = 0;
        const Alpha it = alpha();
        const CAerialRammingAttack& ram = it.ai->m_ram;
        if (ram.m_state == State::kWarns) ++warned, before = energy();
        if (warned == 34 && !rammed) save("alpha_warns");
        if (ram.m_state == State::kRams) ++rammed, fastest = std::max(fastest, dynamic_cast<CMovementComponent*>(it.own->way(Way::kMovement))->real_speed_length);
        if (ram.m_state == State::kRams && rammed % 3 == 0) save("alpha_rams_" + std::to_string(rammed));
        if (ram.m_state == State::kGlides && ram.m_glided_for < 0.05f) save("alpha_impact");
        if (rammed == 0 || ram.m_state != State::kOver) return false;
        std::printf("  it warned for %u steps and rammed for %u, with up to %.0f a second; it took %.0f\n", warned, rammed, double(fastest), double(before - energy()));
        check(warned >= 30, "it warns for a second");
        check(rammed > 3 && fastest > 1500, "it rams, faster than it flies otherwise");
        check(ram.m_stopped && before - energy() == 14, "it comes upon her and takes her energy");
        return true;
    }},
    {"she runs from it", 300, [](uint32_t) {
        static float before = 0;
        static bool rammed = false;
        const Alpha it = alpha();
        const State state = it.ai->m_ram.m_state;
        if (state == State::kWarns) before = energy();
        rammed |= state == State::kRams;
        if (state == State::kRams || state == State::kBrakes) press({kRight, kJumps}); else press({});
        if (!rammed || state != State::kOver) return false;
        check(energy() == before, "it misses her as she runs from under it");
        return true;
    }},
    {"it kills her", 500, [](uint32_t since) {
        press({});
        CLifeComponent& life = *life_of(her());
        if (since == 0) life.set_life(10, false);              // so that the next one is enough
        if (!life.is_dead()) return false;
        check(alpha() && alpha().ai->m_ram.m_state >= State::kRams, "it rams her until she dies of it");
        return true;
    }},
    {"she is back", 700, [](uint32_t since) {
        if (since < 60 || life_of(her())->is_dead()) {
            if (play_menu()->m_state == CIngameMenu::kAfterDeath && !play_menu()->m_is_changing) play_menu()->go_to_state(CIngameMenu::kResting, true, false, false);
            return false;
        }
        if (since < 200) return false;
        const Vector3 at = thing("ST_SG_Alpha_001")->place.place();
        check(!alpha() && std::hypot(at.x - here().x, at.y - here().y) < 60, "she is back before the fight");
        return true;
    }},
    {"the fight begins again", 400, [](uint32_t since) { return goes_in(since, "again"); }},
    {"she shoots it", 2400, [](uint32_t since) {
        static uint32_t fired = 0;
        static float last = 700;
        const Alpha it = alpha();
        if (it.life->life() != last) std::printf("  step %u: it has %.0f, she %.0f\n", since, double(it.life->life()), double(energy())), last = it.life->life();
        if (it.life->is_dead() || life_of(her())->is_dead()) {
            press({});
            check(it.life->is_dead(), "she kills it with the missiles that she fires");
            return true;
        }
        // She jumps over it as it rams. Else she stands and aims at it, in the one of eight directions that is nearest, and fires as it is there.
        const State state = it.ai->m_ram.m_state;
        const float x = it.at().x - here().x, y = it.at().y - here().y - 20, angle = std::atan2(y, x) * 180 / 3.14159265f;
        if (state == State::kRams || (state == State::kBrakes && movement().in_air)) return press({x > 0 ? kRight : kLeft, kJumps}), false;
        const int way = int(std::lround(angle / 45));
        std::vector<SDL_Scancode> keys{kFreely, kMissiles};
        if (std::abs(way) < 2) keys.push_back(kRight);
        if (std::abs(way) > 2) keys.push_back(kLeft);
        if (way > 0 && way < 4) keys.push_back(kUp);
        if (since - fired > 12 && std::fabs(angle - float(45 * way)) < 8) fired = since;
        if (since - fired < 3) keys.push_back(kFires);
        press(keys);
        return false;
    }},
    {"she goes out", 1500, [](uint32_t since) {
        press({});
        const float x = here().x;
        if (is_ignored()) return false;
        const bool shoots = door_is(CDoorLifeComponent::State::kClosed) && x > -1900 && since % 10 < 3;
        shoots ? press({kRight, kFires}) : press({kRight});
        if (x < -1250) return false;
        check(door_is(CDoorLifeComponent::State::kOpen), "she shoots its door open and goes out through it");
        return true;
    }},
};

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
    if (frame < kPut || !game_entities().m_player.get() || now == std::size(kParts)) return;
    const Part& part = kParts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    const bool over = late || part.step(frame - began);
    if (!over) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main() { return play(1950, 11); }
