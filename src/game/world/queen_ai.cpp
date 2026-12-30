#include "game/world/queen_ai.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/lua/lua_api.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/declare.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/ai_attack_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/inventory_component.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassQueenAIComponent::s_class = a_class<CCharClassQueenAIComponent, CCharClassBossAIComponent>("CCharClassQueenAIComponent");
constinit CClass CQueenAIComponent::s_class = a_class<CQueenAIComponent, CBossAIComponent>("CQueenAIComponent");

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

void CQueenAIComponent::renew() {
    CBossAIComponent::renew();
    m_arcs.clear();
    m_balls.clear();
    m_combos.begin_anew();
    m_ahead = 0;
}

void CQueenAIComponent::put_away() {
    CBossAIComponent::put_away();
    m_combos.clear();
}

void CQueenAIComponent::step(float delta) {
    CBossAIComponent::step(delta);
    const CCharClassQueenAIComponent& its = settings();
    const float way = canonical(its.m_camera_speed * delta);
    if (m_arcs.empty()) m_camera_ahead = std::max(canonical(m_camera_ahead - way), its.m_least_camera_ahead);
    else m_camera_ahead = std::min(canonical(m_camera_ahead + way), its.m_most_camera_ahead);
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

void CQueenAIComponent::reset_tile_group(float) { log_once("A group of blocks isn't put back in the Queen's fight, as that isn't ported"); }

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
