#include "game/world/omega_stalactites.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/fx_component.h"
#include "game/world/hornoad_spit.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/omega_ai.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassOmegaStalactiteWaveAttack::s_class = a_class<CCharClassOmegaStalactiteWaveAttack, CCharClassInitSelectorAttack>("CCharClassOmegaStalactiteWaveAttack");
constinit CClass CCharClassOmegaPlasmaPoolAttack::s_class = a_class<CCharClassOmegaPlasmaPoolAttack, CCharClassOmegaStalactiteWaveAttack>("CCharClassOmegaPlasmaPoolAttack");
constinit CClass COmegaStalactiteWaveAttack::s_class = a_class<COmegaStalactiteWaveAttack, CInitSelectorAttack>("COmegaStalactiteWaveAttack");
constinit CClass COmegaPlasmaPoolAttack::s_class = a_class<COmegaPlasmaPoolAttack, COmegaStalactiteWaveAttack>("COmegaPlasmaPoolAttack");
constinit CClass CStalactiteMovement::s_class = a_class<CStalactiteMovement, CProjectileMovement>("CStalactiteMovement");

namespace {

const StringId& quake() { static const StringId its("EARTHQUAKE"); return its; }
const StringId& pool() { static const StringId its("PLASMAPOOL"); return its; }

void tell_destroyed(const CEntity& who) {
    if (CScriptComponent* const script = script_of(who)) script->call_own("OnDestroy");
}

}  // namespace

void COmegaStalactiteWaveAttack::take_settings(const CCharClassAttack* its) {
    CInitSelectorAttack::take_settings(its);
    if (its) m_its_wave = dynamic_cast<const CCharClassOmegaStalactiteWaveAttack*>(its);
}

// The original asks the AI for its target only if there is one.
bool COmegaStalactiteWaveAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CInitSelectorAttack::may_be_chosen(asked, number)) return false;
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    return !ai || ai->m_target_there;
}

void COmegaStalactiteWaveAttack::begins() {
    m_is_over = m_they_fall = false;
    m_for = m_since_last = 0;
    if (auto* const ai = dynamic_cast<COmegaAIComponent*>(m_entity->way(Way::kAI))) ai->m_fell_at.fill(0);
    const CAnimationComponent* const animation = animation_of(*m_entity);
    m_longer = animation && animation->m_tree && animation->m_tree->plays("jump", false) ? 1.0f : 0.0f;
}

void COmegaStalactiteWaveAttack::event_148() {
    if (m_they_fall) return;
    drop();
    m_they_fall = true;
    m_since_last = 0;
}

void COmegaStalactiteWaveAttack::step(float delta) {
    m_for = canonical(m_for + delta);
    if (m_is_over || !m_its_wave) return;            // FIX (A): the original reads its settings through null
    if (const auto* const ai = dynamic_cast<const CBossAIComponent*>(m_entity->way(Way::kAI)); ai && !ai->m_target_inside) {
        if (!m_entity->way(Way::kAnimation)) return;
        start_action(*m_entity, m_its_wave->m_end.c_str(), kOnlyAfter);
        m_is_over = true;
        return;
    }
    if (canonical(m_its_wave->m_seconds + m_longer) <= m_for && start_action(*m_entity, m_its_wave->m_end.c_str())) m_is_over = true;
    if (!m_they_fall) return;
    m_since_last = canonical(m_since_last + delta);
    if (!(m_its_wave->m_between < m_since_last)) return;
    m_since_last = 0;
    drop();
}

// It begins over Samus, or anywhere around the two, and goes on by chance until it comes to a place where none fell lately.
int32_t COmegaStalactiteWaveAttack::next_place(const COmegaAIComponent& ai, float left, float right) const {
    constexpr int32_t kAround = 5, kAhead = 17, kNearAhead = 7, kOver = 4;
    constexpr float kPoolAgain = 2.0f, kQuakeAgain = 1.25f;
    CEntity& player = *game_entities().m_player.get();
    const int32_t last = ai.stalactites() - 1;
    const float wide = canonical(right - left);
    const auto place_over = [&](float x) { return crt::to_s32(std::floor(canonical(0.5f + canonical(canonical(canonical(x - left) / wide) * float(last))))); };
    const int32_t hers = place_over(player.place.place().x), its = place_over(m_entity->place.place().x);
    const int32_t way = player.place.angles().y > 0 ? 1 : -1;
    const auto any = [](int32_t from, int32_t to) { return from + crt::divide(static_cast<int32_t>(crt::random()), to - from).remainder; };
    const bool is_quake = name() == quake(), is_pool = name() == pool();

    const int32_t first = std::max(std::min(hers, its) - kAround, 0), end = std::min(std::max(hers, its) + kAround, last);
    int32_t place = hers;
    if (hers != 0 && hers != last && (!is_quake || crt::random() & 1)) place = any(first, end);
    for (;;) {
        const float at = ai.fell_at(place), since = canonical(m_for - at);
        if (at == 0 || (is_pool && plane::whole(since) > plane::whole(kPoolAgain)) || (is_quake && plane::whole(since) > plane::whole(kQuakeAgain))) return place;
        const int32_t before = place;
        do {
            const int32_t which = crt::divide(static_cast<int32_t>(crt::random()), 3).remainder;
            if (which == 1) place = hers + way * (is_quake ? kAhead : kNearAhead);
            else if (which != 0) place += kOver;
            else if (is_quake) place = hers;
            else place = any(std::max(hers - 1, 0), std::min(hers + 1, last));
            if (place > last) place -= last;
            else if (place < 0) place += last;
        } while (place == before);
    }
}

