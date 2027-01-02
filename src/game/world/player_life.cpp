#include "game/world/boss_checkpoints.h"
#include "game/world/player_life.h"

#include <algorithm>
#include <bit>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/memory_stream.h"
#include "game/camera/camera_presets.h"
#include "game/combat/damage_source.h"
#include "game/collision/collider.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/shared_effects.h"
#include "game/math/directions.h"
#include "game/menus/panels_lock.h"
#include "game/menus/tank_signs.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/energy_shield.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/grab_component.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/player_change.h"
#include "game/world/reserve_tanks.h"
#include "game/world/samus_model.h"
#include "game/world/samus_movement.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CPlayerLifeComponent::s_class = a_class<CPlayerLifeComponent, CCharacterLifeComponent>("CPlayerLifeComponent");

namespace {
constexpr const char* kHalfBall = "Convert To Mb On Damage";    // on her way from the edge into a gap

CInventoryComponent* items_of(const CEntity* entity) { return entity ? static_cast<CInventoryComponent*>(entity->way(Way::kInventory)) : nullptr; }

enum class Look { kUsual, kWhite, kRed, kArmored };

// The colors of her suit, on whichever model she has. @ 0x00404920
void show(const CEntity& entity, Look look) {
    static constexpr float kColors[4][2][4] = {{{0, 0, 0, 1}, {0x1.191918p-1f, 0x1.191918p-2f, 0x1.191918p-2f, 0.5f}}, {{1, 1, 1, 0.6f}, {0, 0, 0, 0.25f}}, {{1, 0, 0, 0.6f}, {0, 0, 0, 0.25f}},
                                               {{0, 1, 0.2f, 0.6f}, {0, 0, 0, 0.5f}}};
    if (auto* const its = dynamic_cast<CSamusModelUpdaterComponent*>(entity.way(Way::kModelUpdater))) its->mix_suit_colors(kColors[int(look)][0], kColors[int(look)][1]);
}

// As she looks while nothing flashes.
Look usual_look() {
    const CAbilityEnergyShield* const armor = lightning_armor_of_player();   // 0x002711DC
    return armor && armor->state() == CAbility::kActive ? Look::kArmored : Look::kUsual;
}

}  // namespace

// @ 0x00383308
void CPlayerLifeComponent::declare(Declare<CPlayerLifeComponent>& d) {
    using C = CPlayerLifeComponent;
    d.field<&C::m_safe_for>("m_fImpactInvulnerableTime", 1.5f);
    d.field<&C::m_hard_action>("m_sImpactHardAnim", "");
    d.field<&C::m_hard_effect>("m_sHardImpactFX", "system/fx/hits/hardimpact.bcptl");
}

void CPlayerLifeComponent::renew() {
    CCharacterLifeComponent::renew();
    go_on_flashing();
}

// The model of who played before is as usual again.
void CPlayerLifeComponent::begins_to_play(CEntity* before) {
    m_state = State::kAlive;
    go_on_flashing();
    if (before) show(*before, Look::kUsual);
}

void CPlayerLifeComponent::player_is_reset(Blackboard&) {
    m_reset_left = 0.25f;
    take_from_items();
    if (auto* const moves = static_cast<CMovementComponent*>(entity->way(Way::kPlayerMovement))) moves->stop(true);
    if (auto* const input = static_cast<CInputComponent*>(entity->way(Way::kInput))) input->forget_all();
    if (auto* const hers = static_cast<CSamusMovement*>(entity->way(Way::kSamusMovement))) {
        if (!hers->on_ground) hers->on_ground = true, hers->ground_changed();
        if (hers->in_air) hers->in_air = false, hers->air_changed();
    }
    if (auto* const aim = static_cast<CAimComponent*>(entity->way(Way::kAim))) aim->forget();
    if (auto* const animation = static_cast<CAnimationComponent*>(entity->way(Way::kAnimation))) animation->play(animation->m_default, -1.0f, 1);
}

void CPlayerLifeComponent::level_changed() {
    CCharacterLifeComponent::level_changed();
    m_not_hurt_for = 0;
    end_flash();
}

void CPlayerLifeComponent::step(float delta) {
    if (m_reset_left > 0) {
        m_reset_left = canonical(m_reset_left - delta);
        if (m_reset_left <= 0) m_reset_left = 0, m_cannot_be_hurt = false;
    }
    step_flash(delta);
    CCharacterLifeComponent::step(delta);
}

