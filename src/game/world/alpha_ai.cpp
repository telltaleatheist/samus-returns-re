#include "game/world/alpha_ai.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/combat/damage_source.h"
#include "game/engine/easing.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/directions.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/audio_component.h"
#include "game/world/collision_component.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/flying_pieces.h"
#include "game/world/fx_component.h"
#include "game/world/grab_component.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
#include "game/world/movement.h"
#include "game/world/projectile_movement.h"
#include "game/world/script_component.h"
#include "game/world/spawn_point.h"
#include "game/world/tutorial_message.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassBaseAlphaAIComponent::s_class = an_abstract_class<CCharClassBaseAlphaAIComponent, CCharClassBossAIComponent>("CCharClassBaseAlphaAIComponent");
constinit CClass CCharClassAlphaAIComponent::s_class = a_class<CCharClassAlphaAIComponent, CCharClassBaseAlphaAIComponent>("CCharClassAlphaAIComponent");
constinit CClass CBaseAlphaAIComponent::s_class = a_class<CBaseAlphaAIComponent, CBossAIComponent>("CBaseAlphaAIComponent");
constinit CClass CAlphaAIComponent::s_class = a_class<CAlphaAIComponent, CBaseAlphaAIComponent>("CAlphaAIComponent");

namespace {
const StringId kIceMaterial("MP_TransCubeMtl00_00");   // the one that ice colors

constexpr Choices<CCharClassAlphaAIComponent::Type>::Choice kTypeNames[] = {
    {"Newborn", CCharClassAlphaAIComponent::Type::kNewborn}, {"Normal", CCharClassAlphaAIComponent::Type::kNormal}, {"Evolved", CCharClassAlphaAIComponent::Type::kEvolved},
};
constexpr Choices<CCharClassAlphaAIComponent::Type> kTypes{kTypeNames, CCharClassAlphaAIComponent::Type::kUnknown};
}  // namespace

void CCharClassBaseAlphaAIComponent::declare(Declare<CCharClassBaseAlphaAIComponent>& d) {
    using C = CCharClassBaseAlphaAIComponent;
    d.field<&C::m_mine>("m_sElectricMineCharClass", "alphaelectricmine");
    d.field<&C::m_mine_offset>("m_vElectricMineOffset", {0.0f, 0.0f, 0.0f});
    d.field<&C::m_mines_most_pause>("m_fElectricMinesMaxTimeBetween", 1.0f);
    d.field<&C::m_mines_most_distance>("m_fElectricMinesMaxDistanceBetween", 300.0f);
    d.field<&C::m_mines_least_distance>("m_fElectricMinesMinDistanceBetween", 150.0f);
    d.field<&C::m_mines_effect>("m_sElectricMinesElectricFX", "lightningcharge");
    d.field<&C::m_mines_apart>("m_fElectricMinesMinDistanceBetweenSameBurst", 80.0f);
    d.field<&C::m_ram_wall_distance>("m_fAerialRammingMinWallDist", 300.0f);
    d.field<&C::m_ram_slope_distance>("m_fAerialRammingMinSlopeDist", 150.0f);
}

void CCharClassAlphaAIComponent::declare(Declare<CCharClassAlphaAIComponent>& d) {
    using C = CCharClassAlphaAIComponent;
    d.choice<&C::m_type, kTypes>("m_eType", "Normal");
    d.property<&C::m_stagger>("m_fStaggerImpulse", 500.0f);
    d.property<&C::m_frozen_for>("m_fFrozenTime", 10.0f);
    d.property<&C::m_frozen_speed>("m_fFrozenMotionSpeedModifier", 0.6f);
    d.property<&C::m_frozen_charged_for>("m_fFrozenChargedTime", 6.0f);
    d.property<&C::m_frozen_charged_speed>("m_fFrozenChargedMotionSpeedModifier", 0.3f);
    d.property<&C::m_frozen_charged_damage>("m_fFrozenChargedMaxDamage", 450.0f);
    d.property<&C::m_fight_box>("m_vCombatBoundingBoxOffset", {150.0f, 150.0f, 0.0f});
    d.property<&C::m_death_impulse>("m_fDeathImpulse", 800.0f);
    d.field<&C::m_death_camera>("m_sDeathCamera", "actors/characters/alpha/cameras/death.bccam");
    d.field<&C::m_death_close_camera>("m_sDeathCloseCamera", "actors/characters/alpha/cameras/deathclose.bccam");
    d.property<&C::m_hit_speed_chance>("m_fImpactSpeedModifierProbability", 0.0f);
    d.property<&C::m_hit_speed>("m_fImpactSpeedModifier", 2.0f);
    d.property<&C::m_hit_speed_for>("m_fImpactSpeedModifierTime", 0.56f);
    d.field<&C::m_hit_speed_curve>("m_sImpactSpeedModifierFunction", "2ais");
    d.field<&C::m_plasma_effect>("m_sPlasmaProtectionFX", "");
    d.field<&C::m_missile_plasma_effect>("m_sMissilePlasmaProtectionFX", "");
    d.property<&C::m_mines_after>("m_fTimeSinceLastAttackToForceMinesAttacks", 2.5f);
}

