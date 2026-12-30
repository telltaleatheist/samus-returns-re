#include "game/world/diggernaut_lasers.h"

#include <array>
#include <bit>
#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/directions.h"
#include "game/math/matrix.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/collision_component.h"
#include "game/world/diggernaut_drills.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/zeta_fire.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassManicMinerBotLaserAttack::s_class = a_class<CCharClassManicMinerBotLaserAttack, CCharClassAttack>("CCharClassManicMinerBotLaserAttack");
constinit CClass CCharClassManicMinerBotMultiplePiercingLaserAttack::s_class = a_class<CCharClassManicMinerBotMultiplePiercingLaserAttack, CCharClassManicMinerBotLaserAttack>("CCharClassManicMinerBotMultiplePiercingLaserAttack");
constinit CClass CCharClassManicMinerBotRotatingLaserAttack::s_class = a_class<CCharClassManicMinerBotRotatingLaserAttack, CCharClassAttack>("CCharClassManicMinerBotRotatingLaserAttack");
constinit CClass CManicMinerBotLaserAttack::s_class = a_class<CManicMinerBotLaserAttack, CAttack>("CManicMinerBotLaserAttack");
constinit CClass CManicMinerBotMultiplePiercingLaserAttack::s_class = a_class<CManicMinerBotMultiplePiercingLaserAttack, CManicMinerBotLaserAttack>("CManicMinerBotMultiplePiercingLaserAttack");
constinit CClass CManicMinerBotRotatingLaserAttack::s_class = a_class<CManicMinerBotRotatingLaserAttack, CAttack>("CManicMinerBotRotatingLaserAttack");
constinit CClass CCharClassManicMinerBotLaserComponent::s_class = a_class<CCharClassManicMinerBotLaserComponent, CCharClassComponent>("CCharClassManicMinerBotLaserComponent");
constinit CClass CManicMinerBotLaserComponent::s_class = a_class<CManicMinerBotLaserComponent, CComponent>("CManicMinerBotLaserComponent");

void CCharClassManicMinerBotLaserComponent::declare(Declare<CCharClassManicMinerBotLaserComponent>& d) {
    d.property<&CCharClassManicMinerBotLaserComponent::m_camera_on_impact>("m_sCameraFXPresetOnImpact", "");
}

namespace {

constexpr float kThick = 5.0f, kSeen = 0.25f;        // of a laser that doesn't burn yet: its size across, and how much is seen of it
constexpr const char* kTurningDamage = "fDamageManicMinerBotRotatingLaser";

template <size_t N>
using Names = std::array<StringId, N>;
const Names<8>& lasers() { static const Names<8> its{StringId("laser00"), StringId("laser01"), StringId("laser02"), StringId("laser03"), StringId("laser04"), StringId("laser05"), StringId("laser06"), StringId("laser07")}; return its; }
const Names<8>& pointers() {
    static const Names<8> its{StringId("pointer00"), StringId("pointer01"), StringId("pointer02"), StringId("pointer03"), StringId("pointer04"), StringId("pointer05"), StringId("pointer06"), StringId("pointer07")};
    return its;
}
const Names<3>& beams() { static const Names<3> its{StringId("particleLaser00"), StringId("particleLaser01"), StringId("particleLaser02")}; return its; }   // @ 0x00787AC4
const Names<3>& impacts() { static const Names<3> its{StringId("Impact00"), StringId("Impact01"), StringId("Impact02")}; return its; }                      // @ 0x00787AD0
const Names<3>& trails() { static const Names<3> its{StringId("trail00"), StringId("trail01"), StringId("trail02")}; return its; }                          // @ 0x00787ADC

CFXComponent* effects_of(const CEntity* entity) { return entity ? dynamic_cast<CFXComponent*>(entity->way(Way::kFX)) : nullptr; }

// Of that kind, or null. FIX (A): the original writes through null in most places.
HeldEffect* model_effect(CFXComponent& effects, const StringId& name) {
    HeldEffect* const its = effects.effect(name);
    return its && its->m_object.is_model() ? its : nullptr;
}
HeldEffect* of_particles(CFXComponent& effects, const StringId& name) {
    HeldEffect* const its = effects.effect(name);
    return its && its->m_marks >> 24 == HeldEffect::kOfParticles >> 24 ? its : nullptr;
}

Vector3 plus(const Vector3& a, const Vector3& b, float times) { return {canonical(a.x + canonical(b.x * times)), canonical(a.y + canonical(b.y * times)), canonical(a.z + canonical(b.z * times))}; }
Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
float length(const Vector3& v) { return canonical(std::sqrt(canonical(canonical(canonical(v.x * v.x) + canonical(v.y * v.y)) + canonical(v.z * v.z)))); }
Vector3 hardly_one_long(const Vector3& v) { return scaled(v, canonical(1.0f / canonical(length(v) + 0.0001f))); }
Vector3 column(const Matrix& of, int at) { return {of.rows[0][at], of.rows[1][at], of.rows[2][at]}; }

float angle_of(float y, float x) {
    const float its = crt::f32_atan2(y, x);
    return its < 0 ? canonical(its + 2 * std::numbers::pi_v<float>) : its;
}

// The joint; all zeros and ones without it. False without a model.
bool find_joint(const CEntity& own, const StringId& name, Matrix& out) {   // 0x0019DFBC
    CComponent* const model = own.way(Way::kModelUpdater);
    if (!model) return false;
    out = scale_matrix(1, 1, 1);
    if (DrawnModel* const drawn = model->drawn_model()) drawn->joint_place(name, out);
    return true;
}
Vector3 before(const Matrix& ring) { return {ring.rows[0][3], ring.rows[1][3], canonical(ring.rows[2][3] + 90.0f)}; }   // where all its lasers begin
const StringId& ring() { static const StringId its("C02_HeadRing_SKN"); return its; }

}  // namespace

