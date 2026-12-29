#include "game/world/zeta_ai.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <memory>
#include <tuple>
#include <utility>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/grab_component.h"
#include "game/world/hornoad_spit.h"
#include "game/world/level_loading.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;
using Surface = CZetaMovement::Surface;

constinit CClass CCharClassZetaAIComponent::s_class = a_class<CCharClassZetaAIComponent, CCharClassBossAIComponent>("CCharClassZetaAIComponent");
constinit CClass CZetaAIComponent::s_class = a_class<CZetaAIComponent, CBossAIComponent>("CZetaAIComponent");

namespace {
const StringId kGroundToCeiling("fGroundToCeilProb"), kCeilingToGround("fCeilToGroundProb"), kFloorWallCeiling("fFloorWallCeilProb"), kCeilingWallCeiling("fCeilWallCeilProb");

// Its one way to fight. 0x0078D434
constexpr float kOffFloorFor = 30.0f;                // seconds, after which it means to come down
constexpr float kUsually[] = {0.5f, 0.75f, 0.8f, 0.2f};
constexpr float kToFloor[] = {0, 1, 0, 0};           // 0x0078D414
constexpr float kToCeiling[] = {1, 0, 1, 1};         // 0x0078D424
// So many attacks at least and at most before it leaves a surface, and between those how likely it is to stay for one more.
struct Attacks {
    const char* least;
    const char* most;
    const char* stays;
    int32_t m_least;
    int32_t m_most;
    float m_stays;
};
constexpr Attacks kAttacks[] = {{"iGroundMinAttacks", "iGroundMaxAttacks", "fGroundKeepAttackingProb", 2, 3, 0.5f},
                                {"iWallMinAttacks", "iWallMaxAttacks", "fWallKeepAttackingProb", 1, 1, 1},
                                {"iCeilMinAttacks", "iCeilMaxAttacks", "fCeilKeepAttackingProb", 1, 2, 0.5f}};
}  // namespace

void CCharClassZetaAIComponent::declare(Declare<CCharClassZetaAIComponent>& d) {
    using C = CCharClassZetaAIComponent;
    d.field<&C::m_death_camera>("m_sDeathCamera", "actors/characters/zeta/cameras/death.bccam");
    d.field<&C::m_death_close_camera>("m_sDeathCloseCamera", "actors/characters/omega/cameras/deathclose.bccam");
    d.field<&C::m_bouncing_fire_ball>("m_sBouncingFireBallCharClassName", "zetabouncingfireball");
    d.field<&C::m_fire_ball>("m_sFireBallCharClassName", "zetafireball");
    d.field<&C::m_fire_ball_arc>("m_sFireBallArcCharClassName", "zetafireballarc");
    d.field<&C::m_is_evolved>("m_bEvolved", false);
}

void CCharClassZetaAIComponent::after_reading() {
    CCharClassBossAIComponent::after_reading();
    m_chooses_ahead = true;
}

void CCharClassZetaAIComponent::name_death_cameras() {
    m_death_cameras = {.m_is_named = true,
                       .m_other_way = true,
                       .m_other_side = true,
                       .m_goes_for = m_camera_goes_for,
                       .m_from_afar = {.m_frame = -1, .m_comes = true, .m_factor = 5, .m_comes_for = m_camera_comes_for, .m_file = m_death_camera},
                       .m_close = {.m_frame = -1, .m_comes = false, .m_factor = 0, .m_comes_for = 0, .m_file = m_death_close_camera}};
}

Bounds3 CCharClassZetaAIComponent::fight_box(const CEntity& own) const {
    Bounds3 box = CCharClassBossAIComponent::fight_box(own);
    const auto* const ai = dynamic_cast<const CZetaAIComponent*>(own.way(Way::kAI));
    if (!ai) return box;
    const auto& rows = own.place.m_matrix.rows;
    for (const float height : {ai->m_arena.least.y, ai->m_arena.most.y}) {
        const Vector3 at{rows[0][3], height, rows[2][3]};
        box.least = {std::min(box.least.x, at.x), std::min(box.least.y, at.y), std::min(box.least.z, at.z)};
        box.most = {std::max(box.most.x, at.x), std::max(box.most.y, at.y), std::max(box.most.z, at.z)};
    }
    return box;
}

