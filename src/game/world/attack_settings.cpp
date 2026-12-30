#include "game/world/attack_settings.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/declare.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack.h"
#include "game/world/attack_turns.h"
#include "game/world/boss_ai.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/interpolation_component.h"
#include "game/world/player_movement.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;

constinit CClass CAttackPreset::s_class = a_class<CAttackPreset, CTypedObject>("CAttackPreset");
constinit CClass CAttackPreset_Default::s_class = a_class<CAttackPreset_Default, CAttackPreset>("CAttackPreset_Default");
constinit CClass CCharClassAttack::s_class = a_class<CCharClassAttack, CTypedObject>("CCharClassAttack");

void CAttackPreset::declare(Declare<CAttackPreset>& d) { d.field<&CAttackPreset::m_enabled>("m_bEnabled", true); }

void CAttackPreset_Default::declare(Declare<CAttackPreset_Default>& d) {
    using C = CAttackPreset_Default;
    d.field<&C::m_looks_to_target>("m_bCheckViewDirection", true);
    d.field<&C::m_looks_away>("m_bCheckNotViewDirection", false);
    d.field<&C::m_least_pause>("m_fMinNextAttackTime", 0.0f);
    d.field<&C::m_most_pause>("m_fMaxNextAttackTime", 0.0f);
    d.field<&C::m_again_after>("m_fRepeatAttackTime", 0.0f);
    d.field<&C::m_near>("m_fShortDistanceProb", 0.0f);
    d.field<&C::m_medium>("m_fMediumDistanceProb", 0.0f);
    d.field<&C::m_far>("m_fLongDistanceProb", 0.0f);
    d.field<&C::m_abused_near>("m_fAbuseShortDistanceProb", 0.0f);
    d.field<&C::m_abused_medium>("m_fAbuseMediumDistanceProb", 0.0f);
    d.field<&C::m_abused_far>("m_fAbuseLongDistanceProb", 0.0f);
    d.field<&C::m_abuse_time>("m_fAbuseTime", -1.0f);
}

CCharClassAttack::~CCharClassAttack() {
    for (const CAttackPreset* const each : m_presets) delete each;
}

CAttackPreset& CCharClassAttack::add_preset(std::unique_ptr<CAttackPreset> preset) {
    preset->m_of = this;
    m_presets.append(preset.get());
    return *preset.release();
}

const CAttackPreset* CCharClassAttack::preset(int32_t number) const {
    return number >= 0 && uint32_t(number) < m_presets.size() ? m_presets.begin()[number] : nullptr;
}

bool CAttackPreset::allows(const AttackAsked& asked, const CCharClassAttack&) const { return asked.m_disabled_too || m_enabled; }

bool is_turning(const CEntity& entity) {
    constexpr int16_t kTurned = 0x93;
    const auto* const animation = dynamic_cast<const CAnimationComponent*>(entity.way(Way::kAnimation));
    if (!animation || !animation->m_tree) return false;
    for (const CAnimatedNode* const node : animation->m_tree->m_animated)
        if (const Action* const action = node->m_runs ? node->m_playing.m28 : nullptr)
            for (const ActionNote& note : action->notes[1])
                if (note.kind == kTurned) return true;
    return false;
}

namespace {

// Not so soon again after the last time.
bool is_too_soon(const AttackAsked& asked, const CAttackPreset_Default& preset) {
    const auto* const ai = asked.m_own ? dynamic_cast<const CAIComponent*>(asked.m_own->way(Way::kAI)) : nullptr;
    if (!(0 < preset.m_again_after) || !ai || !ai->m_forced_attack.empty() || !asked.m_done) return false;
    for (uint32_t i = asked.m_done->size(); i--;) {
        const AttackDone& done = asked.m_done->begin()[i];
        if (done.m_attack->m_its == preset.m_of) return preset.m_again_after > canonical(game_entities().game_time() - done.m_at);
    }
    return false;
}

// What is asked last counts, if both are.
bool player_is_right(uint32_t wanted, const CEntity* target) {
    const auto* const moves = target ? dynamic_cast<const CPlayerMovement*>(target->way(Way::kPlayerMovement)) : nullptr;
    if (!moves) return true;
    bool right = true;
    if (wanted & CAttackPreset_Default::kOnFloor) {
        const Vector3& normal = moves->kept_touch.m_contact.m_normal;
        right = !moves->in_air && (!moves->kept_touch.m_collider.get() || crt::gt_or_nan(normal.x * 0.0f + normal.y + normal.z * 0.0f, 0));
    }
    return wanted & CAttackPreset_Default::kInAir ? moves->in_air : right;
}

}  // namespace

// Compared as bits.
bool looks_to(const CEntity& own, const CEntity& target) {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(own.way(Way::kMovement));
    if (!moves) return true;
    const auto* const ai = dynamic_cast<const CAIComponent*>(own.way(Way::kAI));
    const Vector3 here = own.place.place(), there = target.place.place(), look = ai ? ai->looks_along(*moves) : moves->look;   // FIX (A): without an AI the original reads through null
    const float along = canonical(canonical(look.x * canonical(there.x - here.x)) + canonical(look.y * canonical(there.y - here.y)));
    return is_turning(own) ? std::bit_cast<int32_t>(along) <= 0x33FFFFFF : std::bit_cast<uint32_t>(along) <= 0xB3FFFFFF;
}

