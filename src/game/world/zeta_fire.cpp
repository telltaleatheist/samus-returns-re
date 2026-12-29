#include "game/world/zeta_fire.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/object_place.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/character_movement.h"
#include "game/world/entity.h"
#include "game/world/hornoad_spit.h"
#include "game/world/level_loading.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/start_point.h"
#include "game/engine/game_object.h"
#include "game/script/script_host.h"
#include "game/world/zeta_ai.h"

namespace msr::game {

using crt::canonical;
using Surface = CZetaMovement::Surface;

constinit CClass CCharClassZetaFireBallMovement::s_class = a_class<CCharClassZetaFireBallMovement, CCharClassProjectileMovement>("CCharClassZetaFireBallMovement");
constinit CClass CZetaFireBallMovement::s_class = a_class<CZetaFireBallMovement, CProjectileMovement>("CZetaFireBallMovement");
constinit CClass CCharClassZetaBouncingFireAttack::s_class = a_class<CCharClassZetaBouncingFireAttack, CCharClassZetaAttack>("CCharClassZetaBouncingFireAttack");
constinit CClass CCharClassZetaCloseFireAttack::s_class = a_class<CCharClassZetaCloseFireAttack, CCharClassZetaAttack>("CCharClassZetaCloseFireAttack");
constinit CClass CCharClassZetaFireArcAttack::s_class = a_class<CCharClassZetaFireArcAttack, CCharClassZetaAttack>("CCharClassZetaFireArcAttack");
constinit CClass CCharClassZetaGroundFireBurstAttack::s_class = a_class<CCharClassZetaGroundFireBurstAttack, CCharClassInitSelectorAttack>("CCharClassZetaGroundFireBurstAttack");
constinit CClass CCharClassZetaFireBurstAttack::s_class = a_class<CCharClassZetaFireBurstAttack, CCharClassZetaAttack>("CCharClassZetaFireBurstAttack");
constinit CClass CZetaBouncingFireAttack::s_class = a_class<CZetaBouncingFireAttack, CZetaAttack>("CZetaBouncingFireAttack");
constinit CClass CZetaCloseFireAttack::s_class = a_class<CZetaCloseFireAttack, CZetaAttack>("CZetaCloseFireAttack");
constinit CClass CZetaFireArcAttack::s_class = a_class<CZetaFireArcAttack, CZetaAttack>("CZetaFireArcAttack");
constinit CClass CZetaFireBurstAttack::s_class = a_class<CZetaFireBurstAttack, CZetaAttack>("CZetaFireBurstAttack");
constinit CClass CZetaGroundFireBurstAttack::s_class = a_class<CZetaGroundFireBurstAttack, CInitSelectorAttack>("CZetaGroundFireBurstAttack");

namespace {

using Kind = CCharClassZetaFireBallMovement::Kind;
constexpr Choices<Kind>::Choice kKindNames[] = {{"Normal", Kind::kNormal}, {"Bouncing", Kind::kBouncing}};
constexpr Choices<Kind> kKinds{kKindNames, Kind::kNone};

const StringId kMouth("DC_Shot");
const Vector3 kDown{0, -1, 0};

CZetaAIComponent* zeta_of(const CEntity& own) { return dynamic_cast<CZetaAIComponent*>(own.way(Way::kAI)); }
CZetaMovement* moves_of(const CEntity& own) { return dynamic_cast<CZetaMovement*>(own.way(Way::kEnemyMovement)); }
Surface surface_of(const CEntity& own) { return moves_of(own) ? moves_of(own)->surface_now() : Surface::kNone; }

Vector3 plus(const Vector3& a, const Vector3& b, float times) {
    return {canonical(a.x + canonical(b.x * times)), canonical(a.y + canonical(b.y * times)), canonical(a.z + canonical(b.z * times))};
}
Vector3 less(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
float dot(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }
Vector3 hardly_one_long(const Vector3& v) {
    const float by = canonical(1.0f / canonical(canonical(std::sqrt(dot(v, v))) + 0.0001f));
    return {canonical(v.x * by), canonical(v.y * by), canonical(v.z * by)};
}
Vector3 turned_down(float angle) {                   // that far from straight down. @ 0x00246584
    const Vector2 way = turned(Vector2{kDown.x, kDown.y}, angle);
    return {way.x, way.y, kDown.z};
}
Vector3 column(const Matrix& of, int at) { return {of.rows[0][at], of.rows[1][at], of.rows[2][at]}; }

bool mouth_of(const CEntity& own, Matrix& joint) {   // 0x0019DFBC
    CComponent* const model = own.way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    return drawn && drawn->joint_place(kMouth, joint);
}

// Whom they tell, one animation part at a time.
void tell_from(CAnimationComponent* animation, ObjectRef& last, ActionEndListener& who) {
    if (auto* const before = static_cast<CAnimationComponent*>(last.get())) before->stop_listening(who);
    last.clear();
    if (!animation) return;
    last = ObjectRef(animation);
    animation->listen(who);
}

void play(const CEntity& own, const StringId& action, uint32_t flags = 0) {
    if (CAnimationComponent* const animation = animation_of(own)) animation->play(action, -1.0f, flags);
}

}  // namespace

// The balls.

void CCharClassZetaFireBallMovement::declare(Declare<CCharClassZetaFireBallMovement>& d) {
    d.choice<&CCharClassZetaFireBallMovement::m_kind, kKinds>("m_eType", "None");
}

Kind CZetaFireBallMovement::kind() const {
    const auto* const its = dynamic_cast<const CCharClassZetaFireBallMovement*>(settings);
    return its ? its->m_kind : Kind::kNone;          // FIX (A): the original reads through null, or past other settings
}

void CZetaFireBallMovement::start() {
    CProjectileMovement::start();
    m_faces_way = false;
    m_shows_again = 0;
}

void CZetaFireBallMovement::pre_begin_play() {
    CProjectileMovement::pre_begin_play();
    if (auto* const life = dynamic_cast<CItemLifeComponent*>(entity->way(Way::kLife))) life->m_rule = &m_rule;
}

void CZetaFireBallMovement::begin_play() {
    CProjectileMovement::begin_play();
    m_begins_on = kHittablePlayer;
}

void CZetaFireBallMovement::renew() {
    CProjectileMovement::renew();
    m_shows_again = 0;
}

void CZetaFireBallMovement::take_step(float delta) {
    CProjectileMovement::take_step(delta);
    if (m_shows_again > 0) m_shows_again = canonical(m_shows_again - delta);
}

bool CZetaFireBallMovement::breaks(Hit& hit) {
    constexpr float kNotAgainFor = 0.15f;
    bool is_over = true;
    if (CLifeComponent* const life = entity->is_going ? nullptr : life_of(*entity)) {
        life->lose(hit.m_damage);
        is_over = !(life->life() > 0);
    }
    if (m_shows_again <= 0) {
        const Contact& at = hit.m_contact;
        show_hit(at.m_at, {0, 0, at.m_says & Contact::kToward ? crt::f32_atan2(at.m_toward.y, at.m_toward.x) : 0.0f}, {1, 1, 1}, StringId());
        m_shows_again = kNotAgainFor;
    }
    return is_over;
}

bool CZetaFireBallMovement::hit_entity(const Touch& touch, CEntity& whom) {
    if (kind() == Kind::kNormal) return CProjectileMovement::hit_entity(touch, whom);
    if (kind() != Kind::kBouncing || entity->is_going || !(entity->seconds_left < 0)) return false;
    if (m_shooter.get() != &whom) {
        const Collider* const its = touch.m_collider.get();
        if (its && its->m_layers & kHittableProp) hit_wall(touch);   // FIX (A): the original reads through null without one
        else CProjectileMovement::hit_entity(touch, whom);
    }
    m_met.clear();                                   // so it hurts them again
    return false;
}

bool CZetaFireBallMovement::hit_wall(const Touch& touch) {
    constexpr float kLeast = 0.3f, kDiagonal = 0x1.6a09e6p-1f;
    if (kind() == Kind::kNormal) return CProjectileMovement::hit_wall(touch);
    if (kind() != Kind::kBouncing) return false;
    const Contact& wall = touch.m_contact;
    entity->place.put_at(wall.m_says & Contact::kShare ? plus(m_way_from, m_way_there, wall.m_share) : m_way_from);
    entity->was_placed = true;
    if (!(wall.m_says & Contact::kNormal) || !(dot(wall.m_normal, m_velocity) < 0)) return false;
    // It goes on as light would, but never nearly level or upright.
    const Vector3 edge{-wall.m_normal.y, wall.m_normal.x, 0};
    const float twice = canonical(dot(edge, m_velocity) * 2.0f);
    m_velocity = {canonical(canonical(edge.x * twice) - m_velocity.x), canonical(canonical(edge.y * twice) - m_velocity.y), 0};
    if (const float square = dot(m_velocity, m_velocity); std::bit_cast<int32_t>(square) > 0x34000000) {   // 2^-23
        const float speed = canonical(std::sqrt(square)), by = canonical(1.0f / speed);
        const Vector2 way{canonical(m_velocity.x * by), canonical(m_velocity.y * by)};
        if (plane::whole(std::fabs(way.x)) < plane::whole(kLeast) || plane::whole(std::fabs(way.y)) < plane::whole(kLeast)) {
            const auto halfway = [&](float part, float moved) { return canonical(canonical(canonical(part * 0.5f) + canonical((moved < 0 ? -kDiagonal : kDiagonal) * 0.5f)) * speed); };
            m_velocity = {halfway(way.x, m_velocity.x), halfway(way.y, m_velocity.y), 0};
        }
    }
    if (!entity->is_going && entity->seconds_left < 0) script::call("Zeta.OnFireBallScenarioHitBounce", {m_way_from.x, m_way_from.y, m_way_from.z});
    return false;
}

// The burst.

namespace {

// One of three ways to hold its head, by where the ball goes, with what it plays: while it does, when another follows, and when none does.
struct Aims {
    float m_least;
    const char* m_shoots;
    const char* m_goes_on;
    const char* m_ends;
};
constexpr float kAny = -std::numeric_limits<float>::max();
struct Row {
    float m_least;                                   // so far before it she must be
    float m_speed;
    const char* m_begins;
    const char* m_charges;
    Aims m_aims[3];
};
constexpr Row kRows[] = {                            // 0x007C36E0
    {0, 0x1.c20002p+10f, "attackfireburstgroundinit", "attackfireburstgroundcharge",
     {{0.45f, "attackfireburstgroundup", "attackfireburstgroundup2charge", "attackfireburstgroundupend"},
      {kAny, "attackfireburstground", "attackfireburstground2charge", "attackfireburstgroundend"},
      {-kAny, "", "", ""}}},
    {kAny, 0x1.c20002p+10f, "attackfireburstwallinit", "attackfireburstwallcharge",
     {{0.9f, "attackfireburstwallup", "attackfireburstwallup2charge", "attackfireburstwallupend"},
      {-0.75f, "attackfireburstwall", "attackfireburstwall2charge", "attackfireburstwallend"},
      {kAny, "attackfireburstwalldown", "attackfireburstwalldown2charge", "attackfireburstwalldownend"}}},
    {kAny, 1440.0f, "attackfireburstceilinginit", "attackfireburstceilingcharge",
     {{0.8f, "attackfireburstceilingup", "attackfireburstceilingup2charge", "attackfireburstceilingupend"},
      {-0.8f, "attackfireburstceiling", "attackfireburstceiling2charge", "attackfireburstceilingend"},
      {kAny, "attackfireburstceilingdown", "attackfireburstceilingdown2charge", "attackfireburstceilingdownend"}}}};

const Row* row_of(Surface on) { return on == Surface::kNone ? nullptr : &kRows[int(on) - 1]; }   // FIX (A): the original reads before its table

const Aims* aims_for(const Row& row, CEntity& own, Surface on, const Vector3& way) {   // @ 0x005DEB20
    float by = way.y;
    if (on == Surface::kCeiling) by = own.place.matrix().rows[0][2] < 0 ? -way.x : way.x;
    for (const Aims& each : row.m_aims)
        if (each.m_least <= by) return &each;
    return nullptr;
}

bool space_jumps(const CSamusMovement& samus) { return samus.space_jumps > 0 && action_has(*samus.entity, "Spin Jump"); }   // @ 0x005A9F00

}  // namespace

void ZetaBurst::listen_to(CAnimationComponent* animation) { tell_from(animation, m_listened, *this); }

void ZetaBurst::begin(CEntity& own) {
    m_own = &own;
    listen_to(animation_of(own));
    m_aim = aim(own);
    m_left = kBalls;
    m_speeds.clear();
}

StringId ZetaBurst::first_action(const CEntity& own) {
    const Row* const row = row_of(surface_of(own));
    return StringId(row ? row->m_begins : "");
}

void ZetaBurst::step(const CEntity& own) {
    const CEntity* const her = target_of(own);
    if (!her) return;
    const auto* const moves = dynamic_cast<const CMovementComponent*>(her->way(Way::kMovement));
    m_last_place = her->place.place();
    if (m_speeds.size() == kSteps) m_speeds.erase(m_speeds.begin());
    m_speeds.push_back(moves ? moves->real_speed : Vector3{0, 0, 0});
}

bool ZetaBurst::action_ended(const Action& ended) {
    const Surface on = surface_of(*m_own);
    const Row* const row = row_of(on);
    if (!row) return true;
    const CEntity* const her = target_of(*m_own);
    const auto* const samus = her ? dynamic_cast<const CSamusMovement*>(her->way(Way::kSamusMovement)) : nullptr;
    // It charges first, but not on the floor when she is in a Space Jump.
    if (ended.name == StringId(row->m_charges) || (on == Surface::kFloor && ended.name == StringId(row->m_begins) && samus && space_jumps(*samus))) {
        m_aim = aim(*m_own);
        if (const Aims* const its = aims_for(*row, *m_own, on, m_aim.m_way)) play(*m_own, StringId(its->m_shoots));   // FIX (A): the original reads through null for none
        return true;
    }
    const Aims* const its = aims_for(*row, *m_own, on, m_aim.m_way);
    if (!its || !(ended.name == StringId(its->m_shoots))) return true;   // FIX (A): the same
    if (m_left) m_aim = aim(*m_own);
    play(*m_own, StringId(m_left && m_aim.m_is_there ? its->m_goes_on : its->m_ends));
    return true;
}

ZetaBurst::Aim ZetaBurst::aim(CEntity& own) const {
    constexpr float kFromWall = 50.0f, kFactor = 0.25f, kFactorY = 0.5f, kAirs = 0.5f, kAirsLong = 1.5f;
    const CEntity* const her = target_of(own);
    const CZetaAIComponent* const ai = zeta_of(own);
    const Surface on = surface_of(own);
    const Row* const row = row_of(on);
    if (!her || !ai || !row) return {};              // FIX (A): but for the first the original reads through null
    const Vector3 its = own.place.place(), hers = her->place.place();
    Vector3 ahead = turned(turn_by(own.place.angles()), {0, 0, 1});
    if (Matrix joint; on != Surface::kFloor && mouth_of(own, joint)) ahead = column(joint, 0);
    if (!(row->m_least <= canonical(canonical(canonical(hers.x - its.x) * ahead.x) + canonical(canonical(hers.y - its.y) * ahead.y)))) return {};
    Aim aim{true, hers, {}};
    if (m_speeds.size() == kSteps) {
        // Where she will be as the ball is there, if she goes on as she did; the longer she is in the air, the less it looks ahead.
        Vector3 speed{0, 0, 0};
        const auto mixed = [](float all, float next) { return canonical(canonical(all * 0.25f) + canonical(next * 0.75f)); };
        for (const Vector3& each : m_speeds) speed = {mixed(speed.x, each.x), mixed(speed.y, each.y), mixed(speed.z, each.z)};
        const Vector3 way = less(hers, its);
        const float flies_for = canonical(canonical(std::sqrt(dot(way, way))) / row->m_speed);
        const auto* const moves = dynamic_cast<const CMovementComponent*>(her->way(Way::kMovement));
        const auto* const samus = dynamic_cast<const CSamusMovement*>(moves);
        const auto* const walks = dynamic_cast<const CCharacterMovement*>(moves);
        const bool hangs = samus && action_has(*her, "Hang");   // 0x001EB9D4
        const bool is_above = !hangs && moves && !moves->in_air && walks && walks->kept_touch.m_collider && !ai->is_near_its_floor(walks->kept_touch);
        const float airs = hangs || is_above ? std::numeric_limits<float>::max() : moves ? moves->seconds_in_air : 0.0f;   // FIX (A): the original reads through null
        float share = canonical(canonical(airs - kAirs) / canonical(kAirsLong - kAirs));
        if (share <= 0) share = 0;
        else if (share >= 1.0f) share = 1.0f;
        const float most = canonical(1.0f - share), t = flies_for < most ? flies_for : most, square = canonical(t * t);
        const float gravity = samus ? samus->gravity_of_action() : moves ? canonical(moves->gravity * 1.5f) : 0.0f;
        aim.m_at.x = canonical(canonical(m_last_place.x + canonical(canonical(speed.x * kFactor) * t)) + canonical(0.0f * square));
        aim.m_at.y = canonical(canonical(m_last_place.y + canonical(canonical(speed.y * kFactorY) * t)) + canonical(canonical(-gravity * 0.5f) * square));
        aim.m_at.z = canonical(canonical(m_last_place.z + canonical(speed.z * t)) + canonical(0.0f * square));
        // Above the ground that is under her, and in the arena.
        if (const float ground = ground_under(*her, her->place.place()).y; ground > aim.m_at.y) aim.m_at.y = ground;
        const float left = canonical(ai->m_arena.least.x + kFromWall), right = canonical(ai->m_arena.most.x - kFromWall);
        const float bottom = canonical(ai->m_arena.least.y + kFromWall), top = canonical(ai->m_arena.most.y - kFromWall);
        aim.m_at.x = aim.m_at.x <= left ? left : aim.m_at.x >= right ? right : aim.m_at.x;
        aim.m_at.y = aim.m_at.y <= bottom ? bottom : aim.m_at.y >= top ? top : aim.m_at.y;
        if (on != Surface::kCeiling) {               // not behind it
            aim.m_at.x = canonical(aim.m_at.x - kFromWall);
            if (ahead.x >= 0 ? its.x > aim.m_at.x : its.x < aim.m_at.x) aim.m_at.x = its.x;
        }
    }
    aim.m_way = hardly_one_long(less(aim.m_at, its));
    return aim;
}

void ZetaBurst::shoot(CEntity& own) {
    const CZetaAIComponent* const ai = zeta_of(own);
    const Row* const row = row_of(surface_of(own));
    const auto* const moves = dynamic_cast<const CMovementComponent*>(own.way(Way::kMovement));
    if (!ai || !row || !moves) return;
    Vector3 from = own.place.place(), way = moves->look;
    if (Matrix joint; mouth_of(own, joint)) from = column(joint, 3), way = column(joint, 0);
    if (m_aim.m_is_there) way = hardly_one_long(less(m_aim.m_at, from));
    CProjectileMovement* const ball = make_shot(own, ai->settings().m_fire_ball, from, way, angles_to(way));
    if (ball) {
        ball->m_falls_by = 0;
        ball->how_much = row->m_speed;
        look_before_shot(*ball, from);
    }
    if (m_left) --m_left;                            // in the original only once there is a ball
}

void CZetaGroundFireBurstAttack::take_settings(const CCharClassAttack* its) {
    CInitSelectorAttack::take_settings(its);
    if (its) m_its_burst = dynamic_cast<const CCharClassZetaGroundFireBurstAttack*>(its);
}

bool CZetaGroundFireBurstAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kNotAgainFor = 0.5f;
    constexpr int32_t kMost = 2;
    CZetaAIComponent* const ai = zeta_of(*m_entity);
    const CEntity* const her = target_of(*m_entity);
    if (!ai || !her || !m_its_burst) return false;   // FIX (A): but for her the original reads through null
    const bool is_abused = ai->her_ways() != 0;
    if (!is_abused && ai->m_forced_attack.empty() && asked.m_done)
        for (size_t i = asked.m_done->size(); i--;) {
            const AttackDone& each = asked.m_done->begin()[i];
            if (!each.m_attack || each.m_attack->m_its != m_its_burst) continue;
            if (plane::whole(canonical(g_game->m_game_time - each.m_at)) < plane::whole(kNotAgainFor)) return false;
            break;
        }
    if (!(m_its_burst->m_surfaces & CCharClassZetaAttack::bit(surface_of(*m_entity)))) return false;
    if (ai->bursts_here() >= kMost && !is_abused) return false;
    if (!CInitSelectorAttack::may_be_chosen(asked, number)) return false;
    return is_abused || !(ai->m_on_screen_for < m_its_burst->m_on_screen_for);
}

// The arc.

void CZetaFireArcAttack::listen_to(CAnimationComponent* animation) { tell_from(animation, m_listened, *this); }

void CZetaFireArcAttack::take_settings(const CCharClassAttack* its) {
    CZetaAttack::take_settings(its);
    m_plan = Plan((crt::random() & 0x7FFF) % 2 + 1);
}

StringId CZetaFireArcAttack::action(CEntity&) const {
    const bool to_right = m_plan == Plan::kLeftToRight || m_plan == Plan::kThereAndBack;
    return StringId(m_plan == Plan::kNone ? "" : to_right ? "attackfirearcleftrightinit" : "attackfirearcrightleftinit");
}

bool CZetaFireArcAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    CZetaAIComponent* const ai = zeta_of(*m_entity);
    // One that is evolved makes it only after the bouncing balls, the other one before them.
    return ai && ai->fires_here() == 0 && ai->m_fired != (ai->settings().m_is_evolved ? 0 : 1) && CZetaAttack::may_be_chosen(asked, number);
}