StringId CCharClassZetaAIComponent::turn_action(const CEntity& own) const {
    const auto* const moves = dynamic_cast<const CZetaMovement*>(own.way(Way::kMovement));
    const Surface now = moves ? moves->surface_now() : Surface::kFloor;   // FIX (A): the original reads through null without one
    return StringId(now == Surface::kFloor ? "turn180" : now == Surface::kCeiling ? "turnceiling" : "");
}

bool CZetaAIComponent::is_open(const StringId& part) {
    static const StringId kOpen[] = {StringId("core"), StringId("left_core_grapple"), StringId("right_core_grapple"), StringId("mouth")};
    return std::find(std::begin(kOpen), std::end(kOpen), part) != std::end(kOpen);
}

bool CCharClassZetaAIComponent::ignores(const CEntity& own, const Hit& hit) const {
    if (hit.m_kinds & kEnergyShield) return true;
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(own.way(Way::kCollision));
    if (hit.m_kinds & kSpinAttack || !hit.m_touched || !colliders) return false;
    return !CZetaAIComponent::is_open(colliders->kind_of(*hit.m_touched)) || !(hit.m_kinds & (kIceBeam | kMissile | kSuperMissile | kWeaponBoost));
}

ElectrifiedReaction CCharClassZetaAIComponent::reaction_to_armor(const Hit& hit) const {
    static const StringId kCloseFire("AttackCloseFire");
    return hit.m_by_collider && hit.m_by_collider->m_name == kCloseFire ? ElectrifiedReaction::kNoneFromHer : m_electrified_reaction;
}

void CZetaAIComponent::declare(Declare<CZetaAIComponent>& d) { d.field<&CZetaAIComponent::m_arena_shape>("m_sNavigableAreaID", ""); }

namespace {

// What the bite and the leap share: she stands on the ground, and nothing but a short pause is asked for.
CAttackPreset_Default& add_preset_to(CCharClassZetaAttack& attack) {
    attack.m_flying = CCharClassAttack::Flying::kNot;
    attack.m_target_is = CCharClassAttack::kOnGround | CCharClassAttack::kNotHanging;
    attack.m_surfaces = CCharClassZetaAttack::bit(Surface::kFloor);
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_least_pause = 0, preset->m_most_pause = 0.5f, preset->m_abuse_time = 3.0f;
    preset->m_player_is = CAttackPreset_Default::kOnFloor;
    preset->m_near = preset->m_medium = preset->m_far = 1.0f;
    return static_cast<CAttackPreset_Default&>(attack.add_preset(std::move(preset)));
}

// And what those with fire share, but for the one from the floor.
CAttackPreset_Default& add_fire_to(CCharClassZetaAttack& attack, const char* name, uint32_t surfaces, float chance) {
    attack.m_name = StringId(name);
    attack.m_flying = CCharClassAttack::Flying::kNot;
    attack.m_surfaces = surfaces;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_least_pause = 0, preset->m_most_pause = 0.5f;
    preset->m_near = preset->m_medium = preset->m_far = chance;
    return static_cast<CAttackPreset_Default&>(attack.add_preset(std::move(preset)));
}

}  // namespace

