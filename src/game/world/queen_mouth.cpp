// The Metroid Queen's mouth: the Grapple Beam holds it, a long pull stuns her, and then the ball can roll in. docs/queen.md, "Her mouth".
#include <algorithm>
#include <bit>
#include <numbers>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_presets.h"
#include "game/camera/melee_camera.h"
#include "game/camera/queen_camera.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/lua/lua_api.h"
#include "game/lua/script_garbage.h"
#include "game/menus/ingame_menu.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/queen_ai.h"
#include "game/world/samus_movement.h"

namespace msr::game {
namespace {

using crt::canonical;

const StringId kCamera("QUEENGRAPPLE");

CQueenGrappleCameraCtrl* its_camera() {
    const CCameraComponent* const camera = game_camera(game_entities());
    return camera ? dynamic_cast<CQueenGrappleCameraCtrl*>(camera->controller(kCamera)) : nullptr;
}
void end_camera() {
    if (CQueenGrappleCameraCtrl* const its = its_camera()) its->m_is_over = true;
}

CMorphBallMovement* ball_of(const CEntity* her) { return her ? dynamic_cast<CMorphBallMovement*>(her->way(Way::kMorphBallMovement)) : nullptr; }

// Whether she is so near that she is in the mouth; the original compares the bits.
bool is_in_mouth(const CEntity& her, const CEntity& queen) {
    return std::bit_cast<int32_t>(canonical(her.place.place().x - queen.place.place().x)) < std::bit_cast<int32_t>(CQueenAIComponent::kMouthAhead);
}

void turn_colliders(const CEntity& queen, bool on) {
    if (CComponent* const its = queen.way(Way::kCollision)) its->enable(on);
}

}  // namespace

CQueenAIComponent::CQueenAIComponent() {
    using C = CQueenAIComponent;
    m_states.add({kUsual, nullptr, nullptr, nullptr});
    m_states.add({kGrappled, &C::begin_grappled, &C::end_grappled, &C::step_grappled});
    m_states.add({kStunned, &C::begin_stunned, nullptr, &C::step_stunned});
    m_states.ask(*this, kUsual);
}

bool CQueenAIComponent::is_grappled() const { return m_states.soon() != kNoState && m_states.soon() != kUsual; }

// --- the Grapple Beam ---

void CQueenAIComponent::pull_begins(CEntity& her) {
    static const StringId kBlow("SYNCRONIZEDBLOCK");
    m_pulled_by = EntityHandle(&her);
    m_states.ask(*this, kGrappled);
    CCameraComponent* const camera = game_camera(game_entities());
    if (!settings().m_shows_pull || !camera) return;
    if (auto* const blow = dynamic_cast<CSynchronizedBlockCameraCtrl*>(camera->controller(kBlow))) blow->m_time_left = 0;
    CQueenGrappleCameraCtrl* const its = its_camera();
    if (!its) return;
    its->watch(entity);
    camera->play(kCamera, false);
}

void CQueenAIComponent::begin_grappled() {
    start_action(*entity, "yankinit", kAgain);
    m_state_left = settings().m_most_grappled;
    m_dragged_for = 0;
    m_drags = false;
}

void CQueenAIComponent::step_grappled(float delta) {
    if (m_drags) m_dragged_for = canonical(m_dragged_for + delta);
    if (!(m_state_left > 0)) return;
    m_state_left = canonical(m_state_left - delta);
    if (!m_drags && m_state_left <= 0) break_free();
}

void CQueenAIComponent::end_grappled() {
    const CEntity* const her = m_pulled_by.get();
    if (auto* const samus = her ? dynamic_cast<CSamusMovement*>(her->way(Way::kSamusMovement)) : nullptr) samus->let_go_of_grapple(false);
}

void CQueenAIComponent::break_free() {
    if (CAnimationComponent* const its = animation_of(*entity)) its->play_named(StringId("yankbreak"), -1.0f, false, 0, true);
    end_camera();
}

void CQueenAIComponent::pulled(CEntity&, int32_t stage, int32_t before) {
    constexpr float kTooLong = 0.2f;
    if (stage != 0) {
        if (before != 0) return;
        start_action(*entity, "yankdrag");
        m_drags = true;
        m_dragged_for = 0;
    } else if (m_dragged_for >= kTooLong) {
        m_state_left = -1.0f;
        break_free();
    } else {
        m_drags = false;
        m_dragged_for = 0;
        start_action(*entity, "yank");
    }
}

void CQueenAIComponent::pull_ends(CEntity&, bool finished) {
    if (!is_in_pull()) return;
    if (finished) return m_states.ask(*this, kStunned);
    if (CAnimationComponent* const its = animation_of(*entity)) its->play(StringId("yankrecover"), 0.2f, kAgain, 7);
    end_camera();
    m_states.ask(*this, kUsual);
}

void CQueenAIComponent::push_away(float seconds, const CEntity& her, float& across) const {
    constexpr float kRoom = 50, kSpeed = 300;
    const float too_near = canonical(canonical(canonical(entity->place.place().x + kMouthAhead) + kRoom) - her.place.place().x);
    if (too_near > 0) across = canonical(across + std::min(canonical(seconds * kSpeed), too_near));
}

// --- stunned ---

void CQueenAIComponent::begin_stunned() {
    m_state_left = settings().m_most_stunned;
    m_stun_damage = 0;
    m_hurts_in = settings().m_inside_damage_every;
    start_action(*entity, "stuninit", kAgain);
}

void CQueenAIComponent::step_stunned(float delta) {
    if (m_state_left > 0) m_state_left = canonical(m_state_left - delta);
    bool rolled_out = false;
    const CEntity* const her = target_of(*entity);
    if (const CMorphBallMovement* const ball = ball_of(her)) {
        if (ball->is_inside_queen()) rolled_out = step_with_ball(delta);
        else if (!ball->in_air && is_in_mouth(*her, *entity)) takes_in();
        if (ball->is_inside_queen()) return;
    }
    if (!rolled_out && m_state_left > 0 && settings().m_most_stun_damage > m_stun_damage) {
        if (!her) return;
        const float past = canonical(canonical(entity->place.place().x + kMouthAhead) - her->place.place().x);
        if (past <= 0) return;                       // she is before the mouth
    }
    end_stun();
}

void CQueenAIComponent::end_stun() {
    end_camera();
    start_action(*entity, "stunend");
    m_states.ask(*this, kUsual);
}

// --- the ball inside ---

void CQueenAIComponent::takes_in() {
    m_damage_inside = m_inside_for = 0;
    if (CMorphBallMovement* const ball = ball_of(target_of(*entity))) ball->hold_inside(entity);
    m_hurts_in = settings().m_inside_damage_every;
    turn_colliders(*entity, false);
}

void CQueenAIComponent::let_out(CMorphBallMovement& ball) {
    ball.hold_inside(nullptr);
    turn_colliders(*entity, true);
    show_inside(Inside::kNot);
}

// Her inside flashes. Null if nothing comes of it: she is dead, or has no ball in her.
CMorphBallMovement* CQueenAIComponent::hurt_inside() {
    constexpr float kFlash = 0.15f;
    const CLifeComponent* const life = life_of(*entity);
    if (!life || life->is_dead()) return nullptr;
    CMorphBallMovement* const ball = ball_of(target_of(*entity));
    if (!ball || !ball->is_inside_queen()) return nullptr;
    const CEntity* const inside = m_inside.get();
    if (auto* const effects = inside ? dynamic_cast<CFXComponent*>(inside->way(Way::kFX)) : nullptr) effects->show_hurt(kFlash);
    return ball;
}

// She spits the ball out once she is to get angry, or was hurt enough; not while a Power Bomb is there.
void CQueenAIComponent::bomb_went_off_inside() {
    CMorphBallMovement* const ball = hurt_inside();
    if (!ball || !(m_angry_at > 0 || CTunableCharClassQueenAIComponent::s_tunable.inside_max_damage <= m_damage_inside) || g_game->m_power_bomb.get()) return;
    let_out(*ball);
    if (m_ahead == 1) m_ahead = 0;
    script::call("CurrentScenario.LaunchQueenSpitCutscene");
}

void CQueenAIComponent::power_bomb_went_off_inside() {
    CMorphBallMovement* const ball = hurt_inside();
    if (!ball) return;
    let_out(*ball);
    if (is_stunned()) end_stun();
    if (m_ahead == 1) m_ahead = 0;
    script::call("CurrentScenario.LaunchQueenSpitPowerBombCutscene");
}

void CQueenAIComponent::died(const Hit& hit) {
    static const StringId kBoss("Boss"), kByBomb("QueenDeadByBomb"), kMetroids("ITEM_METROID_COUNT");
    constexpr const char* kDead = "CurrentScenario.OnQueenDead";
    CBossAIComponent::died(hit);
    if (g_game) g_game->m_volatile_board.set(kBoss.hash(), kByBomb, (hit.m_kinds & (kBomb | kPowerBomb)) != 0);
    if (CMorphBallMovement* const ball = ball_of(game_entities().m_second_player.get())) ball->hold_inside(nullptr);
    turn_colliders(*entity, true);
    show_inside(Inside::kNot);
    if (lua_State* const L = lua::g_state; L && script::find_function(L, kDead)) {
        script::push_object(L, *entity);
        script::call_pushed(L, 1, kDead);
    }
    EntityLists& all = game_entities();
    all.delete_later(*entity);
    if (CEntity* const inside = m_inside.get()) all.delete_later(*inside), m_inside = {};
    if (auto* const balls = dynamic_cast<CEntity*>(m_balls.get())) all.delete_later(*balls);
    for (const ObjectRef& each : m_arcs)
        if (auto* const arc = dynamic_cast<CComponent*>(each.get()); arc && arc->entity) all.delete_later(*arc->entity);
    CEntity* const her = all.m_player.get();
    if (auto* const items = her ? dynamic_cast<CInventoryComponent*>(her->way(Way::kInventory)) : nullptr) {
        items->add(kMetroids, 1.0f);
        tell_of_metroids();
    }
}

bool CQueenAIComponent::step_with_ball(float delta) {
    static const StringId kDamage("fDamageQueenInside"), kShake("QUEEN_INSIDE_MAX_TIME");
    constexpr float kShakesBefore = 2.3f;            // she spits it out
    constexpr int32_t kStomachFrom = 34;             // the ball's frame
    const CCharClassQueenAIComponent& its = settings();
    const float before = m_inside_for, shakes_at = canonical(its.m_most_inside - kShakesBefore);
    m_inside_for = canonical(m_inside_for + delta);
    if (before < shakes_at && m_inside_for >= shakes_at) shake_camera(kShake, {0, -1, 0});
    CEntity* const her = target_of(*entity);
    if (!her) return false;
    if (CMorphBallMovement* const ball = ball_of(her); ball && its.m_most_inside <= m_inside_for && !g_game->m_power_bomb.get()) {
        let_out(*ball);
        if (m_ahead == 1) m_ahead = 0;
        script::call("CurrentScenario.LaunchQueenSpitCutscene");
        return false;
    }

    bool dead = false;
    m_hurts_in = canonical(m_hurts_in - delta);
    if (m_hurts_in <= 0) {
        m_hurts_in = its.m_inside_damage_every;
        if (CLifeComponent* const life = life_of(*her)) {
            Hit hit;
            hit.m_damage = CTunableCharClassAttackComponent::s_tunable.queen_inside;
            hit.m_by = entity;
            hit.m_without_reaction = hit.m_without_turn = true;
            hit.m_damage_name = kDamage;
            hit.m_kinds = kInsideQueen;
            life->hit(hit);
            dead = life->life() <= 0;
        }
    }
    if (is_in_mouth(*her, *entity)) {
        const CAnimationComponent* const plays = animation_of(*her);
        if (!dead && plays) show_inside(plays->frame_in("FullBody") < kStomachFrom ? Inside::kThroat : Inside::kStomach);
        return false;
    }
    const CEntity* const one = game_entities().m_second_player.get();
    if (CMorphBallMovement* const ball = ball_of(one)) ball->hold_inside(nullptr);
    turn_colliders(*entity, true);
    show_inside(Inside::kNot);
    return true;
}

void CQueenAIComponent::show_inside(Inside how) {
    static const StringId kOutside[] = {StringId("C01_Body_Ch"), StringId("C01_Core_Ch"), StringId("C01_Nucleus_Ch")}, kThroat("C01_throat_Ch");
    static const StringId kNear("queen_C01_Inside01_Ch"), kFar("queen_C02_Inside01_Ch");
    if (auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater))) {
        for (const StringId& each : kOutside) model->show_part(each, how != Inside::kStomach);
        model->show_part(kThroat, how == Inside::kNot);
    }
    CEntity* const inside = m_inside.get();
    if (!inside) return;
    if (how == Inside::kNot) {
        if (auto* const effects = dynamic_cast<CFXComponent*>(inside->way(Way::kFX))) effects->end_hurt();
        stop_sounds_of(*inside, false, false);
        return inside->turn(false);
    }
    inside->turn(true);
    inside->put_at(entity->place.place());
    inside->face({0, std::numbers::pi_v<float> / 2, 0});
    auto* const model = dynamic_cast<CModelUpdaterComponent*>(inside->way(Way::kModelUpdater));
    if (!model) return;
    model->show_part(kNear, true);
    model->show_part(kFar, how == Inside::kStomach);
}

}  // namespace msr::game
