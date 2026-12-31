// The game itself, without a window, with Samus hit while a crossing into a room with other files is dark: she loses no life then, and does again once the new part has come.
// Then she loses her last energy just before one would begin, and none does; and in the step in which one begins. Each time she comes back at the last checkpoint, and can be hurt there.
#include "by_keys.h"

#include "game/menus/ingame_menu.h"
#include "game/world/sub_areas.h"

namespace {

using Crossing = SubAreas::Crossing;
Vector3 first;

CIngameMenu* play_menu() { return static_cast<CIngameMenu*>(static_cast<IngameMode*>(g_game->find_mode(String("INGAME")))->m_menu.get()); }
bool is_guarded() { return life_of(her())->m_only_reacts; }

float is_hit(float damage) {
    CLifeComponent& life = *life_of(her());
    life.m_not_hurt_for = 0;
    const float before = life.life();
    Hit hit;
    hit.m_damage = damage;
    life.hit(hit);
    return before - life.life();
}

// She is put into a room and runs left out of it, always alike: first where that room alone is, then near the way out. The crossing there begins so many steps later.
uint32_t begins_at = 0;
Vector3 begins_where;
void runs(uint32_t since) {
    if (since == 0 || since == 50) her().put_at(ground_under(her(), {since ? 3130.0f : 3500.0f, 1230, 0}));
    press(since < 60 ? std::vector<SDL_Scancode>{} : std::vector<SDL_Scancode>{kLeft});
}
bool is_dark() { return g_sub_areas->crossing() == Crossing::kFaded; }

// Once she is dead: the menu's question is answered, and she stands at the last checkpoint.
bool is_back() {
    static uint32_t for_steps = 0;
    if (play_menu()->m_state == CIngameMenu::kAfterDeath && !play_menu()->m_is_changing) play_menu()->go_to_state(CIngameMenu::kResting, true, false, false);
    for_steps = life_of(her())->is_dead() || g_sub_areas->crossing() != Crossing::kNone ? 0 : for_steps + 1;
    return for_steps > 150 ? for_steps = 0, true : false;
}

const Part kParts[] = {
    {"the level begins", 100, [](uint32_t since) {
        first = here();
        if (since < 60) return false;
        check(!is_guarded() && is_hit(1) == 1, "she can be hurt");
        return true;
    }},
    {"a crossing is dark", 300, [](uint32_t since) {
        static uint32_t dark = 0, hits = 0;
        static float lost = 0;
        runs(since);
        if (is_dark()) {
            if (dark == 0) begins_at = since, begins_where = here(), check(is_guarded(), "she is guarded as it begins");
            if (dark++ % 4 == 0) ++hits, lost += is_hit(20);
            return false;
        }
        if (!dark) return false;
        std::printf("  it began at step %u; hit %u times in %u steps, %.0f lost\n", begins_at, hits, dark, double(lost));
        check(hits > 3 && lost == 0, "no hit takes life while it is dark");
        check(!is_guarded() && is_hit(1) == 1, "and one does as the new part has come");
        return true;
    }},
    {"she dies and begins again", 1200, [](uint32_t since) {
        if (since == 0) is_hit(100000), press({});
        return is_back();
    }},
    {"she dies just before one begins", 1200, [](uint32_t since) {
        static uint32_t dark = 0;
        if (since < begins_at) runs(since);
        if (since + 1 == begins_at) her().put_at(begins_where), is_hit(100000), check(life_of(her())->is_dead(), "she dies just before the step in which one would begin");
        if (since >= begins_at) press({}), dark += is_dark();
        if (!is_back()) return false;
        check(dark == 0, "none begins: the camera no longer looks where she is");
        return true;
    }},
    {"she dies as one begins", 1200, [](uint32_t since) {
        static uint32_t guarded = 0;
        if (since < begins_at) runs(since);
        if (since + 1 == begins_at) {
            is_hit(100000);
            g_sub_areas->follow_camera(StringId("collision_camera_002"));   // as if the camera had still looked in this step
            check(life_of(her())->is_dead() && is_dark() && is_guarded(), "she dies and one begins in the same step");
        }
        if (since >= begins_at) press({});
        if ((guarded += is_guarded()) % 4 == 1) is_hit(20);
        if (!is_back()) return false;
        std::printf("  back after %u steps, guarded for %u, at %.0f, %.0f with %.0f\n", since, guarded, double(here().x), double(here().y), double(energy()));
        check(std::hypot(here().x - first.x, here().y - first.y) < 100 && energy() > 50, "she is back at the last checkpoint");
        check(!is_guarded() && is_hit(1) == 1, "and can be hurt there");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (wrong || frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main() {
    static_cast<void>(&alpha), static_cast<void>(&door_is), static_cast<void>(&fight_is_on);
    return play(4500, 10);
}
