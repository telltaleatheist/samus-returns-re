#include "game/world/gunzoo.h"

#include <bit>
#include <cmath>
#include <memory>
#include <utility>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/screen_point.h"
#include "game/graphics/shared_effects.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/ai_within_path.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/audio_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/player_movement.h"
#include "game/world/projectile_movement.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CGunzooMovement::s_class = a_class<CGunzooMovement, CEnemyMovement>("CGunzooMovement");
constinit CClass CCharClassGunzooLaserAttack::s_class = a_class<CCharClassGunzooLaserAttack, CCharClassAttack>("CCharClassGunzooLaserAttack");
constinit CClass CGunzooLaserAttack::s_class = a_class<CGunzooLaserAttack, CAttack>("CGunzooLaserAttack");
constinit CClass CCharClassGunzooAIComponent::s_class = a_class<CCharClassGunzooAIComponent, CCharClassRobotAIComponent>("CCharClassGunzooAIComponent");
constinit CClass CGunzooAIComponent::s_class = a_class<CGunzooAIComponent, CRobotAIComponent>("CGunzooAIComponent");
constinit CClass CGunzooFollowPathAction::s_class = a_class<CGunzooFollowPathAction, CGotoAction>("CGunzooFollowPathAction");   // so says its record

namespace {

constexpr float kWholeTurn = 0x1.921fb6p2f, kQuarter = 0x1.921fb6p0f;
constexpr const char* kLaserDamage = "fDamageGunzooLaserWall";
constexpr const char *kRail = "laserrailup", *kTop = "laserendtop", *kBottom = "laserendbottom";

CFXComponent* effects_of(const CEntity& entity) { return dynamic_cast<CFXComponent*>(entity.way(Way::kFX)); }
const StringId& damage_name() { static const StringId kName(kLaserDamage); return kName; }   // @ 0x0072F68C, 0x0072F860

// As the original compares some: as whole numbers.
bool above(float a, float b) { return std::bit_cast<int32_t>(a) > std::bit_cast<int32_t>(b); }

float length(const Vector3& of) { return canonical(std::sqrt(canonical(canonical(canonical(of.x * of.x) + canonical(of.y * of.y)) + canonical(of.z * of.z)))); }
Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 times(const Vector3& of, float by) { return {canonical(of.x * by), canonical(of.y * by), canonical(of.z * by)}; }
Vector3 unit(const Vector3& of) { return times(of, canonical(1.0f / canonical(length(of) + 0x1.a36e2ep-14f))); }

// The one that follows its path now, or stays within it.
const LevelPath* path_of_mode(const CEntity& entity) {
    const CAINavigationComponent* const navigation = navigation_of(entity);
    const NavigationMode* const mode = navigation ? navigation->mode() : nullptr;
    if (const auto* const follows = dynamic_cast<const FollowingMode*>(mode)) {   // @ 0x005C49B8
        const LevelPath* const its = follows->m_follow.path.value_or(nullptr);
        return its && !its->lines.empty() ? its : nullptr;
    }
    const auto* const within = dynamic_cast<const WithinMode*>(mode);
    return within ? within->m_within.path.value_or(nullptr) : nullptr;            // @ 0x005C7B7C
}

}  // namespace

void CGunzooMovement::begin_play() {
    CEnemyMovement::begin_play();
    m_told = m_side;
    Vector3 angles{0, 0, 0};
    set_angles(angles);
    entity->place.take_angles(angles);
}

void CGunzooMovement::set_angles(Vector3& angles) {
    if (!m_keeps_angles) {
        switch (m_side) {
            case GunzooSide::kUp: look = {0, 1.0f, 0}, m_angles = {0, kQuarter, kQuarter}; break;
            case GunzooSide::kDown: look = {0, -1.0f, 0}, m_angles = {0, -kQuarter, kQuarter}; break;
            case GunzooSide::kLeft: look = {-1.0f, 0, 0}, m_angles = angles_to(look); break;
            case GunzooSide::kRight: look = {1.0f, 0, 0}, m_angles = angles_to(look); break;
        }
        if (m_told != m_side) {
            m_told = m_side;
            if (auto* const script = dynamic_cast<CScriptComponent*>(entity->way(Way::kScript))) script->call_own("OnDirectionChanged");
        }
    }
    angles = m_angles;
}