namespace {

// It looks away from its target. One whose turn about y is between the two ways looks to both, unless it only goes to a side.
bool looks_away(const CEntity& own, const CEntity& target) {
    constexpr float kAside = 1.5f;                   // radians
    const auto* const moves = dynamic_cast<const CMovementComponent*>(own.way(Way::kMovement));
    if (!moves) return true;
    const bool to_side = dynamic_cast<const CSideEnemyMovement*>(moves);
    const float here = own.place.place().x, there = target.place.place().x;
    ObjectPlace its_place = own.place;               // a copy, as its angles may have to be found first
    const float angle = its_place.angles().y, seen = shown_angles(own).y;   // either one does
    if (((!to_side && (angle > -kAside || seen > -kAside)) || moves->look.x > 0) && there > here) return false;
    return !(((!to_side && (angle < kAside || seen < kAside)) || moves->look.x < 0) && there < here);
}

bool distance_is_right(const CCharClassAttack& its, const CEntity& own, const CEntity& target) {
    float least = its.least_distance(own), most = its.most_distance(own);
    least = least >= 0 ? canonical(least + target.mC0) : -1.0f;
    most = most >= 0 ? canonical(most + target.mC0) : -1.0f;
    const Vector3 there = target.place.place(), here = own.place.place();
    const float x = there.x - here.x, y = there.y - here.y, z = there.z - here.z;
    const float away = canonical(std::sqrt(x * x + y * y + z * z));
    return !(least > 0 && away < least) && !(most > 0 && away > most);
}

// Where it will stand to attack: no farther off than the most, and no nearer than the least. Whether that is right by the preset's points.
bool stands_well(const CAttackPreset_Default& preset, const CCharClassAttack& its, const CEntity& own, const CEntity& target) {
    const auto* const ai = dynamic_cast<const CAIComponent*>(own.way(Way::kAI));
    if (!ai) return false;                           // FIX (A): the original reads through null
    float least = its.least_distance(own), most = its.most_distance(own);
    least = least >= 0 ? canonical(least + target.mC0) : -1.0f;
    most = most >= 0 ? canonical(most + target.mC0) : -1.0f;
    const float there = target.place.place().x;
    float x = own.place.place().x;
    if (there > x) {
        if (most > 0 && canonical(there - most) > x) x = canonical(there - most);
        if (least > 0 && !(canonical(there - least) > x)) x = canonical(there - least);
    } else {
        if (most > 0 && !(canonical(there + most) > x)) x = canonical(there + most);
        if (least > 0 && canonical(there + least) > x) x = canonical(there + least);
    }
    const Vector3 at = own.place.place();
    for (const String& each : preset.m_past) {
        const LevelPoint* const point = *each.c_str() ? ai->landmark(each) : nullptr;
        if (!point) continue;
        const Vector3 looks = turned(Vector3{0, 0, 1}, point->angles);
        if (canonical(canonical(canonical(looks.x * canonical(x - point->at.x)) + canonical(looks.y * canonical(at.y - point->at.y))) + canonical(looks.z * canonical(at.z - point->at.z))) < 0) return false;
    }
    if (preset.m_short_of.empty()) return true;
    for (const String& each : preset.m_short_of)
        if (const LevelPoint* const point = *each.c_str() ? ai->landmark(each) : nullptr; point && is_ahead(own, x, point->at.x)) return true;
    return false;
}

bool is_long_enough_at_end(const CAttackPreset_Default& preset, const CEntity& own) {
    const auto* const ai = dynamic_cast<const CBossAIComponent*>(own.way(Way::kAI));
    if (!ai) return true;
    if (preset.m_at_end_for >= 0 && preset.m_at_end_for > ai->m_at_end_for) return false;
    return !(preset.m_at_end_less_than >= 0 && preset.m_at_end_less_than <= ai->m_at_end_for);
}

}  // namespace

bool is_ahead(const CEntity& own, float from, float there) {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(own.way(Way::kMovement));
    if (!moves) return false;
    ObjectPlace its_place = own.place;               // a copy, as its angles may have to be found first
    const float look = moves->look.x, angle = its_place.angles().y;
    return (look > 0 && angle > 0 && there > from) || (look < 0 && angle < 0 && there < from);
}

bool CAttackPreset_Default::allows(const AttackAsked& asked, const CCharClassAttack& its) const {
    if (!CAttackPreset::allows(asked, its) || is_too_soon(asked, *this)) return false;
    const CEntity* const target = asked.m_own ? target_of(*asked.m_own) : nullptr;
    if (m_player_is && !player_is_right(m_player_is, target)) return false;
    if (asked.m_minds_look && target && m_looks_to_target && !looks_to(*asked.m_own, *target)) return false;
    if (asked.m_minds_look && target && !m_looks_to_target && m_looks_away && !looks_away(*asked.m_own, *target)) return false;
    // FIX (A): without a target the original reads through null.
    if (!(m_past.empty() && m_short_of.empty()) && target && asked.m_own->way(Way::kMovement) && !stands_well(*this, its, *asked.m_own, *target)) return false;
    if (m_minds_distance && target && !distance_is_right(its, *asked.m_own, *target)) return false;
    return !asked.m_own || is_long_enough_at_end(*this, *asked.m_own);
}

float CAttackPreset_Default::chance(const AttackAsked& asked) const {
    const auto* const ai = asked.m_own ? dynamic_cast<const CAIComponent*>(asked.m_own->way(Way::kAI)) : nullptr;
    if (!ai || !ai->own()) return 0;
    const float away = attack_turns().distance_of(*asked.m_own), near = ai->own()->m_short_distance, far = ai->own()->m_long_distance;
    if (near >= away && near > 0) return asked.m_abused ? m_abused_near : m_near;
    if (far <= away && far > 0) return asked.m_abused ? m_abused_far : m_far;
    if (near > 0 || far > 0) return asked.m_abused ? m_abused_medium : m_medium;
    return 0;
}

float CAttackPreset_Default::pause() const {
    const float share = canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f);
    return canonical(m_least_pause + canonical(canonical(m_most_pause - m_least_pause) * share));
}

}  // namespace msr::game
