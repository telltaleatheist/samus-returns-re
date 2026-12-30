#include "game/world/queen_ai.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <numbers>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/lua/lua_api.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/declare.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/tunables/enemy_tunables.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/energy_shield.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassQueenAIComponent::s_class = a_class<CCharClassQueenAIComponent, CCharClassBossAIComponent>("CCharClassQueenAIComponent");
constinit CClass CQueenAIComponent::s_class = a_class<CQueenAIComponent, CBossAIComponent>("CQueenAIComponent");
constinit CClass CQueenAttackComponent::s_class = a_class<CQueenAttackComponent, CAIAttackComponent>("CQueenAttackComponent");

namespace {

const StringId kPlasmaArc("plasmaarc");
constexpr HitResult kStaggered = HitResult(10);
constexpr float kAhead = 700, kFar = 300, kStaggersAhead = 350;

}  // namespace

void CCharClassQueenAIComponent::declare(Declare<CCharClassQueenAIComponent>& d) {
    using C = CCharClassQueenAIComponent;
    d.property<&C::m_arc_lasts>("m_fPlasmaArcAttackTime", 20.0f);
    d.property<&C::m_arc_goes_at>("m_fPlasmaArcAttackSpeed", 800.0f);
    d.property<&C::time_to_fail, &C::set_time_to_fail>("m_fTimeToEndAttackFail", 6);
    d.property<&C::m_most_stun_damage>("m_fStunnedMaxDamage", 500.0f);
    d.property<&C::m_least_camera_ahead>("m_fCameraMinOffsetX", 1100.0f);
    d.property<&C::m_most_camera_ahead>("m_fCameraMaxOffsetX", 2900.0f);
    d.property<&C::m_camera_speed>("m_fCameraOffsetXIncrementSpeed", 800.0f);
    d.property<&C::m_camera_speed_back>("m_fCameraOffsetXDecrementSpeed", 1500.0f);
    d.property<&C::m_most_grappled>("m_fGrappledMaxTime", 5.0f);
    d.property<&C::m_most_stunned>("m_fStunnedMaxTime", 6.0f);
    d.property<&C::m_inside_damage_every>("m_fInsideDamageToTargetTime", 0.5f);
    d.property<&C::m_most_inside>("m_fInsideMaxTime", 10.0f);
    d.field<&C::m_death_camera>("m_sDeathCamera", "actors/characters/queen/cameras/death.bccam");
    d.field<&C::m_death_close_camera>("m_sDeathCloseCamera", "actors/characters/queen/cameras/deathclose.bccam");
    d.property<&C::m_life_stagger_value>("m_fLifeFeedbackStaggerValue", -1.0f);
    d.property<&C::m_life_stagger_factor>("m_fLifeFeedbackStaggerFactor", -1.0f);
}

int32_t CCharClassQueenAIComponent::time_to_fail() const { return crt::to_s32(m_time_to_fail); }

void CCharClassQueenAIComponent::after_reading() {
    CCharClassBossAIComponent::after_reading();
    m_chooses_ahead = true;
}

void CCharClassQueenAIComponent::name_death_cameras() {
    m_death_cameras = {.m_is_named = true,
                       .m_other_way = true,
                       .m_other_side = true,
                       .m_goes_for = m_camera_goes_for,
                       .m_from_afar = {.m_frame = m_camera_from, .m_comes = true, .m_factor = 5, .m_comes_for = m_camera_comes_for, .m_file = m_death_camera},
                       .m_close = {.m_frame = 10, .m_comes = false, .m_factor = 0, .m_comes_for = 0, .m_file = m_death_close_camera}};
}

float CCharClassQueenAIComponent::preset_from(int32_t preset) const {
    const auto& all = CTunableCharClassQueenAIComponent::s_tunable;
    return preset == 1 ? all.stage_2_life_share : preset == 2 ? all.stage_3_life_share : 0.0f;
}