bool CGunzooMovement::may_go(const Vector3& from, const Vector3& to, Vector3* out) const {
    constexpr float kSame = 0.001f;
    const bool may = CEnemyMovement::may_go(from, to, out);
    const CAINavigationComponent* const navigation = navigation_of(*entity);
    if (!navigation) return may;
    const Vector3 there = navigation->m_place;
    const float x = canonical(there.x - from.x), y = canonical(there.y - from.y);
    float share;
    if (above(std::fabs(x), kSame)) share = canonical(canonical(to.x - from.x) / x);
    else if (above(std::fabs(y), kSame)) share = canonical(canonical(to.y - from.y) / y);
    else return may;
    if (!above(share, 1.0f)) return may;
    *out = there;
    return false;
}

void CGunzooLaserAttack::declare(Declare<CGunzooLaserAttack>& d) {
    using C = CGunzooLaserAttack;
    d.field<&C::m_laser_effect>("m_sLaserFX", "lasertarget");
    d.field<&C::m_charge_effect>("m_sChargeFX", "charge");
    d.field<&C::m_charged_effect>("m_sMaxChargeFX", "maxcharge");
    d.field<&C::m_shot_effect>("m_sShotFX", "laser");
}

void CGunzooLaserAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassGunzooLaserAttack*>(its);
}

CGunzooAIComponent* CGunzooLaserAttack::gunzoo() const { return m_entity ? dynamic_cast<CGunzooAIComponent*>(m_entity->way(Way::kAI)) : nullptr; }
CGunzooMovement* CGunzooLaserAttack::moves() const { return dynamic_cast<CGunzooMovement*>(m_entity->way(Way::kMovement)); }

bool CGunzooLaserAttack::may_be_chosen(const AttackAsked& asked, int32_t preset) const {
    const CGunzooAIComponent* const ai = gunzoo();
    return CAttack::may_be_chosen(asked, preset) && ai && is_partly_on_screen(*m_entity) && ai->m_target_inside;
}

void CGunzooLaserAttack::fire() {
    if (m_fires || !m_its_own) return;
    m_fires = true;
    m_shoots = m_its_own->m_shoots;
}

void CGunzooLaserAttack::charge() {
    static const StringId kHum("actors/autrack/autrack_loop.wav");   // @ 0x0072F694
    CFXComponent* const effects = effects_of(*m_entity);
    if (HeldEffect* const its = effects ? effects->effect(m_charge_effect) : nullptr) {
        effects->enable(m_charge_effect, true, false);
        its->m_object.set_can_be_unseen(false);
    }
    if (!look_at_sound(m_hums)) m_hums = sound_of(*m_entity, kHum, {.volume = 0.3f, .near = 500, .far = 1500, .pitch = 0.8f, .fade_in = 1, .loops = true});
}

void CGunzooLaserAttack::stop_charging() {
    if (look_at_sound(m_hums)) {
        if (auto* const sounds = dynamic_cast<EntitySounds*>(m_entity->way(Way::kAudio))) sounds->stop_later(m_hums, 0, 0);
        m_hums = 0;
    }
    CFXComponent* const effects = effects_of(*m_entity);
    if (!effects) return;                            // FIX (A): the original looks for the effects through null; so in charge and show
    for (const StringId* const each : {&m_charge_effect, &m_charged_effect}) {
        HeldEffect* const its = effects->effect(*each);
        if (!its) continue;
        effects->enable(*each, false, false);
        its->m_object.set_can_be_unseen(true);
    }
}

void CGunzooLaserAttack::go_to(const Vector3& there) {
    CAINavigationComponent* const navigation = navigation_of(*m_entity);
    if (!navigation) return;
    const CGunzooAIComponent* const ai = gunzoo();
    const auto* const its = ai ? dynamic_cast<const CCharClassGunzooAIComponent*>(ai->m_own) : nullptr;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.place = there;
    order.how_much = its ? its->m_goes : m_its_own->m_goes;
    order.when_there = [this](CEntity&) { m_is_there = true, stand(); };   // @ 0x0033313C
    navigation->order(order, true);
}

