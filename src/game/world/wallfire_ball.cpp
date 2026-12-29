#include "game/world/wallfire_ball.h"

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/world/audio_component.h"
#include "game/world/entity.h"
#include "game/world/life_component.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassWallfireFireBall::s_class = a_class<CCharClassWallfireFireBall, CCharClassProjectileMovement>("CCharClassWallfireFireBall");
constinit CClass CWallfireFireBall::s_class = a_class<CWallfireFireBall, CProjectileMovement>("CWallfireFireBall");

void CWallfireFireBall::declare(Declare<CWallfireFireBall>& d) { d.field<&CWallfireFireBall::m_burst_radius>("m_fExplosionRadius", 60.0f); }

void CWallfireFireBall::pre_begin_play() {
    CProjectileMovement::pre_begin_play();
    if (auto* const life = dynamic_cast<CItemLifeComponent*>(entity->way(Way::kLife))) life->m_rule = &m_rule;
}

void CWallfireFireBall::leave_mouth() {
    m_begins_on = kHittablePlayer;
    m_through_walls = 0.1f;
}

void CWallfireFireBall::begin_play() {
    static const StringId kBurns("generic/missile_fireloop.wav");
    CProjectileMovement::begin_play();
    leave_mouth();
    sound_of(*entity, kBurns, {.volume = 1, .near = 300, .far = 1000, .pitch = 1, .loops = true});
}

void CWallfireFireBall::renew() {
    CProjectileMovement::renew();
    leave_mouth();
}

void CWallfireFireBall::step(float delta) {
    CProjectileMovement::step(delta);
    m_through_walls = canonical(m_through_walls - delta);
}

bool CWallfireFireBall::breaks(Hit& hit) {
    if (CLifeComponent* const life = entity->is_going ? nullptr : life_of(*entity)) life->lose(life->life());
    show_burst(hit.m_contact, false);
    return true;
}

bool CWallfireFireBall::hit_entity(const Touch& touch, CEntity& whom) {
    if (!CProjectileMovement::hit_entity(touch, whom)) return false;
    show_burst(touch.m_contact, true);
    return true;
}

bool CWallfireFireBall::hit_blocks(const Touch& touch) {
    show_burst(touch.m_contact, false);
    tell_shooter("OnProjectileScenarioCollision", touch.m_contact.m_at);
    return true;
}

bool CWallfireFireBall::hit_wall(const Touch& touch) {
    if (!(m_through_walls < 0)) return false;
    return CWallfireFireBall::hit_blocks(touch);
}

void CWallfireFireBall::show_burst(const Contact& contact, bool goes_on) {
    const Vector3 normal = one_long(contact.m_says & Contact::kNormal ? contact.m_normal : Vector3{0, 0, 0});
    Vector3 way = one_long(m_velocity);
    if (!goes_on) {
        const float into = canonical(canonical(canonical(way.x * normal.x) + canonical(way.y * normal.y)) + canonical(way.z * normal.z));
        way.x = canonical(way.x - canonical(canonical(normal.x * into) * 2.0f));
        way.y = canonical(way.y - canonical(canonical(normal.y * into) * 2.0f));
    }
    show_hit(contact.m_says & Contact::kAt ? contact.m_at : entity->place.place(), {0, 0, crt::f32_atan2(way.y, way.x)}, {1, 1, 1}, StringId(""));
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnDestroy");
}

}  // namespace msr::game