void CZetaFireArcAttack::begins() {
    CAnimationComponent* const animation = animation_of(*m_entity);
    listen_to(animation);
    m_goes = action_goes_on(*m_entity, StringId("attackfirearcleftrightinit")) ? Side::kLeftToRight : Side::kRightToLeft;
    m_turned_back = 0;
}

void CZetaFireArcAttack::ends() {
    listen_to(nullptr);
    m_plan = Plan((crt::random() & 0x7FFF) % 2 + 1);
}

bool CZetaFireArcAttack::action_ended(const Action& ended) {
    static const StringId kRightInit("attackfirearcleftrightinit"), kLeftInit("attackfirearcrightleftinit"), kRightEnd("attackfirearcleftrightend"), kLeftEnd("attackfirearcrightleftend");
    if (ended.name == kRightInit || ended.name == kLeftInit) {
        aim();
    } else if (ended.name == kRightEnd || ended.name == kLeftEnd) {
        const bool went_right = ended.name == kRightEnd;
        if (m_turned_back == 0 && m_plan == (went_right ? Plan::kThereAndBack : Plan::kBackAndThere)) {
            play(*m_entity, went_right ? kLeftInit : kRightInit);
            m_goes = went_right ? Side::kRightToLeft : Side::kLeftToRight;
            ++m_turned_back;
        } else {
            play(*m_entity, StringId("relaxceilingright"), kOnlyAfter);
        }
    }
    return true;
}

