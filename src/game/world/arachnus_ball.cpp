#include "game/world/arachnus_ball.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <utility>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/angles.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_classes.h"
#include "game/world/aerial_ramming.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/arachnus.h"
#include "game/world/collision_component.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/scenario.h"
#include "game/world/shock_wave.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassArachnusBallRamAttack::s_class = a_class<CCharClassArachnusBallRamAttack, CCharClassAttack>("CCharClassArachnusBallRamAttack");
constinit CClass CArachnusBallRamAttack::s_class = a_class<CArachnusBallRamAttack, CAttack>("CArachnusBallRamAttack");
constinit CClass CCharClassArachnusBallJumpAttack::s_class = a_class<CCharClassArachnusBallJumpAttack, CCharClassAttack>("CCharClassArachnusBallJumpAttack");
constinit CClass CArachnusBallJumpAttack::s_class = a_class<CArachnusBallJumpAttack, CAttack>("CArachnusBallJumpAttack");
constinit CClass CCharClassArachnusBallStompAttack::s_class = a_class<CCharClassArachnusBallStompAttack, CCharClassAttack>("CCharClassArachnusBallStompAttack");
constinit CClass CArachnusBallStompAttack::s_class = a_class<CArachnusBallStompAttack, CAttack>("CArachnusBallStompAttack");
constinit CClass CCharClassArachnusBallAIComponent::s_class = a_class<CCharClassArachnusBallAIComponent, CCharClassBossAIComponent>("CCharClassArachnusBallAIComponent");
constinit CClass CArachnusBallAIComponent::s_class = a_class<CArachnusBallAIComponent, CBossAIComponent>("CArachnusBallAIComponent");
constinit CClass CArachnusBallMovement::s_class = a_class<CArachnusBallMovement, CEnemyMovement>("CArachnusBallMovement");

namespace {

constexpr float kQuarter = std::numbers::pi_v<float> / 2, kTurn = 2 * std::numbers::pi_v<float>;
constexpr float kWhole = -1.0f;                      // the seconds that the action itself says

CArachnusBallAIComponent* ball_of(const CEntity& own) { return dynamic_cast<CArachnusBallAIComponent*>(own.way(Way::kAI)); }

const StringId& rams_section() {   // *0x00721A30
    static const StringId kName("RAM");
    return kName;
}
const StringId& rams_asked() {
    static const StringId kName("NumRams");
    return kName;
}

// How many he was asked for, or a number below 1.
// Along the floor below him, for Samus.
ShockWave wave_from(const CEntity& own) {
    ShockWave wave;
    wave.m_actor = StringId("floorshockwave");
    wave.m_at = own.place.place();
    wave.m_on_floor = true;
    wave.m_side = uint32_t(Side::kPlayers);
    return wave;
}

int32_t rams_asked_of(CAIComponent& ai) {
    int32_t rams = 0;
    ai.m_values.get(rams_section().hash(), rams_asked(), &rams);
    return rams;
}

NavigationOrder to_stand(float look, float how_much) {
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.look = Vector3{look, 0, 0};
    order.how_much = how_much;
    return order;
}

void rest(CEntity& own) {   // @ 0x003A2C4C
    if (CAnimationComponent* const plays = animation_of(own)) plays->play(plays->m_default, kWhole, kOnlyAfter);
}

void statue_plays(const char* action) {
    static const StringId kStatue("LE_StatueArachnus");
    CEntity* const statue = game_entities().find(kStatue, EntityLists::kAsScripts);
    if (CAnimationComponent* const plays = statue ? animation_of(*statue) : nullptr) plays->play(StringId(action));
}

}  // namespace

void CCharClassArachnusBallAIComponent::declare(Declare<CCharClassArachnusBallAIComponent>& d) {
    using C = CCharClassArachnusBallAIComponent;
    d.field<&C::m_other>("m_sArachnusCharClass", "arachnus");
    d.property<&C::m_brakes_from>("m_fChaseSmoothBrakeDistance", 500.0f);
    d.field<&C::m_to_feet>("m_sConvertToArachnusAnim", "mb2relax");
    d.field<&C::m_to_feet_turned>("m_sConvertToArachnusTurnAnim", "mb2turn");
    d.field<&C::m_to_feet_hit>("m_sConvertToArachnusImpactAnim", "mb2stunned");
    d.field<&C::m_to_feet_hit_back>("m_sConvertToArachnusImpactBackAnim", "mb2stunnedback");
}

