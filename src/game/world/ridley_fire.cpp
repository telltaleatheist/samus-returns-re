#include "game/world/ridley_fire.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/random.h"
#include "game/collision/plane.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/shared_effects.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/hornoad_spit.h"
#include "game/world/model_component.h"
#include "game/world/ridley_ai.h"
#include "game/world/samus_movement.h"
#include "game/world/shock_wave.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassRidleyFireBallsAttack::s_class = a_class<CCharClassRidleyFireBallsAttack, CCharClassRidleyAttack>("CCharClassRidleyFireBallsAttack");
constinit CClass CCharClassRidleyFireSweepAttack::s_class = a_class<CCharClassRidleyFireSweepAttack, CCharClassRidleyAttack>("CCharClassRidleyFireSweepAttack");
constinit CClass CRidleyFireBallsAttack::s_class = a_class<CRidleyFireBallsAttack, CRidleyAttack>("CRidleyFireBallsAttack");
constinit CClass CRidleyFireSweepAttack::s_class = a_class<CRidleyFireSweepAttack, CRidleyAttack>("CRidleyFireSweepAttack");
constinit CClass CCharClassRidleyFireBallMovement::s_class = a_class<CCharClassRidleyFireBallMovement, CCharClassZetaFireBallMovement>("CCharClassRidleyFireBallMovement");
constinit CClass CRidleyFireBallMovement::s_class = a_class<CRidleyFireBallMovement, CZetaFireBallMovement>("CRidleyFireBallMovement");
constinit CClass CCharClassRidleyFireSweepBallMovement::s_class = a_class<CCharClassRidleyFireSweepBallMovement, CCharClassZetaFireBallMovement>("CCharClassRidleyFireSweepBallMovement");
constinit CClass CRidleyFireSweepBallMovement::s_class = a_class<CRidleyFireSweepBallMovement, CZetaFireBallMovement>("CRidleyFireSweepBallMovement");

namespace {

using Balls = CCharClassRidleyFireBallsAttack::Balls;

constexpr float kQuarter = std::numbers::pi_v<float> / 2;

CRidleyAIComponent* ridley_of(const CEntity& entity) { return dynamic_cast<CRidleyAIComponent*>(entity.way(Way::kAI)); }
const CMorphBallMovement* ball_of(const CEntity& her) { return dynamic_cast<const CMorphBallMovement*>(her.way(Way::kMorphBallMovement)); }
bool holds_on(const CMorphBallMovement* ball) { return ball && ball->moves_as == BallWay::kHolds; }

bool mouth_of(const CEntity& own, Vector3& at) {     // 0x0019DFBC
    static const StringId kHead("C01_Head_SKN");
    CComponent* const model = own.way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    Matrix joint;
    if (!drawn || !drawn->joint_place(kHead, joint)) return false;
    at = {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};
    return true;
}

Vector3 hardly_one_long(const Vector3& v) {
    const float square = canonical(canonical(canonical(v.x * v.x) + canonical(v.y * v.y)) + canonical(v.z * v.z));
    const float by = canonical(1.0f / canonical(canonical(std::sqrt(square)) + 0.0001f));
    return {canonical(v.x * by), canonical(v.y * by), canonical(v.z * by)};
}

Vector3 turned_by(const Vector3& way, float angle) {   // @ 0x00246584
    const Vector2 its = turned(Vector2{way.x, way.y}, angle);
    return {its.x, its.y, way.z};
}

void sound_at(const StringId& file, const Vector3& at, float pitch) { begin_sound_at({.file = file, .volume = 1, .pitch = pitch}, at, 800, 5500); }

}  // namespace

// The balls.

void CRidleyFireBallsAttack::take_settings(const CCharClassAttack* its) {
    CRidleyAttack::take_settings(its);
    if (its) m_its_balls = dynamic_cast<const CCharClassRidleyFireBallsAttack*>(its);
}

// FIX (A), here and where it is used: without a neck the original reads through null.
CLookAtPosControl* CRidleyFireBallsAttack::neck() const {
    static const StringId kNeck("neck");
    const CAnimationComponent* const animation = animation_of(*m_entity);
    return animation && animation->m_tree ? dynamic_cast<CLookAtPosControl*>(animation->m_tree->control(kNeck)) : nullptr;
}

void CRidleyFireBallsAttack::begins() {
    CRidleyAttack::begins();
    m_looks = m_shoots_level = m_has_shot = false;
    m_at = {0, 0, 0};
}

