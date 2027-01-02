#include "game/world/ability_component.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <string_view>
#include <utility>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/shared_effects.h"
#include "game/menus/hud.h"
#include "game/menus/panels_lock.h"
#include "game/menus/placement.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/ball_movement.h"
#include "game/world/billboard_component.h"
#include "game/world/billboard_group.h"
#include "game/world/billboard_parts.h"
#include "game/world/boss_ai.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/energy_shield.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/grab_component.h"
#include "game/world/gun_component.h"
#include "game/world/item_life.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
#include "game/world/player_change.h"
#include "game/world/reserve_tanks.h"
#include "game/world/samus_movement.h"
#include "game/world/scanning_pulse.h"
#include "game/world/special_energy_component.h"
#include "game/world/sub_areas.h"
#include "game/world/swarm_controller.h"

namespace msr::game {
namespace {


const StringId kWeakens("sedebuf");                      // the burst as a blow takes her abilities
const StringId& her_effect() { static const StringId kIt("specialab"); return kIt; }

bool plays_samus() {
    const CEntity* const player = game_entities().m_player.get();
    return player && dynamic_cast<const CSamusMovement*>(player->way(Way::kPlayerMovement));
}

}  // namespace

constinit CClass CCharClassAbilityComponent::s_class = a_class<CCharClassAbilityComponent, CCharClassComponent>("CCharClassAbilityComponent");
constinit CClass CAbilityComponent::s_class = a_class<CAbilityComponent, CComponent>("CAbilityComponent");

void CCharClassAbilityComponent::declare(Declare<CCharClassAbilityComponent>& d) {
    using C = CCharClassAbilityComponent;
    d.property<&C::m_locks_on>("m_bAutoLockOnMelee", true);
    d.field<&C::m_kill_effect>("m_sMeleeKillFX", "system/fx/generic/energyblocksuc.bcptl");
    d.field<&C::m_kill_sound>("m_sMeleeKillSound", "");
}

void CAbilityComponent::declare(Declare<CAbilityComponent>& d) {
    using C = CAbilityComponent;
    d.property<&C::m_accurate_aiming>("m_bAccurateAiming", false);
    d.function<&C::unlock_ability>("SetAbilityUnlocked");
    d.function<&C::is_ability_active>("IsAbilityActive");
    d.function<&C::has_any_ability>("IsAnyAbilityUnlocked");
    d.function<&C::choose_ability>("TrySetSelectedAbility");
    d.field<&C::m_block_effect>("m_sBlockSyncFX", "blocksync");
    d.field<&C::m_electric_costs>("m_bElectricMeleeSPConsumption", true);
}

CAbilityComponent::~CAbilityComponent() {
    if (CInputComponent* const heard = input_of(entity)) heard->remove(m_hears);
}

void CAbilityComponent::prepare() {
    if (CInputComponent* const heard = m_hears.m_part ? input_of(m_hears.m_part->entity) : nullptr) heard->remove(m_hears);
    if (CInputComponent* const heard = input_of(entity)) heard->add(m_hears);
    m_hears.m_part = this;
    for (const auto& each : m_abilities) each->prepare();
}

void CAbilityComponent::stops_playing(CEntity* next) {
    hear_of(next);
    for (const auto& each : m_abilities) each->stops_playing(next);
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX)); effects && effects->effect(kWeakens)) {
        effects->activate(kWeakens, false, false);
        effects->enable(kWeakens, false, true);
    }
}

void CAbilityComponent::hear_of(CEntity* next) {
    if (CInputComponent* const heard = m_hears.m_part ? input_of(m_hears.m_part->entity) : nullptr) heard->remove(m_hears);
    m_hears.m_part = nullptr;
    CInputComponent* const theirs = input_of(next);          // FIX (A): the original reads through null without a next one
    if (!theirs) return;
    theirs->add(m_hears);
    m_hears.m_part = theirs;
}

int32_t CAbilityComponent::call(FunctionCall& given) {
    static const StringId kAdd("AddAbility");
    if (given.function != kAdd) return CComponent::call(given);
    char name[MemoryStream::kText + 1];
    given.arguments.read_text(name);
    const StringId its(name);
    CAbility* one = ability(its);
    if (!one) {
        std::unique_ptr<CAbility> made = make_ability(its);
        if (!made) return 0;
        made->begin(*this);
        one = m_abilities.emplace_back(std::move(made)).get();
    }
    return one->take_arguments(given);
}

void CAbilityComponent::step(float delta) {
    CComponent::step(delta);
    if (!is_enabled || !entity || !entity->on || !entity->in_play() || cutscene_is_playing()) return;
    if (std::exchange(m_is_allowed, g_game->m13CC) && !m_is_allowed) choose(nullptr, true), turn_all_off(true);
    see_whether_allowed(delta);
    const CInputComponent* const input = input_of(entity);
    if (input && !input->is_input_ignored()) hear_input();
    if (std::exchange(m_began_to_aim, false) && m_was_refused) m_was_refused = false, m_refused_for = 0;
    step_button(delta);
    step_blow(delta);
    for (const auto& each : m_abilities) each->step(delta);
}

void CAbilityComponent::hear_input() {
    if (m_is_allowed) {
        bool pressed = false;
        for (const PlayerActionMessage& each : m_hears.m_messages) pressed = pressed || (each.event == InputEvent::kPressed && each.action == PlayerAction::kMelee);
        if ((pressed || m_waits) && may_strike()) m_waits = false, strike();
        hear_abilities();
    }
    m_hears.m_messages.clear();
}

// --- the abilities ---

CAbilityComponent* abilities_of(const CEntity& player) {
    static const StringId kPart("ABILITY");
    return dynamic_cast<CAbilityComponent*>(player.part(kPart));
}

// FIX (A): without a game there is no blackboard.
void CAbilityComponent::begin_play() {
    if (g_game) player_is_reset(g_game->m_board);
}

void CAbilityComponent::begins_to_play(CEntity*) {
    renew();
    for (const auto& each : m_abilities) each->begins_to_play();
}