int32_t CPlayerLifeComponent::call(FunctionCall& given) {
    static const StringId kTanks("CurrentTanks");
    if (given.m30 || given.function != kTanks) return CCharacterLifeComponent::call(given);
    return given.arguments.write(&m_tanks, sizeof m_tanks) != 0;
}

// FIX (A): without a game nobody listens.
void CPlayerLifeComponent::set_life(float life, bool tells) {
    static const StringId kLife("ITEM_CURRENT_LIFE");
    constexpr float kNear = 0x1.4f8b58p-17f;                     // 1e-5
    if (canonical(life - kNear) <= m_life && canonical(life + kNear) >= m_life) return;
    CCharacterLifeComponent::set_life(life, true);
    m_tanks = std::max(crt::to_s32(canonical(m_life / m_tank)), 0);
    if (CInventoryComponent* const items = items_of(entity)) items->set(kLife, m_life);
    if (tells && g_game) g_game->m_life_listeners.tell();
}

void CPlayerLifeComponent::set_most(float most) {
    static const StringId kMost("ITEM_MAX_LIFE");
    m_most = most;
    set_life(m_life < most ? m_life : most, true);
    m_most_tanks = crt::to_s32(canonical(m_most / m_tank));
    if (CInventoryComponent* const items = items_of(entity)) items->set(kMost, m_most);
}

void CPlayerLifeComponent::lost_all(float, const Hit&) {
    if (!tank_helps(ReserveTank::kEnergy)) return;
    set_life(amount_in_tank(ReserveTank::kEnergy), true);
    show_tank_used(ReserveTank::kEnergy);
    empty_tank(ReserveTank::kEnergy);
}

void CPlayerLifeComponent::die(bool with_action, bool) {
    if (is_dead()) return;
    m_life = 0;
    Hit hit;
    hit.m_without_action = !with_action;
    set_state(State::kDead, &hit);
    if (auto* const moves = static_cast<CMovementComponent*>(entity->way(Way::kPlayerMovement))) moves->set_speed({0, 0, 0}), moves->stop(true);
    m_cannot_be_hurt = true;
}

// Gravity Suit first, then Varia Suit. Neither makes poison weaker.
float CPlayerLifeComponent::factor(uint32_t kinds, bool* never) const {
    static const StringId kGravity("ITEM_GRAVITY_SUIT"), kVaria("ITEM_VARIA_SUIT");
    const CTunablePlayerLifeComponent& numbers = CTunablePlayerLifeComponent::s_tunable;
    const CInventoryComponent* const items = items_of(entity);
    *never = false;
    if (items && items->amount(kGravity) > 0) {
        *never = kinds & (kHeat | kLava | kFleechSwarm);
        return kinds & kPoison ? 1.0f : numbers.gravity_suit_damage_factor;
    }
    if (items && items->amount(kVaria) > 0) {
        *never = kinds & kHeat;
        return kinds & kPoison ? 1.0f : numbers.varia_suit_damage_factor;
    }
    return 1.0f;
}

bool CPlayerLifeComponent::hits_back(Hit& hit) {
    CLifeComponent* const its = hit.m_by ? life_of(*hit.m_by) : nullptr;   // FIX (A): without anyone the original reads near null
    if (!its) return hit.m_kinds & kSpikes;
    bool hurt = true;
    if (hit.m_by_collider && (hit.m_by_collider->m_layers & (kHittableEnemy | kHittableEnemyNoAutoaim))) {
        Hit back;
        back.m_damage = CTunablePlayerLifeComponent::s_tunable.morph_impulse_default_damage;
        back.m_by = entity;
        back.m_touched = hit.m_by_collider, back.m_by_collider = hit.m_touched;
        const Vector3& toward = hit.m_contact.m_toward;
        back.m_contact.m_at = hit.m_contact.m_at, back.m_contact.m_toward = {-toward.x, -toward.y, -toward.z};
        back.m_contact.m_says = Contact::kAt | Contact::kToward;
        back.m_kinds = kSpiderImpulse, back.m_strength = 2;
        hurt = its->hit(back) == HitResult::kHurt;
        if (!hurt) hit.m_damage = 0;
    }
    if (hit.m_kinds & kFleechSwarm) return hit.m_damage = 0, true;
    return !hurt || (hit.m_kinds & kSpikes);
}

