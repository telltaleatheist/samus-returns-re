#include "game/world/player_in_water.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/shared_effects.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/model_component.h"
#include "game/world/movement.h"
#include "game/world/sub_areas.h"

namespace msr::game {

using crt::canonical;

float g_slowed_time = 1, g_slowed_time_back = 1;
SoundThere g_sound_there;

namespace {

const StringId& gravity_suit() {
    static const StringId kSuit("ITEM_GRAVITY_SUIT");
    return kSuit;
}

const CInventoryComponent* items_of(const CEntity& who) { return dynamic_cast<const CInventoryComponent*>(who.way(Way::kInventory)); }

// The actions of both players are from now on those for water, or no longer. What plays goes on where it is. @ 0x00354294, 0x00186814
void play_for_water(bool in_it) {
    constexpr uint32_t kInWater = 4;
    const EntityLists& lists = game_entities();
    for (const CEntity* const one : {lists.m_first_player.get(), lists.m_second_player.get()}) {
        CAnimationComponent* const its = one ? animation_of(*one) : nullptr;
        if (!its) continue;
        const uint32_t before = its->m_place;
        its->m_place = in_it ? before | kInWater : before & ~kInWater;
        if (its->m_place != before && its->m_tree) its->m_tree->play_again(-1.0f, kKeepsPlace);   // FIX (A): the original reads through null without a tree
    }
}

// The faster they go through the surface, the larger. FIX (A): none without a player; the original reads through null.
void splash(const char* effect, const Vector3& at, float slowest, float range, float widest_ball) {
    const CEntity* const player = game_entities().m_player.get();
    if (!player || (g_sub_areas && g_sub_areas->crossing() != SubAreas::Crossing::kNone)) return;
    const auto* const moves = dynamic_cast<const CMovementComponent*>(player->way(Way::kMovement));
    const bool is_ball = player == game_entities().m_second_player.get();
    constexpr float kLeast = 0x1.333334p-1f;             // 0.6
    float share = canonical(canonical(std::abs(moves ? moves->real_speed.y : 0.0f) - slowest) / range);
    share = !(0 < share) ? 0 : 1 <= share ? 1 : share;
    const float size = canonical(kLeast + canonical(canonical((is_ball ? 0.9f : 1.0f) - kLeast) * share));
    const float wide = widest_ball <= 0 ? size : !is_ball ? 1.0f : widest_ball <= size ? widest_ball : size;
    const Vector3 foot = foot_of(*player);
    shared_effects().fire(StringId(effect), {foot.x, at.y, foot.z}, {0, 0, 0}, player->drift_factor, {wide, size, size});
}

}  // namespace

bool has_gravity_suit(const CEntity& who) {
    const CInventoryComponent* const its = items_of(who);
    return !its || !(its->amount(gravity_suit()) < 1.0f);
}

void go_into_water(const Vector3* at) {
    if (g_game->m_waters++ != 0) return;
    if (const CEntity* const player = game_entities().m_player.get(); player && !has_gravity_suit(*player)) play_for_water(true);
    if (at) splash("actors/characters/samus/fx/watersplash.bcptl", *at, 20, 880, 0.8f);
}

void come_out_of_water(const Vector3* at) {
    if (--g_game->m_waters > 0) return;
    g_game->m_waters = 0;
    play_for_water(false);
    if (at) splash("actors/characters/samus/fx/waterexit.bcptl", *at, 200, 700, 0);
}

void see_what_suit_changes() {
    const CEntity* const player = game_entities().m_player.get();
    const CInventoryComponent* const its = player ? items_of(*player) : nullptr;
    if (its && its->amount(gravity_suit()) > 0) g_game->m_slowed_by = 0;
}

bool is_slowed() { return g_game && g_game->m_slowed_by > 0; }
bool is_slowed(const CEntity& who) { return is_slowed() && &who == game_entities().m_player.get(); }

void set_slowed_time(float to) { g_slowed_time = to, g_slowed_time_back = to != 0 ? 1.0f / to : 0; }

}  // namespace msr::game