void CCharClassZetaAIComponent::add_attacks() {
    constexpr uint32_t kFloor = CCharClassZetaAttack::bit(Surface::kFloor), kWall = CCharClassZetaAttack::bit(Surface::kWall), kCeiling = CCharClassZetaAttack::bit(Surface::kCeiling);
    CAttackPreset_Default& close = add_fire_to(m_close_fire, "CLOSEFIRE", kFloor, 1.0f);   // 0x003D4D9C
    m_close_fire.m_action = StringId("attackclosefire");
    m_close_fire.m_least_distance = 300.0f, m_close_fire.m_most_distance = 600.0f;
    close.m_abuse_time = 3.0f;
    close.m_abused_near = close.m_abused_medium = 1.0f;

    m_bite.m_name = StringId("BITE");                // 0x003D48A0
    m_bite.m_action = StringId("attackbiteinit"), m_bite.m_longer = StringId("attackbiteinitlonger"), m_bite.m_shorter = StringId("attackbiteinitshorter");
    m_bite.m_after_hold = 30.0f;
    m_bite.m_least_distance = -1.0f, m_bite.m_most_distance = 400.0f;
    CAttackPreset_Default& bites = add_preset_to(m_bite);
    bites.m_abused_near = bites.m_abused_medium = 1.0f;

    m_jump.m_name = StringId("JUMP");                // 0x003D4A14
    m_jump.m_action = StringId("jump");
    m_jump.m_least_distance = 600.0f, m_jump.m_most_distance = 700.0f;
    m_jump.m_counts = false;
    add_preset_to(m_jump);

    CAttackPreset_Default& bursts = add_fire_to(m_burst, "FIREBURST", kWall | kCeiling, 3.0f);   // 0x003D4E84
    m_burst.m_action = StringId("attackfireburst");
    m_burst.m_on_wall = CCharClassZetaAttack::bit(CZetaMovement::OnWall::kUpright);
    m_burst.m_is_burst = true;
    m_burst.m_least_distance = m_burst.m_most_distance = -1.0f;
    bursts.m_looks_to_target = false;

    m_ground_burst.m_name = StringId("GROUNDFIREBURST");   // 0x003D5144
    m_ground_burst.m_action = StringId("attackfireburstgroundinit");
    m_ground_burst.m_surfaces = kFloor;
    m_ground_burst.m_least = -1.0f, m_ground_burst.m_most = 600.0f;
    m_ground_burst.m_on_screen = false;
    m_ground_burst.add_choice(StringId("attackfireburstjumpback"), -1.0f, 800.0f, -1.0f);
    m_ground_burst.m_least_distance = m_ground_burst.m_most_distance = -1.0f;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_least_pause = 0, preset->m_most_pause = 0.5f, preset->m_abuse_time = 3.0f;
    preset->m_near = preset->m_medium = preset->m_far = 1.0f;
    m_ground_burst.add_preset(std::move(preset));

    for (const auto& [attack, name, chance] : {std::tuple<CCharClassZetaAttack*, const char*, float>{&m_arc, "FIREARC", 1.0f}, {&m_bouncing, "BOUNCINGFIRE", 3.0f}}) {   // 0x003D4AFC, 0x003D4F6C
        CAttackPreset_Default& its = add_fire_to(*attack, name, kCeiling, chance);
        attack->m_is_fire = true;
        attack->m_least_distance = attack->m_most_distance = -1.0f;
        its.m_looks_to_target = false;
    }
}

void CZetaAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBossAIComponent::take_settings(its, its_own);
    const auto* const own = dynamic_cast<const CCharClassZetaAIComponent*>(its);
    const auto add = [this](CAttack& attack, const CCharClassAttack* of) { m_attacks.append(&attack), attack.take_settings(of); };
    add(m_close_fire, own ? &own->m_close_fire : nullptr);
    add(m_bite, own ? &own->m_bite : nullptr);
    add(m_jump, own ? &own->m_jump : nullptr);
    add(m_burst, own ? &own->m_burst : nullptr);
    add(m_ground_burst, own ? &own->m_ground_burst : nullptr);
    add(m_arc, own ? &own->m_arc : nullptr);
    add(m_bouncing, own ? &own->m_bouncing : nullptr);
}

void CZetaAIComponent::renew() {
    CBossAIComponent::renew();
    change(Grapple::kFree);
    end_balls(0);
    mean(Means::kUsual);
    m_means_for = -1.0f;
    m_attacks_here = m_fires_here = m_bursts_here = m_fired = 0;
    m_since_attack_here = 0;
    m_last_bite = StringId("");
    m_fires_up = false, m_fires_up_for = 0;
    listen_to(nullptr);
}

void CZetaAIComponent::listen_to(CAnimationComponent* animation) {
    if (auto* const last = static_cast<CAnimationComponent*>(m_listened.get())) last->stop_listening(*this);
    m_listened.clear();
    if (!animation) return;
    m_listened = ObjectRef(animation);
    animation->listen(*this);
}

void CZetaAIComponent::change(Grapple to) {
    if (m_grapple == to) return;
    if (m_grapple == Grapple::kIsPulled) {           // @ 0x002FCB28
        const CEntity* const her = m_puller.get();
        if (auto* const samus = her ? dynamic_cast<CSamusMovement*>(her->way(Way::kSamusMovement)) : nullptr) samus->let_go_of_grapple(true);
    }
    m_grapple = to;
    if (to == Grapple::kIsPulled) begin_pulled();
    if (to == Grapple::kFalls) begin_fall();
    if (to == Grapple::kLies) m_grapple_seconds = 3;   // @ 0x002FCBBC
}

