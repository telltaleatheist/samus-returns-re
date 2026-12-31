#include "game/world/usable_component.h"

#include <bit>
#include <string>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/collision/plane.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/panels_lock.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/world/action_by_name.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/grapple_beam.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"
#include "game/world/player_info.h"
#include "game/world/script_component.h"
#include "game/world/smart_object.h"
#include "game/world/special_energy_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassUsableComponent::s_class = a_class<CCharClassUsableComponent, CCharClassComponent>("CCharClassUsableComponent");
constinit CClass CUsableComponent::s_class = an_abstract_class<CUsableComponent, CComponent>("CUsableComponent");

void CCharClassUsableComponent::declare(Declare<CCharClassUsableComponent>& d) {
    using C = CCharClassUsableComponent;
    d.field<&C::m_grab_seconds>("m_fGrabInterpTime", 5.0f);
    d.field<&C::m_use_seconds>("m_fUseTime", 0.0f);
    d.field<&C::m_question>("m_sUseQuestionID", "");
    d.field<&C::m_can_not_use>("m_sCanNotUseID", "");
    d.field<&C::m_success>("m_sUseSuccessMessage", "");
    d.field<&C::m_prepare_left>("m_sUsePrepareLeftAction", "leftuseinit");
    d.field<&C::m_prepare_right>("m_sUsePrepareRightAction", "rightuseinit");
    d.field<&C::m_use_begins>("m_sUseInitAction", "");
    d.field<&C::m_use>("m_sUseAction", "");
    d.field<&C::m_use_leaves>("m_sUseLevelChangeAction", "");
    d.field<&C::m_use_ends>("m_sUseEndAction", "");
    d.field<&C::m_usable_begins>("m_sUsableInitAction", "");
    d.field<&C::m_usable>("m_sUsableAction", "");
    d.field<&C::m_usable_leaves>("m_sUsableLevelChangeAction", "");
    d.field<&C::m_usable_ends>("m_sUsableEndAction", "");
    d.field<&C::m_use_idle>("m_sUseIdleAction", "waiting");
}

void CUsableComponent::declare(Declare<CUsableComponent>& d) {
    using C = CUsableComponent;
    d.told<&C::accepted>("OnDialogAccepted", "");
    d.told<&C::declined>("OnDialogDeclined", "");
    d.told<&C::can_not_use_accepted>("OnCanNotUseAccepted", "");
    d.told<&C::success_accepted>("OnUseSuccessAccepted", "");
    d.told<&C::activate>("Activate", "b");
    d.told<&C::found>("Discover", "");
}

// FIX (A): without settings the original reads through null.
const CCharClassUsableComponent& CUsableComponent::its() const {
    static const CCharClassUsableComponent kNothing;
    return settings && is_a(*settings, &CCharClassUsableComponent::s_class) ? static_cast<const CCharClassUsableComponent&>(*settings) : kNothing;
}

// Three of the states have more that begins or ends, which does nothing in any class: vtable +0x120, +0x128, +0x12C, +0x130, +0x138, +0x144, +0x154.
void CUsableComponent::pre_begin_play() {
    using C = CUsableComponent;
    for (const States::State& each : {
             States::State{kIsFound, &C::found_begins, nullptr, &C::found_steps},
             States::State{kIdle, &C::idle_begins, nullptr, nullptr},
             States::State{kPrepares, nullptr, nullptr, &C::prepare_steps},
             States::State{kBegins, &C::begin_begins, nullptr, &C::begin_steps},
             States::State{kIsUsed, &C::use_begins, &C::use_ends, &C::use_steps},
             States::State{kLeaves, nullptr, &C::leave_ends, &C::leave_steps},
             States::State{kEnds, nullptr, &C::end_ends, &C::end_steps}})
        m_states.add(each);
    ask(kIdle);
}

void CUsableComponent::renew() {
    CComponent::renew();
    m_was_found = true;
}

// One that nothing is kept of isn't found, and the game now keeps that.
void CUsableComponent::player_is_reset(Blackboard& kept) {
    const uint32_t section = found_section();
    const StringId name = found_name();
    if (kept.get(section, name, &m_was_found)) return;
    m_was_found = false;
    kept.set(section, name, false);
}