void CCharClassAlphaAIComponent::set_defaults() {
    CCharClassBaseAlphaAIComponent::set_defaults();
    m_follows = Follows::kGround;
    m_struck_only_ahead = true;
}

void CCharClassAlphaAIComponent::after_reading() {
    CCharClassBaseAlphaAIComponent::after_reading();
    m_chooses_ahead = true;
}

void CCharClassAlphaAIComponent::name_death_cameras() {
    m_death_cameras = {.m_is_named = true,
                       .m_other_way = true,
                       .m_other_side = true,
                       .m_goes_for = m_camera_goes_for,
                       .m_from_afar = {.m_frame = m_camera_from, .m_comes = true, .m_factor = 5, .m_comes_for = m_camera_comes_for, .m_file = m_death_camera},
                       .m_close = {.m_frame = m_camera_from, .m_comes = false, .m_factor = 0, .m_comes_for = 0, .m_file = m_death_close_camera}};
}

namespace {
// The parts of its life have the same preset.
void add_presets_to(CCharClassAttack& attack, float weight, float again_after = 0) {
    for (int i = 0; i < 3; ++i) {
        auto preset = std::make_unique<CAttackPreset_Default>();
        preset->set_defaults();
        preset->m_least_pause = 0.5f, preset->m_most_pause = 0.7f;
        preset->m_again_after = again_after;
        preset->m_looks_to_target = false;
        preset->m_near = preset->m_medium = preset->m_far = weight;
        attack.add_preset(std::move(preset));
    }
}

void set_ram(CCharClassAerialRammingAttack& ram, const char* name, const std::string& action, float speed, float speeds_up) {
    ram.m_name = StringId(name);
    ram.m_action = StringId((action + "init").c_str());
    ram.m_turn = StringId((action + "turn").c_str());
    ram.m_end = StringId((action + "end").c_str());
    ram.m_impact = StringId((action + "impact").c_str());
    ram.m_flying = CCharClassAttack::Flying::kOnly;
    ram.m_on_screen_for = 0.01f;
    ram.m_after_2C8 = 3.0f;
    ram.m_speed = speed, ram.m_speeds_up = speeds_up;
    ram.m_least_above = 0.0f, ram.m_most_above = 1000.0f;
    ram.m_least_aside = 300.0f, ram.m_most_aside = 1200.0f;
    ram.m_brakes_for = 0.6f, ram.m_glides = 0.2f, ram.m_glides_for = 0.35f;
}
}  // namespace

// A newborn rams more often than the others, by the weights.
void CCharClassAlphaAIComponent::add_attacks() {
    const bool newborn = m_type == Type::kNewborn;
    set_ram(m_ram, "RAMMING", "attackaerialramming", 3300.0f, 4.0f);
    if (!newborn) m_ram.m_after_hold = 50.0f;
    add_presets_to(m_ram, newborn ? 6.0f : 1.0f);

    set_ram(m_triple_ram, "TRIPLERAMMING", "attacktripleaerialramming", 2800.0f, 2.0f);
    add_presets_to(m_triple_ram, 1.0f);

    m_mines_attack.m_name = StringId("MINES");
    m_mines_attack.m_action = StringId("attackelectricmines");
    m_mines_attack.m_flying = CCharClassAttack::Flying::kOnly;
    m_mines_attack.m_on_screen_for = 0.01f;
    m_mines_attack.m_after_fight_began = 2.0f;
    m_mines_attack.m_lasts = 6.0f, m_mines_attack.m_pause_chance = 1.0f;
    m_mines_attack.m_again_after = 10.0f, m_mines_attack.m_again_if_pushed = 3.0f;
    add_presets_to(m_mines_attack, 1.0f);

    m_giant_mine.m_name = StringId("GIANTMINE");
    m_giant_mine.m_action = StringId("attackgiantelectricminerelax");
    m_giant_mine.m_flying = CCharClassAttack::Flying::kOnly;
    m_giant_mine.m_on_screen_for = 0.01f;
    m_giant_mine.m_after_fight_began = 2.0f;
    add_presets_to(m_giant_mine, 1.0f, 6.0f);

    m_single_mines.m_name = StringId("SINGLEMINES");
    m_single_mines.m_action = StringId("attacksingleelectricminesrelax");
    m_single_mines.m_flying = CCharClassAttack::Flying::kOnly;
    m_single_mines.m_on_screen_for = 0.01f;
    m_single_mines.m_after_fight_began = 2.0f;
    add_presets_to(m_single_mines, 1.0f, 6.0f);
}

