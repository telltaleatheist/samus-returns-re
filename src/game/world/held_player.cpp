#include "game/world/held_player.h"

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/player_in_water.h"
#include "game/world/player_info.h"
#include "game/world/samus_movement.h"

namespace msr::game {

using crt::canonical;

namespace {

const StringId& panics() {
    static const StringId kPanics("larvapanic");
    return kPanics;
}

const CPlayerInfo* info() { return g_game ? g_game->m_player_info : nullptr; }

// On the blackboard, so that it lasts for a whole game.
struct WasHeld {
    const uint32_t section = StringId("PLAYER").hash();
    const StringId name{"PlayerHasBeenAbsorbedPreviously"};
    bool now() const {
        bool its = false;
        g_game->m_board.get(section, name, &its);
        return its;
    }
    void note() const {
        if (!now()) g_game->m_board.set(section, name, true);
    }
};

}  // namespace

CEntity* holds_player() { return info() ? info()->m_held_by.get() : nullptr; }
bool is_player_drained() { return info() && info()->m_is_drained; }

void set_holder(CEntity* by) {
    if (!g_game) return;
    CPlayerInfo& its = player_info();
    const EntityLists& lists = game_entities();
    const CEntity* const player = lists.m_player.get();
    if (its.m_panics && player && player->way(Way::kAnimation) && !action_goes_on(*player, panics())) its.m_panics = false;
    its.m_free_for = 0;
    its.m_held_by = by;
    if (!player || player != lists.m_second_player.get()) return;
    if (auto* const ball = dynamic_cast<CMorphBallMovement*>(player->way(Way::kMorphBallMovement))) ball->use_collider_of_held(by);
}

void hold_player(bool held) {
    static const WasHeld was_held;
    constexpr float kPutOff = 0.8f;
    if (!g_game) return;
    CPlayerInfo& its = player_info();
    its.m_is_drained = held;
    const CEntity* const player = game_entities().m_player.get();
    auto* const moves = player ? dynamic_cast<CSamusMovement*>(player->way(Way::kSamusMovement)) : nullptr;
    const CAnimationComponent* const plays = player ? animation_of(*player) : nullptr;
    const float now = g_game->m_game_time;
    if (moves && player->way(Way::kLife) && plays && moves->on_ground && !(plays->m_tree && plays->m_tree->plays("impact", false)) && held && !was_held.now()) {
        if (auto* const input = dynamic_cast<CInputComponent*>(player->way(Way::kInput))) input->ignore_all(true, false);
        moves->stop(true);
        start_action(*player, panics().c_str());
        its.m_panics = true;
    } else if (!its.m_panics && !was_held.now()) {
        if (its.m_drains_from == -1.0f) {
            its.m_drains_from = canonical(now + kPutOff);
            return;
        }
        if (now <= its.m_drains_from) return;
    } else if ((held || !its.m_held_by.get()) && (its.m_drains_from == -1.0f || now <= its.m_drains_from)) {
        return;
    }
    was_held.note();
}

bool is_drain_put_off() { return info() && (info()->m_panics || g_game->m_game_time < info()->m_drains_from); }

bool may_bomb_throw_ball() { return !info() || (!info()->m_held_by.get() && 0 < info()->m_free_for); }

void count_free_time(float delta) {
    if (!g_game) return;
    if (g_game->m_wind) g_game->m_wind_for = canonical(g_game->m_wind_for + delta);
    CPlayerInfo& its = player_info();
    if (!its.m_held_by.get()) its.m_free_for = canonical(its.m_free_for + delta);
}

float wind_blows_for() { return g_game && g_game->m_wind ? g_game->m_wind_for : -1.0f; }

void set_wind(bool blows) {
    if (g_game->m_wind != blows) g_game->m_wind_for = 0;
    g_game->m_wind = blows;
}

void forget_kept_player() {
    g_game->m_wind = false;
    g_game->m_wind_for = 0;
    CPlayerInfo& its = player_info();
    its.m_is_drained = false;
    its.m_held_by = nullptr;
    its.m_free_for = 0;
    g_game->m_chest_is_under = g_game->m_ears_are_under = false;
    g_game->m_edges_hold = true;
    if (g_game->m_waters > 0) {
        g_game->m_waters = 1;
        come_out_of_water(nullptr);
    }
    g_game->m_metroids_after_her = 0;
}

}  // namespace msr::game