void CRidleyFireBallsAttack::ends() {
    CRidleyAttack::ends();
    let_go_of_head();
}

void CRidleyFireBallsAttack::let_go_of_head() {
    if (!m_looks) return;
    m_looks = false;
    if (CLookAtPosControl* const its = neck()) its->turn_off();
}

void CRidleyFireBallsAttack::event_148() {
    constexpr float kHigher = 100.0f;
    constexpr uint16_t kLooksAlong = 1, kUp = 5;
    const CEntity* const target = target_of(*m_entity);
    if (!target || !m_its_balls) return;             // FIX (A): but for the first the original reads through null
    if (m_looks || m_shoots_level) {
        if (m_has_shot) return let_go_of_head();
        m_has_shot = true;
        return shoot();
    }
    const Vector3 there = target->place.place();
    const float least = holds_on(ball_of(*target)) ? 0.0f : kHigher;
    if (m_its_balls->m_flying == CCharClassAttack::Flying::kNot && canonical(there.y - m_entity->place.place().y) < least) {
        m_shoots_level = true;
        return;
    }
    m_looks = true;
    m_at = there;
    CLookAtPosControl* const its = neck();
    if (!its) return;
    its->m58 = kLooksAlong, its->m5A = kUp;
    its->look_at(m_at, -1.0f);
    its->m28 = 0.09f, its->m2C = 0.16f;
    its->m5C[4] = m_its_balls->m_most_up, its->m5C[5] = m_its_balls->m_most_down, its->m5C[3] = m_its_balls->m_head_turned;
    its->turn_on();
}

void CRidleyFireBallsAttack::shoot() const {
    constexpr float kAhead = 10.0f, kAheadDown = 300.0f, kWide = 0x1.921fb6p-1f, kHalfWide = 0x1.921fb6p-2f;   // an eighth of a circle, and half of that
    const CEntity* const target = target_of(*m_entity);
    Vector3 from;
    if (!target || !target->way(Way::kMovement) || !mouth_of(*m_entity, from)) return;
    // Never behind him, nor straight down.
    const float y = m_shoots_level ? from.y : m_at.y, ahead = y < from.y ? kAheadDown : kAhead;
    float x = m_at.x;
    if (m_entity->place.angles().y > 0) {
        if (const float least = canonical(from.x + ahead); !(x > least)) x = least;
    } else {
        if (const float most = canonical(from.x - ahead); x > most) x = most;
    }
    Vector3 way = hardly_one_long({canonical(x - from.x), canonical(y - from.y), 0});
    if (m_its_balls->m_balls == Balls::kOneBig && way.y < 0) way = hardly_one_long({way.x, 0, way.z});
    shoot(from, way);
    if (m_its_balls->m_balls == Balls::kThree)
        for (const float angle : {kWide, -kWide}) shoot(from, turned_by(way, angle));
    if (m_its_balls->m_balls == Balls::kFive)
        for (const float angle : {kHalfWide, kWide, -kHalfWide, -kWide}) shoot(from, turned_by(way, angle));
}

void CRidleyFireBallsAttack::shoot(const Vector3& from, const Vector3& way) const {
    static const StringId kBall("ridleyfireball"), kBig("ridleyfireballbig");
    CProjectileMovement* const ball = make_shot(*m_entity, m_its_balls->m_balls == Balls::kOneBig ? kBig : kBall, from, way, angles_to(way));
    if (!ball) return;
    ball->m_falls_by = 0;
    ball->how_much = m_its_balls->m_speed;
    look_before_shot(*ball, from);
}

bool CRidleyFireBallsAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kBelow = 250.0f;
    const CEntity* const target = target_of(*m_entity);
    if (m_its_balls && m_its_balls->m_flying == CCharClassAttack::Flying::kNot && target && ball_of(*target)) {
        const float below = canonical(m_entity->place.place().y - target->place.place().y);
        if (below >= kBelow) return false;
    }
    return CRidleyAttack::may_be_chosen(asked, number);
}

