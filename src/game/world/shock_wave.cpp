#include "game/world/shock_wave.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/find_contact.h"
#include "game/collision/space.h"
#include "game/engine/game_steps.h"
#include "game/graphics/shared_effects.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/world/ability_component.h"
#include "game/world/actor_classes.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/movement.h"
#include "game/world/script_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/special_energy_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CShockWaveComponent::s_class = a_class<CShockWaveComponent, CComponent>("CShockWaveComponent");
constinit CClass CFloorShockWaveComponent::s_class = a_class<CFloorShockWaveComponent, CShockWaveComponent>("CFloorShockWaveComponent");

namespace {

constexpr float kAlmostNothing = 0.0001f;

float length(const Vector3& of) { return canonical(std::sqrt(canonical(canonical(canonical(of.x * of.x) + canonical(of.y * of.y)) + canonical(of.z * of.z)))); }
Vector3 one_long(const Vector3& of) {
    const float by = canonical(1.0f / canonical(length(of) + kAlmostNothing));
    return {canonical(of.x * by), canonical(of.y * by), canonical(of.z * by)};
}

// The upright box of an entity, from one corner to the other. In 0x005927BC
struct Box { Vector3 least, most; };
Box box_of(const CEntity& of) {
    const Vector3 at = of.place.place(), half{canonical(of.mCC.x * 0.5f), canonical(of.mCC.y * 0.5f), canonical(of.mCC.z * 0.5f)};
    const float y = canonical(of.mD8 + at.y);
    return {{canonical(at.x - half.x), canonical(y - half.y), canonical(at.z - half.z)}, {canonical(at.x + half.x), canonical(y + half.y), canonical(at.z + half.z)}};
}

// @ 0x00538CD4
bool ball_meets_box(float far, const Vector3& at, const Box& box) {
    const auto off = [](float at, float least, float most) {
        const float near = at <= least ? least : most <= at ? most : at, by = canonical(at - near);
        return canonical(by * by);
    };
    return canonical(canonical(off(at.x, box.least.x, box.most.x) + off(at.y, box.least.y, box.most.y)) + off(at.z, box.least.z, box.most.z)) < canonical(far * far);
}

}  // namespace

void CShockWaveComponent::renew() {
    CComponent::renew();
    m_so = {};
    m_hurt.clear();
    m_since = m_far = m_fast = m_open = 0;
    m_took_aeion = m_disabled = false;
}

void CShockWaveComponent::send(const ShockWave& so) {
    constexpr uint32_t kGround = 1;
    constexpr float kDown = 1500.0f;
    m_so = so;
    m_fast = so.m_seconds != 0 ? canonical(so.m_most / so.m_seconds) : 0.0f;
    Vector3 at = so.m_at;
    if (so.m_on_floor && g_level_shapes) {           // FIX (A): without a level the original reads through null
        SegmentShape down;
        down.m_from = {at.x, at.y}, down.m_to = {at.x, canonical(at.y - kDown)};
        NearestTouch ground(at);
        if (g_level_shapes->m_space.test_shape(kGround, down, place_and_scale({0, 0, 0}, {1, 1, 1}), &ground)) at = ground.m_touch.m_contact.m_at;   // 0x005DE3CC
    }
    entity->put_at(at);
}

float CShockWaveComponent::side_of_sender() const {
    CEntity* const from = m_so.m_from.get();
    return !from || from->place.angles().y > 0 ? 1.0f : -1.0f;
}

// Away from whoever sent it, unless it goes out by its own angles.
Vector3 CShockWaveComponent::middle() const {
    const float side = side_of_sender();
    return one_long(msr::turned(Vector3{side, 0, 0}, {0, 0, side > 0 ? -m_so.m_tilt : m_so.m_tilt}));
}

bool CShockWaveComponent::reaches(const CEntity& whom, const Vector3& middle) const {
    if (std::ranges::find(m_hurt, &whom) != m_hurt.end()) return false;
    const Vector3 at = entity->place.place();
    if (m_so.m_wide < ShockWave::kAllAround) {
        const Vector3 there = whom.place.place(), to = one_long({canonical(there.x - at.x), canonical(there.y - at.y), canonical(there.z - at.z)});
        if (canonical(canonical(canonical(middle.x * to.x) + canonical(middle.y * to.y)) + canonical(middle.z * to.z)) < crt::f32_cos(m_open)) return false;
    }
    return ball_meets_box(m_far, at, box_of(whom));
}