StringId CCharClassManicMinerBotRotatingLaserAttack::action(const CEntity& own) const {
    static const StringId kToRight("attackwhippingdrillsl2r"), kToLeft("attackwhippingdrillsr2l"), kDrills("attackrotatingdrills"), kThrows("attackrockthrowing");
    const StringId now = plays_now(own);
    return now == kToRight ? m_from_whip_to_right : now == kToLeft ? m_from_whip_to_left : now == kDrills ? StringId("attackrotatingdrills2rotlaser") : now == kThrows ? StringId("attackrockthrowing2rotlaser") : m_action;
}

// The lasers that go round.

void CManicMinerBotRotatingLaserAttack::take_settings(const CCharClassAttack* its) {
    COmegaStrikes::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassManicMinerBotRotatingLaserAttack*>(its);
}

void CManicMinerBotRotatingLaserAttack::begins() {
    m_done = 0;
    COmegaStrikes::begins();
    ready(true);
    m_shoots = false;
}

void CManicMinerBotRotatingLaserAttack::ends() {
    COmegaStrikes::ends();
    if (m_shoots) put_out(), m_shoots = false;
    ready(false);
}

bool CManicMinerBotRotatingLaserAttack::action_ended(const Action& ended) {
    CAnimationComponent* const animation = animation_of(*m_entity);
    if (!animation || !m_its_own || !(ended.name == m_its_own->m_turns)) return true;   // FIX (A): the original reads its settings through null, here and in burns() and step()
    if (++m_done >= m_its_own->m_times) {
        animation->play(m_its_own->m_ends);
        return false;
    }
    animation->play(m_its_own->m_turns, -1.0f, kAgain);
    return true;
}

bool CManicMinerBotRotatingLaserAttack::burns() const { return m_its_own && plays_action(*m_entity, m_its_own->m_turns.c_str()); }

