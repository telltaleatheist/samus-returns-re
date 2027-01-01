#include "game/world/attack_component.h"

#include <cmath>
#include <string_view>
#include <variant>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/engine/game_object.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_turns.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/gun_component.h"
#include "game/world/interpolation_component.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassAttackComponent::s_class = a_class<CCharClassAttackComponent, CCharClassComponent>("CCharClassAttackComponent");
constinit CClass CAttackComponent::s_class = a_class<CAttackComponent, CComponent>("CAttackComponent");

namespace {

constexpr Choices<HitEffect>::Choice kEffectNames[] = {
    {"UNKNOWN", HitEffect::kUnknown}, {"ELECTRIC", HitEffect::kElectric}, {"FIRE", HitEffect::kFire}, {"BLOOD", HitEffect::kBlood}, {"STEAM", HitEffect::kSteam},
};
constexpr Choices<HitEffect> kEffects{kEffectNames, HitEffect::kNone};
constexpr float kNearlyNone = 0x1.a36e2ep-14f;       // 0.0001, so that nothing is divided by 0

// A text that an action says with a tag. False without the tag, or when that says none.
bool tag_text(const CEntity& entity, const char* tag, const char* argument, String* text) {
    const ActionCall::Span* const its = action_tag(entity, tag);
    return its && its->arguments && its->arguments->get(name_hash(argument), text);
}

const CCharClassAIComponent* ai_settings_of(const CEntity& entity) {
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity.way(Way::kAI));
    return ai ? ai->own() : nullptr;
}

// Whether that text is one of those with "," between them. The end of the last has no text after it. In 0x002E4D80
bool is_one_of(std::string_view texts, std::string_view wanted) {
    while (!texts.empty()) {
        const size_t end = texts.find(',');
        if (texts.substr(0, end) == wanted) return true;
        if (end == texts.npos) break;
        texts.remove_prefix(end + 1);
    }
    return false;
}

}  // namespace

void CCharClassAttackComponent::declare(Declare<CCharClassAttackComponent>& d) {
    using C = CCharClassAttackComponent;
    d.property<&C::m_damage>("m_sDefaultDamageID", "");
    d.property<&C::source, &C::set_source>("m_sDamageSource", "");
    d.property<&C::m_without_turn>("m_bIgnoreRotateToInstigator", false);
    d.property<&C::m_turns_to_collider>("m_bRotateToInstigatorHitCollider", false);
    d.choice<&C::m_effect, kEffects>("m_eDamageType", "");
    d.property<&C::m_down>("m_sSuccessDownDefaultAnim", "");
    d.property<&C::m_up>("m_sSuccessUpDefaultAnim", "");
    d.property<&C::m_front>("m_sSuccessFrontDefaultAnim", "");
    d.property<&C::m_back>("m_sSuccessBackDefaultAnim", "");
    d.property<&C::m_without_reaction>("m_bIgnoreReaction", false);
    d.property<&C::m_always_reacts>("m_bForceReaction", false);
}

void CAttackComponent::declare(Declare<CAttackComponent>& d) {
    d.field<&CAttackComponent::m_turns>("m_bRotateToDamagedEntity", false);
    d.field<&CAttackComponent::m_most_x>("m_fRotateToDamagedEntityMaxAngle", 0.61f);
    d.field<&CAttackComponent::m_least_x>("m_fRotateToDamagedEntityMinAngle", -0.61f);
}

float attack_damage(const char* name) {
    CTunableCharClassAttackComponent& all = CTunableCharClassAttackComponent::s_tunable;
    const Field* const field = all.get_class()->field(StringId(name));
    if (!field) return 0;
    const Value value = field->get(all);
    const float* const its = std::get_if<float>(&value);
    return its ? *its : 0.0f;
}

void CAttackComponent::take_settings(CCharClassComponent* given, bool its_own) {
    CComponent::take_settings(given, its_own);
    m_its = dynamic_cast<const CCharClassAttackComponent*>(given);   // FIX (A): the original takes any for one of that class
}

void CAttackComponent::renew() {
    CComponent::renew();
    ends();
    begins();
}

int32_t CAttackComponent::call(FunctionCall& given) {
    static const StringId kHasHurt("AnyEntityHittedOnCurrentCombo");
    if (given.m30 || given.function != kHasHurt) return CComponent::call(given);
    const uint8_t has = m_has_hurt;
    given.arguments.write(&has, 1);
    return 1;
}

bool CAttackComponent::may_start(const StringId& action, uint32_t flags) const {
    const CAnimationComponent* const its = animation_of(*entity);   // FIX (A): the original reads through null without one
    return its && !action_has(*entity, "Ignore Add Attack") && its->may_play(action, flags);
}

