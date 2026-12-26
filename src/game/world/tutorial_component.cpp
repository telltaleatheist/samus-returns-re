#include "game/world/tutorial_component.h"

#include "crt/arm_float.h"
#include "game/engine/blackboard.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/blocks.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading.h"
#include "game/world/tutorial_message.h"

namespace msr::game {

constinit CClass CTutorialComponent::s_class = a_class<CTutorialComponent, CComponent>("CTutorialComponent");
constinit CClass CTutorialMissileComponent::s_class = a_class<CTutorialMissileComponent, CTutorialComponent>("CTutorialMissileComponent");
constinit CClass CTutorialAimingComponent::s_class = a_class<CTutorialAimingComponent, CTutorialComponent>("CTutorialAimingComponent");
constinit CClass CTutorialMissileAimingComponent::s_class = a_class<CTutorialMissileAimingComponent, CTutorialComponent>("CTutorialMissileAimingComponent");

void CTutorialComponent::declare(Declare<CTutorialComponent>& d) {
    using C = CTutorialComponent;
    d.function<&C::on_enter>("OnEnter");
    d.function<&C::on_exit>("OnExit");
}

void CTutorialMissileAimingComponent::declare(Declare<CTutorialMissileAimingComponent>& d) {
    using C = CTutorialMissileAimingComponent;
    d.field<&C::m_shows_after>("m_fMinTimeToShowBlockMessage", 5.0f);
    d.field<&C::m_charge_effect>("m_sChargeFX", "charge");
}

// --- what all have ---

void CTutorialComponent::begin_play() {
    player_is_reset(g_game->m_board);
    m_samus = game_entities().m_first_player;
}

void CTutorialComponent::renew() {
    CComponent::renew();
    m_samus = {};
    m_is_inside = false;
    m_done = 0;
    m_done_at = 2;
}

// FIX (A): null without her, here and below, where the original reads through null.
const CAimComponent* CTutorialComponent::aim() const {
    const CEntity* const samus = m_samus.get();
    return samus ? static_cast<const CAimComponent*>(samus->way(Way::kAim)) : nullptr;
}

void CTutorialComponent::delete_both() {
    EntityLists& entities = game_entities();
    if (CEntity* const trigger = entities.find(StringId(m_trigger.c_str()), EntityLists::kAsScripts)) entities.delete_later(*trigger);
    entities.delete_later(*entity);
}

void CTutorialComponent::player_is_reset(Blackboard& kept) {
    bool was_done = false;
    if (kept.get(section_of_level(), m_was_done, &was_done) && was_done) delete_both();
}

void CTutorialComponent::goes_out() {
    drop_tutorial_message();
    m_is_inside = false;
    if (m_done != m_done_at) return;
    g_game->m_board.set(section_of_level(), m_was_done, true);
    delete_both();
}

// --- the blocks ---

void CTutorialOfBlocks::listen() {
    if (g_level_blocks) g_level_blocks->m_listener = this;
}
void CTutorialOfBlocks::stop_listening_any() {
    if (g_level_blocks) g_level_blocks->m_listener = nullptr;
}
void CTutorialOfBlocks::stop_listening() {
    if (g_level_blocks && g_level_blocks->m_listener == this) g_level_blocks->m_listener = nullptr;
}

// --- to fire a missile ---

CTutorialMissileComponent::CTutorialMissileComponent() {
    m_was_done = StringId("entity_tutorial_missile_done");
    m_trigger = String("TG_Tutorial_Missile");
}

void CTutorialMissileComponent::renew() {
    CTutorialComponent::renew();
    m_listened = false;
    m_done_at = 2;
    m_was_done = StringId("entity_tutorial_missile_done");
    m_trigger = String("TG_Tutorial_Missile");
}

void CTutorialMissileComponent::goes_in() {
    CTutorialComponent::goes_in();
    if (m_listened) return;
    listen();
    m_listened = true;
}

void CTutorialMissileComponent::goes_out() {
    CTutorialComponent::goes_out();
    if (m_done == 2) stop_listening_any();
}

void CTutorialMissileComponent::step(float delta) {
    CComponent::step(delta);
    if (!m_is_inside) return;
    if (m_done != 0) drop_tutorial_message();
    else show_tutorial_message(TutorialMessage::kMissile);
}

// --- to aim ---

CTutorialAimingComponent::CTutorialAimingComponent() {
    m_done_at = 1;
    m_was_done = StringId("entity_tutorial_aiming_done");
    m_trigger = String("TG_Tutorial_Aiming");
}

void CTutorialAimingComponent::renew() {
    CTutorialComponent::renew();
    m_done_at = 1;
    m_was_done = StringId("entity_tutorial_aiming_done");
    m_trigger = String("TG_Tutorial_Aiming");
}

void CTutorialAimingComponent::goes_in() {
    CTutorialComponent::goes_in();
    listen();
}

void CTutorialAimingComponent::goes_out() {
    CTutorialComponent::goes_out();
    stop_listening_any();
}

void CTutorialAimingComponent::block_broke() {
    if (m_done == 0) m_done = 1;
}

void CTutorialAimingComponent::step(float delta) {
    CComponent::step(delta);
    if (!m_is_inside) return;
    if (m_done != 0) return drop_tutorial_message();
    const CAimComponent* const its = aim();
    show_tutorial_message(its && its->m_holds ? TutorialMessage::kAimingHeld : TutorialMessage::kAiming);
}

// --- to aim while hanging ---

// Under the name of the one before. Only renew() gives it its own, and nothing in a level calls that: docs/tutorials.md, "One name for two".
CTutorialMissileAimingComponent::CTutorialMissileAimingComponent() {
    m_done_at = 1;
    m_was_done = StringId("entity_tutorial_aiming_done");
    m_trigger = String("TG_Tutorial_Shoot");
}

void CTutorialMissileAimingComponent::renew() {
    CTutorialComponent::renew();
    m_shows_after = 5;
    m_hung_for = 0;
    m_done_at = 1;
    m_was_done = StringId("entity_tutorial_missile_aiming_done");
    m_trigger = String("TG_Tutorial_Shoot");
}

bool CTutorialMissileAimingComponent::she_hangs() const {
    const CEntity* const samus = m_samus.get();
    return samus && action_has(*samus, "Hang");
}

void CTutorialMissileAimingComponent::goes_in() {
    CTutorialComponent::goes_in();
    listen();
}

void CTutorialMissileAimingComponent::goes_out() {
    CTutorialComponent::goes_out();
    stop_listening_any();
}

void CTutorialMissileAimingComponent::block_broke() {
    if (she_hangs()) m_done = 1;
}

void CTutorialMissileAimingComponent::step(float delta) {
    CComponent::step(delta);
    if (!m_is_inside) return;
    if (!she_hangs()) return drop_tutorial_message();
    m_hung_for = crt::canonical(m_hung_for + delta);
    if (m_done != 0) return;
    const CAimComponent* const its = aim();
    if (its && its->m_holds && its->m_free_angle != 0) {
        m_done = 1;
        drop_tutorial_message();
    } else if (m_hung_for > m_shows_after) show_tutorial_message(TutorialMessage::kMissileAiming);
}

}  // namespace msr::game