void CUsableComponent::find() {
    if (m_was_found || !m_is_active) return;
    m_was_found = true;
    const uint32_t section = found_section();
    const StringId name = found_name();
    if (section != StringId().hash() && !name.empty() && g_game) g_game->m_board.set(section, name, true);
    ask(kIsFound);
}

StringId CUsableComponent::use_action(uint32_t state) const {
    switch (state) {
        case kIdle: return its().m_use_idle;
        case kBegins: return its().m_use_begins;
        case kIsUsed: return its().m_use;
        case kLeaves: return its().m_use_leaves;
        case kEnds: return its().m_use_ends;
        default: return {};
    }
}

StringId CUsableComponent::usable_action(uint32_t state) const {
    switch (state) {
        case kBegins: return its().m_usable_begins;
        case kIsUsed: return its().m_usable;
        case kLeaves: return its().m_usable_leaves;
        case kEnds: return its().m_usable_ends;
        default: return {};
    }
}

String CUsableComponent::question() const { return its().m_question; }
String CUsableComponent::can_not_use_text() const { return its().m_can_not_use; }
String CUsableComponent::success_text() const { return its().m_success; }

bool CUsableComponent::show_dialog(const char* function, const String& text) {
    CScriptComponent* const script = script_of(*entity);
    if (!*text.c_str() || !script) return false;
    script->call_own(function, {text.c_str()});
    return true;
}

bool CUsableComponent::start_actions(uint32_t state) {
    const CEntity* const player = game_entities().m_player.get();
    const StringId action = use_action(state), other = usable_action(state);
    if (!player || action.empty() || !has_action(*player, action.c_str())) return false;
    if (CGrabComponent* const holds = grab_of(*player); holds && action_may_have(*player, action.c_str(), "Grabber Track")) {
        m_hold.m_seconds = 0;
        m_hold.m_action = action, m_hold.m_target_action = other;
        m_hold.m_turns = m_hold.m_ends_shots = false;
        holds->ask(m_hold, *entity);
        return true;
    }
    start_action(*player, action.c_str(), 2);
    start_action(*entity, other.empty() ? action.c_str() : other.c_str(), 2);
    return true;
}

bool CUsableComponent::actions_are_over() const {
    const CEntity* const player = m_player.get();
    if (!player) return false;
    const CGrabComponent* const holds = grab_of(*player);
    if (holds && holds->m_state == CGrabComponent::State::kIsAsked && holds->m_asked) return false;   // they begin with the hold
    return !action_is_not_over(*player, use_action(state())) && !action_is_not_over(*entity, usable_action(state()));
}

namespace {

// Where the player looks once what is left of their action is done. @ 0x005B270C
bool looks_right(const CEntity& player) {
    if (const auto* const aim = dynamic_cast<const CAimComponent*>(player.way(Way::kAim)); aim && aim->m_state == AimState::kFree)
        return const_cast<CEntity&>(player).place.angles().y > 0;
    const auto* const movement = dynamic_cast<const CMovementComponent*>(player.way(Way::kMovement));
    if (!movement) return false;                     // FIX (A): the original reads through null
    const CAnimationComponent* const its = animation_of(player);
    return (its ? turned(product(its->m_motion, its->motion_left(kMotionTurn)), movement->look) : movement->look).x > 0;
}

}  // namespace

void CUsableComponent::player_comes() { lock_panels(); }

void CUsableComponent::prepare_use(CEntity& player) {
    m_player = EntityHandle(&player);
    if (!can_be_used()) {
        show_dialog("ShowDialogCanNotUse", can_not_use_text());
        return;
    }
    const StringId action = looks_right(player) ? its().m_prepare_right : its().m_prepare_left;
    player_comes();
    if (auto* const gun = dynamic_cast<CGunComponent*>(player.way(Way::kGun))) {
        gun->end_charge(false);
        if (const auto* const grapple = dynamic_cast<const CGrappleBeamGun*>(gun->in_use()); grapple && player.way(Way::kSamusMovement))   // 0x002C8638
            if (CGrappleBeamComponent* const beam = grapple->beam(); beam && !beam->rests()) beam->come_back();
    }
    if (action.empty()) {
        use(&player);
        return;
    }
    if (!start_action(player, action.c_str())) return;
    m_moves_player = true;
    m_moved_for = 0;
    m_moves_from = player.place.place();
    ask(kPrepares);
    if (!(entity->name == StringId("LE_SamusShip"))) return;
    if (CCameraComponent* const camera = game_camera(game_entities())) camera->stop_file();
}

