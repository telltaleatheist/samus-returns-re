#include "game/world/hornoad_stronger_ai.h"

#include <cmath>
#include <memory>
#include <utility>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/angles.h"
#include "game/math/directions.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/hornoad_spit.h"
#include "game/world/model_joint.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassHornoadSpitAttack::s_class = a_class<CCharClassHornoadSpitAttack, CCharClassAttack>("CCharClassHornoadSpitAttack");
constinit CClass CHornoadSpitAttack::s_class = a_class<CHornoadSpitAttack, CAttack>("CHornoadSpitAttack");
constinit CClass CCharClassHornoadStrongerAIComponent::s_class = a_class<CCharClassHornoadStrongerAIComponent, CCharClassHornoadAIComponent>("CCharClassHornoadStrongerAIComponent");
constinit CClass CHornoadStrongerAIComponent::s_class = a_class<CHornoadStrongerAIComponent, CHornoadAIComponent>("CHornoadStrongerAIComponent");

namespace {

const StringId& mouth_joint() {
    static const StringId kJoint("DC_Shot");
    return kJoint;
}

float radians(float degrees) { return canonical(canonical(degrees * 0x1.921fb6p+1f) * 0x1.6c16c2p-8f); }
Vector3 looks(CEntity& entity) { return turned(turn_by(entity.place.angles()), {0, 0, 1}); }

}  // namespace

void CHornoadSpitAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_spit = dynamic_cast<const CCharClassHornoadSpitAttack*>(its);
}

Vector3 CHornoadSpitAttack::mouth(const CEntity& own) const {
    Vector3 at = own.place.place();
    place_of_joint(own, mouth_joint(), &at);
    return at;
}

// Of the two ways to hit a place the lower one; the higher one if that is lower than it may aim. The original takes `low` as degrees there, but as radians for nearest_turn() and `keeps`: so -10 is a whole turn off, and counts as -3.7.
float CHornoadSpitAttack::aim(float low, float high, const Vector3& from, bool keeps, Vector3* way) const {
    const CEntity* const player = game_entities().m_player.get();
    if (!player) return *way = {0, 0, 0}, 0.0f;
    const Vector3 there = player->place.place();
    const float x = canonical(there.x - from.x), y = canonical(there.y - from.y), far = std::fabs(x);
    const float falls = canonical(canonical(canonical(far * 550.0f) * far) * 0x1.11e9eap-19f);        // half of 1100, by 700 squared
    float under = canonical(canonical(far * far) - canonical(canonical(falls * 4.0f) * canonical(falls - std::fabs(y))));
    if (under < 0) under = 0;
    const float root = canonical(std::sqrt(under)), twice = canonical(falls * 2.0f);
    const Vector3 ahead = looks(*m_entity);
    const float its_own = crt::f32_atan2(ahead.y, std::fabs(ahead.x));
    float angle = canonical(crt::f32_atan2(canonical(canonical(far - root) / twice), 1.0f) - its_own);
    low = nearest_turn(low, angle);
    if (radians(low) > angle) angle = canonical(crt::f32_atan2(canonical(canonical(far + root) / twice), 1.0f) - its_own);
    if (keeps) {
        high = nearest_turn(high, angle);
        if (angle > high) angle = high;
        else if (angle < low) angle = low;
    }
    *way = {canonical(float(int(x > 0) - int(x < 0)) * crt::f32_cos(angle)), crt::f32_sin(angle), 0};
    return angle;
}

// FIX (A): without settings of its kind, here and below, the original reads through null.
bool CHornoadSpitAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CAttack::may_be_chosen(asked, number) || !m_its_spit) return false;
    if (const CEntity* const target = target_of(*m_entity)) {
        const float aside = std::fabs(canonical(m_entity->place.place().x - target->place.place().x));
        if (!is_in_reach(asked, aside, aside)) return false;
    }
    if (!game_entities().m_player.get()) return false;
    Vector3 way;
    const float angle = aim(m_its_spit->m_lowest, -1.0f, mouth(*asked.m_own), false, &way);
    return radians(m_its_spit->m_lowest) <= angle && angle <= radians(m_its_spit->m_highest);
}

