#include "game/world/electric_mines.h"

#include <cmath>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/alpha_ai.h"
#include "game/world/collision_component.h"
#include "game/world/electric_mine_movement.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/interpolation_component.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassBaseAlphaElectricMinesAttack::s_class = a_class<CCharClassBaseAlphaElectricMinesAttack, CCharClassAttack>("CCharClassBaseAlphaElectricMinesAttack");
constinit CClass CCharClassAlphaElectricMinesAttack::s_class = a_class<CCharClassAlphaElectricMinesAttack, CCharClassBaseAlphaElectricMinesAttack>("CCharClassAlphaElectricMinesAttack");
constinit CClass CCharClassAlphaSingleElectricMinesAttack::s_class = a_class<CCharClassAlphaSingleElectricMinesAttack, CCharClassAttack>("CCharClassAlphaSingleElectricMinesAttack");
constinit CClass CBaseAlphaElectricMinesAttack::s_class = a_class<CBaseAlphaElectricMinesAttack, CAttack>("CBaseAlphaElectricMinesAttack");
constinit CClass CAlphaElectricMinesAttack::s_class = a_class<CAlphaElectricMinesAttack, CBaseAlphaElectricMinesAttack>("CAlphaElectricMinesAttack");
constinit CClass CAlphaSingleElectricMinesAttack::s_class = a_class<CAlphaSingleElectricMinesAttack, CAttack>("CAlphaSingleElectricMinesAttack");
constinit CClass CCharClassBaseAlphaGiantElectricMineAttack::s_class = a_class<CCharClassBaseAlphaGiantElectricMineAttack, CCharClassAttack>("CCharClassBaseAlphaGiantElectricMineAttack");
constinit CClass CCharClassAlphaGiantElectricMineAttack::s_class = a_class<CCharClassAlphaGiantElectricMineAttack, CCharClassBaseAlphaGiantElectricMineAttack>("CCharClassAlphaGiantElectricMineAttack");
constinit CClass CBaseAlphaGiantElectricMineAttack::s_class = a_class<CBaseAlphaGiantElectricMineAttack, CAttack>("CBaseAlphaGiantElectricMineAttack");
constinit CClass CAlphaGiantElectricMineAttack::s_class = a_class<CAlphaGiantElectricMineAttack, CBaseAlphaGiantElectricMineAttack>("CAlphaGiantElectricMineAttack");

namespace {

constexpr float kLeastPause = 2.0f;                  // seconds after it was after its target, the AI's m8CC

float a_share() { return canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f); }

CBaseAlphaAIComponent* mines_of(const CEntity* entity) { return entity ? dynamic_cast<CBaseAlphaAIComponent*>(entity->way(Way::kAI)) : nullptr; }
const CSamusMovement* samus_of(const CEntity* her) { return her ? dynamic_cast<const CSamusMovement*>(her->way(Way::kSamusMovement)) : nullptr; }
bool space_jumps(const CEntity* her) { return samus_of(her) && samus_of(her)->space_jumps > 0 && action_has(*her, "Spin Jump"); }   // @ 0x005A9F00
bool hangs(const CEntity* her) { return samus_of(her) && action_has(*her, "Hang"); }

const CCharClassEnemyMovement* movement_settings(const CEntity& own) {
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(own.way(Way::kEnemyMovement));
    return moves ? moves->its : nullptr;
}
void relax(const CEntity& own, uint32_t flags) { start_action(own, movement_settings(own)->flying_relax.c_str(), flags); }

// FIX (A), here and in the next two: one without a navigation gets no order; the original asks for that in some places only.
void order_to(const CEntity& own, const NavigationOrder& order, bool all) {
    if (CAINavigationComponent* const navigation = navigation_of(own)) navigation->order(order, all);
}

void fly_about(const CBaseAlphaAIComponent& ai, float how_much) {
    const LevelPath* const path = ai.choose_of(ai.mine_paths());
    if (!path) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kFollowPath;
    order.how_much = how_much;
    order.follow.path = path;
    order.follow.type = PathOrder::Type::kLoop;
    order_to(*ai.entity, order, true);
}