void CGunzooLaserAttack::stand() {
    CAINavigationComponent* const navigation = navigation_of(*m_entity);
    if (!navigation) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.place = m_entity->place.place();
    order.how_much = 0.0f;
    navigation->order(order, true);
}

GunzooSide CGunzooLaserAttack::side_of_target() const {
    const CGunzooAIComponent* const ai = gunzoo();
    const CEntity* const target = target_of(*m_entity);
    if (!ai || !target) return GunzooSide::kDown;
    const Vector3 there = target->place.place(), here = m_entity->place.place();
    if (!ai->m_lies) return there.x < here.x ? GunzooSide::kLeft : GunzooSide::kRight;
    return here.y <= there.y ? GunzooSide::kUp : GunzooSide::kDown;
}

// FIX (A): without a target the original reads through null.
Vector3 CGunzooLaserAttack::end_toward_target() const {
    const CGunzooAIComponent* const ai = gunzoo();
    const LevelPath* const path = ai ? ai->choose_path() : nullptr;
    const CEntity* const target = target_of(*m_entity);
    if (!path || path->lines.empty() || path->lines[0].empty() || !target) return {0, 0, 0};
    const Vector3 first = path->lines[0].front(), last = path->lines[0].back(), there = target->place.place(), here = m_entity->place.place();
    if (!ai->m_lies) {
        const float y = there.y <= here.y ? (first.y < last.y ? first.y : last.y) : (last.y < first.y ? first.y : last.y);
        return {first.x, y, 0};
    }
    const float x = there.x <= here.x ? (first.x < last.x ? first.x : last.x) : (last.x < first.x ? first.x : last.x);
    return {x, first.y, 0};
}

// FIX (A): a path without a line has no ends; the original reads what isn't there.
void CGunzooLaserAttack::go_to_other_end() {
    const CGunzooAIComponent* const ai = gunzoo();
    const uint32_t lines = ai ? ai->m_path.lines() : 0;
    if (lines == 0) return;
    const Vector2 first = ai->m_path.line(0).from, last = ai->m_path.line(lines - 1).to;
    if (ai->m_lies) go_to({m_end == GunzooSide::kRight ? (first.x >= last.x ? last.x : first.x) : (first.x <= last.x ? last.x : first.x), first.y, 0});
    else go_to({first.x, m_end == GunzooSide::kUp ? (first.y < last.y ? first.y : last.y) : (first.y <= last.y ? last.y : first.y), 0});
}

// FIX (A): the original reads through null for one that isn't the player's movement.
bool CGunzooLaserAttack::is_near() const {
    constexpr float kAlong = 500.0f;
    const CGunzooAIComponent* const ai = gunzoo();
    const CEntity* const target = target_of(*m_entity);
    if (!ai || !target) return false;
    const Vector3 off = minus(target->place.place(), m_entity->place.place());
    if (!ai->m_lies) return above(kAlong, std::fabs(off.y)) && std::fabs(off.x) < m_its_own->m_reach;
    if (!above(kAlong, std::fabs(off.x)) || !(std::fabs(off.y) < m_its_own->m_reach)) return false;
    const CEntity* const her = game_entities().m_player.get();
    const auto* const hers = her ? dynamic_cast<const CPlayerMovement*>(her->way(Way::kPlayerMovement)) : nullptr;
    return hers && !hers->is_jumping();
}

void CGunzooLaserAttack::begins() {
    if (!m_its_own) return;                          // FIX (A): without settings of its kind the original reads through null; so in step
    m_prepares = m_its_own->m_prepares;
    m_cools = m_its_own->m_cools;
    m_shoots = m_its_own->m_shoots;
    m_is_there = m_fires = false;
    m_wrong_for = 0;
    if (CGunzooMovement* const its = moves()) its->m_side = m_wanted = side_of_target();
    if (CGunzooAIComponent* const ai = gunzoo()) ai->light_rail(true);
    m_state = State::kOpens;
    charge();
    start_action(*m_entity, "attackopen");
}

