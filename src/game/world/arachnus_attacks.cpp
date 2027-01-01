#include "game/world/arachnus_attacks.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/engine/game_steps.h"
#include "game/math/directions.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/world/actor_classes.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/arachnus.h"
#include "game/world/arachnus_ball.h"
#include "game/world/arachnus_shots.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/model_joint.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassArachnusEnergyWaveAttack::s_class = a_class<CCharClassArachnusEnergyWaveAttack, CCharClassInitSelectorAttack>("CCharClassArachnusEnergyWaveAttack");
constinit CClass CArachnusEnergyWaveAttack::s_class = a_class<CArachnusEnergyWaveAttack, CInitSelectorAttack>("CArachnusEnergyWaveAttack");
constinit CClass CCharClassArachnusFireSplashAttack::s_class = a_class<CCharClassArachnusFireSplashAttack, CCharClassInitSelectorAttack>("CCharClassArachnusFireSplashAttack");
constinit CClass CArachnusFireSplashAttack::s_class = a_class<CArachnusFireSplashAttack, CInitSelectorAttack>("CArachnusFireSplashAttack");
constinit CClass CCharClassArachnusStompAttack::s_class = a_class<CCharClassArachnusStompAttack, CCharClassAttack>("CCharClassArachnusStompAttack");
constinit CClass CArachnusStompAttack::s_class = a_class<CArachnusStompAttack, CAttack>("CArachnusStompAttack");

namespace {

CArachnusAIComponent* arachnus_of(const CEntity& own) { return dynamic_cast<CArachnusAIComponent*>(own.way(Way::kAI)); }

void stand_turned_to_target(const CEntity& own) {
    const CEntity* const target = target_of(own);
    CAINavigationComponent* const goes = own.way(Way::kAI) ? navigation_of(own) : nullptr;
    if (!target || !goes) return;
    const Vector3 here = own.place.place();
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.look = Vector3{target->place.place().x < here.x ? -1.0f : 1.0f, 0, 0};
    order.how_much = 0.0f;
    order.place = here;
    goes->order(order, true);
}

// It comes into being at his mouth.
CEntity* make_shot(const CEntity& own, const StringId& actor, const Vector3& offset, Vector3* at) {
    constexpr uint8_t kFlags = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, set by 0x0062D000
    CEntity* const shot = make_entity(game_entities(), actor.c_str(), g_actor_classes ? g_actor_classes->find(actor) : nullptr, kFlags);   // 0x001C8540
    *at = own.place.place();
    place_of_joint(own, StringId("DC_Shot"), at);
    *at = {canonical(at->x + offset.x), canonical(at->y + offset.y), canonical(at->z + offset.z)};
    return shot;
}

bool is_near(const CEntity& own, const CEntity& target, float far) { return std::bit_cast<int32_t>(std::fabs(canonical(target.place.place().x - own.place.place().x))) < std::bit_cast<int32_t>(far); }

}  // namespace

void CArachnusEnergyWaveAttack::take_settings(const CCharClassAttack* its) {
    CInitSelectorAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassArachnusEnergyWaveAttack*>(its);
}

void CArachnusEnergyWaveAttack::begins() { stand_turned_to_target(*m_entity); }

bool CArachnusEnergyWaveAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CInitSelectorAttack::may_be_chosen(asked, number)) return false;
    const CArachnusAIComponent* const ai = arachnus_of(*m_entity);
    return !ai || !ai->own() || ai->may_attack_again();
}

void CArachnusEnergyWaveAttack::event_148() {
    constexpr float kFast = 1600.0f, kBehind = 375.0f;
    const CArachnusAIComponent* const ai = arachnus_of(*m_entity);
    if (!ai || !m_its_own) return;                   // FIX (A), as in the fire's: without settings of its kind the original reads through null
    Vector3 at;
    CEntity* const wave = make_shot(*m_entity, m_its_own->m_actor, m_its_own->m_offset, &at);
    if (!wave) return;
    const float side = m_entity->place.angles().y < 0 ? -1.0f : 1.0f;
    wave->put_at(at);
    wave->face(angles_to({side, 0, 0}));
    auto* const goes = dynamic_cast<CArachnusEnergyWaveMovement*>(wave->part(StringId("MOVEMENT")));
    if (!goes) return;
    goes->set_shooter(m_entity);
    goes->way = {side, 0, 0};
    goes->how_much = kFast;
    const std::optional<Vector3>& end = side > 0 ? ai->m_arena_right : ai->m_arena_left;
    if (!end) return;
    goes->m_fades_at = end->x;
    goes->m_ends_at = canonical(end->x + side * kBehind);
}

void CArachnusFireSplashAttack::take_settings(const CCharClassAttack* its) {
    CInitSelectorAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassArachnusFireSplashAttack*>(its);
}

void CArachnusFireSplashAttack::begins() {
    m_thrown = 0;
    stand_turned_to_target(*m_entity);
}

bool CArachnusFireSplashAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CInitSelectorAttack::may_be_chosen(asked, number)) return false;
    const CArachnusAIComponent* const ai = arachnus_of(*m_entity);
    return !ai || ((!ai->own() || ai->may_attack_again()) && ai->target_in_arena());
}