bool CAttackComponent::start_attack(float seconds, const StringId& action, uint32_t flags, bool keeps, int32_t frame) {
    CAnimationComponent* const its = animation_of(*entity);
    if (!its || !may_start(action, flags)) return false;
    const bool kept = m_keeps;
    m_keeps = keeps;
    const bool plays = its->play(action, seconds, flags, frame);
    if (plays) {
        m_attacks = true;
        begins();
    }
    m_keeps = kept;
    return plays;
}

void CAttackComponent::end_attack() {
    if (m_keeps) return;
    m_ended_at = g_game->m_game_time;
    ends();
    AttackTurns::give_up(*entity, false);
}

// "Colliders" names the kinds that do it; of all without that.
bool CAttackComponent::action_says(const Touch* touch, Said* said) const {
    static const uint32_t kColliders = name_hash("Colliders"), kDamage = name_hash("Damage ID"), kStrength = name_hash("DamageStrength");
    const ActionCall::Span* const tag = action_tag(*entity, "Modify Damage");
    if (!tag) return false;
    NamedValues none;
    NamedValues& says = tag->arguments ? *tag->arguments : none;
    if (String kinds; touch && says.get(kColliders, &kinds) && kinds.length()) {
        const Collider* const its = touch->m_collider.get();
        const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
        if (!its || !colliders || !is_one_of(kinds.c_str(), colliders->kind_of(*its).c_str())) return false;
    }
    if (String name; says.get(kDamage, &name) && name.length()) {
        said->damage = StringId(name.c_str());
        said->points = attack_damage(name.c_str());
    }
    int32_t strength = 0;
    says.get(kStrength, &strength);
    said->strength = strength > 0 ? strength - 1 : strength;
    return true;
}

// Samus, in a spin with a full charge or the Screw Attack, strikes before it does.
HitResult CAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    CLifeComponent* const life = life_of(who);
    if (!life || life->is_dead()) return HitResult::kNothing;
    const float before = life->life();
    auto* const gun = hit.m_kinds & kAntiScrewAttack ? nullptr : dynamic_cast<CSamusGunComponent*>(who.way(Way::kGun));
    if (gun && gun->strikes_in_spin() && hit.m_contact.m_says & Contact::kAt) {
        const Vector3& toward = hit.m_contact.m_toward;
        Touch touch;
        if (theirs) touch.m_collider = Handle<Collider>(theirs);
        touch.m_contact.m_at = hit.m_contact.m_at;
        touch.m_contact.m_toward = {-toward.x, -toward.y, -toward.z};
        touch.m_contact.m_normal = toward;
        touch.m_contact.m_says = Contact::kAt | Contact::kToward | Contact::kNormal;
        const HitResult answer = gun->meets(hit.m_by, touch);
        if (answer != HitResult::kSurvived) return answer;
        if (gun->has_screw()) return HitResult::kHurt;   // though it didn't
    }
    auto* const ai = dynamic_cast<CAIComponent*>(entity->way(Way::kAI));
    const HitResult result = !ai || ai->may_hurt() ? life->hit(hit) : HitResult::kCannotBeHurt;
    if (result != HitResult::kHurt) return result;
    has_hurt();
    took_life(canonical(before - life->life()), who, hit);
    return result;
}

void CAttackComponent::took_life(float much, CEntity& of, const Hit& hit) {
    if (auto* const ai = dynamic_cast<CAIComponent*>(entity->way(Way::kAI))) ai->took_life(much, of, hit);
    if (m_hears_life) m_hears_life->hears_life_taken(much, of);
}

// FIX (A): the original reads settings through null.
StringId CAttackComponent::damage_name() const {
    if (Said said; action_says(nullptr, &said)) return said.damage;
    return m_its ? StringId(m_its->m_damage.c_str()) : StringId();
}

