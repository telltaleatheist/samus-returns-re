#include "game/world/gawron_ai.h"

#include <cmath>
#include <memory>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/space.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassGawronKamikazeFlightAttack::s_class =
    a_class<CCharClassGawronKamikazeFlightAttack, CCharClassTrailAttack>("CCharClassGawronKamikazeFlightAttack");
constinit CClass CGawronKamikazeFlightAttack::s_class = a_class<CGawronKamikazeFlightAttack, CAttack>("CGawronKamikazeFlightAttack");
constinit CClass CCharClassGawronAIComponent::s_class = a_class<CCharClassGawronAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassGawronAIComponent");
constinit CClass CGawronAIComponent::s_class = a_class<CGawronAIComponent, CBehaviorTreeAIComponent>("CGawronAIComponent");

namespace {

Vector3 direction(const Vector3& from, const Vector3& to) {
    const Vector3 way{canonical(to.x - from.x), canonical(to.y - from.y), canonical(to.z - from.z)};
    const float squares = canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z));
    const float by = canonical(1.0f / canonical(canonical(std::sqrt(squares)) + 0x1.a36e2ep-14f));   // and 0.0001
    return {canonical(way.x * by), canonical(way.y * by), canonical(way.z * by)};
}

// FIX (A): without a navigation the original reads through null.
void order_to(const CEntity& own, const Vector3& place, const std::optional<Vector3>& look, float how_much, bool all) {
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.look = look;
    order.how_much = how_much;
    order.place = place;
    if (CAINavigationComponent* const navigation = own.way(Way::kAI) ? navigation_of(own) : nullptr) navigation->order(order, all);
}

}  // namespace

CCharClassGawronKamikazeFlightAttack::CCharClassGawronKamikazeFlightAttack() {
    m_actor = StringId("gawrontrail");
    m_hit.m_damage = 100.0f;
    m_hit.m_effect = HitEffect::kBlood;
    m_hit.m_kinds = kMelee;
}

void CGawronKamikazeFlightAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_ram = dynamic_cast<const CCharClassGawronKamikazeFlightAttack*>(its);
}

void CGawronKamikazeFlightAttack::begins() {
    m_charged = 0;
    m_flown = -1.0f;
    m_follows = true;
}

// Once it flies it goes on that way, far past her. After its time it explodes, and in the same step sets off once more.
// FIX (A): without Samus or settings of its own kind the original reads through null.
void CGawronKamikazeFlightAttack::step(float delta) {
    constexpr float kFar = 3000.0f, kSpeed = 6.0f;   // from 0x00402514, 0x00401F2C
    const CEntity* const player = game_entities().m_player.get();
    if (!player || !m_its_ram) return;
    m_charged = canonical(m_charged + delta);
    if (m_flown != -1.0f) {
        if (m_its_ram->m_flies_for > m_flown) {
            m_flown = canonical(m_flown + delta);
            return;
        }
        m_flown = -1.0f;
        start_action(*m_entity, "explode");
    }
    const Vector3 hers = player->place.place(), here = m_entity->place.place();
    if (!(m_charged >= m_its_ram->m_charges_for)) {
        const Vector3 way = direction(here, hers);
        if (!m_follows) return;
        order_to(*m_entity, here, way, 0, false);
        if (auto* const moves = dynamic_cast<CEnemyMovement*>(m_entity->way(Way::kEnemyMovement))) moves->look = way;   // FIX (A): the original asks for none
        return;
    }
    m_entity->steps_always = true;
    const Vector3 to{canonical(hers.x + canonical(m_way.x * kFar)), canonical(hers.y + canonical(m_way.y * kFar)), canonical(hers.z + canonical(m_way.z * kFar))};
    order_to(*m_entity, to, Vector3{canonical(to.x - here.x), canonical(to.y - here.y), canonical(to.z - here.z)}, kSpeed, true);   // 0x00401E48
    m_charged = m_flown = 0;
}

void CGawronKamikazeFlightAttack::event_148() {
    m_follows = false;
    if (const CEntity* const player = game_entities().m_player.get()) m_way = direction(m_entity->place.place(), player->place.place());   // FIX (A): as in `step`
}

HitResult CGawronKamikazeFlightAttack::strike(CEntity& whom) {
    auto* const life = dynamic_cast<CLifeComponent*>(whom.way(Way::kLife));
    if (!life) return HitResult::kNothing;
    Hit hit = m_its_ram->m_hit;
    auto* const colliders = dynamic_cast<CCollisionComponent*>(m_entity->way(Way::kCollision));
    hit.m_touched = colliders ? colliders->find_marked(kHittableEnemy) : nullptr;   // its own, whoever is hit. FIX (A): without any the original reads through null
    hit.m_by = m_entity;
    const Vector3 there = whom.place.place(), way = direction(there, m_entity->place.place());
    hit.m_contact.m_at = there;
    hit.m_contact.m_toward = way;
    hit.m_contact.m_normal = {-way.x, -way.y, -way.z};
    hit.m_contact.m_share = 0;
    hit.m_contact.m_says = Contact::kAt | Contact::kNormal | Contact::kToward;
    return life->hit(hit);
}