// It changes to another of those paths when she isn't over its own.
void follow_her(const CBaseAlphaAIComponent& ai) {
    const CAINavigationComponent* const navigation = navigation_of(*ai.entity);
    const auto* const follows = navigation ? dynamic_cast<const FollowingMode*>(navigation->mode()) : nullptr;
    if (!follows) return;
    const LevelPath* const now = follows->m_follow.path.value_or(nullptr);
    if (now && ai.target_is_over(*now)) return;
    const LevelPath* const next = ai.choose_of(ai.mine_paths());
    if (next == now) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kFollowPath;
    order.follow.path = next;
    order_to(*ai.entity, order, false);
}

void stand_here(CEntity& own) {
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.how_much = 0.0f;
    order.place = own.place.place();
    order.look = Vector3{own.place.angles().y > 0 ? 1.0f : -1.0f, 0, 0};
    order_to(own, order, true);
}

// Both kinds of mines rest for a time after its last attack, if that was one of the two.
bool is_after_mines(const CAlphaAIComponent& ai, const CAttack& asks, const char* other) {
    const auto* const its = static_cast<const CCharClassAlphaAIComponent*>(ai.own());
    if (!its || !(ai.m_since_attack < its->m_mines_after) || ai.m_done.empty()) return false;
    const CAttack& last = *ai.m_done.begin()[ai.m_done.size() - 1].m_attack;
    return &last == &asks || last.name() == StringId(other);
}
bool is_evolved(const CAlphaAIComponent& ai) {
    const auto* const its = static_cast<const CCharClassAlphaAIComponent*>(ai.own());
    return ai.m_forced_attack.empty() && its && its->m_type == CCharClassAlphaAIComponent::Type::kEvolved;
}
// Compared as a whole number, so that 2 seconds is still too soon.
bool was_just_after_target(const CAIComponent& ai) { return 0 <= ai.m8CC && plane::whole(ai.m8CC) <= plane::whole(kLeastPause); }

// How far ahead of it she is; 0 or less when she isn't, or is nowhere.
float ahead(CEntity& own, const CEntity* her) {
    const float away = her ? canonical(her->place.place().x - own.place.place().x) : 0.0f;
    return own.place.angles().y > 0 ? away : -away;
}
// Its path turns round a little farther on than it looks.
bool is_about_to_turn(const CEntity& own) {
    constexpr float kTurnsWithin = 100.0f;
    const CAINavigationComponent* const navigation = navigation_of(own);
    const auto* const follows = navigation ? dynamic_cast<const FollowingMode*>(navigation->mode()) : nullptr;
    return follows && follows->m_its && follows->m_at >= 0 && follows->turns_round_within(canonical(follows->m_its->m_looks_ahead + kTurnsWithin));
}

CAlphaAIComponent* alpha_of(const AttackAsked& asked) { return asked.m_own ? dynamic_cast<CAlphaAIComponent*>(asked.m_own->way(Way::kAI)) : nullptr; }

}  // namespace

void CBaseAlphaElectricMinesAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassBaseAlphaElectricMinesAttack*>(its);
}

void CBaseAlphaElectricMinesAttack::begins() {
    m_for = 0;
    CBaseAlphaAIComponent* const ai = mines_of(m_entity);
    if (!ai) return;
    ai->start_mines(-1);
    fly_about(*ai, m_its_own ? m_its_own->m_how_much : 1.0f);   // FIX (A): without its settings the original reads through null
}

void CBaseAlphaElectricMinesAttack::step(float delta) {
    CBaseAlphaAIComponent* const ai = mines_of(m_entity);
    if (!m_its_own || !ai || !m_entity->way(Way::kAnimation)) return;
    if (movement_settings(*m_entity)) {
        m_for = canonical(m_for + delta);
        if (ai->m_mine_in <= 0 && !action_has(*m_entity, "Dodge") && (m_for > m_its_own->m_lasts || !ai->m_target_inside)) relax(*m_entity, kOnlyAfter);
    }
    follow_her(*ai);
}