Struck CCharClassAlphaAIComponent::struck(const CEntity& own) const { return action_has(own, "Alpha Allow Push") ? Struck::kPushed : Struck::kBlocked; }

Bounds3 CCharClassBaseAlphaAIComponent::with_margin(Bounds3 box, const CEntity& own, const Vector3& margin) {
    const auto& rows = own.place.m_matrix.rows;
    const auto take_in = [](float& least, float& most, float at, float around) {
        for (const float end : {canonical(at + around), canonical(at - around)}) least = std::min(least, end), most = std::max(most, end);
    };
    take_in(box.least.x, box.most.x, rows[0][3], margin.x);
    take_in(box.least.y, box.most.y, rows[1][3], margin.y);
    take_in(box.least.z, box.most.z, rows[2][3], margin.z);
    return box;
}

Bounds3 CCharClassAlphaAIComponent::fight_box(const CEntity& own) const { return with_margin(CCharClassBaseAlphaAIComponent::fight_box(own), own, m_fight_box); }

void CBaseAlphaAIComponent::declare(Declare<CBaseAlphaAIComponent>& d) { d.function<&CBaseAlphaAIComponent::add_mine_path>("AddElectricMinesLogicPath"); }

void CBaseAlphaAIComponent::renew() {
    CBossAIComponent::renew();
    m_shows_mine = false, m_mine_low = 0;
    m_mine_first_before = 0;
    m_mine_first = -1;
    m_mine_paths.clear();
}

CAerialRammingAttack::She CBaseAlphaAIComponent::where_she_is() const {
    using She = CAerialRammingAttack::She;
    constexpr int32_t kSteep = 0x3F7AE148;           // 0.98
    const CEntity* const her = target_of(*entity);
    const auto* const moves = her ? dynamic_cast<const CMovementComponent*>(her->way(Way::kMovement)) : nullptr;
    if (!moves) return She::kInTheOpen;
    if (her->way(Way::kSamusMovement) && action_has(*her, "Hang")) return She::kHangs;
    const auto* const ball = dynamic_cast<const CMovementComponent*>(her->way(Way::kMorphBallMovement));
    if (ball && !ball->in_air && ball->kept_touch.m_collider && !(ball->kept_touch.m_contact.m_normal.y > 0)) return She::kHangs;

    const Touch& floor = moves->kept_touch;
    const auto* const shape = floor.m_collider ? dynamic_cast<const PolygonsShape*>(floor.m_collider.get()->m_shape.get()) : nullptr;
    const uint32_t number = floor.m_edge >> 16, edge = floor.m_edge & 0xFFFF;
    if (!shape || number >= shape->m_polygons.size()) return She::kInTheOpen;
    const Polygon& polygon = shape->m_polygons.begin()[number];
    const uint32_t corners = polygon.m_corners.size(), edges = polygon.m_closed || !corners ? corners : corners - 1;
    if (edge >= corners || !edges) return She::kInTheOpen;   // FIX (A): the original reads past the list
    const auto from = [&](uint32_t which) { return polygon.m_corners.begin()[which].at; };
    const auto to = [&](uint32_t which) { return polygon.m_corners.begin()[which + 1 == corners ? 0 : which + 1].at; };
    const float leans = plane::left_of(plane::minus(to(edge), from(edge))).x;
    if (0 > leans || 0 > -leans) return She::kByWall;

    // The edge beside it goes up from there, and she is near to it: from her foot to where the two meet.
    const auto* const its = static_cast<const CCharClassBaseAlphaAIComponent*>(own());
    const Vector2 foot = plane::xy(floor.m_contact.m_at);
    const auto rises = [&](const Vector2& low, const Vector2& high, const Vector2& meet) {
        const Vector2 way = plane::minus(high, low);
        const float far = canonical(std::sqrt(canonical(canonical(way.x * way.x) + canonical(way.y * way.y))));
        const float up = far == 0 ? way.y : canonical(way.y * canonical(1.0f / far));
        if (!(up > 0) || !its) return false;
        const float near = plane::whole(up) > kSteep ? its->m_ram_wall_distance : its->m_ram_slope_distance;
        const Vector2 off = plane::minus(meet, foot);
        return canonical(near * near) > canonical(canonical(off.x * off.x) + canonical(off.y * off.y));
    };
    const uint32_t after = edge + 1 == edges ? 0 : edge + 1, before = edge ? edge - 1 : edges - 1;
    if (rises(from(after), to(after), to(edge)) || rises(to(before), from(before), from(edge))) return She::kByWall;
    return She::kInTheOpen;
}