void CAbilityComponent::left(ScenarioEntities&) {
    for (const auto& each : m_abilities) each->left();
    show_weakness(false, false);
}

void CAbilityComponent::player_is_reset(Blackboard&) {
    turn_all_off(true);
    for (const auto& each : m_abilities) each->settle();
    choose(nullptr, false);
    choose_any();
    show_weakness(false, false);
}

void CAbilityComponent::level_changed() {
    if (!g_game->m13CC) choose(nullptr, true), turn_all_off(true);
    for (const auto& each : m_abilities) each->renew();
    m_button_seconds = 0;
    m_disabled_for = -1.0f;
    const CEntity* const ball = game_entities().m_second_player.get();
    if (auto* const effects = ball ? dynamic_cast<CFXComponent*>(ball->way(Way::kFX)) : nullptr) effects->enable(kWeakens, false, true), effects->activate(kWeakens, false, false);
}

void CAbilityComponent::show_weakness(bool weak, bool ends) {
    static const StringId kEnds("sereset"), kPart("C01_SPEnergy");
    const CEntity* const player = game_entities().m_player.get();
    if (auto* const effects = player ? dynamic_cast<CFXComponent*>(player->way(Way::kFX)) : nullptr) {
        const StringId& burst = weak ? kWeakens : kEnds;
        if (HeldEffect* const its = weak || ends ? effects->effect(burst) : nullptr) {
            effects->enable(burst, true, true);
            effects->activate(burst, true, false);
            its->m_object.m_with_scene = entity->drift_factor != 1.0f;
            its->m_object.m_least_speed = entity->drift_factor;
        }
        if (weak) effects->show_weak(0.4f);
        else effects->end_weak();
    }
    for (const EntityHandle& each : {game_entities().m_first_player, game_entities().m_second_player})
        if (auto* const model = each.get() ? dynamic_cast<CModelUpdaterComponent*>(each.get()->way(Way::kModelUpdater)) : nullptr) model->show_part(kPart, weak);
}

void CAbilityComponent::turned_off() {
    if (m_was_refused) m_was_refused = false, m_refused_for = 0;
}

CAbility* CAbilityComponent::ability(const StringId& name) const {
    for (const auto& each : m_abilities)
        if (each->m_kind->m_name == name) return each.get();
    return nullptr;
}

void CAbilityComponent::unlock_ability(const char* name, bool unlocked) {
    if (CAbility* const its = ability(StringId(name))) its->unlock(unlocked);
}

bool CAbilityComponent::is_ability_active(const char* name) {
    const CAbility* const its = ability(StringId(name));
    return its && its->state() == CAbility::kActive;
}

bool CAbilityComponent::has_any_ability() {
    return std::ranges::any_of(m_abilities, [](const auto& each) { return each->is_unlocked(); });
}

bool CAbilityComponent::choose_ability(const char* name, bool sounds, bool tells) {
    CAbility* const its = ability(StringId(name));
    if (!its || !its->m_can_be_chosen || !its->is_unlocked()) return false;
    const bool is_another = its != m_chosen;
    choose(its, tells);
    if (sounds && is_another) call_script("OnAbilityTypeChanged");
    return true;
}

// Neither a hold nor the Queen's inside goes back afterwards to the one from before it. For choosing 0x002BE470 and 0x0033DD6C,
// for turning on 0x002BFD5C and 0x00341224, for turning off 0x002BFD6C and 0x00341ACC,
// for turning all off 0x002BF110 and 0x00340928, all alike.
void CAbilityComponent::forget_ability_before() {
    if (CGrabComponent* const holds = grab_of(*entity)) holds->m_ability_before = StringId("");
    if (auto* const ball = dynamic_cast<CMorphBallMovement*>(entity->way(Way::kMorphBallMovement))) ball->m_ability_before = StringId("");
}

// Also if this one was chosen already.
void CAbilityComponent::choose(CAbility* next, bool tells) {
    if (next && !next->is_unlocked()) return;
    const bool is_another = next != m_chosen;
    m_chosen = next;
    if (tells && is_another) script::call("guicallbacks.OnSelectedAbilityChanged", {entity->name.c_str(), next ? next->m_kind->m_name.c_str() : ""});
    forget_ability_before();
}

void CAbilityComponent::choose_if_there(const StringId& name) {
    if (CAbility* const its = ability(name)) choose(its, true);
}

void CAbilityComponent::let_use(const StringId& name, bool may) {
    if (CAbility* const its = ability(name)) its->make_available(may), its->m_can_be_chosen = may;
}

void CAbilityComponent::go_back_to(StringId& before) {
    static const StringId kAll[] = {StringId("PhaseDisplacement"), StringId("ScanningPulse"), StringId("EnergyShield"), StringId("EnergyWave")};
    if (!before.empty()) {
        choose_if_there(StringId(before));
        before = StringId("");
    }
    if (const CSpecialEnergyComponent* const aeion = aeion_of(*entity); aeion && aeion->amount() == 0)
        for (const StringId& name : kAll)
            if (CAbility* const each = ability(name)) each->turn_off(false);
}

void CAbilityComponent::choose_any() {
    static const StringId kInOrder[] = {StringId("EnergyWave"), StringId("EnergyShield"), StringId("PhaseDisplacement"), StringId("ScanningPulse")};
    if (m_chosen && m_chosen->is_unlocked()) return;
    m_chosen = nullptr;
    for (const StringId& name : kInOrder)
        if (CAbility* const its = ability(name); its && its->is_unlocked()) return choose(its, true);
}

void CAbilityComponent::turn_all_off(bool in_any_case) {
    const auto are_on = std::ranges::count_if(m_abilities, [](const auto& each) { return each->is_on(); });
    for (const auto& each : m_abilities)
        if (are_on && (in_any_case || each->can_be_turned_off())) each->turn_off(are_on <= 1);
    if (are_on > 1) show_effect({1, 1, 1, 1});
    forget_ability_before();                                 // also if none was on
}