void CRidleyFireBallsAttack::distances(int32_t number, float* least, float* most) const {
    constexpr float kRoom = 1800.0f;
    CRidleyAttack::distances(number, least, most);
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    const CEntity* const target = target_of(*m_entity);
    if (m_has_shot || !m_its_balls || m_its_balls->m_flying != CCharClassAttack::Flying::kOnly || !ai || !target) return;
    const float edge = m_entity->place.angles().y > 0 ? ai->m_room.most.x : ai->m_room.least.x;
    const float own = std::fabs(canonical(m_entity->place.place().x - edge)), theirs = std::fabs(canonical(target->place.place().x - edge));
    if (!(plane::whole(own) < plane::whole(kRoom)) || theirs > own) return;
    const float at_least = canonical(kRoom - theirs);
    float near = 0, far = 0;
    ai->settings().chase_distances(*m_entity, &near, &far);
    *least = std::max(near, at_least), *most = std::max(far, at_least);
}

// The sweep.

void CRidleyFireSweepAttack::take_settings(const CCharClassAttack* its) {
    CRidleyAttack::take_settings(its);
    if (its) m_its_sweep = dynamic_cast<const CCharClassRidleyFireSweepAttack*>(its);
}

void CRidleyFireSweepAttack::begins() {
    CRidleyAttack::begins();
    m_sweeps = 1;
    if (m_its_sweep) {                               // FIX (A): the original reads through null
        m_all_sweeps = m_its_sweep->m_least_sweeps;
        if (const int32_t more = m_its_sweep->m_most_sweeps - m_all_sweeps) m_all_sweeps += crt::divide(crt::random() & 0x7FFF, more).remainder;
    }
    m_far = m_wants_far = wanted();
    if (CRidleyAIComponent* const ai = ridley_of(*m_entity)) ai->m_has_swept_fire = true;
}

void CRidleyFireSweepAttack::step(float delta) {
    constexpr float kFast = 500.0f, kSame = 0.001f;
    m_wants_far = wanted();
    if (!(canonical(m_far - kSame) > m_wants_far) && canonical(m_far + kSame) >= m_wants_far) return;
    const float by = canonical(delta * kFast);
    m_far = m_far > m_wants_far ? std::max(canonical(m_far - by), m_wants_far) : std::min(canonical(m_far + by), m_wants_far);
}

float CRidleyFireSweepAttack::wanted() const {
    constexpr float kNearEnd = 400.0f, kComes = 780.0f, kSpins = 580.0f;
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    const CEntity* const target = target_of(*m_entity);
    if (!ai || !target) return kUsual;
    const float turned = m_entity->place.angles().y, edge = turned < 0 ? ai->m_room.least.x : ai->m_room.most.x;
    const float to_end = std::fabs(canonical(target->place.place().x - edge));
    if (plane::whole(to_end) < plane::whole(kNearEnd)) return canonical(canonical(kNearEnd - to_end) + kUsual);
    const auto* const moves = dynamic_cast<const CMovementComponent*>(target->way(Way::kMovement));
    if (ai->m_target_stands_for != 0 || !moves) return kUsual;
    const float speed = moves->real_speed.x;
    if ((turned > 0 && speed < 0) || (turned < 0 && speed > 0)) return kComes;
    return target->way(Way::kSamusMovement) && action_has(*target, "Spin Jump") ? kSpins : kUsual;
}

bool CRidleyFireSweepAttack::she_gets_away() const {
    constexpr float kUpright = 0.95f;
    const CEntity* const target = target_of(*m_entity);
    if (!target) return false;
    const CMorphBallMovement* const ball = ball_of(*target);
    if (holds_on(ball) && plane::whole(kUpright) < plane::whole(std::fabs(ball->kept_touch.m_contact.m_normal.x))) return true;
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    return in_space_jump(*target) && ai && ai->m_target_high_for != 0;   // FIX (A): without an AI the original reads through null
}

bool CRidleyFireSweepAttack::action_ended(const Action& ended) {
    static const StringId kSweeps("attackfiresweepside"), kRests("airrelax");
    CAnimationComponent* const animation = animation_of(*m_entity);
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    if (!(ended.name == kSweeps) || !animation || !ai) return CRidleyAttack::action_ended(ended);
    if (m_sweeps >= m_all_sweeps || ai->next_drain() != CRidleyAIComponent::Drain::kNone || she_gets_away()) {
        animation->play(kRests, -1.0f, kOnlyAfter);
        return false;
    }
    ++m_sweeps;
    animation->play(kSweeps, -1.0f, kAgain);
    return CRidleyAttack::action_ended(ended);
}

bool CRidleyFireSweepAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    if (ai && ai->next_drain() != CRidleyAIComponent::Drain::kNone) return false;
    return !she_gets_away() && CRidleyAttack::may_be_chosen(asked, number);
}