void CCharClassArachnusBallAIComponent::set_defaults() {
    CCharClassBossAIComponent::set_defaults();
    m_follows = Follows::kGround;
}

void CCharClassArachnusBallAIComponent::add_attacks() {
    const auto set_up = [](CCharClassAttack& attack, const char* name, const char* action, float after) {
        attack.m_name = StringId(name);
        attack.m_action = StringId(action);
        attack.m_flying = CCharClassAttack::Flying::kNot;
        attack.m_after_fight_began = after;
        attack.add_preset(std::make_unique<CAttackPreset_Default>());
    };
    set_up(m_ram, "RAM", "attackraminit", 0.5f);
    set_up(m_jump, "JUMP", "attackjumpinit", 1.0f);
    set_up(m_stomp, "STOMP", "attackstomp", 1.0f);
}

bool CCharClassArachnusBallAIComponent::ignores(const CEntity& own, const Hit& hit) const {
    static const StringId kIntro("intro");
    const auto* const its = dynamic_cast<const CCollisionComponent*>(own.way(Way::kCollision));
    if (!hit.m_touched || hit.m_kinds & kSpinAttack || !its || its->kind_of(*hit.m_touched) == kIntro) return false;
    return !(hit.m_kinds & kBomb);
}

Bounds3 with_room_around(Bounds3 box, const Vector3& at) {
    constexpr float kAround = 400.0f;
    const auto take_in = [](float& least, float& most, float x, float around) {
        for (const float end : {canonical(x + around), canonical(x - around)}) least = std::min(least, end), most = std::max(most, end);
    };
    take_in(box.least.x, box.most.x, at.x, kAround);
    take_in(box.least.y, box.most.y, at.y, kAround);
    take_in(box.least.z, box.most.z, at.z, 0);
    return box;
}

Bounds3 CCharClassArachnusBallAIComponent::fight_box(const CEntity& own) const { return with_room_around(CCharClassBossAIComponent::fight_box(own), own.place.place()); }

void CArachnusBallAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBossAIComponent::take_settings(its, its_own);
    const auto* const own = dynamic_cast<const CCharClassArachnusBallAIComponent*>(its);
    m_attacks.append(&m_ram);
    m_ram.take_settings(own ? &own->m_ram : nullptr);
    m_attacks.append(&m_jump);
    m_jump.take_settings(own ? &own->m_jump : nullptr);
    m_attacks.append(&m_stomp);
    m_stomp.take_settings(own ? &own->m_stomp : nullptr);
}

void CArachnusBallAIComponent::make_other() {
    constexpr uint8_t kFlags = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0
    if (!own() || settings().m_other.empty()) return;
    const StringId& actor = settings().m_other;
    CEntity* const made = make_entity(game_entities(), actor.c_str(), g_actor_classes ? g_actor_classes->find(actor) : nullptr, kFlags);
    if (!made) return;
    m_other = EntityHandle(made);
    made->turn(false);
    if (auto* const its = dynamic_cast<CArachnusAIComponent*>(made->way(Way::kAI))) {
        its->m_ball = EntityHandle(entity);
        its->set_placeholder(false);
    }
}

void CArachnusBallAIComponent::start() {
    CBossAIComponent::start();
    make_other();
}

void CArachnusBallAIComponent::renew() {
    CBossAIComponent::renew();
    m_is_awake = false;
    make_other();
}

void CArachnusBallAIComponent::begin_play() {
    CBossAIComponent::begin_play();
    if (auto* const its = other() ? dynamic_cast<CBossAIComponent*>(other()->way(Way::kAI)) : nullptr) its->m_camera = m_camera;
}

void CArachnusBallAIComponent::put_away() {
    CBossAIComponent::put_away();
    if (other() && !other()->is_going) game_entities().delete_later(*other());
    m_other = EntityHandle();
}

void CArachnusBallAIComponent::entered(ScenarioEntities&) {
    if (ScenarioEntities* const here = game_entities().m_scenario; here && other()) here->add(other());
}
void CArachnusBallAIComponent::left(ScenarioEntities&) {
    if (ScenarioEntities* const here = game_entities().m_scenario; here && other()) here->add(other());
}

void CArachnusBallAIComponent::turned_on() {
    CBossAIComponent::turned_on();
    game_entities().m_boss = EntityHandle(entity);
}

void CArachnusBallAIComponent::fight_changed() {
    CBossAIComponent::fight_changed();
    share_fight(other());
}

void CArachnusBallAIComponent::came_from_point() {
    CBossAIComponent::came_from_point();
    if (other()) other()->made_by = entity->made_by;
}