void CManicMinerBotRotatingLaserAttack::step(float) {
    constexpr float kReach = 3000.0f, kApart = 0x1.0966dap+1f;   // the last: @ 0x00732FC4, nearly a third of a turn
    if (!action_has(*m_entity, "Manic Miner Bot Laser")) {
        if (m_shoots) put_out(), m_shoots = false;
        return;
    }
    m_shoots = true;
    Matrix joint;
    if (!g_level_shapes || !m_its_own || !find_joint(*m_entity, ring(), joint)) return;
    const Vector3 from = before(joint);
    std::array<Vector3, kMost> ways;
    int count = 0;
    if (m_its_own->m_way == 1) {
        const Vector3 to_side = column(joint, 1);
        ways[count++] = to_side, ways[count++] = {-to_side.x, -to_side.y, -to_side.z};
    } else if (m_its_own->m_way == 2) {
        const Vector3 ahead = column(joint, 2);
        ways[count++] = ahead;
        for (const float angle : {kApart, -kApart}) {
            const Vector2 aside = turned(Vector2{ahead.x, ahead.y}, angle);   // 0x00246584
            ways[count++] = {aside.x, aside.y, ahead.z};
        }
    }
    std::array<Touch, kMost> ends;
    for (int i = 0; i < count; ++i) meet(from, plus(from, ways[i], kReach), ends[i]);
    for (int i = 0; i < count; ++i) show(from, ends[i], i);
    if (burns())
        for (int i = 0; i < count; ++i) dim(i, kSeen);
}

void CManicMinerBotRotatingLaserAttack::meet(const Vector3& from, const Vector3& to, Touch& end) const {
    constexpr uint32_t kMeets = 0x421;
    const Vector2 begin = plane::xy(from), last = plane::xy(to);
    NearestTouches met(from);
    if (!g_level_shapes->m_space.test_line(kMeets, Line{begin, last, plane::minus(last, begin)}, &met)) return;
    const CEntity* const her = target_of(*m_entity);
    bool hurt = false;
    for (uint32_t i = 0; i < met.m_count; ++i) {
        const Touch& touch = met.m_touches[i];
        const Collider* const its = touch.m_collider.get();
        if (!its || its->m_whose == Whose::kNobodys) continue;
        CEntity* const who = its->m_whose == Whose::kEntitys && its->m_part ? its->m_part->entity : nullptr;
        if (!who || who != her) {
            end = touch;
            return;
        }
        if (!burns() || hurt) continue;
        auto* const life = dynamic_cast<CLifeComponent*>(who->way(Way::kLife));
        if (!life || life->m_state == CLifeComponent::State::kDead || who->is_going) continue;
        static const StringId kName(kTurningDamage);
        Hit hit;
        hit.m_by = m_entity;
        hit.m_damage = attack_damage(kTurningDamage);
        hit.m_touched = hit.m_by_collider = touch.m_collider.get();
        hit.m_edge = touch.m_edge;
        hit.m_contact = touch.m_contact;
        hit.m_damage_name = kName;
        hit.m_kinds |= kLaser | kAntiScrewAttack;
        hurt = life->hit(hit) != HitResult::kNothing;
    }
}

void CManicMinerBotRotatingLaserAttack::show(const Vector3& from, const Touch& end, int which) const {
    constexpr float kOff = 5.0f, kFaces = 3.14f, kOfLength = 0.75f;
    CFXComponent* const effects = effects_of(m_entity);
    if (!effects) return;
    const Contact& contact = end.m_contact;
    const Vector3 there = minus(contact.m_at, from), way = hardly_one_long(there);
    const float angle = angle_of(way.y, way.x);
    const StringId &laser = lasers()[which], &beam = beams()[which], &impact = impacts()[which], &trail = trails()[which];
    if (!burns()) {
        HeldEffect* const its = model_effect(*effects, laser);
        if (its) its->set_place(from), its->set_angles({0, 0, angle});
        effects->enable(laser, true, false);
        if (its && its->m_object.m_on) {
            dim(which, kSeen);
            its->m_object.set_scale({canonical(canonical(canonical(std::fabs(there.x) + std::fabs(there.y)) + std::fabs(there.z)) * kOfLength), kThick, kThick});
        }
        effects->activate(impact, false, false);
        effects->activate(beam, false, false);
        effects->activate(trail, false, true);
        effects->enable(beam, false, false);
        return;
    }
    if (HeldEffect* const its = of_particles(*effects, beam)) its->set_place(from), its->set_angles({0, 0, canonical(angle + std::numbers::pi_v<float> / 2)});
    effects->activate(beam, true, false);
    effects->enable(beam, true, false);
    effects->activate(impact, true, false);
    effects->activate(trail, true, false);
    const float into = angle_of(-contact.m_normal.y, -contact.m_normal.x);
    const Vector3 at = plus({contact.m_at.x, contact.m_at.y, from.z}, contact.m_normal, kOff);
    if (HeldEffect* const its = of_particles(*effects, impact)) its->set_angles({0, 0, into});   // at once turned again: so that it always takes what follows
    for (const StringId* const each : {&impact, &trail})
        if (HeldEffect* const its = of_particles(*effects, *each)) its->set_place(at), its->set_angles({into, kFaces, 0});
    effects->enable(laser, false, false);
}