void CZetaFireArcAttack::aim() {
    constexpr float kFirst = -0x1.4ef81cp+0f, kApart = 0x1.bea026p-2f, kSeventh = 0x1.24924ap-3f, kMost = 0x1.651604p+1f;
    const CEntity* const her = target_of(*m_entity);
    const auto* const moves = dynamic_cast<const CMovementComponent*>(m_entity->way(Way::kMovement));
    CAnimationComponent* const animation = animation_of(*m_entity);
    const Action* const action = animation ? animation->find_action(StringId("FullBody"), StringId(m_goes == Side::kLeftToRight ? "attackfirearcleftright" : "attackfirearcrightleft"), false) : nullptr;
    if (!her || !moves || !action) return;           // FIX (A): the original reads through null
    const bool other_way = (moves->look.x < 0 && m_goes == Side::kLeftToRight) || (moves->look.x > 0 && m_goes == Side::kRightToLeft);
    const float sign = other_way ? -1.0f : 1.0f, first = canonical(sign * kFirst);
    m_apart = canonical(sign * kApart), m_between = canonical(action->seconds * kSeventh);
    m_from.clear();
    m_ball = 0;
    float angle = first, at = 0, off = 0, least = 0;
    bool found = false;
    for (uint32_t i = 0; i < kBalls; ++i, angle = canonical(angle + m_apart), at = canonical(at + m_between)) {
        Vector3 from = m_entity->place.place();
        if (Matrix joint; animation->joint_in(at, action, kMouth, &joint)) from = column(joint, 3);
        const Vector3 hers = her->place.place();
        const Vector2 way{canonical(hers.x - from.x), canonical(hers.y - from.y)};
        const float square = canonical(canonical(way.x * way.x) + canonical(way.y * way.y));
        if (std::bit_cast<int32_t>(square) <= 0x34000000) continue;   // 2^-23
        m_from.push_back(from);
        const float to_her = crt::f32_asin(canonical(way.x * canonical(1.0f / canonical(std::sqrt(square)))));
        if (const float by = canonical(to_her - angle); !found || std::fabs(by) < least) found = true, off = by, least = std::fabs(by);
    }
    m_first = canonical(first + off);
    m_first = !(-kMost < m_first) ? -kMost : m_first < kMost ? m_first : kMost;
}