void CGunzooLaserAttack::ends() {
    if (CGunzooAIComponent* const ai = gunzoo()) ai->light_rail(false);
    stop_charging();
}

void CGunzooLaserAttack::change_to(State to) {
    m_state = to;
    CGunzooMovement* const its = moves();
    const CGunzooAIComponent* const ai = gunzoo();
    switch (to) {
        case State::kOpens:                          // never reached, as it begins with it; preserved
            m_prepares = m_its_own->m_prepares;
            charge();
            start_action(*m_entity, "attackopen");
            break;
        case State::kFires: {                        // @ 0x00331B30
            fire();
            m_is_there = false;
            const Vector3 there = end_toward_target();
            go_to(there);
            const Vector3 way = minus(there, m_entity->place.place());
            if (ai && ai->m_lies) m_end = way.x >= 0 ? GunzooSide::kRight : GunzooSide::kLeft;
            else if (ai) m_end = way.y >= 0 ? GunzooSide::kUp : GunzooSide::kDown;
            stop_charging();
            start_action(*m_entity, "attackshooting");
            break;
        }
        case State::kFiresBack: go_to_other_end(); break;
        case State::kCools:
            stand();
            m_fires = false;
            m_cools = m_its_own->m_cools;
            start_action(*m_entity, "attackcooldown");
            break;
        case State::kCloses:
            stand();
            start_action(*m_entity, "close");
            break;
        case State::kTurns:
            stand();
            m_fires = false;
            if (its) its->m_side = side_of_target();
            break;
    }
}

void CGunzooLaserAttack::step(float delta) {
    if (!m_its_own) return;
    CGunzooMovement* const its = moves();
    const CGunzooAIComponent* const ai = gunzoo();
    m_wanted = side_of_target();
    m_wrong_for = !its || its->m_side == m_wanted ? 0 : canonical(m_wrong_for + delta);   // FIX (A): without its movement the original reads through null
    const bool inside = ai && ai->m_target_inside;
    State next = m_state;
    switch (m_state) {
        case State::kOpens:                          // @ 0x003326B8
            if (!(m_prepares > 0) && !plays_action(*m_entity, "attackopen")) {
                next = State::kFires;
                break;
            }
            m_prepares = canonical(m_prepares - delta);
            if (look_at_sound(m_hums)) {
                constexpr float kHigher = 0x1.99999cp-2f;   // 0.4, as 1.2 less 0.8 comes to
                set_sound_pitch(m_hums, m_prepares > 0 ? canonical(1.2f - canonical(canonical(m_prepares * kHigher) / m_its_own->m_prepares)) : 1.2f);
            }
            if (constexpr float kAlmost = 0x1.54fdf4p-1f; !above(m_prepares, kAlmost))
                if (CFXComponent* const effects = effects_of(*m_entity)) effects->enable(m_charged_effect, true, false);
            break;
        case State::kFires:
            if (ai && !inside) {
                next = State::kCloses;
                break;
            }
            if (m_wrong_for > m_its_own->m_until_turn) next = State::kTurns;
            if (!m_is_there || m_shoots > 0) break;
            // As she is always inside here, or it has no AI of its own, it never goes back.
            if (!ai || !is_near() || inside) {
                if (its) its->m_side = side_of_target();
                next = State::kCools;
            } else {
                next = State::kFiresBack;
            }
            break;
        case State::kFiresBack:
            if (inside) next = State::kFires;
            else if (!is_near()) next = State::kCloses;
            break;
        case State::kCools:
            m_cools = canonical(m_cools - delta);
            if (m_cools <= 0) next = State::kCloses;
            break;
        case State::kCloses: break;
        case State::kTurns: {                        // @ 0x003324F0
            constexpr float kSame = 0.1f;
            const Vector3 off = minus(m_entity->place.angles(), shown_angles(*m_entity));
            if (std::fabs(off.x) < kSame && std::fabs(off.y) < kSame && std::fabs(off.z) < kSame) m_fires = true, next = State::kFires;
            break;
        }
    }
    if (next != m_state) change_to(next);

    m_entity->steps_always = false;
    if (!m_fires) return;
    Vector3 from, way, to{0, 0, 0};
    aim(&from, &way);
    CEntity* who = nullptr;
    const bool ends = meets(from, way, &to, &who);
    show(delta, from, to, ends);
    if (m_shoots > 0) m_shoots = canonical(m_shoots - delta);
    if (who) hit(*who);
    m_entity->steps_always = m_entity->is_out_of_view() && is_on_screen(to);
}

