#include "game/world/diggernaut_rock.h"

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/world/enemy_life.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassManicMinerBotRockMovement::s_class = a_class<CCharClassManicMinerBotRockMovement, CCharClassProjectileMovement>("CCharClassManicMinerBotRockMovement");
constinit CClass CManicMinerBotRockMovement::s_class = a_class<CManicMinerBotRockMovement, CProjectileMovement>("CManicMinerBotRockMovement");

void CCharClassManicMinerBotRockMovement::declare(Declare<CCharClassManicMinerBotRockMovement>& d) {
    using C = CCharClassManicMinerBotRockMovement;
    d.field<&C::m_burst_effect>("m_sExplosionFX", "actors/weapons/manicminerbotrock/fx/bubexplode.bcptl");
    d.property<&C::m_bursts_above>("m_fFloorExplodeOffsetY", 30.0f);
}

const CCharClassManicMinerBotRockMovement* CManicMinerBotRockMovement::its_own() const { return dynamic_cast<const CCharClassManicMinerBotRockMovement*>(settings); }

void CManicMinerBotRockMovement::start() {
    CProjectileMovement::start();
    m_faces_way = false;
}

void CManicMinerBotRockMovement::pre_begin_play() {
    CProjectileMovement::pre_begin_play();
    if (auto* const life = dynamic_cast<CItemLifeComponent*>(entity->way(Way::kLife))) life->m_rule = &m_rule;
}

void CManicMinerBotRockMovement::begin_play() {
    CProjectileMovement::begin_play();
    m_begins_on = kHittablePlayer;
}

void CManicMinerBotRockMovement::renew() {
    CProjectileMovement::renew();
    m_can_break = false;
    m_floor = m_flashes = m_flashed_for = 0;
    flash(false);
}

void CManicMinerBotRockMovement::flash(bool on) const {
    static const StringId kMaterial("mp_hazbubblemtl00");
    constexpr uint32_t kWhich = 1;
    CComponent* const model = entity->way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    if (!drawn) return;
    float color[4] = {1, 1, 1, 1};
    drawn->mix_color(kMaterial, kWhich, color);
    color[3] = on ? 0.0f : 1.0f;
    drawn->set_mix_color(kMaterial, kWhich, color);
}

// It would come and go by the time that the flash of an enemy's life takes. The cartridge's rock has no such part: it stays white all the while.
void CManicMinerBotRockMovement::step(float delta) {
    CProjectileMovement::step(delta);
    if (!(m_flashes > 0)) return;
    m_flashed_for = canonical(m_flashed_for + delta);
    const CComponent* const life = entity->way(Way::kEnemyLife);
    // FIX (A): without settings the original reads through null
    if (const auto* const its = life ? dynamic_cast<const CCharClassEnemyLifeComponent*>(life->settings) : nullptr) flash(crt::to_u32(canonical(m_flashed_for / its->m_flash_for)) % 2 == 0);
    m_flashes = canonical(m_flashes - delta);
    if (m_flashes > 0) return;
    m_flashes = m_flashed_for = 0;
    flash(false);
}

// FIX (A), here and in take_step(): without settings the original reads through null.
void CManicMinerBotRockMovement::burst() const {
    if (const auto* const its = its_own(); its && !its->m_burst_effect.empty()) shared_effects().fire(its->m_burst_effect, entity->place.place(), {0, 0, 0}, entity->drift_factor, {1, 1, 1});
}

void CManicMinerBotRockMovement::take_step(float delta) {
    CProjectileMovement::take_step(delta);
    const auto* const its = its_own();
    if (entity->is_going || !its || !(entity->place.place().y < canonical(its->m_bursts_above + m_floor))) return;
    burst();
    game_entities().delete_later(*entity);
}

bool CManicMinerBotRockMovement::hit_entity(const Touch& touch, CEntity& whom) {
    const bool ends = CProjectileMovement::hit_entity(touch, whom);
    if (ends) burst();
    return ends;
}

bool CManicMinerBotRockMovement::breaks(Hit& hit) {
    constexpr float kFlashes = 0.15f;
    if (entity->is_going) return false;
    bool is_over = m_can_break;
    if (CLifeComponent* const life = m_can_break ? life_of(*entity) : nullptr) {
        life->lose(hit.m_damage);
        is_over = !(life->life() > 0);
        if (is_over) burst();
    }
    const Contact& at = hit.m_contact;
    show_hit(at.m_at, {0, 0, crt::f32_atan2(at.m_toward.y, at.m_toward.x)}, {1, 1, 1}, StringId());
    if (m_flashes == 0) m_flashed_for = 0, flash(true);
    m_flashes = kFlashes;
    return is_over;
}

}  // namespace msr::game