HitResult CPlayerLifeComponent::hit(Hit& hit) {
    constexpr uint32_t kOfLevels = kSpikes | kBrambles | kHeat | kPoison | kLava | kFleechSwarm;
    const CTunablePlayerLifeComponent& numbers = CTunablePlayerLifeComponent::s_tunable;
    if (!(hit.m_kinds & kOfLevels)) {
        if (g_game->m_fusion) hit.m_damage = canonical(hit.m_damage * numbers.fusion_damage_factor);
        else if (g_game->m_hard) hit.m_damage = canonical(hit.m_damage * numbers.hard_mode_damage_factor);
    }
    bool never = false;
    const float suits = factor(hit.m_kinds, &never);
    if (never) return HitResult::kCannotBeHurt;
    if (suits != 1.0f) hit.m_damage = canonical(hit.m_damage * suits);

    if (m_hurts_in_flight && !hits_back(hit)) return HitResult::kCannotBeHurt;

    const CAbilityEnergyShield* const armor = lightning_armor_of_player();
    if (!m_only_reacts && ((!hit.m_whatever && (cannot_be_hurt() || action_has(*entity, "Ignore Impact") || (armor && armor->was_just_hit_by(hit)))) || is_dead())) return HitResult::kCannotBeHurt;
    const CLifeComponent* const its_life = hit.m_by ? life_of(*hit.m_by) : nullptr;
    if (its_life && its_life->is_dead()) return HitResult::kCannotBeHurt;
    if (hit.m_by && is_frozen(*hit.m_by)) return HitResult::kCannotBeHurt;
    if (hit.m_contact.m_says & Contact::kAt) m_hit_at = hit.m_contact.m_at;

    constexpr float kLittle = 0.1f;
    const auto* const input = static_cast<const CInputComponent*>(entity->way(Way::kInput));
    const bool deaf_ball = entity->way(Way::kMorphBallMovement) && input && input->m_ignored.to_right && input->m_ignored.to_left;   // to both sides
    const bool nothing_new = (entity->way(Way::kSamusMovement) ? cannot_be_hurt() : deaf_ball) && canonical(hit.m_damage - kLittle) <= 0 && canonical(hit.m_damage + kLittle) >= 0;
    const bool is_safe_then = !m_only_reacts && !nothing_new;     // for a time

    // FIX (A): the original reads that part through null.
    static const StringId kAbility("ABILITY");
    auto* const melee = dynamic_cast<CAbilityComponent*>(entity->part(kAbility));
    HitResult result = HitResult::kNothing;
    if (!m_only_reacts && !(m_hurts_in_flight && hit.m_damage == 0)) result = melee ? melee->keeps_off(hit) : HitResult::kNothing;
    if (result == HitResult::kCannotBeHurt) return result;
    if (!m_only_reacts && result == HitResult::kNothing) result = lose_to(hit);
    if (result == HitResult::kHurt) {
        tell_hurt(hit, true);
        if (g_game) g_game->m_hit_listeners.tell(hit.m_without_reaction);   // also of the hit that kills her. At 0x00385158
        if (armor_gives_back(*entity, hit)) {}                     // nothing is seen of it. 0x005A99A4
        else if (!hit.m_without_reaction && is_safe_then) flash(Flash::kHurt);
        else m_red_left = m_red_for, step_flash(0);
    }

    const CGrabComponent* const holds = grab_of(*entity);
    const bool reacts = (!hit.m_without_reaction && !(m44 > 0) && !action_has(*entity, "Ignore Reaction") && result != HitResult::kCannotBeHurt && result != HitResult::kBlocked && result != HitResult::kCountered) || (hit.m_always_reacts && !(holds && holds->is_in_grab()));
    const bool climbs = entity->way(Way::kSamusMovement) && action_has(*entity, "Climbing"), counters = result == HitResult::kCountered;   // @ 0x005A9AD4
    if (hit.m_by && result != HitResult::kBlocked && !climbs && (counters || (!hit.m_without_turn && !action_has(*entity, "Ignore Rotate To Damage") && (reacts || m_life <= 0)))) turn_to(hit, counters);

    if (!(m_life > 0)) {
        if (!action_has(*entity, "Ignore Death")) {
            set_state(State::kDead, &hit);
        } else if (auto* const input = dynamic_cast<CInputComponent*>(entity->way(Way::kInput))) {   // she dies as soon as that action lets her
            input->ignore_all(true, false);
            lock_panels();
        }
        return result;
    }
    // On her way into a narrow gap she is the ball at once, and nothing else comes of it: she couldn't stand there.
    if (reacts && action_has(*entity, kHalfBall)) ask_for_ball(*g_game, true, false);
    else if (reacts) react(hit);
    if (counters) return melee->counter(*hit.m_by, &hit), result;
    if (result == HitResult::kBlocked) return melee->answer(hit), result;
    if (result != HitResult::kNoHarm && result != HitResult::kShielded && !hit.m_without_reaction && is_safe_then) {
        m_not_hurt_for = m_safe_for;
        if (result != HitResult::kHurt) flash(Flash::kUnhurt);
    }
    return result;
}