void CAbilityComponent::use_aeion(float amount) {
    constexpr float kLeast = 0x1p-23f;                       // of which the bits are compared
    CSpecialEnergyComponent* const aeion = aeion_of(*entity);
    if (!aeion) return;
    if (aeion->amount() <= amount) amount = aeion->amount();
    if (std::bit_cast<int32_t>(amount) > std::bit_cast<int32_t>(kLeast)) aeion->use(amount);
}

HeldEffect* CAbilityComponent::show_effect(const Color& color) {
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    HeldEffect* const its = effects ? effects->effect(her_effect()) : nullptr;
    if (!its || !its->m_object.particles()) return nullptr;
    effects->enable(her_effect(), true, true);
    effects->activate(her_effect(), true, false);
    its->m_object.m_with_scene = false;
    its->m_object.set_mix_color(0, {color.r, color.g, color.b, color.a});
    return its;
}

// FIX (A): the original keeps a pointer, which nothing says is still good.
void CAbilityComponent::hide_effect(HeldEffect& effect) {
    for (const EntityHandle& one : {game_entities().m_first_player, game_entities().m_second_player}) {
        const CEntity* const whose = one.get();
        const auto* const effects = whose ? dynamic_cast<const CFXComponent*>(whose->way(Way::kFX)) : nullptr;
        if (effects && std::ranges::any_of(effects->m_kept, [&](const CFXComponent::Kept& each) { return each.m_effect == &effect; })) return effect.set_on(false);
    }
}

void CAbilityComponent::cutscene_begins() {
    static const StringId kPulse("ScanningPulse");
    allow(false);
    if (auto* const its = dynamic_cast<CAbilityScanningPulse*>(ability(kPulse)); its && its->is_unlocked()) its->hide(false);
}

void CAbilityComponent::disable_for(float seconds) {
    if (m_disabled_for <= 0 && seconds > 0) call_script("OnBeginAbilitiesDisabled");
    m_disabled_for = seconds;
    if (seconds > 0) show_weakness(true, false), call_script("OnResetAbilitiesDisabled");
    allow(false, true);
    if (CHUD* const hud = hud_in_play()) hud->take_abilities();
}

void CAbilityComponent::see_whether_allowed(float delta) {
    if (m_disabled_for > 0) {
        m_disabled_for = crt::canonical(m_disabled_for - delta);
        if (m_disabled_for <= 0) {
            show_weakness(false, true);
            call_script("OnEndAbilitiesDisabled");
            if (CHUD* const hud = hud_in_play()) hud->m_abilities_are_taken = false;
        }
        return allow(false, true);
    }
    const CEntity* const player = game_entities().m_player.get();
    if (!player) return allow(false);                        // FIX (A): the original reads through null
    const CInputComponent* const input = input_of(player);
    const bool is_deaf = input && input->is_input_ignored() && !(g_sub_areas && g_sub_areas->crossing() == SubAreas::Crossing::kFaded);
    allow(!action_has(*player, "Ignore Ability Activation") && !is_deaf && !scenario_is_loading() && !g_game->m_request.m_asked);
}

void CAbilityComponent::allow(bool allowed, bool turns_off) {
    if (m_can_be_used == allowed) return;
    if (allowed) unlock_panels_for_abilities();
    else {
        m_button_seconds = 0, m_button_is_down = false;
        stop_cancel_hum();
    }
    m_can_be_used = allowed;
    for (const auto& each : m_abilities)
        if (each->settle(); turns_off) each->turn_off(true);
}

// The last of the messages chooses.
void CAbilityComponent::hear_abilities() {
    const char* name = nullptr;
    bool is_pressed = false, is_held = false, aims = false;
    for (const PlayerActionMessage& each : m_hears.m_messages) {
        if (each.event == InputEvent::kPressed) {
            if (each.action == PlayerAction::kActivateAbility) is_pressed = true;
            if (each.action == PlayerAction::kSelectAbilityLeftRight) name = each.value > 0 ? "EnergyWave" : "EnergyShield";
            if (each.action == PlayerAction::kSelectAbilityUpDown) name = each.value > 0 ? "ScanningPulse" : "PhaseDisplacement";
        } else if (each.event == InputEvent::kHeld) {
            const auto action = static_cast<uint16_t>(each.action);
            if (action == 0x10 || action == 0x40) aims = true;
            if (each.action == PlayerAction::kActivateAbility) is_held = true;
        }
    }
    if (!std::exchange(m_aims, aims) && aims) m_began_to_aim = true;
    const bool was_down = std::exchange(m_button_is_down, m_button_is_down ? is_held : is_pressed);
    if (was_down && !m_button_is_down && !m_was_refused) release_button();
    m_button_seconds = m_button_is_down ? crt::canonical(m20 / game_speed() + m_button_seconds) : 0;
    if (name && !m_was_refused) choose_ability(name, true, true);
}

void CAbilityComponent::release_button() {
    constexpr float kLeast = 0x1.4f8b58p-17f;                // 1e-5
    if (!(CTunableAbilityComponent::s_tunable.hold_to_start_deactivating_all > m_button_seconds) || !m_chosen) return;
    if (m_chosen->is_on()) {
        if (m_chosen->can_be_turned_off()) m_chosen->turn_off(true), forget_ability_before();
        else show_refusal(false, true), refuse();
        return;
    }
    const CSpecialEnergyComponent* const aeion = aeion_of(*entity);
    if (!aeion) return;                                      // FIX (A): the original reads through null
    static const StringId kScanPulse("ScanningPulse");       // which costs all at once, and what is in her Reserve Tank doesn't count for it here
    if ((m_chosen->m_kind->m_name == kScanPulse ? aeion->amount() : aeion_with_tank(*aeion)) < std::max(m_chosen->m_cost, kLeast)) return show_refusal(true, false);
    if (m_chosen->can_be_turned_on()) m_chosen->turn_on(), forget_ability_before();
    else show_refusal(false, false), refuse();
}

void CAbilityComponent::show_refusal(bool too_little, bool cannot_stop) const {
    static const StringId kPulse("ScanningPulse");
    const StringId& name = m_chosen->m_kind->m_name;
    if (CHUD* const hud = hud_in_play()) hud->refuse_ability(name, too_little, cannot_stop && name == kPulse);
}