void CBaseAlphaAIComponent::step(float delta) {
    m_she = where_she_is();
    if (!is_dead(entity)) follow_giant_mine(delta), step_mines(delta);
    CBossAIComponent::step(delta);
}

// FIX (A): a preset below 0 is passed over.
void CBaseAlphaAIComponent::add_mine_path(float preset, const char* path) {
    const int32_t number = crt::to_s32(preset);
    if (!own() || number < 0 || number >= own()->m_presets || !is_level_path(path)) return;
    m_mine_paths[uint32_t(number)].append(String(path));
}

void CBaseAlphaAIComponent::find_ground(Touch& ground, float down) {
    if (!g_level_shapes) return;
    const Vector3 at = entity->place.place();
    const Vector2 from{at.x, at.y}, to{at.x, canonical(at.y - down)};
    NearestTouch below(at);
    const bool any = g_level_shapes->m_space.test_line(kGeneric, {from, to, {canonical(to.x - from.x), canonical(to.y - from.y)}}, &below);
    if (!any || (ground.m_collider.get() == below.m_touch.m_collider.get() && ground.m_edge == below.m_touch.m_edge)) return;
    ground = below.m_touch;
    find_path_along_ground();
}

void CBaseAlphaAIComponent::throw_away(const Hit& hit, float fast) {
    auto* const moves = dynamic_cast<CMovementComponent*>(entity->way(Way::kMovement));
    if (!moves) return;
    float x = 0, y = 0;
    if (hit.m_contact.m_says & Contact::kToward) {
        x = hit.m_contact.m_toward.x, y = hit.m_contact.m_toward.y;
    } else if (const CEntity* const target = target_of(*entity)) {   // FIX (A): the original reads through null without one
        const Vector3 own = entity->place.place(), its = target->place.place();
        x = canonical(own.x - its.x), y = canonical(own.y - its.y);
        const float one = canonical(1.0f / canonical(canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y)))) + 0.0001f));
        x = canonical(x * one), y = canonical(y * one);
    }
    moves->set_speed({canonical(x * fast), canonical(y * fast), 0});
}

void CBaseAlphaAIComponent::throw_by(const Hit& hit, float fast) {
    auto* const moves = dynamic_cast<CMovementComponent*>(entity->way(Way::kMovement));
    if (moves) moves->set_speed({canonical(hit.m_contact.m_toward.x * fast), canonical(hit.m_contact.m_toward.y * fast), 0});
}

bool CBaseAlphaAIComponent::has_room_ahead(float times, float seconds) const {
    const CAINavigationComponent* const navigation = navigation_of(*entity);
    const auto* const follows = navigation ? dynamic_cast<const FollowingMode*>(navigation->mode(NavigationMode::Kind::kFollowPath)) : nullptr;
    const LevelPath* const path = follows ? choose_path() : nullptr;
    const auto* const moves = path ? dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement)) : nullptr;
    return moves && follows->has_room_along(*path, canonical(canonical(moves->CMovementComponent::motion_speed() * times) * seconds));
}

void CBaseAlphaAIComponent::call_script(const char* function) const {
    if (auto* const script = dynamic_cast<CScriptComponent*>(entity->way(Way::kScript))) script->call_own(function);
}

DrawnModel* CBaseAlphaAIComponent::drawn_model() const {
    auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
    return model ? model->drawn_model() : nullptr;
}