void CBaseAlphaElectricMinesAttack::ends() {
    CBaseAlphaAIComponent* const ai = mines_of(m_entity);
    if (!ai) return;
    ai->stop_mines();
    stand_here(*m_entity);
}

bool CBaseAlphaElectricMinesAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CAttack::may_be_chosen(asked, number)) return false;
    const CBaseAlphaAIComponent* const ai = mines_of(asked.m_own);
    if (!ai) return true;
    if (was_just_after_target(*ai)) return false;
    if (!m_its_own || !(0 < m_its_own->m_again_after)) return true;
    if (0 < m_its_own->m_again_if_pushed && 0 < ai->m2C8 && ai->m2C8 < m_its_own->m_again_if_pushed) return true;
    if (!asked.m_done) return true;
    for (uint32_t i = asked.m_done->size(); i--;) {
        const AttackDone& done = asked.m_done->begin()[i];
        if (done.m_attack == this) return !(canonical(game_entities().game_time() - done.m_at) < m_its_own->m_again_after);
    }
    return true;
}

float CBaseAlphaElectricMinesAttack::pause_after(CEntity& own, int32_t number) const {
    const float share = a_share();
    return m_its_own && !(share <= m_its_own->m_pause_chance) ? 0.0f : CAttack::pause_after(own, number);
}

void CAlphaElectricMinesAttack::take_settings(const CCharClassAttack* its) {
    CBaseAlphaElectricMinesAttack::take_settings(its);
    m_alphas = dynamic_cast<const CCharClassAlphaElectricMinesAttack*>(its);
}

void CAlphaElectricMinesAttack::begins() {
    CBaseAlphaElectricMinesAttack::begins();
    m_may_ram = m_alphas && m_alphas->m_ram_chance > 0 && a_share() <= m_alphas->m_ram_chance;
}

void CAlphaElectricMinesAttack::step(float delta) {
    auto* const ai = dynamic_cast<CAlphaAIComponent*>(m_entity->way(Way::kAI));
    const auto may_come = [&](const char* name) {
        const CAttack* const ram = ai->attack_named(String(name));
        AttackAsked asked;
        asked.m_own = m_entity;
        asked.m_done = &ai->m_done;
        return ram && ram->may_be_chosen(asked, ai->m_preset);
    };
    const bool may = m_may_ram && ai && m_alphas && movement_settings(*m_entity) && m_entity->way(Way::kAnimation);
    if (may && ai->m_layers.is_in_other()) {
        relax(*m_entity, kOnlyAfter);
    } else if (may && !(0 < ai->m_mine_in) && !action_has(*m_entity, "Dodge") &&
        m_for > canonical(m_alphas->m_lasts * 0.5f) && (may_come("RAMMING") || may_come("TRIPLERAMMING"))) {
        relax(*m_entity, kOnlyAfter);
        ai->m_attacks_now = true;
    }
    CBaseAlphaElectricMinesAttack::step(delta);
}

bool CAlphaElectricMinesAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (m_entity && !shows_its_turn(*m_entity, 0.1f)) return false;
    if (const CAlphaAIComponent* const ai = alpha_of(asked); ai && (!ai->m_layers.may_attack() || is_evolved(*ai) || is_after_mines(*ai, *this, "SINGLEMINES"))) return false;
    return !(m_entity && hangs(target_of(*m_entity))) && CBaseAlphaElectricMinesAttack::may_be_chosen(asked, number);
}

void CAlphaSingleElectricMinesAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassAlphaSingleElectricMinesAttack*>(its);
}

void CAlphaSingleElectricMinesAttack::begins() {
    m_was_ahead = false;
    m_for = m_waits = 0;
    if (const CBaseAlphaAIComponent* const ai = mines_of(m_entity)) fly_about(*ai, 1.0f);
}

void CAlphaSingleElectricMinesAttack::end_and_attack(CBaseAlphaAIComponent& ai) {
    relax(*m_entity, kAgain);
    if (auto* const alpha = dynamic_cast<CAlphaAIComponent*>(&ai)) alpha->m_attacks_now = true;
}