void CAbilityComponent::refuse() {
    if (m_was_refused) return;
    m_was_refused = true;
    m_refused_for = 0;
}

void CAbilityComponent::step_button(float delta) {
    m_refused_for = crt::canonical(m_refused_for + delta);
    if (m_was_refused) {
        if (m_refused_for > 0.1f) m_was_refused = false, m_refused_for = 0;
        return;
    }
    if (!m_button_is_down || !(m_button_seconds >= CTunableAbilityComponent::s_tunable.hold_to_complete_deactivating_all)) return;
    if (std::ranges::count_if(m_abilities, [](const auto& each) { return each->is_unlocked(); }) < 2) return;
    turn_all_off(false);
    m_button_is_down = false;
    m_button_seconds = 0;
}

// --- the blow ---

namespace {

const StringId& blow_collider(uint32_t blow) {
    static const StringId kPlain("Melee"), kElectric("ElectricMelee");
    return blow == CAbilityComponent::kElectricBlow ? kElectric : kPlain;
}

// @ 0x00301920
const StringId& effect_of_blow(uint32_t blow, bool in_time) {
    static const StringId kNames[2][2] = {{StringId("system/fx/hits/melee.bcptl"), StringId("system/fx/hits/meleesuc.bcptl")},
                                          {StringId("system/fx/generic/energyblock.bcptl"), StringId("system/fx/generic/energyblocksuc.bcptl")}};
    return kNames[blow == CAbilityComponent::kElectricBlow][in_time];
}

float reach_of(Collider& hers) {
    if (hers.m_bounds_are_old) hers.find_bounds();
    const float wide = hers.m_bounds.most.x - hers.m_bounds.least.x, high = hers.m_bounds.most.y - hers.m_bounds.least.y;
    return (wide > high ? wide : high) * 0.5f;
}

}  // namespace

CAbilityEnergyShield* CAbilityComponent::armor() const {
    static const StringId kArmor("EnergyShield");
    return dynamic_cast<CAbilityEnergyShield*>(ability(kArmor));
}

uint32_t CAbilityComponent::kinds_of_blow() const { return m_blow == kElectricBlow ? kMelee | kElectricMelee : uint32_t(kMelee); }

void CAbilityComponent::call_script(const char* function, CScriptComponent::Values values) const {
    if (auto* const script = dynamic_cast<CScriptComponent*>(entity->way(Way::kScript))) script->call_own(function, values);
}

void CAbilityComponent::show_trail(bool on, bool end) const {
    static const StringId kTrail("meleetrail"), kEnd("meleetrailend"), kElectricTrail("meleetrailelectric"), kElectricEnd("meleetrailendelectric");
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (!effects) return;
    const bool electric = m_blow == kElectricBlow;
    effects->enable(electric ? kElectricTrail : kTrail, on, true);
    effects->enable(electric ? kElectricEnd : kEnd, end, true);
}

void CAbilityComponent::happened(int16_t kind, NamedValues& with) {
    static const StringId kEnabled("EnabledFX");
    if (kind != 28) return;                          // 38 comes here, too, and does nothing
    int32_t which = 0;
    with.get(kEnabled.hash(), &which);
    show_trail((which & 0xFF) == 1, (which & 0xFF) == 2);
}

// As the ball she needs room to stand up, and doesn't strike from what it holds on to. Nor as it flies off by the Spider Boost.
bool CAbilityComponent::may_strike() {
    bool may = true;
    if (!plays_samus()) {
        const auto* const ball = dynamic_cast<const CMorphBallMovement*>(entity->way(Way::kMorphBallMovement));
        RoomForSamus room;
        may = ball && ball->moves_as != BallWay::kHolds && ball->moves_as != BallWay::kFlies && !ball->is_inside_queen() && find_room_for_samus(game_entities(), room, false);
    }
    if (may && !action_has(*entity, "Ignore Melee"))
        return !(crt::canonical(m_struck_at + CTunableAbilityComponent::s_tunable.min_time_between_melee) > g_game->m_game_time);
    if (action_has(*entity, "Turn")) m_waits = true;
    return false;
}

// With the Lightning Armor on it is an electric one.
void CAbilityComponent::strike() {
    if (!plays_samus()) {
        ask_for_samus(*g_game, true, false, StandsUp::kUpright, StringId(), true);
        m_waits = true;
        if (!plays_samus()) return;
    }
    m_waits = false;
    if (!start_action_of_blow()) return;
    const CAbilityEnergyShield* const shield = armor();
    m_blow = shield && shield->state() == CAbility::kActive ? kElectricBlow : kPlainBlow;
    if (m_blow == kElectricBlow) call_script("OnElectricMeleeStart");
    mark(true);
    if (auto* const gun = dynamic_cast<CGunComponent*>(entity->way(Way::kGun))) gun->end_charge(false);
    if (auto* const movement = dynamic_cast<CSamusMovement*>(entity->way(Way::kSamusMovement))) {
        movement->let_go_of_grapple(true);
        const float to = movement->look.x;                   // she may still turn: then she has turned
        if (crt::canonical(entity->place.angles().y * to) < 0 && !action_has(*entity, "Hang"))
            entity->place.take_angles({0, float(int(to > 0) - int(to < 0)) * (std::numbers::pi_v<float> / 2), 0});
    }
    if (auto* const aim = dynamic_cast<CAimComponent*>(entity->way(Way::kAim))) {
        aim->lock_on(nullptr);
        aim->hide_laser();
    }
    m_struck_angle = entity->place.angles().y;
    m_struck_at = g_game->m_game_time;
    m_struck.clear();
}

// FIX (A): without a movement of hers the original reads through null.
bool CAbilityComponent::start_action_of_blow() {
    const CAnimationComponent* const its = animation_of(*entity);
    if (!its) return false;
    const auto* const movement = dynamic_cast<const CSamusMovement*>(entity->way(Way::kSamusMovement));
    const char* name = "melee";
    if (its->m_tree && its->m_tree->plays("mb2", false)) name = "meleemb";
    else if (action_has(*entity, "Hang")) name = "meleehang";
    else if (movement && movement->in_air) name = "meleefall";
    if (plays_action(*entity, name)) start_action(*entity, "relax", kOnlyAfter);
    const uint32_t flags = (action_has(*entity, "Force Melee Action") ? kOnlyAfter : 0) | (m_struck_at == kAgainAtOnce ? kAgain : 0);
    return start_action(*entity, name, flags);
}