bool CUsableComponent::use(CEntity* player) {
    if (!player) return false;
    m_player = EntityHandle(player);
    if (!can_be_used()) {
        if (!show_dialog("ShowDialogCanNotUse", can_not_use_text())) stop_use();
        return false;
    }
    if (show_dialog("ShowDialogChoice", question())) return false;
    begin_use();
    return true;
}

bool CUsableComponent::leave(CEntity* player, const String& to) {
    if (!player) return false;
    script::call("Scenario.OnLevelChangeUse", {to.c_str()});
    m_player = EntityHandle(player);
    if (start_actions(kLeaves)) ask(kLeaves);
    else end_use(false);
    return true;
}

void CUsableComponent::begin_use() {
    if (start_actions(kBegins)) ask(kBegins);
    else go_on_using();
}

void CUsableComponent::stop_use() {
    if (state() == kIdle) return;
    if (const CEntity* const player = game_entities().m_first_player.get()) start_action(*player, "useend", 1);
    ask(kIdle);
}

void CUsableComponent::go_on_using() {
    start_actions(kIsUsed);
    m_seconds_left = its().m_use_seconds;
    m_is_timed = !plane::near(m_seconds_left, 0, 0.001f);
    ask(kIsUsed);
}

void CUsableComponent::end_use(bool says_so) {
    start_actions(kEnds);
    ask(kEnds);
    if (says_so) show_dialog("ShowDialogUseSuccess", success_text());
}

namespace {

struct Ammunition { StringId most, now; };
const Ammunition (&ammunition())[3] {
    static const Ammunition kAll[] = {{StringId("ITEM_WEAPON_MISSILE_MAX"), StringId("ITEM_WEAPON_MISSILE_CURRENT")}, {StringId("ITEM_WEAPON_SUPER_MISSILE_MAX"), StringId("ITEM_WEAPON_SUPER_MISSILE_CURRENT")},
                                      {StringId("ITEM_WEAPON_POWER_BOMB_MAX"), StringId("ITEM_WEAPON_POWER_BOMB_CURRENT")}};
    return kAll;
}

// Of a reserve tank, which the game's blackboard keeps: whether the player has it, and whether it is full. @ 0x005AC4D4, 0x005AC3F4
bool kept_of_tank(const char* tank, const char* what) {
    bool on = false;
    return g_game && g_game->m_board.get(StringId("GAME").hash(), StringId((std::string("ITEM_RESERVE_TANK_") + tank + what).c_str()), &on) && on;
}
bool tank_is_full(const char* tank) { return !kept_of_tank(tank, "_ACTIVE") || kept_of_tank(tank, "_FULL"); }

}  // namespace

// FIX (A): without the player's items the original reads through null.
bool CUsableComponent::is_ammunition_full() const {
    const CEntity* const player = m_player.get();
    const auto* const items = player ? dynamic_cast<const CInventoryComponent*>(player->way(Way::kInventory)) : nullptr;
    if (!items) return false;
    for (const Ammunition& each : ammunition()) {
        const float most = items->amount(each.most);
        if (most != items->amount(each.now) && (&each == ammunition() || !(most < 0))) return false;
    }
    return tank_is_full("MISSILE");
}

bool CUsableComponent::is_life_full() const {
    const CEntity* const player = m_player.get();
    const CLifeComponent* const life = player ? life_of(*player) : nullptr;
    return life && life->most() <= life->life() && tank_is_full("LIFE");
}