void CCharClassQueenAIComponent::add_attacks() {
    const auto fill = [this](CCharClassAttack& attack, const char* name, const char* action, float least = -1.0f, float most = -1.0f, float again_after = 0.5f) {
        attack.m_name = StringId(name), attack.m_action = StringId(action);
        attack.m_flying = CCharClassAttack::Flying::kNot;
        attack.m_on_screen = false;
        attack.m_least_distance = least, attack.m_most_distance = most;
        for (int32_t i = 0; i < m_presets; ++i) {
            auto preset = std::make_unique<CAttackPreset_Default>();
            preset->set_defaults();
            preset->m_looks_to_target = false, preset->m_again_after = again_after;
            preset->m_near = preset->m_medium = preset->m_far = preset->m_abused_near = preset->m_abused_medium = preset->m_abused_far = 1;
            attack.add_preset(std::move(preset));
        }
    };
    using Arc = CCharClassQueenPlasmaArcAttack;
    using Goes = Arc::Goes;
    const auto arc = [&](Arc& attack, Goes goes, const char* name, const char* action, bool single = false, bool first_part_goes = false) {
        fill(attack, name, action);
        attack.m_goes = goes, attack.m_is_single = single, attack.m_first_part_goes = first_part_goes;
        attack.m_length = -1.0f, attack.m_lasts = m_arc_lasts, attack.m_goes_at = m_arc_goes_at;
        attack.m_actor = StringId("queenplasmaarc"), attack.m_effect = StringId("");
    };
    using From = CCharClassQueenAttack::From;
    constexpr float kLeast = 1150, kMost = 1575;
    fill(m_crushing, "CRUSHING", "attackcrushing", kLeast, kMost);
    arc(m_floor, Goes::kFloor, "PLASMAARCFLOOR", "attackplasmaarcfloor");   // 0x003F0860
    arc(m_floor_to_wall, Goes::kFloorToWall, "PLASMAARCFLOOR2WALL", "attackplasmaarcfloor2wallinit");   // 0x003F112C
    arc(m_ceiling, Goes::kCeiling, "PLASMAARCCEILING", "attackplasmaarcceiling");   // 0x003F0AEC
    arc(m_ceiling_to_wall, Goes::kCeilingToWall, "PLASMAARCCEILING2WALL", "attackplasmaarcceiling2wallinit");   // 0x003F13E8
    arc(m_wall_up, Goes::kWallUp, "PLASMAARCWALLUP", "attackplasmaarcwallup");   // 0x003F09A4
    arc(m_wall_down, Goes::kWallDown, "PLASMAARCWALLDOWN", "attackplasmaarcwalldown");   // 0x003F0C38
    fill(m_balls, "PLASMABALLS", "attackplasmaballs");
    fill(m_shaking_jump, "SHAKINGJUMP", "attackshakingjump");
    fill(m_shaking_jump_ceiling, "SHAKINGJUMPCEILING", "attackshakingjump");
    m_shaking_jump_ceiling.m_ceiling = true;
    fill(m_roar, "ROAR", "attackroarinit");          // 0x003EF8A4
    m_roar.m_ends = StringId("attackroarend");
    fill(m_short_assault, "SHORTASSAULT", "attackshortassault", kLeast, kMost);
    fill(m_walk_front, "WALKFRONT", "attackwalkfront", kMost, -1.0f, 4.0f);
    fill(m_walk_back, "WALKBACK", "attackwalkback");
    fill(m_nothing, "NOTHING", "attacknothing");
    arc(m_floor_single, Goes::kFloor, "PLASMAARCFLOORSINGLE", "attackplasmaarcfloor", true);
    arc(m_ceiling_single, Goes::kCeiling, "PLASMAARCCEILINGSINGLE", "attackplasmaarcceiling", true);
    arc(m_wall_up_single, Goes::kWallUp, "PLASMAARCWALLUPSINGLE", "attackplasmaarcwallup", true);
    arc(m_wall_down_single, Goes::kWallDown, "PLASMAARCWALLDOWNSINGLE", "attackplasmaarcwalldown", true);
    arc(m_ceiling_to_wall_single, Goes::kCeilingToWall, "PLASMAARCCEILING2WALLSingle", "attackplasmaarcceiling2wallinit", true);
    fill(m_short_assault_abuse, "SHORTASSAULTABUSE", "attackshortassault", -1.0f, kLeast);
    fill(m_crushing_abuse, "CRUSHINGABUSE", "attackcrushing", -1.0f, kLeast);
    arc(m_floor_to_wall_floor_goes, Goes::kFloorToWall, "PLASMAARCFLOOR2WALL_FLOORDISAPPEAR", "attackplasmaarcfloor2wallinit", false, true);
    arc(m_ceiling_to_wall_ceiling_goes, Goes::kCeilingToWall, "PLASMAARCCEILING2WALL_CEILINGDISAPPEAR", "attackplasmaarcceiling2wallinit", false, true);
    arc(m_floor_slow, Goes::kFloor, "PLASMAARCFLOORSLOW", "attackplasmaarcfloorslow");
    m_crushing.m_from = m_shaking_jump.m_from = m_shaking_jump_ceiling.m_from = m_nothing.m_from = From::kAnywhere;
    m_walk_back.m_from = From::kAhead;
}