void CPlayerLifeComponent::throw_back(const Hit& hit) {
    auto* const moves = static_cast<CPlayerMovement*>(entity->way(Way::kPlayerMovement));
    if (!moves) return;
    const bool climbs = entity->way(Way::kSamusMovement) && action_has(*entity, "Climbing");
    const Vector3 way = moves->impact(climbs ? entity->place.angles() : away_angles(hit), hit);
    moves->thrown(way, hit.m_by);
    if (hit.m_strength == 2 || hit.m_strength == 3) shake_camera(StringId("DAMAGE_STRENGTH_HARD"), one_long(way));
}

void CPlayerLifeComponent::react(Hit& hit) {
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnBeforeDamage", {hit.m_strength == 2 || hit.m_strength == 3});
    if (CGrabComponent* const holds = grab_of(*entity); holds && holds->is_in_grab()) holds->let_go();
    if (auto* const aim = dynamic_cast<CAimComponent*>(entity->way(Way::kAim))) aim->let_go_when_hurt();
    if (plays_action(*entity, "crouch2mb") || action_has(*entity, kHalfBall)) ask_for_ball(*g_game, true, false);
    if (hit.m_kinds & kLaser) {
        static const StringId kOne("weapons/grapple_hit_01.wav"), kOther("weapons/grapple_hit_02.wav");
        const float share = canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f);
        sound_of(*entity, std::bit_cast<int32_t>(share) <= std::bit_cast<int32_t>(0.5f) ? kOther : kOne, {.volume = 1, .near = 5000, .far = 20000, .pitch = 1});
    }
    const CAnimationComponent* const animation = animation_of(*entity);
    if (!animation) return;
    if (!hit.m_action.empty()) {
        static const StringId kGrapple("grapplebeam");
        play(hit.m_action, -1, kOnlyAfter);
        if (auto* const guns = dynamic_cast<CGunComponent*>(entity->way(Way::kGun))) guns->choose_no_more(kGrapple);
        return;
    }
    throw_back(hit);
    const bool is_hard = hit.m_strength == 2 || hit.m_strength == 3;
    if (is_hard && !m_hard_effect.empty()) shared_effects().fire(m_hard_effect, hit.m_contact.m_at, {0, 0, 0}, entity->drift_factor, {1, 1, 1});
    const StringId& action = is_hard && !m_hard_action.empty() ? m_hard_action : m_hurt_action;
    if (action.empty()) return;
    const bool from_ball = animation->m_tree && animation->m_tree->plays("mb2", false);
    play(action, from_ball ? -0.12f : -1.0f, hit.m_turned ? 0x40 : 0);
}

void CPlayerLifeComponent::play(const StringId& action, float seconds, uint32_t flags) { animation_of(*entity)->play(action, seconds, flags); }

void CPlayerLifeComponent::flash(Flash how, float seconds) {
    m_flash = how;
    m_flash_left = seconds > 0 ? seconds : m_safe_for;
    m_flash_since = seconds > 0 ? canonical(m_safe_for - seconds) : 0;
    step_flash(0);
}

void CPlayerLifeComponent::end_flash() {
    m_flash_left = m_red_left = 0;
    m_flash = Flash::kNone;
    show(*entity, usual_look());
}