void CArachnusBallAIComponent::wake_up() {
    if (m_is_awake) return;
    m_is_awake = true;
    if (CAnimationComponent* const plays = animation_of(*entity)) plays->play(StringId("intro"));
    statue_plays("intro");
}

void CArachnusBallAIComponent::step(float delta) {
    static const StringId kCheck("check");
    auto* const its = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    if (Collider* const near = !m_is_awake && its && g_level_shapes ? its->find_kind(kCheck) : nullptr) {   // FIX (A): without that one the original reads through null
        constexpr uint32_t kPlayer = 0x20;
        FirstTouch first;
        if (g_level_shapes->m_space.test_shape(kPlayer, *near->m_shape, near->m_place, &first)) wake_up();
    }
    CBossAIComponent::step(delta);
}

HitResult CArachnusBallAIComponent::met_hit(Hit& hit) {
    static const StringId kIntro("intro");
    if (const HitResult result = CBossAIComponent::met_hit(hit); result != HitResult::kNothing) return result;
    const auto* const its = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    if (!hit.m_touched || !its) return HitResult::kCannotBeHurt;
    if (its->kind_of(*hit.m_touched) == kIntro) {
        wake_up();
        return HitResult::kCannotBeHurt;
    }
    if (hit.m_kinds & kSpinAttack) return HitResult::kHurt;
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    if (!hit.m_by || !moves || moves->in_air) return HitResult::kCannotBeHurt;
    const float side = entity->place.angles().y;
    const bool behind = hit.m_by->place.place().x <= entity->place.place().x ? !(side < 0) : !(side > 0);
    get_on_feet(behind ? settings().m_to_feet_hit : settings().m_to_feet_hit_back);
    return HitResult::kCannotBeHurt;
}

void CArachnusBallAIComponent::happened(int16_t kind, NamedValues* arguments) {
    constexpr int16_t kGetsUp = 92, kHitsWall = 193;
    CBossAIComponent::happened(kind, arguments);
    if (kind == kGetsUp) get_on_feet(StringId());
    if (kind == kHitsWall) hits_wall();
}

// Left out: what his jump and his stomp do when he lands.
void CArachnusBallAIComponent::hits_wall() {
    shake(StringId("ARACHNUS_RAM_WALL_COLLISON"), {0, -1.0f, 0});
    const auto* const part = dynamic_cast<const CAIAttackComponent*>(entity->way(Way::kAIAttack));
    if (part && part->m_attack == &m_jump && m_jump.m_its_own && m_jump.m_its_own->m_makes_waves) send_shock_wave(m_jump.wave(), *entity);
    if (part && part->m_attack == &m_stomp) send_shock_wave(m_stomp.wave(), *entity);
    statue_plays("impacthard");
}

float CArachnusBallAIComponent::within_arena(float x) const {
    constexpr float kLeast = 160.0f, kMore = 161.0f;
    const CSpawnPointComponent* const point = point_of(*entity);
    const auto* const here = static_cast<const Scenario*>(game_entities().m_scenario);
    const LevelShape* const its = point && here && !point->m_route.empty() ? find(here->m_shapes, point->m_route) : nullptr;
    const Bounds3 box = its && its->shape ? its->shape->box(its->shape->m_place) : Bounds3{{0, 0, 0}, {0, 0, 0}};
    const float right = m_arena_right ? m_arena_right->x : box.most.x, left = m_arena_left ? m_arena_left->x : box.least.x;
    if (std::fabs(canonical(x - right)) < kLeast) x = canonical(right - kMore);
    if (std::fabs(canonical(x - left)) < kLeast) x = canonical(left + kMore);
    return x;
}

void CArachnusBallAIComponent::get_on_feet(const StringId& action) {
    CEntity* const its = other();
    if (!its) return;
    entity->turn(false);
    its->turn(true);
    its->put_at(entity->place.place(), false);
    if (CAnimationComponent* const plays = animation_of(*its)) {
        const CAnimationComponent* const mine = animation_of(*entity);
        const float side = entity->place.angles().y;
        if (mine && mine->m_tree && mine->m_tree->plays("intro", false)) {
            its->face(entity->place.angles());
            plays->play(StringId("intro"), 0, kAgain);
        } else {
            if (const CEntity* const target = target_of(*entity)) {
                const bool to_right = entity->place.place().x < target->place.place().x;
                its->face(entity->place.angles());
                const bool in_front = to_right ? side > 0 : side < 0;
                plays->play(!action.empty() ? action : in_front ? settings().m_to_feet : settings().m_to_feet_turned, 0, kAgain);
            }
            const Vector3 here = entity->place.place();
            auto& rows = its->place.m_matrix.rows;
            rows[0][3] = within_arena(here.x), rows[1][3] = here.y, rows[2][3] = here.z;
            its->was_placed = true;
        }
    }
    if (auto* const model = dynamic_cast<CModelUpdaterComponent*>(its->way(Way::kModelUpdater)); model && model->m_held) model->m_held->m_object.step_at_once(0, false);
}

void CArachnusBallRamAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassArachnusBallRamAttack*>(its);
}

void CArachnusBallRamAttack::ram(CEntity& own) {
    constexpr float kFast = 5.0f;
    const CEntity* const target = target_of(own);
    CAINavigationComponent* const goes = own.way(Way::kAI) ? navigation_of(own) : nullptr;
    if (!target || !goes || !m_its_own) return;
    const Vector3 here = own.place.place();
    const float side = target->place.place().x < here.x ? -1.0f : 1.0f;
    NavigationOrder order = to_stand(side, kFast);
    order.place = Vector3{canonical(here.x + canonical(side * m_its_own->m_far)), here.y, here.z};
    order.when_there = rest;
    goes->order(order, true);
}

void CArachnusBallRamAttack::begins() {
    m_rams = 1;
    m_bounce = {0, 0, 0};
    if (!m_entity) return;
    const CAnimationComponent* const plays = animation_of(*m_entity);
    if (const Action* const wall = plays && m_its_own ? plays->find_action(StringId("FullBody"), m_its_own->m_wall, false) : nullptr) {
        const Matrix moved = plays->motion(0, wall->seconds, wall, false, true, kMotionPlace);
        m_bounce = turned(turn_by({0, kQuarter, 0}), {moved.rows[0][3], moved.rows[1][3], moved.rows[2][3]});
    }
    ram(*m_entity);
}

void CArachnusBallRamAttack::event_148() {
    CAnimationComponent* const plays = animation_of(*m_entity);
    CArachnusBallAIComponent* const ai = ball_of(*m_entity);
    if (!plays || !ai || !m_its_own) return;
    const int32_t asked = rams_asked_of(*ai), most = asked > 0 ? asked : m_its_own->m_most_rams;
    if (ai->m_target_inside && ai->target_in_arena() && m_rams < most) {
        ++m_rams;
        plays->play(action(*m_entity), kWhole, kOnlyAfter);
        ram(*m_entity);
    } else {
        ai->get_on_feet(StringId());
    }
}

void CArachnusBallRamAttack::ends() {
    static const StringId kNext("NextAttack");
    CArachnusBallAIComponent* const ai = ball_of(*m_entity);
    if (!ai || rams_asked_of(*ai) < 1) return;
    ai->m_values.set(rams_section().hash(), rams_asked(), -1);
    ai->m_values.set(CAIComponent::section(), kNext, String("JUMP"));
}

// He bounces off, and turns to Samus: the wall may be in front of him or, once he bounced past her, behind.
void CArachnusBallRamAttack::met(CEntity& own, const Touch&) {
    const CEntity* const target = target_of(own);
    CArachnusBallAIComponent* const ai = ball_of(own);
    CAINavigationComponent* const goes = navigation_of(own);
    CAnimationComponent* const plays = animation_of(own);
    if (!target || !ai || !goes || !plays || !m_its_own) return;
    const Action* const now = plays->action_in("FullBody");
    if (!now || now->name == m_its_own->m_action || now->name == m_its_own->m_wall || now->name == m_its_own->m_wall_back) return;   // FIX (A): without an action the original reads through null
    const bool to_right = own.place.angles().y > 0;
    const float here = own.place.place().x, far = std::fabs(m_bounce.x), then = to_right ? canonical(here - far) : canonical(here + far);
    const bool she_is_right = target->place.place().x > then;
    const bool played = plays->play(she_is_right == to_right ? m_its_own->m_wall_back : m_its_own->m_wall);
    own.face({0, she_is_right ? kQuarter : -kQuarter, 0});
    if (!played) return;
    NavigationOrder order = to_stand(she_is_right ? 1.0f : -1.0f, 0);
    order.when_there = std::function<void(CEntity&)>();
    goes->order(order, false);
    ai->hits_wall();
}

void CArachnusBallJumpAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassArachnusBallJumpAttack*>(its);
}