void HitSpeed::step(float delta, float most, const char* curve) {
    if (!(m_left > 0) || !(m_for > 0) || canonical(m_left - delta) <= 0 || m_wanted == 1.0f) {
        *this = HitSpeed();
        return;
    }
    m_left = canonical(m_left - delta);
    const float all = std::min(most, m_for);
    const float left = m_left <= all ? canonical(m_left / all) : 1.0f;
    const float eased = follow_curve(canonical(1.0f - left), curve);
    if (m_wanted > 1.0f) m_now = canonical(1.0f + canonical(canonical(m_wanted - 1.0f) * eased));
    else m_now = canonical(m_wanted + canonical(canonical(1.0f - eased) * canonical(1.0f - m_wanted)));
}

float CBaseAlphaAIComponent::factor(const MetroidFactors& all, const Hit& hit, bool in_head) const {
    const CGrabComponent* const holds = grab_of(*entity);
    return metroid_factor(all, hit.m_kinds, holds && holds->is_in_grab() ? MetroidPart::kHeld : in_head ? MetroidPart::kMouth : MetroidPart::kCore);
}

void CAlphaAIComponent::declare(Declare<CAlphaAIComponent>& d) {
    using C = CAlphaAIComponent;
    d.property<&C::m_uses_group_edges>("m_bUseSpawnGroupEdges", true);
    d.property<&C::m_mines_if_hanging>("m_bCanUseMinesIfHangInNeutralZone", true);
    d.function<&C::set_layer_shape>("SetMultiLayerArenaPoly");
    d.function<&C::add_layer_path>("AddMultiLayerArenaLogicPath");
    d.function<&C::add_layer_mine_path>("AddMultiLayerArenaElectricMinesLogicPath");
    d.function<&C::add_layer_idle_path>("AddMultiLayerArenaIdleLogicPath");
}

void CAlphaAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBaseAlphaAIComponent::take_settings(its, its_own);
    for (CAttack* const each : {static_cast<CAttack*>(&m_ram), static_cast<CAttack*>(&m_triple_ram), static_cast<CAttack*>(&m_mines_attack), static_cast<CAttack*>(&m_single_mines), static_cast<CAttack*>(&m_giant_mine_attack)}) m_attacks.append(each);
    const auto* const own = dynamic_cast<const CCharClassAlphaAIComponent*>(its);
    m_ram.take_settings(own ? &own->m_ram : nullptr);
    m_triple_ram.take_settings(own ? &own->m_triple_ram : nullptr);
    m_mines_attack.take_settings(own ? &own->m_mines_attack : nullptr);
    m_single_mines.take_settings(own ? &own->m_single_mines : nullptr);
    m_giant_mine_attack.take_settings(own ? &own->m_giant_mine : nullptr);
}

void CAlphaAIComponent::renew() {
    CBaseAlphaAIComponent::renew();
    m_uses_group_edges = true;
    m_ground.m_collider = {};
    m_was_countered = m_attacks_now = false;
    m_layers = ArenaLayers();
    m_frozen_left = m_frozen_damage = m_thrown_for = 0;
    m_frozen = Frozen::kNot;
    m_speed = HitSpeed();
}

void CAlphaAIComponent::begin_play() {
    CBaseAlphaAIComponent::begin_play();
    const CSpawnPointComponent* const point = m_uses_group_edges && g_nav_mesh ? point_of(*entity) : nullptr;
    if (point) m_floors = point->spawn_group() ? g_nav_mesh->floors(StringId(point->group())) : nullptr;
    if (const DrawnModel* const model = drawn_model()) model->mix_color(kIceMaterial, 2, m_own_color);
}

// Which of its group's floors is under it, and which under her. Floors that go on one from another count as one, by the number of their first.
void CAlphaAIComponent::find_floors() {
    constexpr float kApart = 0.1f;
    m_own_floor = m_her_floor = -1;
    const CEntity* const her = target_of(*entity);
    if (!m_floors || !her) return;
    const Vector3 here = entity->place.place(), there = her->place.place();
    const auto is_near = [](float a, float b) { return canonical(b - kApart) <= a && a <= canonical(b + kApart); };
    const auto is_over = [](const Vector3& at, const NavFloors::Floor& floor) { return floor.m_from.y < at.y && !(at.x < floor.m_from.x) && !(floor.m_to.x < at.x); };
    int32_t first = -1;
    for (uint32_t i = 0; i < m_floors->m_floors.size() && !(m_own_floor >= 0 && m_her_floor >= 0); ++i) {
        const NavFloors::Floor& floor = m_floors->m_floors.begin()[i];
        const NavFloors::Floor* const before = i ? &floor - 1 : nullptr;
        if (!before || !is_near(floor.m_from.x, before->m_to.x) || !is_near(floor.m_from.y, before->m_to.y)) first = int32_t(i);
        if (is_over(here, floor)) m_own_floor = first;
        if (is_over(there, floor)) m_her_floor = first;
    }
}