// It costs Aeion by itself, too, but by the game's own numbers none.
void CAbilityComponent::mark(bool begun) {
    if (m_begun == begun) return;
    m_begun = begun;
    if (begun) m_seconds = 0, use_aeion(CTunableAbilityComponent::s_tunable.energy_used_on_block);
    else if (auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision))) colliders->as_in_file();
}

// In the air a blow ends when she turns round.
void CAbilityComponent::step_blow(float delta) {
    bool strikes = action_has(*entity, "Melee");
    if (m_begun && !strikes) mark(false);
    else if (m_begun) m_seconds = crt::canonical(m_seconds + delta);
    const auto* const movement = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    if (strikes && movement && movement->in_air) {
        const float angle = entity->place.angles().y;
        if ((m_struck_angle > 0 && angle < 0) || (m_struck_angle < 0 && angle > 0)) {
            start_action(*entity, "fall", action_has(*entity, "Ignore Priority Of Fall On Change Dir") ? kOnlyAfter : 0);
            strikes = false;
        }
    }
    if (m_blow == 0) return;
    if (strikes) return strike_touched();
    show_trail(false, false);
    m_blow = 0;
}

void CAbilityComponent::strike_touched() {
    bool checks = false;
    const ActionCall::Span* const tag = action_tag(*entity, "Melee Damage");
    if (!tag || !tag->arguments || !tag->arguments->get(name_hash("CheckCollider"), &checks) || !checks) return;
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    Collider* const hers = colliders ? colliders->find(blow_collider(m_blow)) : nullptr;
    if (!hers || !hers->m_shape || !g_level_shapes) return;   // FIX (A): the original reads a shape and a level through null
    EightTouches touches;
    if (g_level_shapes->m_space.test_shape(kHittableEnemyNoAutoaim | kHittableEnemy, *hers->m_shape, hers->m_place, &touches)) strike_all(*hers, touches);
}

// FIX (A): the original has room for eight that one blow strikes, and writes on past it. One of a swarm stands where
// its group is.
void CAbilityComponent::strike_all(Collider& hers, const EightTouches& touches) {
    for (uint32_t i = 0; i < touches.m_count; ++i) {
        const Collider* const its = touches.m_touches[i].m_collider.get();
        const auto* const part = its ? dynamic_cast<const CCollisionComponent*>(its->m_part) : nullptr;
        if (!part || !part->entity) continue;
        CEntity& who = *part->entity;
        if (std::ranges::find(m_struck, &who) != m_struck.end()) continue;
        const BillboardGroup* const group = group_at(who, its);
        if (!reaches(who, group ? group->place() : who.place.place())) continue;
        if (strike_one(who, &hers, touches.m_touches[i]) != Struck::kNothing) m_struck.push_back(&who);
    }
}

// She strikes ahead and up: not what is more than so far below or behind her.
bool CAbilityComponent::reaches(const CEntity& who, const Vector3& at) const {
    const auto* const ai = dynamic_cast<const CAIComponent*>(who.way(Way::kAI));
    const auto* const settings = ai ? ai->own() : nullptr;
    bool only_ahead = settings && settings->m_struck_only_ahead;
    if (!only_ahead && entity->way(Way::kSamusMovement) && action_has(*entity, "Hang")) {
        const auto* const moves = dynamic_cast<const CMovementComponent*>(who.way(Way::kMovement));
        only_ahead = (settings && settings->m_struck_only_ahead_hanging) || (moves && !moves->is_flying());
    }
    return blow_reaches(entity->place.place(), entity->place.angles(), at, only_ahead);
}

bool blow_reaches(const Vector3& from, const Vector3& angles, const Vector3& at, bool only_ahead) {
    constexpr float kLeast = -0x1.eaee9p-2f;         // the sine of -0.5
    constexpr Vector3 kWay{0x1.c4dbc6p-1f, 0x1.ddc20cp-2f, 0};
    const Vector3 way{at.x - from.x, at.y - from.y, at.z - from.z};
    const float share = 1.0f / (std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z) + 0x1.a36e2ep-14f);
    const Vector3 to{crt::canonical(way.x * share), crt::canonical(way.y * share), crt::canonical(way.z * share)};
    const bool left = angles.y < 0;
    if (to.x * (left ? -kWay.x : kWay.x) + to.y * kWay.y + to.z * kWay.z < kLeast) return false;
    return !only_ahead || !crt::lt_or_nan(crt::canonical(to.x * (left ? -1.0f : 1.0f) + to.y * 0 + to.z * 0), 0);
}