void CAlphaSingleElectricMinesAttack::step(float delta) {
    static constexpr char kLeaves[] = "attacksingleelectricmines";
    constexpr float kWaits = 0.5f;
    const CEntity* const her = target_of(*m_entity);
    if (ahead(*m_entity, her) > 0) m_was_ahead = true;
    CBaseAlphaAIComponent* const ai = mines_of(m_entity);
    if (!ai || !m_its_own || !m_entity->way(Way::kAnimation) || !movement_settings(*m_entity)) return;
    m_for = canonical(m_for + delta);
    follow_her(*ai);
    if (0 < m_waits) {
        m_waits = canonical(m_waits - delta);
        if (0 < m_waits) return;
        m_waits = 0;
        return relax(*m_entity, kAgain);
    }
    if (plays_action(*m_entity, kLeaves)) {
        if (0 < ai->m_mine_in) return;
        ai->stop_mines();
        m_waits = kWaits;
        return;
    }
    if (m_was_ahead && is_about_to_turn(*m_entity)) {
        end_and_attack(*ai);
    } else if (!action_has(*m_entity, "Dodge")) {
        if (her && !hangs(her) && (m_its_own->m_lasts < m_for || space_jumps(her))) {
            end_and_attack(*ai);
        } else if (!ai->m_target_inside) {
            relax(*m_entity, kAgain);
        }
    }
    const float away = ahead(*m_entity, her);
    if (!(away > 0) || m_entity->place.angles().y == 0 || m_its_own->m_near <= away || !start_action(*m_entity, kLeaves)) return;
    ai->start_mines(hangs(her) ? 0 : -1);
}

void CAlphaSingleElectricMinesAttack::ends() {
    CBaseAlphaAIComponent* const ai = mines_of(m_entity);
    if (!ai) return;
    stand_here(*m_entity);
    ai->stop_mines();
}

bool CAlphaSingleElectricMinesAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const CAlphaAIComponent* const ai = m_entity ? dynamic_cast<const CAlphaAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    const CEntity* const her = ai ? target_of(*m_entity) : nullptr;
    // Samus is in none of the arena's layers where she hangs from its edge.
    if (her && ai->m_layers.any() && !ai->m_mines_if_hanging && ai->m_layers.m_hers == -1 && hangs(her)) return false;
    if (m_entity && !shows_its_turn(*m_entity, 0.1f)) return false;
    if (her && (was_just_after_target(*ai) || !ai->m_layers.may_attack() || is_evolved(*ai) || is_after_mines(*ai, *this, "MINES"))) return false;
    return CAttack::may_be_chosen(asked, number);
}

void CBaseAlphaGiantElectricMineAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_giant = dynamic_cast<const CCharClassBaseAlphaGiantElectricMineAttack*>(its);
}

void CBaseAlphaGiantElectricMineAttack::begins() {
    m_left_it = false;
    shared_effects().m_electric_ground.m_taken = true;
}

void CBaseAlphaGiantElectricMineAttack::ends() {
    if (!m_left_it) shared_effects().m_electric_ground.m_taken = false;
}

bool CBaseAlphaGiantElectricMineAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    if (shared_effects().m_electric_ground.m_taken || (ai && was_just_after_target(*ai))) return false;
    return CAttack::may_be_chosen(asked, number);
}

bool target_is_at_electric_ground(const CEntity& own) {
    static const StringId kElectrify("electrify");
    const CEntity* const her = target_of(own);
    const auto* const hers = her ? dynamic_cast<const CPlayerMovement*>(her->way(Way::kPlayerMovement)) : nullptr;
    auto* const colliders = dynamic_cast<CCollisionComponent*>(own.way(Way::kCollision));
    const Collider* const ground = colliders ? colliders->find(kElectrify) : nullptr;
    return ground && hers && hers->m_hittable && shapes_touch(*hers->m_hittable, *ground, 0);
}