bool CAlphaAIComponent::goes_by_motion_speed() const {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    return moves && moves->is_flying();
}

bool CBaseAlphaAIComponent::show_kept_off(const Hit& hit, const StringId& sparks, const StringId& on_missile, bool with_sparks) const {
    constexpr const char* kBody = "C01_Master_SKN";
    if (sparks.empty()) return false;
    bool made = false;
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX)); effects && with_sparks) {   // FIX (A): the original reads through null without a part for effects
        Matrix body = scale_matrix(1, 1, 1);
        matrix_of_joint(*entity, StringId(kBody), &body);
        Matrix there = turn_by(angles_to(hit.m_contact.m_toward));
        const Vector3& at = hit.m_contact.m_at;
        there.rows[0][3] = at.x, there.rows[1][3] = at.y, there.rows[2][3] = at.z;
        there = product(inverse(body), there);
        made = effects->fire_with_joint(sparks, kBody, {there.rows[0][3], there.rows[1][3], there.rows[2][3]}, angles_of(there));
    }
    if (on_missile.empty() || !hit.m_by || !dynamic_cast<const CMissileMovement*>(hit.m_by->way(Way::kMovement))) return made;
    if (auto* const effects = dynamic_cast<CFXComponent*>(hit.m_by->way(Way::kFX))) effects->activate(on_missile, true, false), effects->enable(on_missile, true, true);
    return made;
}

// Whether lightning is all around it, as its action says, so that only a boost of Samus's gets through. In 0x0030CA44
static bool is_in_lightning(const CEntity& entity) {
    static const StringId kEnabled("Enabled"), kActive("Active");
    const ActionCall::Span* const says = action_tag(entity, "FX Control");
    if (!says || !says->arguments) return false;
    String enabled(""), active("");
    says->arguments->get(kEnabled.hash(), &enabled);
    says->arguments->get(kActive.hash(), &active);
    return !*enabled.c_str() && active == "lightningbody";
}

// Only its core and its head can be hurt, and there beams do nothing without ice, a missile or a boost of Samus's in them.
HitResult CAlphaAIComponent::met_hit(Hit& hit) {
    static const StringId kCore("core"), kHead("head");
    const MetroidFactors& all = static_cast<const CCharClassAlphaAIComponent*>(own())->m_type == CCharClassAlphaAIComponent::Type::kEvolved ? static_cast<const MetroidFactors&>(CTunableCharClassAlphaEvolvedAIComponent::s_tunable)
                                                                                                                                            : CTunableCharClassAlphaAIComponent::s_tunable;
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    const StringId part = colliders && hit.m_touched ? colliders->kind_of(*hit.m_touched) : StringId("");
    const bool in_core = part == kCore, in_head = part == kHead;
    const CGrabComponent* const holds = grab_of(*entity);
    if (in_core || in_head || (hit.m_touched && colliders && holds && holds->is_in_grab())) hit.m_damage = canonical(hit.m_damage * factor(all, hit, in_head));
    const bool kept_off = !(hit.m_kinds & kWeaponBoost) && is_in_lightning(*entity);
    if (kept_off) show_kept_off(hit, settings().m_plasma_effect, settings().m_missile_plasma_effect, true);
    if (hit.m_kinds & kSpinAttack) return HitResult::kHurt;
    if ((!in_core && !in_head) || kept_off) return HitResult::kCannotBeHurt;
    if (const HitResult answer = CBaseAlphaAIComponent::met_hit(hit); answer != HitResult::kNothing) return answer;
    if (hit.m_kinds & kSuperMissile && m_thrown_for <= 0 && !action_has(*entity, "Alpha Ignore Super Missile Reaction")) thrown_by_super_missile(hit);
    return hit.m_kinds & (kIceBeam | kMissile | kSuperMissile | kWeaponBoost) ? HitResult::kNothing : HitResult::kCannotBeHurt;
}