HitResult CAttackComponent::touched(CEntity& who, const Touch& touch, Collider* theirs, bool whatever) {
    if (action_has(*entity, "Melee Hit Reaction") && action_has(who, "Ignore Melee Hit Reaction Damage")) return HitResult::kNothing;
    const CLifeComponent* const life = life_of(who);
    if (!life || life->is_dead() || !m_its) return HitResult::kNothing;   // FIX (A): the original reads settings through null

    Hit hit;
    Said said;
    const bool says = action_says(&touch, &said);
    hit.m_damage_name = says && !said.damage.empty() ? said.damage : StringId(m_its->m_damage.c_str());
    hit.m_damage = says && !(said.points < 0) ? said.points : attack_damage(hit.m_damage_name.c_str());
    hit.m_strength = says && said.strength != 4 ? said.strength : 0;
    hit.m_by = entity;
    hit.m_kinds = m_its->m_source.kinds;
    hit.m_effect = m_its->m_effect;
    hit.m_without_turn = m_its->m_without_turn;
    hit.m_turns_to_collider = m_its->m_turns_to_collider;
    hit.m_without_reaction = m_its->m_without_reaction;
    hit.m_always_reacts = m_its->m_always_reacts;
    hit.m_whatever = whatever;
    hit.m_touched = theirs;
    hit.m_by_collider = touch.m_collider.get();
    if (touch.m_contact.m_says & Contact::kToward) {
        hit.m_edge = touch.m_edge;
        hit.m_contact = touch.m_contact;
    } else {
        const Vector3 to = who.place.place(), from = entity->place.place();
        const Vector3 way{to.x - from.x, to.y - from.y, to.z - from.z};
        const float share = 1.0f / (std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z) + kNearlyNone);
        hit.m_contact.m_at = touch.m_contact.m_at;
        hit.m_contact.m_toward = {canonical(way.x * share), canonical(way.y * share), canonical(way.z * share)};
        hit.m_contact.m_says = Contact::kAt | Contact::kToward;
    }
    return hurt(who, hit, theirs);
}

bool CAttackComponent::target_is_in_front(const CEntity& target, float* look) const {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    *look = moves ? moves->look.x : looks_to_x(entity->place.angles());
    const float own = shown_place(*entity).x, its = shown_place(target).x;
    return (*look > 0 && its > own) || (*look <= 0 && its < own);
}

// What its action says goes before the settings, also when it says an empty text.
String CAttackComponent::action_after() const {
    static constexpr char kTag[] = "Modify Bumped Action";
    String action;
    const CEntity* const target = target_of(*entity);
    if (!target) return action;
    const CCharClassAIComponent* const ai = ai_settings_of(*entity);
    if (ai && action_has(*entity, "Crazy")) {
        action = String(ai->m_crazy_end_action.c_str());
        if (String other; tag_text(*entity, "Allow Crazy End", "Action", &other) && other.length()) action = other;
        return action;
    }
    // FIX (A): without settings no action. The original reads through null
    const auto from_settings = [this](const String CCharClassAttackComponent::*which) { return m_its ? m_its->*which : String(); };
    const Vector3 own = shown_place(*entity), its = shown_place(*target);
    if (std::fabs(its.x - own.x) <= entity->mC0) {
        const bool below = !(own.y <= its.y);
        if (!tag_text(*entity, kTag, below ? "On Success Down" : "On Success Up", &action))
            action = from_settings(below ? &CCharClassAttackComponent::m_down : &CCharClassAttackComponent::m_up);
        if (action.length()) return action;
    }
    float look;
    const bool front = ai && ai->m_same_from_both_sides ? its.x <= own.x : target_is_in_front(*target, &look);
    if (!tag_text(*entity, kTag, front ? "On Success Front (left)" : "On Success Back (right)", &action))
        action = from_settings(front ? &CCharClassAttackComponent::m_front : &CCharClassAttackComponent::m_back);
    return action;
}

bool CAttackComponent::has_hurt() {
    if (!entity->way(Way::kAnimation)) return false;
    const String action = action_after();
    if (!action.length()) return false;
    const bool turns_round = action_has(*entity, "Turn");
    if (!action_has(*entity, "Attack") || !start_action(*entity, action.c_str())) return false;
    const CEntity& target = *target_of(*entity);
    if (const CCharClassAIComponent* const ai = ai_settings_of(*entity); !ai || !ai->m_same_from_both_sides) {
        float look;
        const bool front = target_is_in_front(target, &look);
        if (look != 0 && turns_round) {
            Vector3 angles = entity->place.angles();
            angles.y = look > 0 == front ? 0x1.921fb6p+0f : -0x1.921fb6p+0f;
            entity->face(angles);
        }
    }
    if (!m_turns) return true;
    if (CAnimationComponent* const its = animation_of(*entity)) its->forget_motion();
    const Vector3 to = target.place.place(), from = entity->place.place();
    const float x = to.x - from.x, y = to.y - from.y;
    const float share = 1.0f / (std::sqrt(x * x + y * y) + kNearlyNone);
    Vector3 angles = CMovementComponent::angles_along({canonical(x * share), canonical(y * share), canonical(0 * share)});
    if (angles.x <= m_least_x) angles.x = m_least_x;
    else if (angles.x >= m_most_x) angles.x = m_most_x;
    entity->face(angles);
    angles.x = 0;                                    // its parts know of the lean, it doesn't
    entity->place.take_angles(angles);
    entity->was_turned = true;
    return true;
}

}  // namespace msr::game