// FIX (A): without a target the original reads through null.
void CGunzooLaserAttack::aim(Vector3* from, Vector3* way) const {
    static const StringId kMuzzle("DC_Shot");
    *from = m_entity->place.place(), *way = {0, 0, 0};
    const CGunzooAIComponent* const ai = gunzoo();
    if (const CEntity* const target = ai ? target_of(*m_entity) : nullptr) {
        const Vector3 there = target->place.place();
        if (ai->m_lies) way->x = canonical(there.x - from->x);
        else way->y = canonical(there.y - from->y);
    }
    if (!m_entity->way(Way::kAnimation)) return;
    CComponent* const model = m_entity->way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    if (Matrix joint; drawn && drawn->joint_place(kMuzzle, joint)) {   // @ 0x0019DFBC
        *from = {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};
        *way = {-joint.rows[0][2], -joint.rows[1][2], -joint.rows[2][2]};
    }
}

bool CGunzooLaserAttack::meets(const Vector3& from, const Vector3& way, Vector3* to, CEntity** who) const {
    constexpr uint32_t kMeets = 0x29;
    const Vector3 along = times(unit(way), m_its_own->m_reach);
    *to = {canonical(from.x + along.x), canonical(from.y + along.y), canonical(from.z + along.z)};
    if (!g_level_shapes) return false;               // FIX (A): the original asks for the level's shapes through null
    NearestTouch first(from);
    const Vector2 begin = plane::xy(from), end = plane::xy(*to);
    if (!g_level_shapes->m_space.test_line(kMeets, Line{begin, end, plane::minus(end, begin)}, &first)) return false;
    *to = first.m_touch.m_contact.m_at;
    const Collider* const met = first.m_touch.m_collider.get();
    CEntity* const its = met && met->m_part ? met->m_part->entity : nullptr;
    if (!its || its == m_entity) return true;
    if (its->way(Way::kAI)) return false;            // other creatures
    *who = its;
    return true;
}

void CGunzooLaserAttack::show(float delta, const Vector3& from, const Vector3& to, bool meets) {
    static const StringId kBurst("actors/characters/gunzoo/fx/explosion.bcptl");   // @ 0x0072F690
    CFXComponent* const effects = effects_of(*m_entity);
    HeldEffect* const shot = effects ? effects->effect(m_shot_effect) : nullptr;
    if (!shot) return;
    effects->enable(m_shot_effect, true, false);
    shot->m_object.set_can_be_unseen(false);
    const Vector3 way = minus(to, from), toward = unit(way);
    shot->m_object.set_scale({length(way), 5.0f, 5.0f});
    shot->m_object.fade_to(0, 0.4f, 1.0f, true, true);
    if (!meets) return;
    float angle = crt::f32_atan2(toward.y, toward.x);
    if (angle < 0) angle = canonical(angle + kWholeTurn);
    const auto* const its = dynamic_cast<const CMovementComponent*>(m_entity->way(Way::kMovement));
    const Vector3 on = its ? times(times(its->real_speed, delta), 2.0f) : Vector3{0, 0, 0};   // FIX (A): the original reads through null
    shared_effects().fire(kBurst, {canonical(to.x + on.x), canonical(to.y + on.y), canonical(to.z + on.z)}, {0, 0, angle}, m_entity->drift_factor, {1.0f, 1.0f, 1.0f});
}

