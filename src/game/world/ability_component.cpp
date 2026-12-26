#include "game/world/ability_component.h"

#include <numbers>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/player_change.h"
#include "game/world/samus_movement.h"

namespace msr::game {
namespace {

CInputComponent* input_of(const CEntity* entity) { return entity ? dynamic_cast<CInputComponent*>(entity->way(Way::kInput)) : nullptr; }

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
}

void CAbilityComponent::stops_playing(CEntity* next) {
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
    log_once("A call that does nothing yet, as no ability is ported: AddAbility");
    return 1;
}

void CAbilityComponent::step(float delta) {
    CComponent::step(delta);
    if (!is_enabled || !entity || !entity->on || !entity->in_play() || cutscene_is_playing()) return;
    m_is_allowed = g_game->m13CC;
    const CInputComponent* const input = input_of(entity);
    if (input && !input->is_input_ignored()) hear_input();
    step_blow(delta);
}

void CAbilityComponent::hear_input() {
    if (m_is_allowed) {
        bool pressed = false;
        for (const PlayerActionMessage& each : m_hears.m_messages) pressed = pressed || (each.event == InputEvent::kPressed && each.action == PlayerAction::kMelee);
        if ((pressed || m_waits) && may_strike()) m_waits = false, strike();
    }
    m_hears.m_messages.clear();
}

// As the ball she needs room to stand up. Left out: that the Spider Ball can't (its +0x284 at 2 or 3).
bool CAbilityComponent::may_strike() {
    bool may = true;
    if (!plays_samus()) {
        const auto* const ball = dynamic_cast<const CMorphBallMovement*>(entity->way(Way::kMorphBallMovement));
        RoomForSamus room;
        may = ball && !ball->is_inside_queen() && find_room_for_samus(game_entities(), room, false);
    }
    if (may && !action_has(*entity, "Ignore Melee"))
        return !(crt::canonical(m_struck_at + CTunableAbilityComponent::s_tunable.min_time_between_melee) > g_game->m_game_time);
    if (action_has(*entity, "Turn")) m_waits = true;
    return false;
}

// Left out: an electric blow, which one of the abilities makes of it, with its script "OnElectricMeleeStart"; that the Grapple Beam lets go (0x002C8394), that
// a locked aim does (0x002A181C) and the end of the aim's effect (0x0029EB7C).
void CAbilityComponent::strike() {
    if (!plays_samus()) {
        ask_for_samus(*g_game, true, false, StandsUp::kUpright, StringId(), true);
        m_waits = true;
        if (!plays_samus()) return;
    }
    m_waits = false;
    if (!start_action_of_blow()) return;
    m_blow = 1;
    mark(true);
    if (auto* const gun = dynamic_cast<CGunComponent*>(entity->way(Way::kGun))) gun->end_charge(false);
    if (const auto* const movement = dynamic_cast<const CSamusMovement*>(entity->way(Way::kSamusMovement))) {
        const float to = movement->look.x;                   // she may still turn: then she has turned
        if (crt::canonical(entity->place.angles().y * to) < 0 && !action_has(*entity, "Hang"))
            entity->place.take_angles({0, float(int(to > 0) - int(to < 0)) * (std::numbers::pi_v<float> / 2), 0});
    }
    m_struck_angle = entity->place.angles().y;
    m_struck_at = g_game->m_game_time;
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

// Left out: the Aeion that it costs (0x003BC088), by the game's own numbers none.
void CAbilityComponent::mark(bool begun) {
    if (m_begun == begun) return;
    m_begun = begun;
    if (begun) m_seconds = 0;
    else if (auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision))) colliders->as_in_file();
}

// In the air a blow ends when she turns round. Left out: whom it hits (0x00304934), and its trail (the effects "meleetrail" and "meleetrailend").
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
    if (!strikes) m_blow = 0;
}

}  // namespace msr::game
