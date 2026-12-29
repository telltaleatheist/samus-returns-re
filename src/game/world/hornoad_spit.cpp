#include "game/world/hornoad_spit.h"

#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/collision/shape_tests.h"
#include "game/collision/space.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/ability_component.h"
#include "game/world/actor_classes.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassHornoadSpit::s_class = a_class<CCharClassHornoadSpit, CCharClassProjectileMovement>("CCharClassHornoadSpit");
constinit CClass CHornoadSpit::s_class = a_class<CHornoadSpit, CProjectileMovement>("CHornoadSpit");

namespace {
// Of length 1, or a little less.
Vector3 direction(const Vector3& way) {
    const float far = canonical(std::sqrt(canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z))));
    const float by = canonical(1.0f / canonical(far + 0.0001f));
    return {canonical(way.x * by), canonical(way.y * by), canonical(way.z * by)};
}

const CircleShape* circle_of(const Collider* collider) {
    return collider && collider->m_shape && collider->m_shape->kind() == ShapeKind::kCircle ? static_cast<const CircleShape*>(collider->m_shape.get()) : nullptr;
}
}  // namespace

void CHornoadSpit::declare(Declare<CHornoadSpit>& d) {
    d.field<&CHornoadSpit::m_stands_for>("m_fTimeStopped", 0.5f);
    d.field<&CHornoadSpit::m_bursts_from>("m_fMinTimeToExplode", 2.0f);
    d.field<&CHornoadSpit::m_bursts_until>("m_fMaxTimeToExplode", 3.5f);
    d.field<&CHornoadSpit::m_burst_radius>("m_fExplosionRadius", 60.0f);
}

void CHornoadSpit::pre_begin_play() {
    CProjectileMovement::pre_begin_play();
    if (auto* const life = dynamic_cast<CItemLifeComponent*>(entity->way(Way::kLife))) life->m_rule = &m_rule;
}

bool CHornoadSpit::breaks(Hit& hit) {
    bool breaks = true;
    if (CLifeComponent* const life = entity->is_going ? nullptr : life_of(*entity)) {
        life->lose(hit.m_damage);
        breaks = !(0 < life->m_life);
    }
    show_burst(HitResult::kBlocked, hit.m_by, hit.m_contact, hit.m_touched);
    return breaks;
}

bool CHornoadSpit::hit_entity(const Touch& touch, CEntity& whom) {
    const CLifeComponent* const life = m_shooter.get() == &whom ? nullptr : life_of(whom);
    if (!life || life->cannot_be_hurt()) return false;
    burst(&whom, touch);
    return true;
}

bool CHornoadSpit::hit_blocks(const Touch& touch) {
    burst(nullptr, touch);
    return true;
}

bool CHornoadSpit::hit_wall(const Touch& touch) {
    burst(nullptr, touch);
    return true;
}

void CHornoadSpit::burst(CEntity* whom, const Touch& touch) {
    HitResult result = HitResult::kNothing;
    if (whom) {
        m_hit.m_edge = ShapeListener::kNoEdge;
        m_hit.m_contact = touch.m_contact;
        m_hit.m_contact.m_says = Contact::kAt | Contact::kNormal | Contact::kToward | Contact::kShare;   // whatever it said
        result = hurt(*whom);
    }
    if (result != HitResult::kBlocked && g_level_shapes) {
        const Vector3 at = entity->place.place();
        CircleShape circle;
        circle.m_middle = {at.x, at.y};
        circle.m_radius = m_burst_radius;
        EightTouches touches;
        g_level_shapes->m_space.test_shape(layers(), circle, place_and_scale({0, 0, 0}, {1, 1, 1}), &touches);
        for (uint32_t i = 0; i < touches.m_count; ++i) {
            const Collider* const met = touches.m_touches[i].m_collider.get();
            CEntity* const near = met && met->m_whose == Whose::kEntitys && met->m_part ? met->m_part->entity : nullptr;
            if (near && near != whom) hurt(*near);
        }
    }
    show_burst(result, whom, touch.m_contact, touch.m_collider.get());
}