void CGawronKamikazeFlightAttack::explode() {
    if (!m_its_ram) return;                          // FIX (A): as in `step`
    strike(*m_entity);
    if (!g_level_shapes) return;
    const Vector3 here = m_entity->place.place();
    CircleShape circle;
    circle.m_middle = {here.x, here.y};
    circle.m_radius = m_its_ram->m_radius;
    EightTouches touches;
    g_level_shapes->m_space.test_shape(kHittablePlayer, circle, place_and_scale({0, 0, 0}, {1, 1, 1}), &touches);
    for (uint32_t i = 0; i < touches.m_count; ++i) {
        const Collider* const met = touches.m_touches[i].m_collider.get();
        CEntity* const near = met && met->m_whose == Whose::kEntitys && met->m_part ? met->m_part->entity : nullptr;
        if (near && near != m_entity) strike(*near);
    }
}

void CCharClassGawronAIComponent::declare(Declare<CCharClassGawronAIComponent>& d) {
    using C = CCharClassGawronAIComponent;
    d.property<&C::m_charging>("m_fTimeCharging", 1.1f);
    d.property<&C::m_until_charge>("m_fTimeToStartCharge", 0.1f);
    d.property<&C::m_until_end>("m_fTimeToEndAttack", 2.0f);
    d.property<&C::m_damage>("m_fExplosionDamage", 100.0f);
    d.property<&C::m_radius>("m_fExplosionRadius", 170.0f);
    d.field<&C::m_trail_length>("m_fAcidDroolAttackLength", 5000.0f);
    d.property<&C::m_trail_apart>("m_fAcidDroolAttackFXSeparation", 50.0f);
    d.property<&C::m_trail_lasts>("m_fAcidDroolAttackDisapTime", 0.5f);
    d.property<&C::m_trail_goes_at>("m_fAcidDroolAttackDisapSpeed", 2000.0f);
}

void CCharClassGawronAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_leaves_path = true;
    m_same_from_both_sides = true;
}

void CCharClassGawronAIComponent::add_attacks() {
    m_ram.m_name = StringId("KAMIKAZE");
    m_ram.m_action = StringId("attackkamikazeinit");
    m_ram.m_flying = CCharClassAttack::Flying::kOnly;
    m_ram.m_after_2C8 = 0;
    m_ram.m_least_distance = 0;
    m_ram.m_most_distance = 4000.0f;
    m_ram.m_charges_for = m_charging;
    m_ram.m_flies_for = m_until_end;
    m_ram.m_radius = m_radius;
    m_ram.m_hit.m_damage = m_damage;
    m_ram.m_length = m_trail_length;
    m_ram.m_lasts = m_trail_lasts;
    m_ram.m_goes_at = m_trail_goes_at;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_near = preset->m_medium = preset->m_far = preset->m_abused_near = preset->m_abused_medium = preset->m_abused_far = 1.0f;
    preset->m_least_pause = 0.7f, preset->m_most_pause = 1.4f;
    m_ram.add_preset(std::move(preset));
}

Struck CCharClassGawronAIComponent::struck(const CEntity& own) const {
    if (is_frozen(own)) return m_struck_frozen;
    if (auto* const life = dynamic_cast<CEnemyLifeComponent*>(own.way(Way::kEnemyLife))) life->m_died_specially = true;
    return Struck::kPushed;
}

void CGawronAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_ram);
    const auto* const own = dynamic_cast<const CCharClassGawronAIComponent*>(its);
    m_ram.take_settings(own ? &own->m_ram : nullptr);
}

void CGawronAIComponent::begin_play() {
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (HeldEffect* const tail = effects ? effects->effect(StringId("kamikazeattack")) : nullptr) tail->m_object.set_can_be_unseen(false);
}

void CGawronAIComponent::happened(int16_t kind, NamedValues* arguments) {
    constexpr int16_t kExplodes = 32;
    CBehaviorTreeAIComponent::happened(kind, arguments);
    if (kind == kExplodes) m_ram.explode();
}

void CGawronAIComponent::met(const Touch& touch) const {
    static const StringId kFlies("attackkamikaze");
    CBehaviorTreeAIComponent::met(touch);
    if (action_goes_on(*entity, kFlies)) bursts();
}

void CGawronAIComponent::has_hurt(CEntity& who, const Hit& hit) {
    CBehaviorTreeAIComponent::has_hurt(who, hit);
    bursts();
}

void CGawronAIComponent::bursts() const {
    start_action(*entity, "deathbutnotdrop");
    order_to(*entity, entity->place.place(), std::nullopt, 0, false);
}

bool CGawronAIComponent::goes_by_motion_speed() const {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    return moves && moves->is_flying();
}

}  // namespace msr::game