void CZetaAIComponent::happened(int16_t kind, NamedValues* arguments) {
    CBossAIComponent::happened(kind, arguments);
    if (kind == 73 && m_grapple == Grapple::kIsPulled) change(Grapple::kFree);
}

void CZetaAIComponent::pull_begins(CEntity& her) {
    m_puller = EntityHandle(&her);
    change(Grapple::kIsPulled);
}

void CZetaAIComponent::begin_pulled() {
    if (CAnimationComponent* const animation = animation_of(*entity)) {
        if (const Action* const now = animation->action_in("FullBody")) m_action_before = now->name;   // FIX (A): the original reads through null without one
        animation->play(StringId("yankinit"), -1.0f, kOnlyAfter);
    }
    m_grapple_seconds = 5;
    m_is_dragged = false, m_dragged_for = 0;
}

void CZetaAIComponent::break_away(bool late) const {
    if (CAnimationComponent* const animation = animation_of(*entity)) animation->play_named(StringId("yankbreak"), -1.0f, false, late ? 16 : 0, true);
}

void CZetaAIComponent::pulled(CEntity&, int32_t stage, int32_t before) {
    CAnimationComponent* const animation = animation_of(*entity);
    if (stage != 0) {
        if (before != 0) return;
        if (animation) animation->play(StringId("yankdrag"));
        m_is_dragged = true, m_dragged_for = 0;
    } else if (plane::whole(m_dragged_for) >= plane::whole(0.2f) && !holds_out()) {
        m_grapple_seconds = -1.0f;
        break_away(false);
    } else {
        m_is_dragged = false, m_dragged_for = 0;
        if (animation) animation->play(StringId("yank"));
    }
}

void CZetaAIComponent::pull_ends(CEntity&, bool finished) {
    if (is_dead(entity) || m_grapple != Grapple::kIsPulled) return;
    if (finished) {
        end_exhaustion();
        return change(Grapple::kFalls);
    }
    if (m_exhausted && !holds_out()) {
        end_exhaustion();
    } else {
        m_is_dragged = false, m_dragged_for = 0;
        if (CAnimationComponent* const animation = animation_of(*entity)) animation->play(StringId(m_exhausted ? "yank2exhausted" : "exhaustedfirearcinit"), -1.0f, kOnlyAfter);
        if (!m_exhausted && !m_fires_up) m_fires_up = true, m_fires_up_for = 0;
    }
    change(Grapple::kFree);
}

void CZetaAIComponent::end_exhaustion() {
    if (m_grapple != Grapple::kFree) {
        break_away(true);
        change(Grapple::kFree);
    } else if (CAnimationComponent* const animation = animation_of(*entity)) {
        if (action_goes_on(*entity, StringId("exhausted"))) animation->play(StringId("attackbouncingfireend"), -1.0f, kOnlyAfter);
        else if (action_goes_on(*entity, StringId("exhaustedfirearc"))) animation->play(StringId("exhaustedfirearcend"), -1.0f, kOnlyAfter);
    }
    end_balls(0.6f);
    m_fires_up = false, m_fires_up_for = 0;
}

void CZetaAIComponent::begin_exhaustion(float seconds) {
    m_exhausted = plane::whole(seconds) > 0x34000000;   // 2^-23
    m_exhausted_for = seconds;
}

void CZetaAIComponent::end_balls(float seconds) {
    static const StringId kFire("fireball");
    for (const EntityHandle& each : m_balls) {
        CEntity* const ball = each.get();
        if (!ball) continue;
        if (!(seconds > 0)) {
            game_entities().delete_later(*ball);
            continue;
        }
        if (ball->seconds_left < 0) ball->seconds_left = seconds;   // 0x00593180
        auto* const effects = dynamic_cast<CFXComponent*>(ball->way(Way::kFX));
        if (HeldEffect* const its = effects ? effects->effect(kFire) : nullptr; its && its->m_object.particles()) {   // 0x005A4228
            its->m_object.particles()->set_emits(false);
            its->m_object.end_after_last();
        }
    }
    m_balls.clear();
    m_exhausted = false, m_exhausted_for = -1.0f;
}