void CBaseAlphaGiantElectricMineAttack::event_148() {
    constexpr float kFalls = 100.0f, kElectricFor = 0.33f;
    if (!m_its_giant) return;                        // FIX (A): without its settings the original reads through null
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    CEntity* const mine = CBaseAlphaAIComponent::make_mine(m_its_giant->m_mine);
    if (!mine) return;
    mine->drift_factor = m_entity->drift_factor;
    m_left_it = true;
    const Vector3 &here = m_entity->place.place(), &off = m_its_giant->m_mine_offset;
    mine->put_at({canonical(here.x + off.x), canonical(here.y + off.y), canonical(here.z + off.z)});
    if (auto* const falls = dynamic_cast<CAlphaGiantElectricMineMovement*>(mine->part(StringId("MOVEMENT")))) {
        falls->way = {0, -1, 0};
        falls->how_much = kFalls;
        falls->set_shooter(m_entity);
        falls->m_goes_after = kElectricFor;
        if (ai) {
            falls->m_has_floor = ai->m_path.height_at(here.x, falls->m_floor);
            falls->m_area = ai->m_electric;
        }
    }
    if (CScriptComponent* const script = script_of(*m_entity)) script->call_own("OnBombFire");
}

void CAlphaGiantElectricMineAttack::take_settings(const CCharClassAttack* its) {
    CBaseAlphaGiantElectricMineAttack::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassAlphaGiantElectricMineAttack*>(its);
}

void CAlphaGiantElectricMineAttack::begins() {
    CBaseAlphaGiantElectricMineAttack::begins();
    m_for = 0;
    m_was_ahead = false;
    if (const CBaseAlphaAIComponent* const ai = mines_of(m_entity)) fly_about(*ai, 1.0f);
}

bool CAlphaGiantElectricMineAttack::is_over_her(CAlphaAIComponent& ai) const {
    return (ai.m_her_floor >= 0 && ai.m_her_floor == ai.m_own_floor) || target_is_at_electric_ground(*m_entity);
}

void CAlphaGiantElectricMineAttack::step(float delta) {
    static constexpr char kLeaves[] = "attackgiantelectricmine";
    const CEntity* const her = target_of(*m_entity);
    if (ahead(*m_entity, her) > 0) m_was_ahead = true;
    auto* const ai = dynamic_cast<CAlphaAIComponent*>(m_entity->way(Way::kAI));
    if (!ai || !m_entity->way(Way::kAnimation) || plays_action(*m_entity, kLeaves)) return;
    if (movement_settings(*m_entity)) {
        m_for = canonical(m_for + delta);
        if (ai->m_layers.is_in_other()) {
            relax(*m_entity, kOnlyAfter);
        } else if ((m_was_ahead && is_about_to_turn(*m_entity)) || (!action_has(*m_entity, "Dodge") && ((m_its_own && m_its_own->m_lasts < m_for) || space_jumps(her)))) {
            relax(*m_entity, kOnlyAfter);
            ai->m_attacks_now = true;
        } else if (!action_has(*m_entity, "Dodge") && !ai->m_target_inside) {
            relax(*m_entity, kOnlyAfter);
        }
    }
    follow_her(*ai);
    if (is_over_her(*ai) && start_action(*m_entity, kLeaves)) stand_here(*m_entity);
}

void CAlphaGiantElectricMineAttack::ends() {
    CBaseAlphaGiantElectricMineAttack::ends();
    if (m_entity && m_entity->way(Way::kAI)) stand_here(*m_entity);
}

bool CAlphaGiantElectricMineAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (const auto* const ai = dynamic_cast<const CAlphaAIComponent*>(m_entity->way(Way::kAI))) {
        const auto* const its = static_cast<const CCharClassAlphaAIComponent*>(ai->own());
        const bool may = !ai->m_forced_attack.empty() || !its || its->m_type == CCharClassAlphaAIComponent::Type::kEvolved;
        if (!ai->m_layers.may_attack() || !may || space_jumps(target_of(*m_entity))) return false;
    }
    return CBaseAlphaGiantElectricMineAttack::may_be_chosen(asked, number);
}

}  // namespace msr::game