void CManicMinerBotRotatingLaserAttack::dim(int which, float alpha) const {
    CFXComponent* const effects = effects_of(m_entity);
    if (HeldEffect* const its = effects ? model_effect(*effects, lasers()[which]) : nullptr) its->m_object.set_alpha(alpha);
}

void CManicMinerBotRotatingLaserAttack::ready(bool on) const {
    CFXComponent* const effects = effects_of(m_entity);
    for (int i = 0; effects && i < kMost; ++i) effects->enable(lasers()[i], on, false), dim(i, 0);
}

void CManicMinerBotRotatingLaserAttack::put_out() const {
    for (int i = 0; i < kMost; ++i) dim(i, 0);
    CFXComponent* const effects = effects_of(m_entity);
    if (!effects) return;
    for (const StringId& each : impacts()) effects->activate(each, false, false);
    for (const StringId& each : beams()) effects->enable(each, false, true);
    for (const StringId& each : trails()) effects->activate(each, false, false);
}

// The eight at once.

CEntity* CManicMinerBotLaserAttack::make_laser(const StringId& action) const {
    static const StringId kActor("manicminerbotlaser"), kPart("LASER");
    CEntity* const its = make_where_it_is(*m_entity, kActor);
    if (!its) return nullptr;
    its->face(m_entity->place.angles());             // 0x001D7200
    if (auto* const part = dynamic_cast<CManicMinerBotLaserComponent*>(its->part(kPart))) part->set_owner(m_entity);
    if (CAnimationComponent* const animation = animation_of(*its); animation && !action.empty()) animation->play(action, 0, kAgain);
    return its;
}

void CManicMinerBotMultiplePiercingLaserAttack::take_settings(const CCharClassAttack* its) {
    CManicMinerBotLaserAttack::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassManicMinerBotMultiplePiercingLaserAttack*>(its);
}

void CManicMinerBotMultiplePiercingLaserAttack::begins() {
    static const StringId kFirst("attackpiercinglaserxinit");
    CManicMinerBotLaserAttack::begins();
    m_shows = m_burns = false;
    if (CEntity* const laser = make_laser(kFirst)) m_laser = EntityHandle(laser);
}

void CManicMinerBotMultiplePiercingLaserAttack::ends() {
    CManicMinerBotLaserAttack::ends();
    if (CEntity* const laser = m_laser.get()) game_entities().delete_later(*laser);
}

void CManicMinerBotMultiplePiercingLaserAttack::event_148() {
    m_shows = true;
    CFXComponent* const effects = effects_of(m_laser.get());   // FIX (A): the original asks for them through null
    for (int i = 0; effects && i < kLasers; ++i) effects->enable(pointers()[i], true, true), effects->activate(pointers()[i], true, false);
}

bool CManicMinerBotMultiplePiercingLaserAttack::laser_action_ended(const StringId& name) {
    static const StringId kFirst("attackpiercinglaserxinit"), kThen("attackpiercinglaserx"), kLast("attackpiercinglaserxend");
    CEntity* const laser = m_laser.get();
    CAnimationComponent* const animation = laser ? animation_of(*laser) : nullptr;
    if (!animation) return true;
    if (name == kFirst) {
        animation->play(kThen, -1.0f, kAgain);
    } else if (name == kThen) {
        animation->play(kLast, -1.0f, kAgain);
        if (CAnimationComponent* const own = animation_of(*m_entity); own && m_its_own) own->play(m_its_own->m_ends);   // FIX (A): as above
    } else if (name == kLast) {
        game_entities().delete_later(*laser);
        return false;
    }
    return true;
}