void CZetaAIComponent::let_ball_bounce(const Vector3& from, const Vector3& way) {
    CProjectileMovement* const ball = make_shot(*entity, settings().m_bouncing_fire_ball, from, way, angles_to(way));
    if (!ball) return;
    ball->how_much = CTunableZetaAIComponent::s_tunable.bouncing_fire_ball_speed;
    ball->m_falls_by = 0;
    auto* const effects = dynamic_cast<CFXComponent*>(ball->entity->way(Way::kFX));
    if (HeldEffect* const its = effects ? effects->effect(StringId("fireball")) : nullptr; its && its->m_object.particles()) its->m_object.set_can_be_unseen(false);
    m_balls.push_back(EntityHandle(ball->entity));
}

void CZetaAIComponent::begin_fall() {
    constexpr float kBehind = 200, kNear = 500, kDown = -2500;
    const auto sign = [](float x) { return float((x > 0) - (x < 0)); };
    CAnimationComponent* const animation = animation_of(*entity);
    if (animation) animation->play(StringId("yankfallinit"), -1.0f, kOnlyAfter);
    auto* const moves = dynamic_cast<CMovementComponent*>(entity->way(Way::kMovement));
    const CEntity* const her = target_of(*entity);
    if (moves && her) {                              // FIX (A): the original reads through null without them
        const float off = canonical(her->place.place().x - canonical(entity->place.place().x - canonical(sign(moves->look.x) * kBehind)));
        moves->set_speed({plane::whole(std::fabs(off)) <= plane::whole(kNear) ? canonical(sign(off) * -kBehind) : 0.0f, kDown, 0});
    }
    listen_to(animation);
}

bool CZetaAIComponent::action_ended(const Action& ended) {
    static const StringId kLeft("yankfallendleft"), kRight("yankfallendright");
    if (!(ended.name == kLeft) && !(ended.name == kRight)) return true;
    change(Grapple::kLies);
    return false;
}

void CZetaAIComponent::step_grapple(float delta) {
    if (m_grapple == Grapple::kIsPulled) {
        if (m_is_dragged) m_dragged_for = canonical(m_dragged_for + delta);
        if (!(m_grapple_seconds > 0)) return;
        m_grapple_seconds = canonical(m_grapple_seconds - delta);
        if (!m_is_dragged && m_grapple_seconds <= 0) break_away(false);
    } else if (m_grapple == Grapple::kLies) {
        if (!(m_grapple_seconds > 0) || is_dead(entity)) return;
        m_grapple_seconds = canonical(m_grapple_seconds - delta);
        if (m_grapple_seconds <= 0) get_up();
    }
}

void CZetaAIComponent::get_up() {
    if (CAnimationComponent* const animation = animation_of(*entity); animation && entity->way(Way::kLife) && !is_dead(entity)) {
        const CEntity* const her = target_of(*entity);
        const bool is_ahead = !her || canonical(entity->place.matrix().rows[0][2] * canonical(her->place.place().x - entity->place.place().x)) >= 0;
        const char* name = "";
        if (action_goes_on(*entity, StringId("stunleft"))) name = is_ahead ? "attackrecoveryleft" : "attackrecoveryleftback";
        else if (action_goes_on(*entity, StringId("stunright"))) name = is_ahead ? "attackrecoveryright" : "attackrecoveryrightback";
        animation->play(StringId(name), -1.0f, kOnlyAfter);
    }
    change(Grapple::kFree);
}

void CZetaAIComponent::write_chances(const float (&four)[4]) {
    int at = 0;
    for (const StringId* const each : {&kGroundToCeiling, &kCeilingToGround, &kFloorWallCeiling, &kCeilingWallCeiling}) m_values.set(section(), *each, four[at++]);
}

void CZetaAIComponent::write_attacks() {
    for (const Attacks& each : kAttacks) {
        m_values.set(section(), StringId(each.least), each.m_least);
        m_values.set(section(), StringId(each.most), each.m_most);
        m_values.set(section(), StringId(each.stays), each.m_stays);
    }
}