void COmegaStalactiteWaveAttack::drop() {
    constexpr uint8_t kFlags = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, set by 0x0062D000
    constexpr uint32_t kMeets = 0x401;
    constexpr float kApart = 100.0f, kFirst = 50.0f, kUp = 3000.0f, kInCeiling = 125.0f, kSpeed = 300.0f;
    constexpr float kShare = 0x1.0002p-15f, kWhole = 0x1.921fb6p+2f;
    static const StringId kDebris("Debris");
    auto* const ai = dynamic_cast<COmegaAIComponent*>(m_entity->way(Way::kAI));
    if (!ai || !ai->own()) return;
    const StringId& actor = ai->settings().m_stalactite;
    CEntity* const made = make_entity(game_entities(), actor.c_str(), g_actor_classes ? g_actor_classes->find(actor) : nullptr, kFlags);   // 0x001C8540
    if (!made) return;
    made->drift_factor = CTunableAbilityPhaseDisplacement::s_tunable.omega_factor;
    Vector3 at = m_entity->place.place();
    if (target_of(*m_entity) && ai->m_arena_left && ai->m_arena_right && game_entities().m_player.get()) {   // FIX (A): the original goes on without a player
        const int32_t place = next_place(*ai, ai->m_arena_left->x, ai->m_arena_right->x);
        at.x = canonical(ai->m_arena_left->x + canonical(kFirst + canonical(float(place) * kApart)));
        ai->fell(place, m_for);
    }
    if (g_level_shapes) {
        const Vector2 from = plane::xy(at), to{canonical(from.x + 0.0f), canonical(from.y + kUp)};
        NearestTouch ceiling(at);
        if (g_level_shapes->m_space.test_line(kMeets, Line{from, to, plane::minus(to, from)}, &ceiling)) {
            at = ceiling.m_touch.m_contact.m_at;
            at.y = canonical(at.y + kInCeiling);
        }
    }
    made->put_at(at);
    made->place.take_angles({canonical(canonical(float(crt::random() & 0x7FFF) * kShare) * kWhole), 0, 0});
    made->was_turned = true;
    if (auto* const falls = dynamic_cast<CProjectileMovement*>(made->way(Way::kMovement))) {
        falls->way = {0, -1, 0};
        falls->how_much = kSpeed;
        falls->set_shooter(m_entity);
    }
    if (auto* const effects = dynamic_cast<CFXComponent*>(made->way(Way::kFX))) effects->enable(kDebris, true, true), effects->activate(kDebris, true, false);
}

void COmegaPlasmaPoolAttack::take_settings(const CCharClassAttack* its) {
    COmegaStalactiteWaveAttack::take_settings(its);
    if (its) m_its_pool = dynamic_cast<const CCharClassOmegaPlasmaPoolAttack*>(its);
}

void COmegaPlasmaPoolAttack::begins() {
    COmegaStalactiteWaveAttack::begins();
    m_far = 0;
}

// FIX (A): without a level, or a model, the original reads through null.
void COmegaPlasmaPoolAttack::find_middle() {
    static const StringId kHead("C01_Head_SKN");
    constexpr float kReach = 800.0f, kHardly = 1e-4f;
    CComponent* const model = m_entity->way(Way::kModelUpdater);
    if (!model) return;
    Matrix head = scale_matrix(1, 1, 1);
    if (DrawnModel* const drawn = model->drawn_model()) drawn->joint_place(kHead, head);
    const auto& rows = head.rows;
    const Vector3 from{rows[0][3], rows[1][3], rows[2][3]};
    const float x = rows[0][0], y = rows[1][0];
    const float by = canonical(1.0f / canonical(canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y)))) + kHardly));
    m_middle = {canonical(from.x + canonical(canonical(x * by) * kReach)), canonical(from.y + canonical(canonical(y * by) * kReach)), from.z};
    if (!g_level_shapes) return;
    const Vector2 a = plane::xy(from), b = plane::xy(m_middle);
    NearestTouch floor(from);
    if (g_level_shapes->m_space.test_line(static_cast<uint16_t>(m_entity->m38), Line{a, b, plane::minus(b, a)}, &floor)) m_middle = floor.m_touch.m_contact.m_at;
}