void CZetaFireArcAttack::event_142() {
    const CZetaAIComponent* const ai = zeta_of(*m_entity);
    if (!ai) return;
    if (m_from.size() <= m_ball) m_from.resize(m_ball + 1, Vector3{0, 0, 0});
    const Vector3 from = m_from[m_ball], way = turned_down(canonical(m_first + canonical(m_apart * float(m_ball))));
    if (CProjectileMovement* const ball = make_shot(*m_entity, ai->settings().m_fire_ball_arc, from, way, angles_to(way))) {
        ball->m_falls_by = 0;
        ball->how_much = CTunableZetaAIComponent::s_tunable.fire_arc_ball_speed;
        look_before_shot(*ball, from);
    }
    ++m_ball;
}

// The balls that bounce.

void CZetaBouncingFireAttack::listen_to(CAnimationComponent* animation) { tell_from(animation, m_listened, *this); }

bool CZetaBouncingFireAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    CZetaAIComponent* const ai = zeta_of(*m_entity);
    return ai && ai->fires_here() == 0 && (ai->settings().m_is_evolved ? 0 : 1) <= ai->m_fired && CZetaAttack::may_be_chosen(asked, number);
}

void CZetaBouncingFireAttack::begins() {
    listen_to(animation_of(*m_entity));
    m_exhausted_for = -1.0f;
    m_ball = 0;
}

