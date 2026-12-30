#include "game/world/queen_inside.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_steps.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"
#include "game/world/model_joint.h"
#include "game/world/queen_ai.h"

namespace msr::game {
namespace {

using crt::canonical;

const CMorphBallMovement* ball_that_plays() {
    const CEntity* const one = game_entities().m_player.get();
    return one ? dynamic_cast<const CMorphBallMovement*>(one->way(Way::kMorphBallMovement)) : nullptr;
}

// Who has the ball inside her, or null.
CEntity* queen_around() {
    const CMorphBallMovement* const ball = ball_that_plays();
    return ball ? ball->m_inside.get() : nullptr;
}

bool ball_says(const char* tag) {
    const CEntity* const one = game_entities().m_player.get();
    return one && action_has(*one, tag);
}

// The rest of 0x003299EC and 0x003B8B14, which are the same but for what the Queen hears. She may let go of the ball in that.
void hurt_her(const Hit& how, bool& hurts, void (CQueenAIComponent::*hears)()) {
    CEntity* const queen = queen_around();
    if (!queen) return;
    CLifeComponent* const life = life_of(*queen);
    auto* const ai = dynamic_cast<CQueenAIComponent*>(queen->way(Way::kAI));
    if (!life || !ai || !queen->way(Way::kCollision)) return;
    Hit hit = how;
    life->hit(hit);
    hurts = false;
    (ai->*hears)();
}

// Behind the ball's body, on the floor of her throat, turned as the ball is. False outside her.
bool laid_inside(const CEntity& bomb, const CEntity& by, Vector3* at, Vector3* angles) {
    static const StringId kBody("C01_Body_Ch");
    constexpr float kBehind = 0.75f, kBelow = 0.85f;
    const auto* const ball = dynamic_cast<const CMorphBallMovement*>(by.way(Way::kMorphBallMovement));
    if (!ball || !ball->is_inside_queen()) return false;
    *at = by.place.place();
    *angles = {0, 0, 0};
    Matrix body = scale_matrix(1, 1, 1);
    if (!by.way(Way::kModelUpdater) || !matrix_of_joint(by, kBody, &body)) return true;
    const Vector3 across{body.rows[0][0], body.rows[1][0], body.rows[2][0]};
    const float behind = canonical(bomb.mC0 + canonical(by.mC0 * kBehind)), below = canonical(canonical(by.mC0 * kBelow) - bomb.mC0);
    const auto put = [&](float from, float way, float down) { return canonical(canonical(from + canonical(way * behind)) + canonical(down * below)); };
    *at = {put(body.rows[0][3], across.x, 0), put(body.rows[1][3], across.y, -1), put(body.rows[2][3], across.z, 0)};
    *angles = angles_to(across);
    return true;
}

}  // namespace

constinit CClass CBombQueenMovement::s_class = a_class<CBombQueenMovement, CBombMovement>("CBombQueenMovement");
constinit CClass CPowerBombQueenMovement::s_class = a_class<CPowerBombQueenMovement, CPowerBombMovement>("CPowerBombQueenMovement");
constinit CClass CEnergyWaveQueenMovement::s_class = a_class<CEnergyWaveQueenMovement, CEnergyWaveMovement>("CEnergyWaveQueenMovement");

void CBombQueenMovement::renew() {
    CBombMovement::renew();
    m_hurts_her = false;
    m_since = 0;
}

void CBombQueenMovement::turned_on() {
    CBombMovement::turned_on();
    m_hurts_her = ball_says("Queen Bomb Core Damage");
}

void CBombQueenMovement::take_step(float delta) {
    constexpr float kShare = 0.6f;                   // of the time that it stays
    CBombMovement::take_step(delta);
    if (!m_hurts_her) return;
    if (m_went_off) m_since = canonical(m_since + delta);
    if (crt::gt_or_nan(canonical(m_stays_for * kShare), m_since)) return;
    hurt_her(m_hit, m_hurts_her, &CQueenAIComponent::bomb_went_off_inside);
}

void CBombQueenMovement::where_laid(const CEntity& by, Vector3* at, Vector3* angles) const {
    if (!laid_inside(*entity, by, at, angles)) CBombMovement::where_laid(by, at, angles);
}

void CPowerBombQueenMovement::renew() {
    CPowerBombMovement::renew();
    m_hurts_her = false;
}

void CPowerBombQueenMovement::turned_on() {
    CPowerBombMovement::turned_on();
    m_hurts_her = ball_says("Queen Power Bomb Core Damage");
}

void CPowerBombQueenMovement::take_step(float delta) {
    const float before = m_waited, until = canonical(m_stays_for + 0.33f);
    CPowerBombMovement::take_step(delta);
    if (!m_hurts_her || (m_grows && (!(m_waited > until) || crt::gt_or_nan(before, until)))) return;
    hurt_her(m_hit, m_hurts_her, &CQueenAIComponent::power_bomb_went_off_inside);
}

void CPowerBombQueenMovement::where_laid(const CEntity& by, Vector3* at, Vector3* angles) const {
    if (!laid_inside(*entity, by, at, angles)) CPowerBombMovement::where_laid(by, at, angles);
}

void CEnergyWaveQueenMovement::renew() {
    CEnergyWaveMovement::renew();
    m_leaves_ball = true;
    m_ahead = -1.0f;
}

Vector3 CEnergyWaveQueenMovement::target_place() const {
    const CEntity* const queen = queen_around();
    if (!queen) return CEnergyWaveMovement::target_place();
    const Vector3 at = queen->place.place();
    return {canonical(at.x - 550.0f), canonical(at.y - 80.0f), canonical(at.z - 150.0f)};
}

void CEnergyWaveQueenMovement::remember_place(float delta) {
    CEnergyWaveMovement::remember_place(delta);
    const Vector3 there = target_place(), at = entity->place.place();
    const float x = canonical(there.x - at.x), y = canonical(there.y - at.y), z = canonical(there.z - at.z);
    const float away = canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z))));
    if (std::bit_cast<int32_t>(away) >= std::bit_cast<int32_t>(150.0f)) return;
    CEntity* const queen = queen_around();
    if (!queen) return;
    strike(*queen);
    game_entities().delete_later(*entity);
}