// FIX (A): for a collider without a shape, or a part that has none of that name, the original reads through null; here the place stays.
void CHornoadSpit::find_edge(const Collider& touched, Vector3& at) const {
    constexpr float kFar = 100.0f;                   // from 0x00272328
    const Collider* its = &touched;
    if (!circle_of(its)) {
        static const StringId kShield("ElectricMelee"), kBlow("Melee");
        const CEntity* const player = game_entities().m_player.get();
        auto* const abilities = player ? dynamic_cast<CAbilityComponent*>(player->part(StringId("ABILITY"))) : nullptr;
        its = touched.m_part ? touched.m_part->find(abilities && abilities->is_ability_active("EnergyShield") ? kShield : kBlow) : nullptr;
    }
    const CircleShape* const circle = circle_of(its);
    if (!circle) return;
    const Matrix whole = product(its->m_place, circle->m_place);   // 0x001FDFD0
    const Vector3 middle{whole.rows[0][3], whole.rows[1][3], whole.rows[2][3]};
    const Vector2 from{canonical(at.x - middle.x), canonical(at.y - middle.y)};
    const Vector2 to{canonical(from.x + canonical(-m_velocity.x * kFar)), canonical(from.y + canonical(-m_velocity.y * kFar))};
    Contacts contacts;
    segment_meets_circle(from, to, circle->m_middle, circle->m_radius, true, contacts);
    if (contacts.m_count && (contacts.m_all[0].m_says & Contact::kAt)) at.x = canonical(contacts.m_all[0].m_at.x + middle.x), at.y = canonical(contacts.m_all[0].m_at.y + middle.y);
}

void CHornoadSpit::show_burst(HitResult result, const CEntity* whom, const Contact& contact, const Collider* touched) {
    Vector3 at = contact.m_at, away{-m_velocity.x, -m_velocity.y, -m_velocity.z};
    if (result == HitResult::kBlocked) {
        if (touched) find_edge(*touched, at);        // FIX (A): without one the original reads through null
        away = direction(away);
    } else if (whom) {
        const Vector3 theirs = whom->place.place();
        away = direction({canonical(at.x - theirs.x), canonical(at.y - theirs.y), canonical(at.z - theirs.z)});
    } else if (contact.m_says & Contact::kNormal) {
        away = contact.m_normal;
    }
    show_hit(at, {0, 0, crt::f32_atan2(away.y, away.x)}, {1, 1, 1}, StringId(""));
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnDestroy");
}

CProjectileMovement* make_shot(CEntity& whose, const StringId& actor, const Vector3& at, const Vector3& way, const Vector3& angles) {
    constexpr uint8_t kFlags = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, set by 0x0062D000
    CEntity* const drop = make_entity(game_entities(), actor.c_str(), g_actor_classes ? g_actor_classes->find(actor) : nullptr, kFlags);   // 0x001C8540
    if (!drop) return nullptr;
    drop->put_at(at);
    drop->face(angles);
    auto* const flies = dynamic_cast<CProjectileMovement*>(drop->part(StringId("MOVEMENT")));   // of its own class; nothing here asks for more
    if (!flies) return nullptr;
    flies->way = way;
    flies->set_shooter(&whose);
    return flies;
}

void look_before_shot(CProjectileMovement& shot, const Vector3& at) {
    constexpr float kBefore = 90.0f;                 // from 0x00395DB4, 0x00334890, 0x003BD9B4
    const Vector3 &way = shot.way, from{canonical(at.x - canonical(way.x * kBefore)), canonical(at.y - canonical(way.y * kBefore)), canonical(at.z - canonical(way.z * kBefore))};
    if (shot.hits(from, at, false, true)) game_entities().delete_later(*shot.entity);
}

void let_spit_fly(CEntity& whose, const StringId& actor, const Vector3& at, const Vector3& way, const Vector3& angles) {
    if (CProjectileMovement* const flies = make_shot(whose, actor, at, way, angles)) look_before_shot(*flies, at);
}

}  // namespace msr::game