Bounds3 CCharClassQueenAIComponent::fight_box(const CEntity& own) const {
    const auto* const ai = dynamic_cast<const CQueenAIComponent*>(own.way(Way::kAI));
    if (!ai) return CCharClassBossAIComponent::fight_box(own);
    const Vector3 at = own.place.place();
    const float top = canonical(own.mD8 + at.y), ahead = canonical(at.x + ai->m_camera_ahead);
    return {{std::min(at.x, ahead), std::min(top, at.y), at.z}, {std::max(at.x, ahead), std::max(top, at.y), at.z}};
}

bool CCharClassQueenAIComponent::ignores(const CEntity& own, const Hit& hit) const {
    static const StringId kParts[] = {StringId("mouth"), StringId("mouthup"), StringId("mouthdown"), StringId("head")};
    constexpr uint32_t kHurts = kIceBeam | kMissile | kSuperMissile | kWeaponBoost | kSpiderImpulse;
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(own.way(Way::kCollision));
    if (!hit.m_touched || (hit.m_kinds & kSpinAttack) || !colliders) return false;
    return std::find(std::begin(kParts), std::end(kParts), colliders->kind_of(*hit.m_touched)) == std::end(kParts) || !(hit.m_kinds & kHurts);
}

void CQueenAIComponent::declare(Declare<CQueenAIComponent>& d) {
    using C = CQueenAIComponent;
    d.makes<&C::create_combo>("CreateCombo");
    d.makes<&C::add_combo_attack>("AddComboAttack");
    d.function<&C::reset_tile_group>("ResetTileGroup");
}

// In the order of the original's list.
void CQueenAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBossAIComponent::take_settings(its, its_own);
    const auto* const own = dynamic_cast<const CCharClassQueenAIComponent*>(its);
    const auto add = [&](CAttack& attack, const auto CCharClassQueenAIComponent::* of) { m_attacks.append(&attack), attack.take_settings(own ? &(own->*of) : nullptr); };
    using S = CCharClassQueenAIComponent;
    add(m_crushing, &S::m_crushing);
    add(m_floor, &S::m_floor);
    add(m_floor_to_wall, &S::m_floor_to_wall);
    add(m_ceiling, &S::m_ceiling);
    add(m_ceiling_to_wall, &S::m_ceiling_to_wall);
    add(m_wall_up, &S::m_wall_up);
    add(m_wall_down, &S::m_wall_down);
    add(m_plasma_balls, &S::m_balls);
    add(m_shaking_jump, &S::m_shaking_jump);
    add(m_shaking_jump_ceiling, &S::m_shaking_jump_ceiling);
    add(m_roar, &S::m_roar);
    add(m_short_assault, &S::m_short_assault);
    add(m_walk_front, &S::m_walk_front);
    add(m_walk_back, &S::m_walk_back);
    add(m_nothing, &S::m_nothing);
    add(m_floor_single, &S::m_floor_single);
    add(m_ceiling_single, &S::m_ceiling_single);
    add(m_wall_up_single, &S::m_wall_up_single);
    add(m_wall_down_single, &S::m_wall_down_single);
    add(m_ceiling_to_wall_single, &S::m_ceiling_to_wall_single);
    add(m_short_assault_abuse, &S::m_short_assault_abuse);
    add(m_crushing_abuse, &S::m_crushing_abuse);
    add(m_floor_to_wall_floor_goes, &S::m_floor_to_wall_floor_goes);
    add(m_ceiling_to_wall_ceiling_goes, &S::m_ceiling_to_wall_ceiling_goes);
    add(m_floor_slow, &S::m_floor_slow);
}

void CQueenAIComponent::pre_begin_play() {
    CBossAIComponent::pre_begin_play();
    const CScriptComponent* const script = script_of(*entity);
    if (!script) return;
    lua_State* const L = lua::g_state;
    const std::string name = std::string(script->m_name.c_str()) + ".CreateComboTree";
    if (!L || !script::find_function(L, name.c_str())) return;
    script::push_object(L, *this);
    script::call_pushed(L, 1, name.c_str());
}