// Her abilities only by a wave that may take Aeion and didn't yet, as in the original.
void CShockWaveComponent::weaken(CEntity& whom) {
    if (!m_so.m_aeion || m_took_aeion || &whom != game_entities().m_player.get()) return;
    if (CSpecialEnergyComponent* const aeion = aeion_of_player(); aeion && aeion->use(*m_so.m_aeion)) {
        m_took_aeion = true;
        const Vector3 there = whom.place.place(), at = entity->place.place();
        if (auto* const effects = dynamic_cast<CFXComponent*>(whom.way(Way::kFX))) effects->show_loss(0.1f, one_long({canonical(there.x - at.x), canonical(there.y - at.y), canonical(there.z - at.z)}), true);
        if (auto* const script = dynamic_cast<CScriptComponent*>(whom.way(Way::kScript))) script->call_own("OnSpecialEnergyLost");
    }
    if (!m_so.m_disables_for || m_disabled) return;
    if (CAbilityComponent* const abilities = abilities_of_who_plays()) abilities->disable_for(*m_so.m_disables_for), m_disabled = true;
}

void CShockWaveComponent::hurt_side(uint32_t side, const Vector3& middle) {
    if (!m_so.m_reaches_all && m_so.m_side != side && m_so.m_side != 7) return;
    std::vector<CEntity*> there;                     // the original keeps a list for each side
    for (CEntity* const each : game_entities().m_stepped.m_entities)
        if (each && uint32_t(side_of(*each)) == side) there.push_back(each);
    for (CEntity* const each : there) {
        if (each == m_so.m_from.get() || !reaches(*each, middle)) continue;
        weaken(*each);
        CLifeComponent* const life = m_so.m_hit.m_damage > 0 ? life_of(*each) : nullptr;
        if (!life) continue;
        Hit hit = m_so.m_hit;
        if (!(side & m_so.m_side)) hit.m_damage = 0;
        hit.m_by = entity;
        if (life->hit(hit) != HitResult::kNothing) m_hurt.push_back(each);
    }
}

void CShockWaveComponent::step(float delta) {
    CComponent::step(delta);
    m_since = canonical(m_since + delta);
    if (m_far < m_so.m_most) {
        m_far = std::min(canonical(m_since * m_fast), m_so.m_most);
        m_open = m_so.m_wide;
    } else if (m_so.m_stays >= 0) {
        m_so.m_stays = canonical(m_so.m_stays - delta);
        if (m_so.m_stays <= 0) {
            m_so.m_stays = 0;
            game_entities().delete_later(*entity);
        }
    }
    if (m_so.m_speed > 0 && m_so.m_most <= m_far) {
        Vector3 at = entity->place.place();
        at.x = canonical(at.x + canonical(canonical(delta * m_so.m_goes) * m_so.m_speed));
        entity->place.put_at(at);
        entity->was_placed = true;
        if (at.x < m_so.m_left || at.x > m_so.m_right) game_entities().delete_later(*entity);
    }
    const Vector3 out = middle();
    for (const Side each : {Side::kPlayers, Side::kEnemies, Side::kNeutral}) hurt_side(uint32_t(each), out);
}

void CFloorShockWaveComponent::send(const ShockWave& so) {
    CShockWaveComponent::send(so);
    m_so.m_wide = ShockWave::kAllAround;
}

bool CFloorShockWaveComponent::reaches(const CEntity& whom, const Vector3& middle) const {
    constexpr float kHigh = 50.0f;
    if (!CShockWaveComponent::reaches(whom, middle)) return false;
    const Vector3 at = entity->place.place();
    if (const auto* const moves = dynamic_cast<const CMovementComponent*>(whom.way(Way::kMovement))) {
        if (moves->in_air) return false;
        const Box box = box_of(whom);
        const Vector3 foot = foot_of(whom);
        const float far = canonical(m_far + canonical(canonical(box.most.x - box.least.x) * 0.5f)), from = canonical(at.x - far), wide = canonical(canonical(at.x + far) - from);
        const float share = canonical(canonical(wide * canonical(foot.x - from)) / canonical(wide * wide));
        if (!(share >= 0 && share <= 1) || !(canonical(std::fabs(canonical(foot.y - at.y)) - kHigh) <= 0)) return false;
    }
    const float there = whom.place.place().x;
    return m_so.m_tilt > 0 ? !(there < at.x) : m_so.m_tilt < 0 ? !(there > at.x) : true;
}

CEntity* send_shock_wave(const ShockWave& so, CEntity& sender) {
    static const StringId kShockWave("SHOCKWAVE");
    constexpr uint8_t kMade = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, as what is fired
    CEntity* const wave = make_entity(game_entities(), so.m_actor.c_str(), g_actor_classes ? g_actor_classes->find(so.m_actor) : nullptr, kMade);   // 0x001C8540
    if (!wave) return nullptr;
    if (sender.way(Way::kLife))
        if (const CSpawnPointComponent* const point = point_of(sender))
            if (CSpawnGroupComponent* const group = point->spawn_group()) group->belongs(*wave);
    if (auto* const its = dynamic_cast<CShockWaveComponent*>(wave->part(kShockWave))) its->send(so);
    wave->drift_factor = sender.drift_factor;
    if (!so.m_effect.empty()) shared_effects().fire(so.m_effect, wave->place.place(), wave->place.angles(), wave->drift_factor, {1, 1, 1});
    return wave;
}

}  // namespace msr::game