void CManicMinerBotMultiplePiercingLaserAttack::light(bool on) const {
    CFXComponent* const effects = effects_of(m_laser.get());
    for (int i = 0; effects && i < kLasers; ++i) {
        if (on) effects->enable(lasers()[i], true, true), effects->activate(lasers()[i], true, false);
        const StringId& ends = (on ? pointers() : lasers())[i];
        effects->activate(ends, false, false);
        if (HeldEffect* const its = of_particles(*effects, ends)) its->m_object.end_after_last();
    }
}

void CManicMinerBotMultiplePiercingLaserAttack::step(float) {
    static const Names<8> kJoints{StringId("C01_Laser_SKN"), StringId("C02_Laser_SKN"), StringId("C03_Laser_SKN"), StringId("C04_Laser_SKN"),
                                  StringId("C05_Laser_SKN"), StringId("C06_Laser_SKN"), StringId("C07_Laser_SKN"), StringId("C08_Laser_SKN")};
    Matrix joint, end;
    const CEntity* const laser = m_laser.get();
    if (find_joint(*m_entity, ring(), joint) && laser && laser->way(Way::kModelUpdater)) {
        if (laser->way(Way::kAnimation) && m_burns != action_has(*laser, "Modify Collider State")) {
            m_burns = !m_burns;
            if (!m_burns) m_shows = false;
            light(m_burns);
        }
        for (int i = 0; i < kLasers; ++i) {
            find_joint(*laser, kJoints[i], end);
            lay(before(joint), column(end, 3), i);
        }
    }
    fade();
}

void CManicMinerBotMultiplePiercingLaserAttack::lay(const Vector3& from, const Vector3& to, int which) const {
    CFXComponent* const effects = effects_of(m_entity);
    HeldEffect* const its = effects ? model_effect(*effects, lasers()[which]) : nullptr;
    if (!its) return;
    constexpr float kHardlyOne = 0x1.fff2e4p-1f;
    const Vector3 along = minus(to, from), way = hardly_one_long(along);
    const float by = canonical(1.0f / canonical(length(way) + 0.0001f));
    float share = canonical(kHardlyOne * canonical(way.x * by));
    if (plane::whole(share) > plane::kOne) share = 1.0f;
    else if (std::bit_cast<uint32_t>(share) > 0xBF800000u) share = -1.0f;
    its->set_place(from);
    its->set_angles(angles_of(turn_about({0, -way.z, way.y}, crt::f32_acos(share))));
    its->m_object.set_scale({length(along), kThick, kThick});
}

void CManicMinerBotMultiplePiercingLaserAttack::fade() const {
    CFXComponent* const effects = effects_of(m_entity);
    const float to = m_shows ? kSeen : 0.0f, by = m_shows ? 0.3f : 0.1f;
    for (int i = 0; effects && i < kLasers; ++i) {
        if (HeldEffect* const its = model_effect(*effects, lasers()[i])) its->m_object.set_alpha(canonical(canonical(canonical(1.0f - by) * its->m_object.m_alpha) + canonical(to * by)));
        effects->enable(lasers()[i], m_shows, false);
    }
}

// The actor's part.

CManicMinerBotLaserComponent::~CManicMinerBotLaserComponent() { tell_from(nullptr, m_listened, *this); }

void CManicMinerBotLaserComponent::begin_play() {
    if (CAnimationComponent* const animation = animation_of(*entity)) tell_from(animation, m_listened, *this);
}

void CManicMinerBotLaserComponent::put_away() { tell_from(nullptr, m_listened, *this); }

bool CManicMinerBotLaserComponent::action_ended(const Action& ended) {
    const CEntity* const owner = m_owner.get();
    const auto* const part = owner ? dynamic_cast<const CAIAttackComponent*>(owner->way(Way::kAIAttack)) : nullptr;
    auto* const attack = part ? dynamic_cast<CManicMinerBotLaserAttack*>(part->m_attack) : nullptr;
    return !attack || attack->laser_action_ended(ended.name);
}

}  // namespace msr::game