// FIX (A): the original asks whether she hangs through her movement, which it reads through null when she has none.
Struck CAbilityComponent::strike_one(CEntity& who, Collider* hers, const Touch& touch, const Hit* answered) {
    if (const CLifeComponent* const life = life_of(who); life && life->is_dead()) return Struck::kNothing;
    if (action_has(who, "Ignore Melee Hit") && !is_frozen(who)) return Struck::kNothing;
    if (action_has(who, "Attack Fail Action")) {
        if (!counters(who, touch.m_collider.get())) return Struck::kNothing;
        counter(who);
        return Struck::kCountered;
    }
    auto* const ai = dynamic_cast<CAIComponent*>(who.way(Way::kAI));
    Struck does = !ai || !ai->own() ? Struck::kNothing : answered ? ai->own()->struck_for(who, *answered) : ai->own()->struck(who);
    if (does == Struck::kNothing)
        if (const auto* const thing = dynamic_cast<const CItemLifeComponent*>(life_of(who)); thing && thing->m_open_to & kinds_of_blow()) does = Struck::kImpact;
    if (does == Struck::kNothing && swarm_controller_of(who)) does = Struck::kImpact;
    switch (does) {
        case Struck::kPushed:
            call_script("OnMeleeAttackPush");
            if (ai) ai->pushed(*entity);
            if (CAbilityEnergyShield* const shield = armor(); shield && shield->state() == CAbility::kActive) shield->struck(who);
            keep_away(who, false);
            break;
        case Struck::kCrazy:
            call_script("OnMeleeAttackCrazy");
            throw_back(who);
            if (CAbilityEnergyShield* const shield = armor(); shield && m_blow == kElectricBlow) shield->struck(who);
            m_struck_at = kAgainAtOnce;
            keep_away(who, true);
            follow_up(who);
            break;
        case Struck::kImpact:
            call_script("OnMeleeAttackImpact");
            hit_thing(who, hers, touch);
            break;
        case Struck::kBlocked:
            if (const auto* const aim = dynamic_cast<const CAimComponent*>(entity->way(Way::kAim)); !aim || aim->m_locked_on) break;
            if (m_blow == kElectricBlow && !touches_with(who, kPlainBlow)) {   // the lightning alone reaches it
                show_where_it_reaches(who);
                break;
            }
            call_script("OnMeleeAttackBlocked", {is_frozen(who)});
            if (start_action(*entity, action_has(*entity, "Hang") ? "meleehangfail" : "meleefail", kOnlyAfter)) show_block(touch);
            if (ai) ai->blocked(*entity);
            break;
        case Struck::kNothing: call_script("OnMeleeAttack"); break;
        case Struck::kCountered: break;
    }
    return does;
}

void CAbilityComponent::throw_back(CEntity& who) {
    if (!who.way(Way::kAnimation) || action_has(who, "Ignore Crazy")) return;
    auto* const ai = dynamic_cast<CAIComponent*>(who.way(Way::kAI));
    std::string name;
    if (ai) {
        const Vector3 from = foot_of(*entity), its = who.place.place();
        name = ai->side_away_from({crt::canonical(from.x - its.x), crt::canonical(from.y - its.y)});
    }
    name += "crazyinit";
    const bool of_no_side = !has_action(who, name.c_str());
    if (of_no_side) {
        name = has_action(who, "crazyinit") ? "crazyinit" : "crazy";
        if (!has_action(who, name.c_str())) return;
    }
    start_action(who, name.c_str(), kOnlyAfter);
    if (ai) ai->thrown_back(*entity, m_blow);
    auto* const movement = dynamic_cast<CEnemyMovement*>(who.way(Way::kEnemyMovement));
    if (!movement) return;
    movement->set_speed({0, 0, 0});
    if (of_no_side) who.place.take_angles(movement->angles_on_path()), who.was_turned = true;
}

void CAbilityComponent::show_where_it_reaches(const CEntity& who) const {
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    Collider* const hers = colliders ? colliders->find(blow_collider(m_blow)) : nullptr;
    const float reach = hers ? reach_of(*hers) : 0;
    if (!(reach > 0)) return;
    const auto part = [](float x) { return crt::canonical(x); };
    const Vector3 from = entity->place.place(), its = who.place.place();
    const Vector3 far{part(its.x - from.x), part(its.y - from.y), part(its.z - from.z)};
    const float share = 1.0f / (std::sqrt(part(part(part(far.x * far.x) + part(far.y * far.y)) + part(far.z * far.z))) + 0x1.a36e2ep-14f);
    const Vector3 way{part(far.x * share), part(far.y * share), part(far.z * share)};
    const Vector3 at{part(from.x + part(way.x * reach)), part(from.y + part(way.y * reach)), part(from.z + part(way.z * reach))};
    shared_effects().fire(effect_of_blow(m_blow, false), at, {0, 0, crt::f32_atan2(way.y, way.x)}, who.drift_factor, {1, 1, 1});
}

// At her cannon, whatever stopped the blow.
void CAbilityComponent::show_block(const Touch& touch) const {
    static const StringId kPlain("system/fx/generic/block.bcptl"), kElectric("system/fx/generic/energyblock.bcptl"), kCannon("DC_Shot");
    CComponent* const model = entity->way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    Matrix cannon;
    if (!drawn || !drawn->joint_place(kCannon, cannon)) cannon = {};
    float angle = 0;
    if (m_blow == kElectricBlow) {
        const auto part = [](float x) { return crt::canonical(x); };
        const Contact& its = touch.m_contact;
        Vector3 back{-its.m_toward.x, -its.m_toward.y, 0};
        if (!(its.m_says & Contact::kToward)) {
            const Vector3 from = entity->place.place(), far{part(its.m_at.x - from.x), part(its.m_at.y - from.y), part(its.m_at.z - from.z)};
            const float length = std::sqrt(part(part(part(far.x * far.x) + part(far.y * far.y)) + part(far.z * far.z)));
            const float one = plane::whole(length) > 0x34000000 ? part(1.0f / length) : 0.0f;
            back = one > 0 ? Vector3{part(-far.x * one), part(-far.y * one), 0} : Vector3{0, 0, 0};
        }
        angle = crt::f32_atan2(back.y, back.x);
    }
    shared_effects().fire(m_blow == kElectricBlow ? kElectric : kPlain, {cannon.rows[0][3], cannon.rows[1][3], cannon.rows[2][3]}, {0, 0, angle}, entity->drift_factor, {1, 1, 1});
}