// With room along its path it is faster for a time too, and what it does looks otherwise.
void CAlphaAIComponent::thrown_by_super_missile(const Hit& hit) {
    const float seconds = settings().m_hit_speed_for, thrown_for = canonical(seconds + kThrownFor);
    const bool has_room = has_room_ahead(settings().m_hit_speed, seconds);
    if (!entity->way(Way::kMovement) || !start_action(*entity, has_room ? "stagger" : "staggercorner", 2)) return;
    throw_by(hit, settings().m_stagger);
    if (has_room) m_speed.begins(settings().m_hit_speed, thrown_for);
    else m_thrown_for = m8C4 = thrown_for;
}

bool CAlphaAIComponent::is_newborn() const { return settings().m_type == CCharClassAlphaAIComponent::Type::kNewborn; }

float CAlphaAIComponent::speed_factor() const {
    const float share = m_frozen == Frozen::kByShot ? settings().m_frozen_speed : m_frozen == Frozen::kByCharged ? settings().m_frozen_charged_speed : 1.0f;
    return canonical(m_speed.m_now * canonical(share * m_speed_factor));
}

// The effects and the color come with a charged shot alone; the color goes slowly.
void CAlphaAIComponent::show_ice() {
    static const float kColor[4] = {0.2f, 0.3f, 1.0f, 0};   // 0x007819E4
    constexpr float kSlowly = 0.3f;
    const bool is = m_frozen == Frozen::kByCharged;
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) effects->enable(StringId("icemodel"), is, false), effects->enable(StringId("iceparticles"), is, true);
    DrawnModel* const model = drawn_model();
    if (!model) return;
    if (is) model->set_mix_color(kIceMaterial, 2, kColor);
    else if (m_frozen == Frozen::kNot) model->change_mix_color(kIceMaterial, 2, m_own_color, kSlowly);
}

// Another shot begins its time anew, but a plain one doesn't after a charged one.
void CAlphaAIComponent::freeze(bool by_charged) {
    const Frozen before = m_frozen, now = by_charged ? Frozen::kByCharged : Frozen::kByShot;
    if (before == Frozen::kNot) call_script("OnFrozenStart");
    if (before <= now) {
        m_frozen_left = by_charged ? settings().m_frozen_charged_for : settings().m_frozen_for;
        if (by_charged) m_frozen_damage = 0;
        m_frozen = now;
        if (before != now) show_ice();
    }
    static const StringId kIce("generic/freezed_bosses_loop.wav");
    if (m_frozen != Frozen::kByCharged || sound_is_heard(m_ice_sound)) return;
    m_ice_sound = sound_of(*entity, kIce, {.volume = 1, .near = 5000, .far = 20000, .pitch = 1, .loops = true});
    cry_at(0.8f);
}

// What it sounds like all the time goes on, lower.
void CAlphaAIComponent::cry_at(float pitch) const {
    static const StringId kCry("actors/alpha/alpha_loop.wav");
    const auto* const its = dynamic_cast<const EntitySounds*>(entity->way(Way::kAudio));
    if (const sound::SoundId heard = its ? its->heard(kCry) : 0) set_sound_pitch(heard, pitch);
}

void CAlphaAIComponent::put_away() {
    CBaseAlphaAIComponent::put_away();
    end_sound(*entity, m_ice_sound, 0);
    if (is_newborn()) forget_tutorial_message();
}

void CAlphaAIComponent::thaw() {
    if (m_frozen == Frozen::kByCharged) fly_off_in_pieces(*entity, StringId("ice_casquery"), 5, {-1200, -100, -100}, {1200, 1200, 3000});
    if (m_frozen != Frozen::kNot) call_script("OnFrozenEnd");
    end_sound(*entity, m_ice_sound, 0.1f);
    cry_at(1);
    m_frozen_left = m_frozen_damage = 0;
    m_frozen = Frozen::kNot;
    show_ice();
}

void CAlphaAIComponent::countered(CEntity&) {
    m_was_countered = true;
    if (!is_newborn()) return;
    drop_tutorial_message();
    remember(m_ram);
}

void CAlphaAIComponent::hold_ends() {
    const Vector3 angles = entity->place.angles();
    entity->place.take_angles({angles.x, canonical(angles.y * -1.0f), angles.z});
    entity->was_turned = true;
}

void CAlphaAIComponent::fight_changed() {
    CBaseAlphaAIComponent::fight_changed();
    if (!is_newborn() || m_was_countered || cutscene_is_playing()) return;
    if (m_fights) show_tutorial_message(TutorialMessage::kMeleeAgain);
    else drop_tutorial_message();
}