void CQueenAIComponent::begin_play() {
    static const StringId kInside("queeninside");
    constexpr uint8_t kFlags = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, set by 0x0062D000
    CBossAIComponent::begin_play();
    log_once("The Metroid Queen can't die yet: it isn't ported");
    g_block_rules.m_hits_are_locked = true;
    m_has_place = true;
    m_place = entity->place.place();
    CEntity* const inside = make_entity(game_entities(), kInside.c_str(), g_actor_classes ? g_actor_classes->find(kInside) : nullptr, kFlags);   // 0x001C8540
    if (!inside) return;
    inside->turn(false);
    m_inside = EntityHandle(inside);
}

void CQueenAIComponent::renew() {
    CBossAIComponent::renew();
    m_fails_for = 0;
    m_has_place = m_staggered_last = false;
    m_bites = 1;
    m_states.ask(*this, kUsual);
    m_arcs.clear();
    m_balls.clear();
    m_combos.begin_anew();
    m_ahead = 0;
}

void CQueenAIComponent::put_away() {
    CBossAIComponent::put_away();
    m_combos.clear();
    if (CEntity* const inside = m_inside.get(); inside && !inside->is_going) game_entities().delete_later(*inside);
    m_inside = EntityHandle();
    m_has_place = false;
}

void CQueenAIComponent::step(float delta) {
    CBossAIComponent::step(delta);
    if (m_fails_for > 0) m_fails_for = std::max(canonical(m_fails_for - delta), 0.0f);
    const CCharClassQueenAIComponent& its = settings();
    const float way = canonical(its.m_camera_speed * delta);
    if (m_arcs.empty()) m_camera_ahead = std::max(canonical(m_camera_ahead - way), its.m_least_camera_ahead);
    else m_camera_ahead = std::min(canonical(m_camera_ahead + way), its.m_most_camera_ahead);
    m_states.step(*this, delta);
    const auto* const part = dynamic_cast<const CAIAttackComponent*>(entity->way(Way::kAIAttack));
    if (m_combos.step(delta, !part || part->m_attacks)) m1A4 = 0;
}

void CQueenAIComponent::attack_ended(const CAttack* attack) {
    CBossAIComponent::attack_ended(attack);
    m1A4 = m_combos.pause();
    m_combos.attack_ended();
}

void CQueenAIComponent::let_attack_go(bool given_up) {
    CBossAIComponent::let_attack_go(given_up);
    m_combos.let_go(given_up);
}

void CQueenAIComponent::order_attacks(AttackAsked& asked, int32_t, bool) const {
    static const StringId kPowerBombs("ITEM_WEAPON_POWER_BOMB_CURRENT");
    const CEntity* const her = target_of(*entity);
    const auto* const inventory = her ? dynamic_cast<const CInventoryComponent*>(her->way(Way::kInventory)) : nullptr;
    m_combos.choose(asked.m_may, m_preset, m_done, inventory ? crt::to_s32(inventory->amount(kPowerBombs)) : 0, m_nothing);
}

void CQueenAIComponent::arc_is_there(CTypedObject& arc) {
    for (auto each = m_arcs.begin(); each != m_arcs.end();) {
        if (each->get() == &arc) return;
        each = each->get() ? each + 1 : m_arcs.erase(each);
    }
    if (m_arcs.size() < kMostArcs) m_arcs.emplace_back(&arc);
}

void CQueenAIComponent::arc_is_gone(const CTypedObject& arc) {
    std::erase_if(m_arcs, [&arc](const ObjectRef& each) { return !each.get() || each.get() == &arc; });
}

void CQueenAIComponent::reset_tile_group(float group) {
    if (g_level_blocks) g_level_blocks->put_back(uint32_t(crt::to_s32(group)));
}