void CEnergyWaveQueenMovement::go_on(float delta, Vector3& to) {
    static const StringId kMotion("DC_RootMotion");
    constexpr float kFaster = 3, kUntil = 0.8f;      // of the action
    if (!m_leaves_ball) return CEnergyWaveMovement::go_on(delta, to);
    const CEntity* const one = game_entities().m_player.get();
    const auto* const plays = ball_that_plays() ? animation_of(*one) : nullptr;
    if (!plays) return;
    if (m_ahead < 0) m_ahead = plays->seconds_in("FullBody");
    m_ahead = canonical(m_ahead + canonical(delta * kFaster));
    const Action* const action = plays->action_in("FullBody");
    if (!action) return;
    if (const float until = canonical(action->seconds * kUntil); m_ahead > until) {
        m_ahead = until;
        m_leaves_ball = false;
    }
    Matrix then = scale_matrix(1, 1, 1), now = then;
    plays->joint_in(m_ahead, action, kMotion, &then);
    plays->joint_in(plays->seconds_in("FullBody"), action, kMotion, &now);
    const Vector3 ball = one->place.place();
    const auto moved = [&](float from, int row) { return canonical(from + canonical(then.rows[row][3] - now.rows[row][3])); };
    to = {moved(ball.x, 0), moved(ball.y, 1), moved(ball.z, 2)};
    const float part = canonical(1.0f / delta);
    m_velocity = {canonical(canonical(to.x - origin.x) * part), canonical(canonical(to.y - origin.y) * part), canonical(canonical(to.z - origin.z) * part)};
}

HitResult CEnergyWaveQueenMovement::strike(CEntity& whom) {
    CLifeComponent* const life = life_of(whom);
    if (!life) return HitResult::kNothing;
    Hit hit = m_hit;
    const HitResult result = life->hit(hit);
    const Vector3& v = m_velocity;
    const float speed = canonical(std::sqrt(canonical(canonical(canonical(v.x * v.x) + canonical(v.y * v.y)) + canonical(v.z * v.z))));
    const float part = canonical(1.0f / canonical(speed + 0.0001f));
    const Vector3 angles = angles_to({-canonical(v.x * part), -canonical(v.y * part), -canonical(v.z * part)});
    if (result == HitResult::kHurt) show_hit(entity->place.place(), angles, {1, 1, 1}, StringId());
    else did_no_harm(entity->place.place(), angles);
    return result;
}

bool CEnergyWaveQueenMovement::is_over(float delta) {
    const CEntity* const its = queen_around() ? m_target.get() : nullptr;
    const CLifeComponent* const life = its ? life_of(*its) : nullptr;
    return !(life && !life->is_dead()) && CEnergyWaveMovement::is_over(delta);
}

}  // namespace msr::game