bool CUsableComponent::is_all_full() const {
    if (!is_life_full() || !is_ammunition_full()) return false;
    const CSpecialEnergyComponent* const aeion = aeion_of(*m_player.get());
    return aeion && aeion->most() <= aeion->amount() && tank_is_full("SPECIAL_ENERGY");
}

void CUsableComponent::fill_life() {
    const CEntity* const player = m_player.get();
    if (CLifeComponent* const life = player ? life_of(*player) : nullptr; life && life->most() > 0 && life->life() < life->most()) life->set_life(canonical(life->life() + life->most()), true);   // 0x00145114
    fill_reserve_tank("LIFE");
}

void CUsableComponent::fill_special_energy() {
    const CEntity* const player = m_player.get();
    if (CSpecialEnergyComponent* const aeion = player ? aeion_of(*player) : nullptr) aeion->fill();
    fill_reserve_tank("SPECIAL_ENERGY");
}

void CUsableComponent::fill_ammunition() {
    const CEntity* const player = m_player.get();
    auto* const items = player ? dynamic_cast<CInventoryComponent*>(player->way(Way::kInventory)) : nullptr;
    if (!items) return;
    for (const Ammunition& each : ammunition())
        if (const float most = items->amount(each.most); most > 0) items->set(each.now, most);
    fill_reserve_tank("MISSILE");
    if (const CComponent* const gun = player->part(StringId("GUN")); gun && is_a(*gun, &CGunComponent::s_class)) script::call("guicallbacks.OnPlayerSecondaryGunsFire");   // 0x0015D9BC
}

void CUsableComponent::activate(MemoryStream& given) {
    bool on = true;
    given.move_to(0);
    given.read(&on, 1);
    if (m_is_active == on) return;
    m_is_active = on;
    on ? was_turned_on() : was_turned_off();
}

bool CUsableComponent::use_is_over(float delta) {
    if (!m_is_timed) return actions_are_over();
    if (m_seconds_left > 0) m_seconds_left = canonical(m_seconds_left - delta);
    return m_seconds_left <= 0;
}

void CUsableComponent::found_begins() {
    static const StringId kSmartObject("SMARTOBJECT");
    const CEntity* const of = m_belongs_to.get();
    if (CComponent* const part = of ? of->part(kSmartObject) : nullptr; part && is_a(*part, &CSmartObjectComponent::s_class)) static_cast<CSmartObjectComponent*>(part)->usable_was_found();
}

void CUsableComponent::idle_begins() {
    if (const CAnimationComponent* const its = animation_of(*entity)) start_action(*entity, its->m_default.c_str(), 1);
}

void CUsableComponent::prepare_steps(float delta) {
    CEntity* const player = game_entities().m_player.get();
    if (!player || !m_moves_player) return;
    m_moved_for = canonical(m_moved_for + delta);
    const float share = m_move_seconds > 0 ? canonical(m_moved_for / m_move_seconds) : 1.0f;
    const Vector3 here = entity->place.place();
    Vector3 to{here.x, m_moves_from.y, here.z};
    const bool is_there = std::bit_cast<int32_t>(share) >= std::bit_cast<int32_t>(1.0f);   // so NaN is
    if (!is_there) {
        const float rest = canonical(1.0f - share);
        const auto part = [rest, share](float from, float till) { return canonical(canonical(from * rest) + canonical(till * share)); };
        to = {part(m_moves_from.x, here.x), part(m_moves_from.y, m_moves_from.y), part(m_moves_from.z, here.z)};
    }
    player->place.m_matrix.rows[0][3] = to.x;
    player->place.m_matrix.rows[1][3] = to.y;
    player->place.m_matrix.rows[2][3] = to.z;
    player->was_placed = true;
    if (is_there) m_moves_player = false;
}

void CUsableComponent::begin_steps(float) {
    if (actions_are_over()) go_on_using();
}

void CUsableComponent::use_steps(float delta) {
    if (use_is_over(delta)) end_use(true);
}

void CUsableComponent::leave_steps(float) {
    if (actions_are_over()) end_use(false);
}

void CUsableComponent::end_steps(float) {
    if (!actions_are_over()) return;
    start_actions(kIdle);
    ask(kIdle);
}

}  // namespace msr::game