void CZetaAIComponent::mean(Means to) {
    if (std::exchange(m_means, to) == to) return;
    if (to == Means::kUsual) m_means_for = -1.0f;
    if (to != Means::kNothing) write_chances(to == Means::kUsual ? kUsually : to == Means::kToFloor ? kToFloor : kToCeiling);
}

void CZetaAIComponent::preset_changed() {
    CBossAIComponent::preset_changed();
    if (m_means == Means::kUsual) write_chances(kUsually);
    write_attacks();
}

void CZetaAIComponent::begin_play() {
    CBossAIComponent::begin_play();
    if (!m_placeholder) {
        write_chances(kUsually);
        write_attacks();
        if (const LevelShape* const its = m_arena_shape.empty() ? nullptr : level_shape(m_arena_shape.c_str())) {
            const Bounds3 box = its->shape->box(its->shape->m_place);
            m_arena = {{box.least.x, box.least.y}, {box.most.x, box.most.y}};
        }
    }
    m_since_attack_here = 0;
}

const CZetaMovement* CZetaAIComponent::movement() const { return dynamic_cast<const CZetaMovement*>(entity->way(Way::kEnemyMovement)); }

void CZetaAIComponent::look_at_surface(float delta) {
    const CZetaMovement* const moves = movement();
    if (!moves) return;
    if (const Surface before = std::exchange(m_surface, moves->surface); before != m_surface) {
        m_attacks_here = 0, m_since_attack_here = 0;
        m_fires_here = m_bursts_here = 0;
        m810 = 0;
        if (before == Surface::kCeiling) write_attacks();
    }
    const auto* const attacks = dynamic_cast<const CAttackComponent*>(entity->way(Way::kAttack));
    const bool counts = !(attacks && attacks->m_attacks) && !m_ignored && !shown_placeholder();   // FIX (A): the original reads through null without one
    m_since_attack_here = counts ? canonical(m_since_attack_here + delta) : 0;
}

int32_t CZetaAIComponent::attacks_here() {
    look_at_surface(0);
    return m_attacks_here;
}

int32_t CZetaAIComponent::fires_here() {
    look_at_surface(0);
    return m_fires_here;
}

int32_t CZetaAIComponent::bursts_here() {
    look_at_surface(0);
    return m_bursts_here;
}

bool CZetaAIComponent::is_near_its_floor(const Touch& touch) const {
    constexpr float kAbove = 500.0f;
    // As the original compares it: toward it at -0.99 or below, NaN with its sign too.
    return touch.m_collider && std::bit_cast<uint32_t>(touch.m_contact.m_toward.y) >= 0xBF7D70A4 &&
           plane::whole(canonical(touch.m_contact.m_at.y - m_arena.least.y)) < plane::whole(kAbove);
}

void CZetaAIComponent::attack_begun(const CAttack& attack) {
    CBossAIComponent::attack_begun(attack);
    if (&attack == &m_bite)
        if (const CAnimationComponent* const animation = animation_of(*entity)) {
            const Action* const plays = animation->action_in("FullBody");
            m_last_bite = StringId(plays ? plays->name.c_str() : "");
        }
    look_at_surface(0);
    const auto* const its = dynamic_cast<const CCharClassZetaAttack*>(attack.m_its);
    if (!its || its->m_counts) ++m_attacks_here;
    if (its && its->m_is_fire) ++m_fired, ++m_fires_here;
    if (its ? its->m_is_burst : attack.m_its && attack.m_its->m_name == StringId("GROUNDFIREBURST")) ++m_bursts_here;
}

void CZetaAIComponent::attack_ended(const CAttack* attack) {
    CBossAIComponent::attack_ended(attack);
    look_at_surface(0);
    m_since_attack_here = 0;
}

void CZetaAIComponent::order_attacks(AttackAsked& asked, int32_t preset, bool) const { order_varied(asked, preset, 1, 4); }

void CZetaAIComponent::hold_ends() {
    m_attacks_here = std::numeric_limits<int32_t>::max();
    mean(Means::kToCeiling);
    m_means_for = 20.0f;
}