void CGunzooLaserAttack::hit(CEntity& who) {
    auto* const life = dynamic_cast<CLifeComponent*>(who.way(Way::kLife));
    if (!life) return;
    Hit hit = m_its_own->m_hit;
    const Vector3 at = who.place.place(), way = unit(minus(m_entity->place.place(), at));
    auto* const own = dynamic_cast<CCollisionComponent*>(m_entity->way(Way::kCollision));
    hit.m_by = m_entity;
    hit.m_touched = own ? own->find_marked(0x80) : nullptr;   // its own, not that of who is hit
    hit.m_edge = ShapeListener::kNoEdge;
    hit.m_contact = {at, way, {-way.x, -way.y, -way.z}, 0, Contact::kAt | Contact::kNormal | Contact::kToward};
    hit.m_damage = attack_damage(kLaserDamage);
    hit.m_damage_name = damage_name();
    life->hit(hit);
}

void CCharClassGunzooAIComponent::declare(Declare<CCharClassGunzooAIComponent>& d) {
    using C = CCharClassGunzooAIComponent;
    d.field<&C::m_prepares>("m_fAttackPreparationTime", 1.0f);
    d.field<&C::m_cools>("m_fAttackCooldownTime", 1.0f);
    d.field<&C::m_reach>("m_fLaserMaxRange", 500.0f);
    d.field<&C::m_rail_length>("m_fRailLength", 100.0f);
    d.field<&C::m_goes>("m_fAttackMovementSpeed", 1.0f);
    d.field<&C::m_shoots>("m_fMinAttackTime", 1.0f);
    d.field<&C::m_until_shot>("m_fWaitToShotTime", 0.3f);
    d.field<&C::m_until_turn>("m_fTurnDelay", 0.5f);
}

void CCharClassGunzooAIComponent::set_defaults() {
    CCharClassRobotAIComponent::set_defaults();
    m_sleeps_out_of_view = false;
}

void CCharClassGunzooAIComponent::add_attacks() {
    m_laser.m_name = StringId("GUNZOO_LASER");
    m_laser.m_action = StringId("attackprepare");
    m_laser.m_flying = CCharClassAttack::Flying::kOnly;
    m_laser.m_after_2C8 = m_laser.m_on_screen_for = 0;
    m_laser.m_least_distance = 0;
    m_laser.m_most_distance = 1500.0f;
    m_laser.m_prepares = m_prepares;
    m_laser.m_cools = m_cools;
    m_laser.m_goes = m_goes;
    m_laser.m_shoots = m_shoots;
    m_laser.m_until_turn = m_until_turn;
    m_laser.m_reach = m_reach;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_least_pause = preset->m_most_pause = 0;
    preset->m_near = preset->m_medium = preset->m_far = 1.0f;
    preset->m_abused_near = preset->m_abused_medium = preset->m_abused_far = 1.0f;
    m_laser.add_preset(std::move(preset));
}

ElectrifiedReaction CCharClassGunzooAIComponent::reaction_to_armor(const Hit& hit) const {
    return hit.m_damage_name == damage_name() ? ElectrifiedReaction::kNoneFromHer : m_electrified_reaction;
}

void CGunzooAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CRobotAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_laser);
    const auto* const own = dynamic_cast<const CCharClassGunzooAIComponent*>(its);
    m_laser.take_settings(own ? &own->m_laser : nullptr);
}

void CGunzooAIComponent::begin_play() {
    CRobotAIComponent::begin_play();
    if (const LevelPath* const path = choose_of(paths_of_preset())) {
        if (!path->lines.empty()) {
            const Bounds3 its = path->bounds(0);
            m_lies = canonical(its.most.y - its.least.y) <= canonical(its.most.x - its.least.x);
            if (auto* const moves = dynamic_cast<CGunzooMovement*>(entity->way(Way::kMovement))) {
                const float turned = entity->place.angles().y;
                moves->m_side = m_lies ? (turned < 0 ? GunzooSide::kDown : GunzooSide::kUp) : (turned >= 0 ? GunzooSide::kRight : GunzooSide::kLeft);
            }
        }
        take_rail(*path);
    }
    m_target_inside = false;
    CFXComponent* const effects = effects_of(*entity);
    if (!effects) return;
    static const StringId kTheRail(kRail), kTheTop(kTop), kTheBottom(kBottom), kCircles("railcircles");
    if (m_rail = effects->effect(kTheRail); m_rail) {
        m_rail->m_object.set_can_be_unseen(false);
        m_rail->m_object.set_alpha(0);
        effects->enable(kTheRail, false, false);
    }
    const auto ready = [&](const StringId& name) {
        HeldEffect* const its = effects->effect(name);
        if (!its) return its;
        its->m_object.set_can_be_unseen(false);
        effects->enable(name, true, false);
        effects->activate(name, false, false);
        return its;
    };
    m_top = ready(kTheTop);
    m_bottom = ready(kTheBottom);
    if (HeldEffect* const circles = effects->effect(kCircles)) circles->m_object.set_can_be_unseen(false), effects->activate(kCircles, false, false);
}

