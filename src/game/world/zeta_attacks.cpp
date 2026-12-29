#include "game/world/zeta_attacks.h"

#include <limits>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/object_place.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/entity.h"
#include "game/world/gamma_attacks.h"
#include "game/world/samus_movement.h"
#include "game/world/zeta_ai.h"

namespace msr::game {

using crt::canonical;
using Surface = CZetaMovement::Surface;

constinit CClass CCharClassZetaAttack::s_class = a_class<CCharClassZetaAttack, CCharClassAttack>("CCharClassZetaAttack");
constinit CClass CCharClassZetaBiteAttack::s_class = a_class<CCharClassZetaBiteAttack, CCharClassZetaAttack>("CCharClassZetaBiteAttack");
constinit CClass CCharClassZetaJumpAttack::s_class = a_class<CCharClassZetaJumpAttack, CCharClassZetaAttack>("CCharClassZetaJumpAttack");
constinit CClass CZetaAttack::s_class = a_class<CZetaAttack, CAttack>("CZetaAttack");
constinit CClass CZetaBiteAttack::s_class = a_class<CZetaBiteAttack, CZetaAttack>("CZetaBiteAttack");
constinit CClass CZetaJumpAttack::s_class = a_class<CZetaJumpAttack, CZetaAttack>("CZetaJumpAttack");

namespace {

CZetaAIComponent* zeta_of(const CEntity& own) { return dynamic_cast<CZetaAIComponent*>(own.way(Way::kAI)); }
CZetaMovement* moves_of(const CEntity& own) { return dynamic_cast<CZetaMovement*>(own.way(Way::kEnemyMovement)); }

float along(const Vector3& a, const Vector3& b) { return canonical(canonical(a.x * b.x) + canonical(a.y * b.y)); }

}  // namespace

StringId CCharClassZetaBiteAttack::action(const CEntity& own) const {
    const CZetaAIComponent* const ai = zeta_of(own);
    return ai ? one_that_warns(ai->m_last_bite, m_action, m_longer, m_shorter) : m_action;
}

void CZetaAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_zeta = dynamic_cast<const CCharClassZetaAttack*>(its);
}

bool CZetaAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    CZetaMovement* const moves = asked.m_own ? moves_of(*asked.m_own) : nullptr;
    if (!moves || !m_its_zeta) return false;         // FIX (A): the original reads through null
    const Surface on = moves->surface_now();
    if (!(m_its_zeta->m_surfaces & CCharClassZetaAttack::bit(on))) return false;
    if (on == Surface::kWall && !(m_its_zeta->m_on_wall & CCharClassZetaAttack::bit(moves->on_wall()))) return false;
    return CAttack::may_be_chosen(asked, number);
}

bool CZetaAttack::gets_to_her() const {
    constexpr float kInAir = 3.0f;
    const CEntity* const her = target_of(*m_entity);
    const auto* const moves = her ? dynamic_cast<const CMovementComponent*>(her->way(Way::kMovement)) : nullptr;
    if (!moves) return false;
    if (moves->kept_touch.m_collider) {
        const CZetaAIComponent* const ai = zeta_of(*m_entity);
        if (!ai || !ai->is_near_its_floor(moves->kept_touch)) return false;   // FIX (A): without an AI of its own the original reads through null
    }
    if (plane::whole(moves->seconds_in_air) >= plane::whole(kInAir)) return false;
    const auto* const samus = dynamic_cast<const CSamusMovement*>(moves);
    return !samus || !((samus->space_jumps > 0 && action_has(*her, "Spin Jump")) || action_has(*her, "Hang"));
}

bool CZetaBiteAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const { return CZetaAttack::may_be_chosen(asked, number) && gets_to_her(); }

CZetaJumpAttack::~CZetaJumpAttack() { listen_to(nullptr); }

void CZetaJumpAttack::listen_to(CAnimationComponent* animation) {
    if (auto* const last = static_cast<CAnimationComponent*>(m_listened.get())) last->stop_listening(*this);
    m_listened.clear();
    if (!animation) return;
    m_listened = ObjectRef(animation);
    animation->listen(*this);
}

void CZetaJumpAttack::begins() {
    if (m_its && m_its->action(*m_entity) == StringId("jump")) listen_to(animation_of(*m_entity));
}

bool CZetaJumpAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kRoom = 1400.0f;
    if (!CZetaAttack::may_be_chosen(asked, number)) return false;
    CZetaMovement* const moves = moves_of(*m_entity);
    const CZetaAIComponent* const ai = zeta_of(*m_entity);
    Collider* const its = moves ? moves->collider() : nullptr;
    const CEntity* const her = target_of(*m_entity);
    if (!its || !ai || !her) return false;           // FIX (A): but for the first the original reads through null
    const float at = its->m_place.rows[0][3], hers = her->place.place().x;
    const Vector3 ahead = turned(turn_by(m_entity->place.angles()), {0, 0, 1});
    const float room = canonical(hers - at) >= 0 ? canonical(hers - ai->m_arena.least.x) : canonical(ai->m_arena.most.x - hers);
    if (its->m_bounds_are_old) its->find_bounds();
    if (!(room >= canonical(m_its->most_distance(*m_entity) + canonical(canonical(its->m_bounds.most.x - its->m_bounds.least.x) * 0.5f)))) return false;
    const auto* const theirs = dynamic_cast<const CMovementComponent*>(her->way(Way::kMovement));
    if (theirs && !(along(theirs->real_speed, ahead) <= 0)) return false;
    return plane::whole(ahead.x > 0 ? canonical(ai->m_arena.most.x - at) : canonical(at - ai->m_arena.least.x)) > plane::whole(kRoom);
}

bool CZetaJumpAttack::action_ended(const Action& ended) {
    constexpr float kAhead = 100.0f, kRunsOn = 0.5f;
    constexpr int32_t kLeastAttacks = 1;             // these two in the table of 0x0078D434 too
    if (!(ended.name == StringId("jump"))) return false;
    CZetaAIComponent* const ai = zeta_of(*m_entity);
    CAnimationComponent* const animation = animation_of(*m_entity);
    const auto* const moves = dynamic_cast<const CMovementComponent*>(m_entity->way(Way::kMovement));
    if (!ai || !animation || !moves) return false;   // FIX (A): the original reads through null
    const int32_t made = ai->attacks_here();         // it looks at the surface before it knows where she is: 0x002FCDF4 does
    bool runs_on = false;
    if (const CEntity* const her = target_of(*m_entity)) {
        const Vector3 at = m_entity->place.place(), hers = her->place.place();
        runs_on = plane::whole(along({canonical(hers.x - at.x), canonical(hers.y - at.y), 0}, moves->look)) > plane::whole(kAhead) ||
                  (made >= kLeastAttacks && canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f) < kRunsOn);
    }
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    if (runs_on) {
        animation->play(StringId("jump2run"), 0, kOnlyAfter, 1);
        ai->m_attacks_here = std::numeric_limits<int32_t>::max();   // so it leaves the floor
        order.how_much = 1.0f, order.look = moves->look;
    } else {
        animation->play(StringId("jumpturn"), 0, kOnlyAfter, 1);
        order.how_much = 0.0f, order.look = Vector3{-moves->look.x, -moves->look.y, -moves->look.z};
    }
    if (CAINavigationComponent* const navigation = navigation_of(*m_entity)) navigation->order(order, true);
    return false;
}

}  // namespace msr::game