void CRidleyFireSweepAttack::event_148() {
    static const StringId kBall("ridleyfiresweepball");
    constexpr float kFast = 2500.0f;
    const Vector3 down{0, -1, 0};
    Vector3 from;
    if (!mouth_of(*m_entity, from)) return;          // there it is made even so, and stays at the origin
    CProjectileMovement* const ball = make_shot(*m_entity, kBall, from, down, {0, kQuarter, -kQuarter});
    if (!ball) return;
    ball->m_falls_by = 0;
    ball->how_much = kFast;
    look_before_shot(*ball, from);
}

// How they fly.

namespace {

void sound_of_burst(const Touch& touch) {
    static const StringId kBurst("actors/arachnus/arachnus_fireboom_01.wav");
    sound_at(kBurst, touch.m_contact.m_at, 1.2f);
}

}  // namespace

bool CRidleyFireBallMovement::hit_entity(const Touch& touch, CEntity& whom) {
    sound_of_burst(touch);
    m_hit.m_turns_to.reset();
    if (CEntity* const his = m_shooter.get()) m_hit.m_turns_to = Vector3{0, his->place.angles().y > 0 ? -kQuarter : kQuarter, 0};
    return CZetaFireBallMovement::hit_entity(touch, whom);
}

bool CRidleyFireBallMovement::hit_wall(const Touch& touch) {
    sound_of_burst(touch);
    return CZetaFireBallMovement::hit_wall(touch);
}

void CCharClassRidleyFireSweepBallMovement::declare(Declare<CCharClassRidleyFireSweepBallMovement>& d) {
    d.field<&CCharClassRidleyFireSweepBallMovement::m_shock_wave_effect>("m_sShockwaveFX", "actors/characters/ridley/fx/firesweep.bcptl");
}

CRidleyFireSweepBallMovement::~CRidleyFireSweepBallMovement() {
    if (!m_made_ahead.empty()) shared_effects().drop(m_made_ahead);
}

void CRidleyFireSweepBallMovement::pre_begin_play() {
    CZetaFireBallMovement::pre_begin_play();
    const auto* const its = dynamic_cast<const CCharClassRidleyFireSweepBallMovement*>(settings);
    if (!its) return;                                // FIX (A): the original reads through null, or past other settings
    shared_effects().make_ahead(its->m_shock_wave_effect, 1, true);
    m_made_ahead = its->m_shock_wave_effect;
}

void CRidleyFireSweepBallMovement::renew() {
    CZetaFireBallMovement::renew();
    m_has_burst = false;
}

bool CRidleyFireSweepBallMovement::hit_entity(const Touch& touch, CEntity& whom) {
    CZetaFireBallMovement::hit_entity(touch, whom);
    return false;
}

bool CRidleyFireSweepBallMovement::hit_wall(const Touch& touch) {
    static const StringId kSides("actors/characters/ridley/fx/firesweepsides.bcptl"), kFirst("actors/ridley/ridley_firefloor_01.wav"), kSecond("actors/ridley/ridley_firefloor_02.wav");
    constexpr float kGoesIn = 0.3f, kHigher = 52.0f;
    if (std::exchange(m_has_burst, true)) return false;
    const Vector3 at = touch.m_contact.m_at;
    ShockWave wave;
    wave.m_actor = StringId("floorshockwave");
    wave.m_at = at;
    wave.m_most = 1000.0f, wave.m_seconds = 0.3f, wave.m_stays = 0;
    wave.m_side = uint32_t(Side::kPlayers);
    wave.m_hit.m_damage_name = StringId("fDamageRidleyFireSweepShockwave");
    wave.m_hit.m_damage = CTunableCharClassAttackComponent::s_tunable.ridley_fire_sweep_shockwave;
    send_shock_wave(wave, *entity);
    const Vector3 above{at.x, canonical(at.y + kHigher), at.z}, back{0, 3.141f, 0};
    const auto* const its = dynamic_cast<const CCharClassRidleyFireSweepBallMovement*>(settings);
    if (its) shared_effects().fire(its->m_shock_wave_effect, above, back, entity->drift_factor, {1, 1, 1});
    for (const float side : {1.0f, -1.0f}) shared_effects().fire(kSides, above, back, entity->drift_factor, {side, 1, 1});
    for (const StringId& each : {kFirst, kSecond}) sound_at(each, at, 1);
    if (entity->seconds_left < 0) entity->seconds_left = kGoesIn;   // 0x00593180
    return false;
}

}  // namespace msr::game