float CQueenAIComponent::factor(uint32_t kinds) const {
    const auto& all = CTunableCharClassQueenAIComponent::s_tunable;
    if (kinds & kBomb) return all.bomb;
    if (kinds & kPowerBomb) return all.power_bomb;
    const bool stunned = action_has(*entity, "Stunned"), staggers = !stunned && action_has(*entity, "Stagger");
    const auto of = [&](float usual, float stagger, float stun) { return stunned ? stun : staggers ? stagger : usual; };
    if (kinds & kWeaponBoost) return g_time_speed == 1.0f ? of(all.boost, all.stagger_boost, all.stunned_boost) : of(all.boost_phase, all.stagger_boost_phase, all.stunned_boost_phase);
    if (kinds & kIceBeam) return kinds & kChargeBeam ? of(all.charged_ice_beam, all.stagger_charged_ice_beam, all.stunned_charged_ice_beam) : of(all.ice_beam, all.stagger_ice_beam, all.stunned_ice_beam);
    if (kinds & kSuperMissile) return of(all.super_missile, all.stagger_super_missile, all.stunned_super_missile);
    return kinds & kMissile ? of(all.missile, all.stagger_missile, all.stunned_missile) : 1.0f;
}

HitResult CQueenAIComponent::met_hit(Hit& hit) {
    static const StringId kHead("head"), kMouths[] = {StringId("mouth"), StringId("mouthup"), StringId("mouthdown")};
    constexpr uint32_t kHurts = kIceBeam | kMissile | kSuperMissile | kWeaponBoost;
    hit.m_damage = canonical(hit.m_damage * factor(hit.m_kinds));
    if (const CLifeComponent* const life = life_of(*entity); life && hit.m_kinds & kPowerBomb && m_staggered_last) hit.m_damage = life->life();
    if (const HitResult answer = CBossAIComponent::met_hit(hit); answer != HitResult::kNothing) return answer;
    if (hit.m_kinds & kSpiderImpulse) {
        if (!action_has(*entity, "Can Be Staggered By Spider Impulse")) return HitResult::kCannotBeHurt;
        start_action(*entity, "staggerspiderimpulse", kAgain);
        end_combo(false);
        return kStaggered;
    }
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    if (!hit.m_touched || !colliders) return HitResult::kNothing;
    const StringId& kind = colliders->kind_of(*hit.m_touched);
    if (hit.m_kinds & kSpinAttack) return hit.m_kinds & kIceBeam && std::find(std::begin(kMouths), std::end(kMouths), kind) != std::end(kMouths) ? HitResult::kNothing : HitResult::kHurt;
    return hit.m_kinds & kHurts && !(kind == kHead) && !action_has(*entity, "Queen Ignore Mouth Damage") ? HitResult::kNothing : HitResult::kNoHarm;
}

void CQueenAIComponent::was_hurt(const Hit& hit) {
    CBossAIComponent::was_hurt(hit);
    if (is_stunned()) m_stun_damage = canonical(m_stun_damage + hit.m_damage);
    const CEntity* const her = target_of(*entity);
    const auto* const ball = her ? dynamic_cast<const CMorphBallMovement*>(her->way(Way::kMorphBallMovement)) : nullptr;
    if (ball && ball->is_inside_queen()) m_damage_inside = canonical(m_damage_inside + hit.m_damage);
    stagger_last();
}

void CQueenAIComponent::stagger_last() {
    const CLifeComponent* const life = life_of(*entity);
    if (!life || !(life->life() <= CTunableCharClassQueenAIComponent::s_tunable.final_stagger_life) || m_staggered_last || !action_has(*entity, "Can Be Staggered")) return;
    m_staggered_last = true;
    const bool far = is_far_from_place();
    if (!start_action(*entity, far ? "staggermidinit" : "staggerinit")) return;
    stand_at(far ? Vector3{canonical(m_place.x + kStaggersAhead), m_place.y, m_place.z} : m_place);
    m_ahead = 0;
    end_combo(false);
}

// A stage begins with a stagger: as if from a blow when a hit did it, and another one when she is on her way.
StringId CQueenAIComponent::angry_action() const {
    const float ahead = canonical(entity->place.place().x - m_place.x);
    if (ahead >= kFar && ahead < 650) return StringId("staggermidinit");
    const auto* const life = dynamic_cast<const CEnemyLifeComponent*>(life_of(*entity));
    return StringId(life && life->m_is_being_hit ? "staggerinit" : "staggernoimpactinit");
}

bool CQueenAIComponent::may_get_angry() const {
    if (entity->way(Way::kAnimation) && (action_has(*entity, "Stagger") || !action_has(*entity, "Can Be Staggered"))) return false;
    const CEntity* const her = target_of(*entity);
    const auto* const ball = her ? dynamic_cast<const CMorphBallMovement*>(her->way(Way::kMorphBallMovement)) : nullptr;
    return !ball || !ball->is_inside_queen();
}