// One that stands on the ground stays at its height, its foot where the round about her ends. Nobody is drawn nearer. The effect points to where it goes from there.
void CAbilityComponent::keep_away(CEntity& who, bool in_time) {
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    Collider* const hers = colliders ? colliders->find(blow_collider(m_blow)) : nullptr;
    if (!hers) return;
    constexpr float kSeconds = 0x1.eb851ep-6f;           // 0.03
    static const StringId kRoot("C01_Master_SKN");
    const auto part = [](float x) { return crt::canonical(x); };
    const auto between = [&](const Vector3& a, const Vector3& b) { return Vector3{part(b.x - a.x), part(b.y - a.y), part(b.z - a.z)}; };
    const auto squared = [&](const Vector3& of) { return part(part(part(of.x * of.x) + part(of.y * of.y)) + part(of.z * of.z)); };
    const float reach = reach_of(*hers);
    if (!(reach > 0)) return;
    const Vector3 from = entity->place.place(), its = who.place.place(), far = between(from, its);
    const float share = 1.0f / (std::sqrt(squared(far)) + 0x1.a36e2ep-14f);
    const Vector3 way{part(far.x * share), part(far.y * share), part(far.z * share)};
    Vector3 at{part(from.x + part(way.x * reach)), part(from.y + part(way.y * reach)), part(from.z + part(way.z * reach))};
    float angle = crt::f32_atan2(way.y, way.x);
    if (auto* const movement = dynamic_cast<CEnemyMovement*>(who.way(Way::kEnemyMovement))) {
        const auto* const model = dynamic_cast<const CModelUpdaterComponent*>(who.way(Way::kModelUpdater));
        Vector3 to = at;
        if (!movement->is_flying() && model) {
            const float across = std::sqrt(part(part(reach * reach) - part(model->m_floor * model->m_floor)));
            to = {part(from.x + part((way.x > 0 ? 1.0f : -1.0f) * across)), its.y, its.z};
        }
        if (squared(between(from, to)) < squared(far)) to = its;
        movement->push_to(to, kSeconds);
        if (m_blow == kElectricBlow) movement->pushed_by_electric_blow = true;
        at.y = its.y;
        if (Vector3 root{0, 0, 0}; model && place_of_joint(who, kRoot, &root)) at.y = root.y;
        Vector3 goes = between(at, to);
        if (const CAnimationComponent* const animation = animation_of(who)) {
            const Vector3 more = animation->whole_way(who.place.angles());
            goes = {part(goes.x + more.x), part(goes.y + more.y), part(goes.z + more.z)};
        }
        if (const float length = squared(goes); plane::whole(length) > 0x34000000) {   // 1.2e-7
            const float one = part(1.0f / part(std::sqrt(length)));
            angle = crt::f32_atan2(part(goes.y * one), part(goes.x * one));
        }
    }
    shared_effects().fire(effect_of_blow(m_blow, in_time), at, {0, 0, angle}, entity->drift_factor, {1, 1, 1});
}

void CAbilityComponent::follow_up(CEntity& who) {
    const ActionCall::Span* const tag = action_tag(*entity, "Melee Success Action");
    const auto* const movement = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    if (!tag || (movement && movement->in_air)) return;
    if (String name; tag->arguments && tag->arguments->get(name_hash("Action"), &name) && name.length()) {
        bool keeps = false;
        tag->arguments->get(name_hash("Maintain Frame"), &keeps);
        const float look = entity->place.matrix().rows[0][2], own = entity->place.place().x, its = who.place.place().x;
        const String back = String((std::string(name.c_str()) + "back").c_str());
        const bool behind = (look > 0 && its < own) || (look < 0 && its > own);
        start_action(*entity, behind && has_action(*entity, back.c_str()) ? back.c_str() : name.c_str(), keeps ? kOnlyAfter | kKeepsSeconds : kOnlyAfter);
    }
    aim_at(who);
}

void CAbilityComponent::aim_at(CEntity& who) {
    const auto* const its = dynamic_cast<const CCharClassAbilityComponent*>(settings);
    if (!its || !its->m_locks_on) return;
    if (auto* const aim = dynamic_cast<CAimComponent*>(entity->way(Way::kAim))) aim->lock_on(&who, true);
    if (auto* const gun = dynamic_cast<CGunComponent*>(entity->way(Way::kGun)); gun && gun->mB0 != FireKind::kBurst) gun->fill_charge();
}

// What is frozen loses all the life that it has, and a creature that isn't is thrown away.
void CAbilityComponent::hit_thing(CEntity& who, Collider* hers, const Touch& touch) {
    const bool frozen = is_frozen(who);
    CLifeComponent* const its = life_of(who);
    CAbilityEnergyShield* const shield = m_blow == kElectricBlow ? armor() : nullptr;
    auto* const ai = frozen ? nullptr : dynamic_cast<CAIComponent*>(who.way(Way::kAI));
    if (ai) ai->struck(*entity);
    CSwarmControllerComponent* const swarm = frozen || ai ? nullptr : swarm_controller_of(who);
    if (swarm && hers) swarm->struck_by_blow(*entity, hers, touch, m_blow == kElectricBlow);
    if (ai || swarm || !its || (!frozen && !dynamic_cast<const CItemLifeComponent*>(its))) {
        if (shield) shield->struck(who);
        return;
    }
    Hit hit;
    hit.m_damage = frozen ? its->life() : 1000.0f;
    hit.m_by = entity;
    hit.m_kinds = kinds_of_blow();
    hit.m_touched = touch.m_collider.get();
    hit.m_edge = touch.m_edge;
    hit.m_contact = touch.m_contact;
    hit.m_by_collider = hers;
    its->hit(hit);
    if (shield) shield->struck(who);
}

// It is early enough for a time that the action gives, or that of her own numbers. The action may say which of the creature's colliders she has to meet.
bool CAbilityComponent::counters(CEntity& who, const Collider* its) const {
    const float hers = entity->place.angles().y, theirs = who.place.angles().y;
    if (!(theirs >= 0 && hers <= 0) && !(theirs <= 0 && hers >= 0)) return false;
    const auto* const ai = dynamic_cast<const CAIComponent*>(who.way(Way::kAI));
    if (!m_begun || !ai || !dynamic_cast<const CCharClassBossAIComponent*>(ai->own())) return false;
    const ActionCall::Span* const says = action_tag(who, "Attack Fail Action");
    String text;
    if (!says || !says->arguments || !says->arguments->get(name_hash("SyncBlockAction"), &text) || !text.length()) return false;
    float seconds = -1;
    says->arguments->get_number(StringId("SyncBlockWindowTime"), &seconds);
    if (!(seconds >= 0)) seconds = CTunableAbilityComponent::s_tunable.synchronized_block_time;
    if (crt::gt_or_nan(m_seconds, seconds)) return false;
    String kinds;
    if (!says->arguments->get(name_hash("Collider"), &kinds) || !kinds.length()) return true;
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(who.way(Way::kCollision));
    if (!its || !colliders) return false;
    const std::string_view all = kinds.c_str(), kind = colliders->kind_of(*its).c_str();
    for (size_t at = 0; at < all.size();) {
        const size_t end = std::min(all.find(',', at), all.size());
        if (all.substr(at, end - at) == kind) return true;
        at = end + 1;
    }
    return false;
}