void CPlayerLifeComponent::go_on_flashing() {
    if (m_flash_left > 0 || m_red_left > 0) {
        if (m_flash_left > 0) m_flash_since = canonical(m_safe_for - m_flash_left), step_flash(0);
        if (m_red_left > 0) step_flash(0);
    } else {
        end_flash();
    }
}

// White for a tenth of a second, as usual for the next, and so on; a hit that hurt makes her red first.
void CPlayerLifeComponent::step_flash(float delta) {
    if (!(m_flash_left > 0) && !(m_red_left > 0)) return;
    if (m_flash_left > 0) {
        m_flash_left = canonical(m_flash_left - delta);
        if (m_flash_left <= 0) m_flash_left = 0, m_flash = Flash::kNone;
    }
    if (m_red_left > 0) {
        m_red_left = canonical(m_red_left - delta);
        if (!(m_red_left > 0)) m_red_left = 0;
    }
    m_flash_since = canonical(m_flash_since + delta);
    if (!dynamic_cast<CSamusModelUpdaterComponent*>(entity->way(Way::kModelUpdater))) return;
    if (!(m_flash_left > 0) && !(m_red_left > 0)) return end_flash();

    const auto is_lit = [](float seconds) { return crt::to_s32(canonical(seconds * 30)) % 6 < 3; };
    Look look = Look::kUsual;
    if (m_flash == Flash::kHurt) {
        if (m_flash_left > canonical(m_safe_for - m_red_for)) look = Look::kRed;
        else if (is_lit(canonical(m_flash_since - m_red_for))) look = Look::kWhite;
    } else if (m_flash == Flash::kUnhurt && is_lit(m_flash_since)) {
        look = Look::kWhite;
    }
    if (m_red_left > 0 && look == Look::kUsual) look = Look::kRed;
    show(*entity, look == Look::kUsual ? usual_look() : look);
}

Passes CPlayerLifeComponent::lets_through(uint32_t, const Collider*) const { return cannot_be_hurt() ? Passes::kYes : Passes::kNo; }

// Left out: the hit's own action for it (its +0x5C, which nothing
// ported sets), the script's "OnPlayerDeadControl" as she comes back on the spot (the game's +0x154, which nothing sets: player_info.h), two lists of a boss's checkpoint (0x003A3984),
// and that a script of hers hears of it.
void CPlayerLifeComponent::died(State before, const Hit* hit) {
    CCharacterLifeComponent::died(before, hit);
    end_flash();
    if (CAbilityComponent* const its = abilities_of(*entity)) its->turn_all_off(true);
    if (CGrabComponent* const holds = grab_of(*entity); holds && holds->is_in_grab()) holds->let_go();
    if (auto* const gun = static_cast<CGunComponent*>(entity->way(Way::kGun))) gun->end_charge(false);
    if (entity->way(Way::kAnimation) && !hit->m_without_action && !m_death_action.empty()) play(m_death_action, -1, kOnlyAfter);
    if (auto* const moves = static_cast<CPlayerMovement*>(entity->way(Way::kPlayerMovement))) moves->dies();
    for (const char* const function : {"guicallbacks.OnPlayerDead", "logiccallbacks.OnPlayerDead", "CurrentScenario.OnPlayerDead"}) tell_scripts(function);
    if (begin_end()) m_cannot_be_hurt = true;
    boss_checkpoints().forget_doors();
}

void CPlayerLifeComponent::came_alive(State before) {
    CCharacterLifeComponent::came_alive(before);
    if (auto* const moves = static_cast<CPlayerMovement*>(entity->way(Way::kPlayerMovement))) moves->lives_again();
}

void CPlayerLifeComponent::tell_scripts(const char* function) { script::call(function, {entity->name.c_str()}); }

bool CPlayerLifeComponent::begin_end() {
    auto* const mode = static_cast<IngameMode*>(g_game->find_mode(String("INGAME")));
    if (mode) mode->begin_end();
    return mode;
}

// Left out: "OnRevived" of her own script (0x0020F0F0). It only asks the level for "OnPlayerRevived", which no level has.
void CPlayerLifeComponent::revived() { tell_scripts("guicallbacks.OnPlayerRevived"); }

}  // namespace msr::game