void CQueenAIComponent::got_angry() {
    if (is_stunned()) end_stun();
    end_combo(true);
    if (!m_has_place) return;
    stand_at(is_far_from_place() ? Vector3{canonical(m_place.x + kStaggersAhead), m_place.y, m_place.z} : m_place);
    m_ahead = 0;
}

float CQueenAIComponent::life_gone() const {
    if (!CTunableCharClassQueenAIComponent::s_tunable.life_feedback_by_stages) return CBossAIComponent::life_gone();
    if (m_angry_at > 0) return 1;
    const CLifeComponent* const life = life_of(*entity);
    if (!life) return 0;
    const CCharClassQueenAIComponent& its = settings();
    const float most = life->most(), share = its.preset_from(m_preset);
    const float from = share > 0 ? canonical(share * most) : most, to = m_preset < its.m_presets - 1 ? canonical(its.preset_from(m_preset + 1) * most) : 0.0f;
    const float left = canonical(life->life() - to), all = canonical(from - to), value = its.m_life_stagger_value, factor = its.m_life_stagger_factor;
    if (m_preset < 1 || !(value > 0) || !(factor > 0)) return canonical(1.0f - canonical(left / all));
    const float gone = canonical(all - left);
    if (gone <= value) return canonical(factor * canonical(gone / value));
    return canonical(factor + canonical(canonical(1.0f - factor) * canonical(canonical(gone - value) / canonical(all - value))));
}

void CQueenAIComponent::stand_at(const Vector3& there) {
    entity->place.put_at(there);
    entity->was_placed = true;
}

namespace {

float distance(const Vector3& a, const Vector3& b) {
    const float x = canonical(a.x - b.x), y = canonical(a.y - b.y), z = canonical(a.z - b.z);
    return canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z))));
}

}  // namespace

bool CQueenAIComponent::is_far_from_place() const { return distance(m_place, entity->place.place()) >= kFar; }

void CQueenAIComponent::end_combo(bool forgets_last) {
    m_combos.end(forgets_last);
    m1A4 = 0;
}

void CQueenAIComponent::happened(int16_t kind, NamedValues* arguments) {
    CBossAIComponent::happened(kind, arguments);
    if (kind == 16) {                                // after a stagger: she bites Samus before her
        const CEntity* const her = target_of(*entity);
        if (!her) return;
        const Vector3 there = her->place.place(), here = entity->place.place();
        const float ahead = canonical(there.x - here.x);
        if (ahead >= 0 && ahead <= 1575 && canonical(there.y - here.y) <= 0) start_action(*entity, "staggergiantbite");
    } else if (kind == 17 && m_has_place && (m_ahead == 0 || m_ahead == 1)) {   // at rest she is just where she belongs
        constexpr float kNear = 0.1f;
        const Vector3 there = m_ahead == 0 ? m_place : Vector3{canonical(m_place.x + kAhead), m_place.y, m_place.z};
        if (!(canonical(distance(entity->place.place(), there) - kNear) <= 0)) stand_at(there);
    } else if (kind == 34) {
        if (m_fails_for == 0) start_action(*entity, "attacksynchrofailend", kOnlyAfter);
    } else if (kind == 61) {
        if (!m_staggered_last || m_bites >= CTunableCharClassQueenAIComponent::s_tunable.final_stagger_max_bites || !entity->way(Way::kAnimation)) return;
        start_action(*entity, "staggergiantbitetostagger");
        ++m_bites;
    } else if (kind == 73 && is_in_pull()) {
        m_states.ask(*this, kUsual);
    }
}

void CQueenAIComponent::countered(CEntity&) {
    m_fails_for = settings().m_time_to_fail;
    stand_at(entity->place.place());
}

void CQueenAIComponent::took_life(float much, CEntity& of, const Hit& hit) {
    if (!(much > 0) && !action_has(*entity, "Queen Roar Attack")) return;
    if (is_stunned()) return end_stun();
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    if (colliders && hit.m_by_collider && colliders->kind_of(*hit.m_by_collider) == kPlasmaArc) arc_took_life(much, of);
}

