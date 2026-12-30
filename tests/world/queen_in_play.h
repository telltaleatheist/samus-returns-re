// The game itself, without a window, with the Queen of Area 10: what the tests with her share. A new game begins before her room, with the ten Metroids before her dead, and goes through the test's parts.
#pragma once
#include "by_keys.h"

#include <cstring>
#include <set>

#include "crt/random.h"
#include "game/menus/ingame_menu.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/cutscene.h"
#include "game/world/inventory_component.h"
#include "game/world/queen_ai.h"
#include "game/world/samus_model.h"

namespace {

const char* const kLevel = "s100_area10";
[[maybe_unused]] const std::vector<SDL_Scancode> kNone;
uint32_t first_number = 1;                            // the test's argument: what the random numbers begin with

struct Queen {
    CEntity* own = nullptr;
    CQueenAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && life; }
    Vector3 at() const { return own->place.place(); }
};

[[maybe_unused]] Queen queen() {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (each->entity->name == StringId("SP_Queen"))
                if (CEntity* const one = each->m_last.get())
                    if (auto* const ai = dynamic_cast<CQueenAIComponent*>(one->way(Way::kAI))) return {one, ai, life_of(*one)};
    return {};
}

std::string plays(const CEntity& one) {
    const Action* const action = animation_of(one)->action_in("FullBody");
    return action ? action->name.c_str() : "";
}
[[maybe_unused]] bool plays(const Queen& it, const char* begins) { return plays(*it.own).rfind(begins, 0) == 0; }

[[maybe_unused]] void tells(const char* what) {
    std::printf("  %s: she %.0f %.0f %s", what, double(here().x), double(here().y), plays(her()).c_str());
    if (const Queen it = queen()) std::printf(", the Queen %.0f %.0f %s life %.0f stage %d ahead %d", double(it.at().x), double(it.at().y), plays(*it.own).c_str(), double(it.life->life()), it.ai->m_preset, it.ai->m_ahead);
    std::printf("\n");
}
[[maybe_unused]] void keeps_her_well() { life_of(her())->m_most = 1099, life_of(her())->set_life(1099, false); }
[[maybe_unused]] CIngameMenu& menu() { return *static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()); }
[[maybe_unused]] bool camera_is_on() { return queen() && fight_camera() && fight_camera()->boss() == queen().own; }
[[maybe_unused]] bool is_at(const Queen& it, float ahead) { return std::fabs(it.at().x - it.ai->m_place.x - ahead) < 2; }

[[maybe_unused]] HitResult hits(const Queen& it, uint32_t kinds, float damage, const char* part) {
    Hit hit;
    hit.m_damage = damage, hit.m_kinds = kinds, hit.m_by = &her();
    hit.m_touched = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId(part));
    if (!hit.m_touched) check(false, std::string("she has a ") + part);
    return it.life->hit(hit);
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        crt::seed_random(first_number);
        game.m_board.set(StringId("DEFEATED_ENEMIES").hash(), StringId("Metroid"), 10);   // as if the ten before her were dead
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String(kLevel), String("ST_SG_Queen"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    if (static bool has_all = false; game_entities().m_player.get() && !std::exchange(has_all, true)) {
        for (const auto& [item, how_many] : std::initializer_list<std::pair<const char*, float>>{{"ITEM_WEAPON_MISSILE_MAX", 200.0f}, {"ITEM_WEAPON_MISSILE_CURRENT", 200.0f}, {"ITEM_WEAPON_CHARGE_BEAM", 1.0f}, {"ITEM_WEAPON_ICE_BEAM", 1.0f},
                 {"ITEM_WEAPON_PLASMA_BEAM", 1.0f}, {"ITEM_VARIA_SUIT", 1.0f}, {"ITEM_GRAVITY_SUIT", 1.0f}, {"ITEM_MORPH_BALL", 1.0f}, {"ITEM_WEAPON_BOMB", 1.0f}, {"ITEM_WEAPON_POWER_BOMB_MAX", 5.0f}, {"ITEM_WEAPON_POWER_BOMB_CURRENT", 5.0f}})
            script::call("Game.SetItemAmount", {"Samus", item, how_many});
        dynamic_cast<CSamusModelUpdaterComponent*>(her().way(Way::kModelUpdater))->choose_model();   // an item alone doesn't change what she wears
    }
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long"), tells("late");
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    now = std::min(now + 1, parts.size()), began = frame + 1;
}

// From now on this is the one combo that she has.
[[maybe_unused]] void no_attacks(const Queen& it) {
    it.ai->m_combos.end(true);
    for (auto& each : it.ai->m_combos.m_of_stage) each.clear();
}
[[maybe_unused]] void only(const Queen& it, CAttack& attack, float seconds = 0) {
    QueenCombos& all = it.ai->m_combos;
    no_attacks(it);
    all.create(0, "test")->m_can_repeat = true;
    all.add(0, "test", &attack, nullptr)->m_seconds = seconds;
}

// She rests at the back of the room and attacks no more.
[[maybe_unused]] bool goes_back(uint32_t since) {
    static uint32_t rests = 0;
    const Queen it = queen();
    keeps_her_well(), press(kNone);
    if (since == 0) no_attacks(it), rests = 0;
    if (!plays(it, "relax")) return rests = 0, false;
    if (!is_at(it, 0)) return only(it, it.ai->m_walk_back), false;
    no_attacks(it);
    return ++rests > 30;
}

[[maybe_unused]] constexpr float kWall = 1458;                        // where the far one of her room stops Samus
[[maybe_unused]] float shifted() { return 12 * float(first_number); }
[[maybe_unused]] CMorphBallMovement* ball() { return is_ball() ? dynamic_cast<CMorphBallMovement*>(her().way(Way::kMorphBallMovement)) : nullptr; }
[[maybe_unused]] bool is_thrown() { return plays(her()).rfind("impact", 0) == 0; }

// One attack from its beginning to its end.
struct Strike {
    bool began = false, thrown = false;
    uint32_t at = 0;                                 // steps since it began
    float energy_before = 0, x = 0;

    // Whether it is over. `stands`: where Samus is as it begins; `runs`: what she holds from then on.
    bool goes(uint32_t since, CAttack& attack, const char* action, float stands, const std::vector<SDL_Scancode>& runs, const char* picture, float seconds = 0) {
        const Queen it = queen();
        if (since == 0) *this = {}, only(it, attack, seconds), keeps_her_well(), press(kNone), stands_at(her(), stands, 11330);
        return goes_on(action, runs, picture);
    }
    bool goes_on(const char* action, const std::vector<SDL_Scancode>& runs, const char* picture) {
        const Queen it = queen();
        if (!began) {
            if (!plays(it, action)) return false;
            began = true, energy_before = energy(), x = here().x;
        }
        press(runs);
        thrown |= is_thrown();
        if (at % 5 == 0) save(std::string(picture) + "_" + std::to_string(1000 + at));
        return ++at > 3 && !plays(it, action);
    }
    float harm() const { return energy_before - energy(); }
    void tell() const { std::printf("  %u steps, %.0f harm, from %.0f to %.0f\n", at, double(harm()), double(x), double(here().x)); }
};
[[maybe_unused]] Strike strike;

}  // namespace