// Half a right angle up. To the left it is flatter: there the original sets how far to the side it goes to 1 and leaves how far up.
void CArachnusFireSplashAttack::event_148() {
    constexpr float kUp = 0x1.921fb6p-1f, kRight = 0x1.921fb6p+0f, kFromEnd = 10.0f, kShort = 120.0f, kBefore = 90.0f;
    ++m_thrown;
    const CEntity* const target = target_of(*m_entity);
    if (!target || !m_entity->way(Way::kModelUpdater) || !m_its_own) return;
    Vector3 at;
    CEntity* const fire = make_shot(*m_entity, m_its_own->m_actor, m_its_own->m_offset, &at);
    if (!fire) return;
    const Vector2 up = turned(Vector2{1, 0}, kUp);
    Vector3 way{m_entity->place.angles().y < 0 ? -1.0f : up.x, up.y, 0};
    const float by = canonical(1.0f / canonical(canonical(std::sqrt(canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + 0.0f))) + 0.0001f));
    way = {canonical(way.x * by), canonical(way.y * by), canonical(way.z * by)};

    float to = target->place.place().x;
    if (const CArachnusAIComponent* const ai = arachnus_of(*m_entity); ai && ai->m_arena_right) to = std::min(to, canonical(ai->m_arena_right->x - kFromEnd));
    const float far = std::fabs(canonical(std::fabs(canonical(to - at.x)) - kShort));
    const float speed = std::max(m_its_own->m_least_speed, canonical(std::sqrt(canonical(canonical(far * m_its_own->m_falls_by) / crt::f32_sin(kRight)))));

    fire->put_at(at);
    fire->face(angles_to(way));
    auto* const flies = dynamic_cast<CProjectileMovement*>(fire->part(StringId("MOVEMENT")));
    if (!flies) return;
    flies->way = way;
    flies->set_shooter(m_entity);
    flies->how_much = speed;
    flies->m_falls_by = m_its_own->m_falls_by;
    const Vector3 from{canonical(at.x - canonical(way.x * kBefore)), canonical(at.y - canonical(way.y * kBefore)), canonical(at.z - canonical(way.z * kBefore))};
    if (flies->hits(from, at, false, true)) game_entities().delete_later(*fire);
}

void CArachnusFireSplashAttack::event_142() {
    constexpr int32_t kMost = 3;
    const CEntity* const target = target_of(*m_entity);
    if (m_thrown < kMost && target) {
        const float side = m_entity->place.angles().y, his = m_entity->place.place().x, hers = target->place.place().x;
        if (!(side > 0 && hers < his) && !(side < 0 && hers > his)) return;
    }
    if (CAnimationComponent* const plays = animation_of(*m_entity); plays && m_its_own) plays->play(m_its_own->m_end);
}

void CArachnusStompAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassArachnusStompAttack*>(its);
}

void CArachnusStompAttack::distances(int32_t, float* least, float* most) const {
    const CEntity* const target = target_of(*m_entity);
    const float half = target ? target->mC0 : 0.0f;
    *least = *most = -1.0f;
    if (!m_its_own) return;
    if (m_its_own->m_least >= 0) *least = canonical(m_its_own->m_least + half);
    if (m_its_own->m_most >= 0) *most = canonical(m_its_own->m_most + half);
}

bool CArachnusStompAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kMore = 400.0f, kFromEnd = 400.0f;
    if (!CAttack::may_be_chosen(asked, number)) return false;
    if (const CArachnusAIComponent* const ai = arachnus_of(*m_entity); ai && ai->own() && ai->may_attack_again()) return false;
    float least, most;
    distances(number, &least, &most);
    const bool too_far = most >= 0 && asked.m_far >= 0 && asked.m_far > most, too_near = least >= 0 && asked.m_near >= 0 && asked.m_near < least;
    if (!too_far && !too_near) return true;
    const CEntity* const target = target_of(*asked.m_own);
    const auto* const ai = dynamic_cast<const CAIComponent*>(asked.m_own->way(Way::kAI));
    if (!(most > 0) || asked.m_far > canonical(most + kMore) || !target || !ai) return false;
    const float hers = target->place.place().x;
    float end = 0;                                   // without a path
    if (const uint32_t lines = ai->m_path.lines()) end = hers > asked.m_own->place.place().x ? ai->m_path.line(lines - 1).to.x : ai->m_path.line(0).from.x;   // 0x005A16A0, 0x005A2B78
    return std::bit_cast<int32_t>(std::fabs(canonical(hers - end))) < std::bit_cast<int32_t>(kFromEnd);
}

void CArachnusStompAttack::event_148() {
    static const StringId kStomps("WantsLaunchStomp");
    CArachnusAIComponent* const ai = arachnus_of(*m_entity);
    if (!ai) return;
    ai->become_ball();
    CEntity* const ball = ai->m_ball.get();          // FIX (A): without the ball the original reads through null
    if (auto* const its = ball ? dynamic_cast<CAIComponent*>(ball->way(Way::kAI)) : nullptr) its->m_values.set(CAIComponent::section(), kStomps, true);
}

StringId CArachnusStompAttack::action(CEntity& own) const {
    constexpr float kNear = 500.0f;
    const CEntity* const target = target_of(*m_entity);
    if (target && m_its_own) {
        const auto* const moves = dynamic_cast<const CEnemyMovement*>(own.way(Way::kEnemyMovement));
        const CAnimationComponent* const plays = animation_of(own);
        const Action* const now = plays ? plays->action_in("FullBody") : nullptr;
        const bool is_near_her = is_near(*m_entity, *target, kNear);
        if (moves && moves->its && now) {            // FIX (A): without a movement or an action the original reads through null
            const CCharClassEnemyMovement& names = *moves->its;
            if (now->name == names.walking_front_begins || now->name == names.walking_front || now->name == names.walking_front_ends)
                return is_near_her ? m_its_own->m_running_near : m_its_own->m_running;
        }
        if (is_near_her) return m_its_own->m_near;
    }
    return CAttack::action(own);
}

}  // namespace msr::game