void CQueenAIComponent::arc_took_life(float much, CEntity& of) {
    static const StringId kAbility("ABILITY");
    if (!(much > 0) && !action_has(*entity, "Queen Roar Attack")) return;
    const auto* const abilities = dynamic_cast<const CAbilityComponent*>(of.part(kAbility));
    if (const CAbilityEnergyShield* const armor = abilities ? abilities->armor() : nullptr; armor && armor->state() == CAbility::kActive) return;
    if (!action_has(*entity, "Queen Ignore Plasma Arc Damage")) m_combos.samus_was_hit();
}

HitResult CQueenAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    static const StringId kDamage("fDamageQueenPlasmaArc");
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    if (colliders && hit.m_by_collider && colliders->kind_of(*hit.m_by_collider) == kPlasmaArc) {
        hit.m_kinds |= kAntiScrewAttack;
        hit.m_damage_name = kDamage;
        hit.m_damage = CTunableCharClassAttackComponent::s_tunable.queen_plasma_arc;
    }
    hit.m_turns_to = Vector3{0, -std::numbers::pi_v<float> / 2, 0};
    return CAIAttackComponent::hurt(who, hit, theirs);
}

bool CQueenAttackComponent::throws_back(const CEntity& who, const Touch& touch) const {
    static const StringId kBody("body");
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    const Collider* const mine = touch.m_collider.get();
    if (!colliders || !mine || !(colliders->kind_of(*mine) == kBody)) return false;
    const CLifeComponent* const life = life_of(who);
    const CAbilityEnergyShield* const armor = lightning_armor_of_player();
    if (!(life && life->cannot_be_hurt()) && !(armor && armor->state() == CAbility::kActive)) return false;
    const auto* const samus = dynamic_cast<const CPlayerMovement*>(who.way(Way::kSamusMovement));
    if (samus && !samus->cannot_steer()) return true;
    const auto* const input = who.way(Way::kMorphBallMovement) ? dynamic_cast<const CInputComponent*>(who.way(Way::kInput)) : nullptr;
    return input && !input->m_ignored.to_right && !input->m_ignored.to_left;
}

HitResult CQueenAttackComponent::touched(CEntity& who, const Touch& touch, Collider* theirs, bool) {
    return CAIAttackComponent::touched(who, touch, theirs, throws_back(who, touch));
}

CTypedObject* CQueenAIComponent::create_combo(float stage, const char* name) { return m_combos.create(crt::to_s32(stage), name); }

CTypedObject* CQueenAIComponent::add_combo_attack(float stage, const char* combo, const char* attack, CTypedObject* after) {
    const std::pair<const char*, CAttack*> all[] = {
        {"Crushing", &m_crushing}, {"PlasmaArcCeiling", &m_ceiling}, {"PlasmaArcFloor", &m_floor}, {"PlasmaArcFloor2Wall", &m_floor_to_wall}, {"PlasmaArcCeiling2Wall", &m_ceiling_to_wall},
        {"PlasmaArcWallUp", &m_wall_up}, {"PlasmaArcWallDown", &m_wall_down}, {"PlasmaBalls", &m_plasma_balls}, {"ShakingJump", &m_shaking_jump}, {"ShakingJumpCeiling", &m_shaking_jump_ceiling},
        {"Roar", &m_roar}, {"ShortAssault", &m_short_assault}, {"WalkFront", &m_walk_front}, {"WalkBack", &m_walk_back}, {"Nothing", &m_nothing},
        {"PlasmaArcCeilingSingle", &m_ceiling_single}, {"PlasmaArcFloorSingle", &m_floor_single}, {"PlasmaArcWallUpSingle", &m_wall_up_single}, {"PlasmaArcWallDownSingle", &m_wall_down_single},
        {"PlasmaArcCeiling2WallSingle", &m_ceiling_to_wall_single}, {"ShortAssaultAbuse", &m_short_assault_abuse}, {"CrushingAbuse", &m_crushing_abuse},
        {"PlasmaArcFloor2Wall_FloorDisappear", &m_floor_to_wall_floor_goes}, {"PlasmaArcCeiling2Wall_CeilingDisappear", &m_ceiling_to_wall_ceiling_goes}, {"PlasmaArcFloorSlow", &m_floor_slow}};
    const auto its = std::find_if(std::begin(all), std::end(all), [attack](const auto& each) { return std::strcmp(each.first, attack) == 0; });
    return m_combos.add(crt::to_s32(stage), combo, its == std::end(all) ? nullptr : its->second, dynamic_cast<CQueenComboAttack*>(after));
}

}  // namespace msr::game