bool CZetaBouncingFireAttack::action_ended(const Action& ended) {
    constexpr float kExhaustedFor = 10.0f;
    if (!(ended.name == StringId("attackbouncingfire"))) return true;
    play(*m_entity, StringId("exhausted"), kOnlyAfter);
    if (CZetaAIComponent* const ai = zeta_of(*m_entity)) ai->begin_exhaustion(kExhaustedFor);
    m_exhausted_for = kExhaustedFor;
    return true;
}

void CZetaBouncingFireAttack::step(float delta) {
    if (!(m_exhausted_for > 0)) return;
    m_exhausted_for = canonical(m_exhausted_for - delta);
    if (!(m_exhausted_for <= 0)) return;
    play(*m_entity, StringId("attackbouncingfireend"), kOnlyAfter);
    if (CZetaAIComponent* const ai = zeta_of(*m_entity)) ai->end_exhaustion();
}

void CZetaBouncingFireAttack::ends() {
    listen_to(nullptr);
    if (CZetaAIComponent* const ai = zeta_of(*m_entity); ai && ai->m_grapple != CZetaAIComponent::Grapple::kIsPulled) ai->end_exhaustion();
}

void CZetaBouncingFireAttack::event_142() {
    constexpr float kAll = 0x1.4f1b1cp+1f, kApart = 0x1.0c15bp-1f;   // 0x00741FD4, 0x00741FE8
    CZetaAIComponent* const ai = zeta_of(*m_entity);
    const auto* const moves = dynamic_cast<const CMovementComponent*>(m_entity->way(Way::kMovement));
    if (!ai || !moves) return;                       // FIX (A): the original reads through null
    Vector3 from = m_entity->place.place();
    if (Matrix joint; mouth_of(*m_entity, joint)) from = {joint.rows[0][3], joint.rows[1][3], from.z};
    const float sign = moves->look.x < 0 ? -1.0f : 1.0f;
    const Vector3 way = turned_down(canonical(sign * canonical(canonical(float(m_ball) * kApart) - canonical(kAll * 0.5f))));
    ai->let_ball_bounce(from, way);
    ++m_ball;
}

// Close by.

bool CZetaCloseFireAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kRoom = 700.0f;
    if (!CZetaAttack::may_be_chosen(asked, number) || !gets_to_her()) return false;
    CZetaMovement* const moves = moves_of(*m_entity);
    const Collider* const its = moves ? moves->collider() : nullptr;
    const CEntity* const her = target_of(*m_entity);
    if (!its || !its->m_shape || !her || !g_level_shapes) return false;   // FIX (A): but for the first the original reads through null
    // Where it would stand for that. @ 0x005A014C
    Vector3 from = column(its->m_place, 3);
    const Vector3 hers = her->place.place();
    const float far = canonical(canonical(canonical(hers.x - from.x) * moves->look.x) + canonical(canonical(hers.y - from.y) * moves->look.y));
    const float least = m_its->least_distance(*m_entity), most = m_its->most_distance(*m_entity);
    from.x = canonical(hers.x - canonical((far <= least ? least : far >= most ? most : far) * moves->look.x));
    return !g_level_shapes->m_space.test_way(moves->stopping, *its->m_shape, place_and_scale(from, {1, 1, 1}), {canonical(moves->look.x * kRoom), canonical(moves->look.y * kRoom)}, nullptr);
}

}  // namespace msr::game