void CZetaAIComponent::step(float delta) {
    CBossAIComponent::step(delta);
    if (m_fires_up) {
        m_fires_up_for = canonical(m_fires_up_for + delta);
        if (plane::whole(m_fires_up_for) > plane::whole(3.0f)) end_exhaustion();
    }
    step_grapple(delta);
    look_at_surface(delta);
    if (m_means_for > 0) {
        m_means_for = canonical(m_means_for - delta);
        if (m_means_for <= 0) mean(Means::kUsual);
    }
    const CZetaMovement* const moves = movement();
    if (!moves) return;                                              // FIX (A): the original reads through null without one
    if (m_means == Means::kUsual) {
        if (moves->surface != Surface::kFloor && kOffFloorFor <= moves->off_floor_for) mean(Means::kToFloor);
    } else if (m_means == Means::kToFloor && moves->surface == Surface::kFloor) {
        mean(Means::kUsual);
    }
    if (m_exhausted) {
        m_exhausted_for = std::max(canonical(m_exhausted_for - delta), 0.0f);
        if (m_exhausted_for <= 0 && m_grapple != Grapple::kIsPulled) end_exhaustion();
    }
    if (m_surface == Surface::kFloor) step_abuse();
}

uint32_t CZetaAIComponent::her_ways() const {
    const CEntity* const her = target_of(*entity);
    if (!her) return 0;
    if (const auto* const samus = dynamic_cast<const CSamusMovement*>(her->way(Way::kSamusMovement))) {
        if (action_has(*her, "Hang")) return kHangs;
        return samus->in_air && samus->space_jumps > 0 && action_has(*her, "Spin Jump") && plane::whole(samus->spin_seconds) > plane::whole(1.0f) ? kSpaceJumps : 0;
    }
    const auto* const ball = dynamic_cast<const CMorphBallMovement*>(her->way(Way::kMorphBallMovement));
    return ball && ball->moves_as == BallWay::kHolds && plane::whole(ball->spider_seconds) > plane::whole(2.0f) && ball->kept_touch.m_collider && 0 <= ball->kept_touch.m_contact.m_toward.y ? kSpiderBall : 0;
}

// She stays out of its reach, and in a Space Jump it has turned round twice for her.
bool CZetaAIComponent::is_abused() const {
    const uint32_t ways = her_ways();
    return ways & kSpiderBall || (ways & kSpaceJumps && m810 >= 2);
}

// It jumps back from her then, unless there is more room before it than behind it.
void CZetaAIComponent::step_abuse() {
    const auto* const attacks = dynamic_cast<const CAIAttackComponent*>(entity->way(Way::kAIAttack));
    if (!entity->way(Way::kAnimation) || action_has(*entity, "Ignore Attack") || !attacks || attacks->m_attacks || !is_abused()) return;
    const float at = entity->place.place().x, hers = target_of(*entity)->place.place().x;
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    if (!moves || !(canonical(moves->look.x * canonical(hers - at)) > 0)) return;
    float ahead = canonical(m_arena.most.x - at), behind = canonical(at - m_arena.least.x);
    if (!(entity->place.matrix().rows[0][2] > 0)) std::swap(ahead, behind);
    if (ahead <= behind && start_action(*entity, "abusejumpback")) m810 = 0;
}

HitResult CZetaAIComponent::met_hit(Hit& hit) {
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    const StringId part = colliders && hit.m_touched ? colliders->kind_of(*hit.m_touched) : StringId("");
    if (hit.m_kinds & kSpinAttack && !(hit.m_kinds & kIceBeam && is_open(part))) return HitResult::kHurt;
    if (hit.m_touched && colliders) {
        const CGrabComponent* const holds = grab_of(*entity);
        const bool is_held = holds && holds->is_in_grab();
        const MetroidFactors& all = settings().m_is_evolved ? static_cast<const MetroidFactors&>(CTunableCharClassZetaEvolvedAIComponent::s_tunable) : CTunableCharClassZetaAIComponent::s_tunable;
        const MetroidPart where = is_held ? MetroidPart::kHeld : part == StringId("mouth") ? MetroidPart::kMouth : MetroidPart::kCore;
        if (is_held || is_open(part)) hit.m_damage = canonical(hit.m_damage * metroid_factor(all, hit.m_kinds, where));
    }
    return CBossAIComponent::met_hit(hit);
}

void CZetaAIComponent::died(const Hit& hit) {
    CBossAIComponent::died(hit);
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) effects->end_and_let_go(StringId("initfireburst"));
}

}  // namespace msr::game