void CArachnusBallJumpAttack::begins() {
    m_jumps = 1;
    m_is_over = false;
    m_side_before = m_side = 0;
}

void CArachnusBallJumpAttack::event_148() {
    CAnimationComponent* const plays = m_entity ? animation_of(*m_entity) : nullptr;
    const CEntity* const target = plays ? target_of(*m_entity) : nullptr;
    if (!plays || !target || !m_its_own) return;     // FIX (A): without settings of its kind the original reads through null, here and as he comes down
    const Vector3 looks = m_entity->place.angles();
    const float here = m_entity->place.place().x, hers = target->place.place().x;
    if ((looks.y > 0 && here > hers) || (looks.y < 0 && here < hers)) m_entity->face({-looks.x, -looks.y, -looks.z});
    plays->play(m_its_own->m_jump, kWhole, kOnlyAfter);
}

void CArachnusBallJumpAttack::event_142() {
    CAnimationComponent* const plays = m_entity ? animation_of(*m_entity) : nullptr;
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    CArachnusBallAIComponent* const ai = m_entity ? ball_of(*m_entity) : nullptr;
    if (!plays || !target || !ai || !m_its_own) return;
    if (!ai->m_target_inside || !ai->target_in_arena() || m_is_over || m_jumps > m_its_own->m_most_jumps) return ai->get_on_feet(StringId());
    const auto* const part = dynamic_cast<const CAIAttackComponent*>(m_entity->way(Way::kAIAttack));
    if (m_its_own->m_until_it_hurt && part && part->m_attack_hurt) m_is_over = true;
    ++m_jumps;
    const CLifeComponent* const life = life_of(*target);
    if (!life || life->cannot_be_hurt()) return;
    const float side = m_entity->place.angles().y > 0 ? 1.0f : -1.0f;
    const bool there_and_back = side > 0 ? m_side_before > 0 && m_side < 0 : m_side_before < 0 && m_side > 0;
    m_side_before = std::exchange(m_side, side);
    if (!there_and_back) return;
    plays->play(plays->m_default, kWhole, kOnlyAfter);
    if (rams_asked_of(*ai) != 1) ai->m_values.set(rams_section().hash(), rams_asked(), 1);
}

ShockWave CArachnusBallJumpAttack::wave() const {
    ShockWave wave = wave_from(*m_entity);
    wave.m_most = 325.0f, wave.m_seconds = 0.3f;     // and it does no harm
    return wave;
}

void CArachnusBallStompAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassArachnusBallStompAttack*>(its);
}

StringId CArachnusBallStompAttack::action(CEntity& own) const {
    const CArachnusBallAIComponent* const ai = ball_of(*m_entity);
    const CEntity* const other = ai ? ai->other() : nullptr;
    const CAnimationComponent* const plays = other ? animation_of(*other) : nullptr;
    const Action* const now = plays ? plays->action_in("FullBody") : nullptr;
    return now ? now->name : CAttack::action(own);   // FIX (A): when the other plays none the original reads through null
}

ShockWave CArachnusBallStompAttack::wave() const {
    ShockWave wave = wave_from(*m_entity);
    wave.m_most = 500.0f, wave.m_seconds = 0.4f;
    wave.m_hit.m_damage = 50.0f;
    return wave;
}

void CArachnusBallMovement::begin_play() {
    CEnemyMovement::begin_play();
    m_rolled = {0, 0, 0};
    m_looked = 0;
}

void CArachnusBallMovement::take_step(float delta) {
    CEnemyMovement::take_step(delta);
    roll();
}

void CArachnusBallMovement::roll() {
    static const StringId kMaster("C01_Master_SKN"), kBall("C01_Ball_SKN");
    auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    if (!drawn) return;
    const float before = std::exchange(m_looked, entity->place.angles().y);
    if (0 < before && m_looked < 0) m_rolled = {-m_rolled.x, -m_rolled.y, -m_rolled.z};
    const float x = entity->place.place().x, turns = canonical(std::fabs(canonical(x - origin.x)) / canonical(entity->mC0 * kTurn));
    const bool forward = (origin.x < x && 0 < m_looked) || (x < origin.x && m_looked < 0);
    const float by = canonical(turns * kTurn);
    m_rolled = within_half_turn({canonical(m_rolled.x + (forward ? 0.0f - by : by)), m_rolled.y, m_rolled.z});
    Matrix at = scale_matrix(1, 1, 1);
    drawn->joint_place(kMaster, at);
    drawn->place_joint(kBall, product(at, turn_by(m_rolled)));
}

}  // namespace msr::game