void COmegaPlasmaPoolAttack::step(float delta) {
    static const StringId kUsual("fDamageOmegaPlasmaPool"), kEvolved("fDamageOmegaEvolvedPlasmaPool");
    constexpr float kHardly = 0.001f;
    COmegaStalactiteWaveAttack::step(delta);
    if (m_is_over || !m_its_pool || m_its_pool->m_seconds < m_for) return;
    if (!m_entity->way(Way::kAnimation) || !action_has(*m_entity, "Process Attack")) return;
    if (canonical(m_far - kHardly) <= 0 && canonical(m_far + kHardly) >= 0) find_middle();
    if (m_far < m_its_pool->m_most) m_far = std::clamp(canonical(m_far + canonical(delta * m_its_pool->m_fast)), 0.0f, m_its_pool->m_most);
    CEntity* const her = target_of(*m_entity);
    const auto* const moves = her ? dynamic_cast<const CMovementComponent*>(her->way(Way::kMovement)) : nullptr;
    if (!moves || moves->in_air || m_far < std::fabs(canonical(her->place.place().x - m_middle.x))) return;
    const auto* const ai = dynamic_cast<const COmegaAIComponent*>(m_entity->way(Way::kAI));
    const bool is_evolved = ai && ai->own() && ai->settings().m_is_evolved;
    Hit hit;
    hit.m_damage_name = is_evolved ? kEvolved : kUsual;
    hit.m_damage = attack_damage(hit.m_damage_name.c_str());
    hit.m_by = m_entity;
    if (CLifeComponent* const life = life_of(*her)) life->hit(hit);   // FIX (A): the original reads through null without one
}

COmegaAIComponent* CStalactiteMovement::omega() const {
    const CEntity* const whose = m_shooter.get();
    return whose ? dynamic_cast<COmegaAIComponent*>(whose->way(Way::kAI)) : nullptr;
}

CStalactiteMovement::~CStalactiteMovement() { put_away(); }

void CStalactiteMovement::pre_begin_play() {
    CProjectileMovement::pre_begin_play();
    if (auto* const life = dynamic_cast<CItemLifeComponent*>(entity->way(Way::kLife))) life->m_rule = &m_rule;
}

void CStalactiteMovement::begin_play() {
    CProjectileMovement::begin_play();
    if (COmegaAIComponent* const its = omega()) its->m_falling.push_back(entity);
}

void CStalactiteMovement::renew() {
    CProjectileMovement::renew();
    m_comes_out = true;
    m_falls_by = 0;
}

void CStalactiteMovement::put_away() {
    COmegaAIComponent* const its = omega();
    if (!its) return;
    if (const auto here = std::ranges::find(its->m_falling, entity); here != its->m_falling.end()) its->m_falling.erase(here);
}

void CStalactiteMovement::take_step(float delta) {
    constexpr float kSlowsBy = 500.0f, kFallsBy = 1000.0f;
    CProjectileMovement::take_step(delta);
    if (!m_comes_out) return;
    m_velocity.y = canonical(m_velocity.y + canonical(delta * kSlowsBy));
    if (!(m_velocity.y > 0)) return;
    m_velocity.y = 0;
    m_falls_by = kFallsBy;
    m_comes_out = false;
}

// Whoever it touches, it is over, also when that isn't hurt.
bool CStalactiteMovement::hit_entity(const Touch& touch, CEntity& whom) {
    CProjectileMovement::hit_entity(touch, whom);
    tell_destroyed(*entity);
    return true;
}

bool CStalactiteMovement::hit_wall(const Touch& touch) {
    constexpr float kHardly = 1e-4f, kNone = 0.001f, kAlong = 0.9f;
    const CEntity* const whose = m_shooter.get();
    if (!whose || !whose->way(Way::kMovement)) return false;
    const Vector3& v = m_velocity;
    const float far = canonical(std::sqrt(canonical(canonical(canonical(v.x * v.x) + canonical(v.y * v.y)) + canonical(v.z * v.z))));
    const float by = canonical(1.0f / canonical(far + kHardly));
    const Vector3 goes{canonical(v.x * by), canonical(v.y * by), canonical(v.z * by)}, &normal = touch.m_contact.m_normal;
    const auto is_none = [](float x) { return canonical(x - kNone) <= 0 && canonical(x + kNone) >= 0; };
    if (is_none(goes.x) && is_none(goes.y) && is_none(goes.z)) return false;
    const float along = canonical(canonical(canonical(goes.x * normal.x) + canonical(goes.y * normal.y)) + canonical(goes.z * normal.z));
    if (plane::whole(along) > plane::whole(kAlong)) return false;
    tell_destroyed(*entity);
    return CProjectileMovement::hit_wall(touch);
}

bool CStalactiteMovement::breaks(Hit& hit) {
    constexpr float kLitUp = 0.15f;
    if (entity->is_going || m_comes_out || hit.m_kinds & kScrewAttack) return false;
    CLifeComponent* const life = life_of(*entity);
    if (!life) return true;
    life->lose(hit.m_damage);
    if (life->m_life > 0) {
        if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) effects->show_hurt(kLitUp);
        return false;
    }
    const Vector3& toward = hit.m_contact.m_toward;
    show_hit(hit.m_contact.m_at, {0, 0, crt::f32_atan2(toward.y, toward.x)}, {1, 1, 1}, StringId(""));
    tell_destroyed(*entity);
    return true;
}

}  // namespace msr::game