// By a charged shot it is frozen until its action lets it go.
void CAlphaAIComponent::step_after_hits(float delta) {
    constexpr float kHardly = 0.001f;                // 0x0030C4C8
    if (m_thrown_for > 0) m_thrown_for = std::max(canonical(m_thrown_for - delta), 0.0f);
    m_speed.step(delta, settings().m_hit_speed_for, settings().m_hit_speed_curve.c_str());
    if (m_frozen_left > 0) m_frozen_left = std::max(canonical(m_frozen_left - delta), 0.0f);
    if (m_frozen == Frozen::kNot) return;
    const bool is_over = canonical(m_frozen_left - kHardly) <= 0 || settings().m_frozen_charged_damage < m_frozen_damage;
    if (is_over && (m_frozen != Frozen::kByCharged || start_action(*entity, "unfreeze"))) thaw();
}

// While it follows a path that goes on straight for long enough, and isn't faster already.
bool CAlphaAIComponent::may_dodge() const {
    const CAINavigationComponent* const navigation = navigation_of(*entity);
    const auto* const follows = navigation ? dynamic_cast<const FollowingMode*>(navigation->mode()) : nullptr;
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    const float chance = settings().m_hit_speed_chance;
    if (!follows || !(chance > 0) || m_speed.m_now != m_speed.m_wanted) return false;
    if (!(canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f) <= chance) || !moves) return false;   // FIX (A): the original reads through null without a part that moves it
    return !follows->turns_round_within(canonical(canonical(moves->CMovementComponent::motion_speed() * settings().m_hit_speed) * settings().m_hit_speed_for));
}

void CAlphaAIComponent::was_hurt(const Hit& hit) {
    CBaseAlphaAIComponent::was_hurt(hit);
    if (!entity->way(Way::kLife) || is_dead(entity) || !entity->way(Way::kAnimation)) return;
    const auto start = [&](const char* name, const char* tag, uint32_t flags) {   // or the action that the one at play says instead
        StringId its(name);
        if (const ActionCall::Span* const tweak = action_tag(*entity, tag); tweak && tweak->arguments) names_action(*tweak->arguments, &its);
        return !its.empty() && start_action(*entity, its.c_str(), flags);
    };
    const Frozen before = m_frozen;
    if (hit.m_kinds & kIceBeam && !(hit.m_kinds & kSpinAttack)) freeze(hit.m_kinds & kChargeBeam);
    if (may_dodge() && start("dodge", "Alpha Tweak Dodge Action", 0)) m_speed.begins(settings().m_hit_speed, settings().m_hit_speed_for);

    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    const CGrabComponent* const holds = grab_of(*entity);
    if (holds && !holds->is_in_grab() && moves && moves->is_flying()) {
        const bool begins = m_frozen == Frozen::kByCharged && before != Frozen::kByCharged;
        if (begins ? start("frozenimpact", "Alpha Tweak Frozen Impact Anim", 2)
                   : hit.m_kinds & kMissile && action_has(*entity, "Alpha Allow Missile Stagger") && start_action(*entity, "stagger", 2))
            throw_by(hit, settings().m_stagger);
    }
    if (before == Frozen::kByCharged && m_frozen == Frozen::kByCharged) m_frozen_damage = canonical(m_frozen_damage + hit.m_damage);
}

void CAlphaAIComponent::died(const Hit& hit) {
    CBaseAlphaAIComponent::died(hit);
    if (is_newborn()) drop_tutorial_message();
    if (m_frozen != Frozen::kNot) thaw();
    throw_away(hit, static_cast<const CCharClassAlphaAIComponent*>(own())->m_death_impulse);
}

void CAlphaAIComponent::step(float delta) {
    constexpr float kDown = 5000.0f;                 // 0x0030C2D4
    m_layers.step(delta, *entity, m_fights);
    if (auto* const part = dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack)); m_attacks_now && !is_dead(entity) && part && !part->m_attacks) {
        m_attacks_now = false;
        if (!m_chosen) {
            m1A4 = 0;
            AttackAsked asked;
            asked.m_own = entity;
            asked.m_done = &m_done;
            if (CAttack* const next = choose_attack(asked, false)) part->begin(-1.0f, next, 0, StringId(""), 0);
        }
    }
    if (!is_dead(entity)) {
        find_ground(m_ground, kDown), find_floors();
        step_after_hits(delta);
    }
    CBaseAlphaAIComponent::step(delta);
}

}  // namespace msr::game