void CGunzooAIComponent::take_rail(const LevelPath& path) {
    m_path.clear();
    if (path.lines.empty()) return;
    m_path_is_limited = !path.lines[0].empty();
    for (const Vector3& each : path.lines[0]) m_path.add(plane::xy(each), GroundPath::Of::kWall);
}

// FIX (A): without a path the original reads through null in the step.
void CGunzooAIComponent::step(float delta) {
    constexpr float kStill = 0.1f;
    CRobotAIComponent::step(delta);
    const CEntity* const target = target_of(*entity);
    m_target_inside = target && is_inside_spawn_shape(*target, false);
    if (!m_path_is_limited)
        if (const LevelPath* const path = path_of_mode(*entity)) take_rail(*path);
    place_rail();
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    const Vector3 way = moves ? moves->real_speed : Vector3{0, 0, 0};
    if (above(canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z)), kStill)) m_way = way;
}

void CGunzooAIComponent::place_rail() {
    constexpr float kUpright = 1.57f;
    const uint32_t lines = m_path_is_limited ? m_path.lines() : 0;
    if (lines == 0) return;
    Vector2 first = m_path.line(0).from, last = m_path.line(lines - 1).to;
    if (m_lies ? first.x > last.x : first.y > last.y) std::swap(first, last);
    if (m_lies) {
        if (m_rail) {
            m_rail->set_place({canonical(first.x - 40.0f), first.y, 0});
            m_rail->set_angles({0, 0, 0});
            m_rail->m_object.set_scale({canonical(canonical(last.x - first.x) * 0.0105f), 1.0f, 1.0f});
        }
        if (m_bottom) m_bottom->set_place({canonical(first.x - 90.0f), first.y, 0});
        if (m_top) m_top->set_place({canonical(last.x + 90.0f), last.y, 0});
        return;
    }
    if (m_rail) {
        m_rail->set_place({first.x, canonical(first.y - 40.0f), 0});
        m_rail->set_angles({0, 0, kUpright});
        m_rail->m_object.set_scale({canonical(canonical(last.y - first.y) * 0.011f), 1.0f, 1.0f});
    }
    if (m_bottom) m_bottom->set_place({first.x, canonical(first.y - 80.0f), 0}), m_bottom->set_angles({-kUpright, 0, 0});
    if (m_top) m_top->set_place({last.x, canonical(last.y + 80.0f), 0}), m_top->set_angles({kUpright, 0, 0});
}

void CGunzooAIComponent::light_rail(bool on) {
    if (!m_rail || !m_top || !m_bottom) return;
    if (on) m_rail->m_object.fade_to(1.0f, 3.0f, -1.0f, true, false);
    else m_rail->m_object.fade_to(0, 0.5f, -1.0f, true, true);
    static const StringId kTheTop(kTop), kTheBottom(kBottom);
    CFXComponent* const effects = effects_of(*entity);
    if (!effects) return;
    effects->activate(kTheBottom, on, false);
    effects->activate(kTheTop, on, false);
}

void CGunzooFollowPathAction::follow() {
    CAINavigationComponent* const navigation = navigation_of(*m_entity);
    if (!navigation) return;                         // FIX (A): the original gives the order through null
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kFollowPath;
    order.how_much = m_share;
    order.follow.path = m_path;
    order.follow.type = m_type;
    if (const auto* const ai = dynamic_cast<const CGunzooAIComponent*>(m_entity->way(Way::kAI))) order.follow.begins_toward = ai->m_way;
    navigation->order(order, true);
}

}  // namespace msr::game