StringId CHornoadSpitAttack::action(CEntity& own) const {
    if (!m_its_spit) return CAttack::action(own);
    const Vector3 at = mouth(own), &off = m_its_spit->m_offset;
    Vector3 way;
    const float angle = aim(m_its_spit->m_lowest, -1.0f, {canonical(at.x + off.x), canonical(at.y + off.y), canonical(at.z + off.z)}, false, &way);
    m_action = radians(m_its_spit->m_up_from) < angle ? m_its_spit->m_up : radians(m_its_spit->m_front_up_from) < angle ? m_its_spit->m_front_up : m_its_spit->m_front;
    return m_action;
}

// It aims anew, but only as high or low as its action goes. Behind itself it doesn't spit: then it goes where its mouth points, as with some of its actions always.
void CHornoadSpitAttack::event_148() {
    if (!m_its_spit || !is_partly_on_screen(*m_entity)) return;
    const CCharClassHornoadSpitAttack& its = *m_its_spit;
    Vector3 at = mouth(*m_entity), way{0, 0, 0};
    at = {canonical(at.x + its.m_offset.x), canonical(at.y + its.m_offset.y), canonical(at.z + its.m_offset.z)};
    const auto [low, high] = m_action == its.m_up ? std::pair(its.m_up_from, its.m_highest) : m_action == its.m_front_up ? std::pair(its.m_front_up_from, its.m_up_from) : std::pair(its.m_lowest, its.m_front_up_from);
    aim(radians(low), radians(high), at, true, &way);
    const Vector3 ahead = looks(*m_entity);
    const float along = canonical(canonical(canonical(way.x * ahead.x) + canonical(way.y * ahead.y)) + canonical(way.z * ahead.z));
    if (0 > along || action_has(*m_entity, "Use DC_Shot Orientation")) {
        CComponent* const model = m_entity->way(Way::kModelUpdater);
        DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
        if (Matrix joint; drawn && drawn->joint_place(mouth_joint(), joint)) way = {joint.rows[0][0], joint.rows[1][0], joint.rows[2][0]};   // 0x0019DFBC
    }
    let_spit_fly(*m_entity, its.m_actor, at, way, angles_to(way));
}

void CCharClassHornoadStrongerAIComponent::add_attacks() {
    CCharClassHornoadAIComponent::add_attacks();
    m_spit.m_name = StringId("SPIT");
    m_spit.m_action = StringId("attackspitfront");
    m_spit.m_flying = CCharClassAttack::Flying::kNot;
    m_spit.m_near_enough = 100.0f, m_spit.m_after_2C8 = 3.5f;
    m_spit.m_sight = Sight::kParabolic;
    m_spit.m_line.m_from = {-5.0f, 55.0f}, m_spit.m_line.m_to = {0, 350.0f};
    m_spit.m_up = StringId("attackspitup"), m_spit.m_front_up = StringId("attackspitfrontup"), m_spit.m_front = StringId("attackspitfront");
    m_spit.m_highest = 85.0f, m_spit.m_up_from = 45.0f, m_spit.m_lowest = -10.0f;
    m_spit.m_offset = {0, 0, 0};
    m_spit.m_on_screen = true;
    m_spit.m_on_screen_for = 0.6f;
    m_spit.m_least_distance = 350.0f, m_spit.m_most_distance = 800.0f;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_near = preset->m_medium = preset->m_far = preset->m_abused_near = preset->m_abused_medium = preset->m_abused_far = 1.0f;
    preset->m_least_pause = 0.2f, preset->m_most_pause = 0.3f, preset->m_again_after = 2.0f;
    m_spit.add_preset(std::move(preset));
}

void CHornoadStrongerAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CHornoadAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_spit);
    const auto* const own = dynamic_cast<const CCharClassHornoadStrongerAIComponent*>(its);
    m_spit.take_settings(own ? &own->m_spit : nullptr);
}

}  // namespace msr::game