// For one that isn't a boss the original has time go slower; none comes here.
void CAbilityComponent::counter(CEntity& who, const Hit* hit) {
    static const StringId kInTime("blocksync");
    if (CAbilityEnergyShield* const shield = armor(); shield && m_blow == kElectricBlow) shield->countered(who, hit);
    CGrabComponent* const its = grab_of(who);
    const Grab* const kind = its ? its->kind_for(*entity) : nullptr;
    if (kind) its->be_ready_for(*entity);
    const auto* const moves = dynamic_cast<const CPlayerMovement*>(entity->way(Way::kPlayerMovement));
    const bool hangs = dynamic_cast<const CSamusMovement*>(moves) && action_has(*entity, "Hang");
    if (hangs || (moves && !moves->in_air)) start_action(*entity, hangs ? "blockhang" : "block", kOnlyAfter);
    if (auto* const attacks = dynamic_cast<CAttackComponent*>(who.way(Way::kAttack))) attacks->countered(*entity, kind);
    if (const auto* const any = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement)); !any || !any->in_air) aim_at(who);
    call_script("OnShieldSynchronizedBlock");
    if (const float now = g_game->m_game_time; plane::whole(crt::canonical(now - m_shown_at)) > 0x3E800000) {   // 0.25
        if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) effects->play_to_end(m_block_effect);
        m_shown_at = now;
    }
    if (CLifeComponent* const life = life_of(*entity)) life->m_not_hurt_for = 0.03f;
    if (auto* const ai = dynamic_cast<CAIComponent*>(who.way(Way::kAI))) ai->countered(*entity);
    mark(false);
}

HitResult CAbilityComponent::keeps_off(Hit& hit) {
    if (!hit.m_whatever && hit.m_by) {
        if (counters(*hit.m_by, hit.m_by_collider)) return HitResult::kCountered;
        if (blocks(hit)) return HitResult::kBlocked;
    }
    // Hers must keep it off, and then that of who plays does.
    static const StringId kArmor("EnergyShield");
    const auto* const hers = dynamic_cast<const CAbilityEnergyShield*>(ability(kArmor));
    CAbilityEnergyShield* const armor = hers && hers->shields(hit) ? lightning_armor_of_player() : nullptr;
    return armor ? armor->keep_off(hit) : HitResult::kNothing;
}

// FIX (A): the original reads the shape through null.
Collider* CAbilityComponent::touches_with(CEntity& who, uint32_t blow, Touch* touch) const {
    auto* const his = dynamic_cast<CCollisionComponent*>(who.way(Way::kCollision));
    bool checks = false;
    const ActionCall::Span* const tag = his ? action_tag(*entity, "Melee Damage") : nullptr;
    if (!tag || !tag->arguments || !tag->arguments->get(name_hash("CheckCollider"), &checks) || !checks) return nullptr;
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    Collider* const hers = colliders ? colliders->find(blow_collider(blow)) : nullptr;
    FirstTouch first;
    if (!hers || !hers->m_shape || !his->test_shape(kHittableEnemyNoAutoaim | kHittableEnemy, *hers->m_shape, hers->m_place, &first)) return nullptr;
    if (!reaches(who, who.place.place())) return nullptr;
    if (touch) *touch = first.m_touch;
    return hers;
}

bool CAbilityComponent::strikes_who_touches(const Hit& hit) {
    CEntity& who = *hit.m_by;
    Touch touch;
    Collider* const hers = touches_with(who, m_blow, &touch);
    return hers && strike_one(who, hers, touch, &hit) != Struck::kNothing;
}

bool CAbilityComponent::blocks(const Hit& hit) const {
    const CEntity& who = *hit.m_by;
    const bool strikes = action_has(*entity, "Melee Damage");
    if ((!strikes && !action_has(*entity, "Melee")) || !reaches(who, who.place.place())) return false;
    if (const auto* const ai = dynamic_cast<const CAIComponent*>(who.way(Way::kAI)); ai && !ai->can_be_blocked()) return false;
    if (who.way(Way::kAnimation)) return strikes && action_has(who, "Attack") && !action_has(who, "Cant Be Blocked With Melee");
    // Of one without actions the original takes this number's lowest byte for a flag.
    const auto* const moves = dynamic_cast<const CMovementComponent*>(who.way(Way::kMovement));
    const auto* const its = moves ? dynamic_cast<const CCharClassMovementComponent*>(moves->settings) : nullptr;
    return its && (std::bit_cast<uint32_t>(its->motion_speed) & 0xFF) != 0;
}

// Who hits is struck where it hit her, by its own collider.
void CAbilityComponent::answer(const Hit& hit) {
    mark(false);
    if (!hit.m_by) return;
    auto* const colliders = dynamic_cast<CCollisionComponent*>(hit.m_by->way(Way::kCollision));
    Collider* its = colliders ? colliders->find_marked(kDamage) : nullptr;
    if (!its && colliders) its = colliders->find(StringId("Body"));
    Touch touch;
    touch.m_collider = Handle<Collider>(its), touch.m_edge = hit.m_edge, touch.m_contact = hit.m_contact;
    strike_one(*hit.m_by, nullptr, touch, &hit);
}

CAbilityComponent* abilities_of_who_plays() {
    const CEntity* const player = game_entities().m_player.get();
    static const StringId kAbility("ABILITY");
    return player ? dynamic_cast<CAbilityComponent*>(player->part(kAbility)) : nullptr;
}

bool can_use_aeion() {
    CAbilityComponent* const its = abilities_of_who_plays();
    return its && its->has_any_ability();
}

}  // namespace msr::game
