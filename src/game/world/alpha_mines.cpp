// The mines that an Alpha or a Gamma leaves behind. docs/alpha.md, "The mines".
#include <cmath>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_steps.h"
#include "game/world/actor_classes.h"
#include "game/world/alpha_ai.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/fx_component.h"
#include "game/world/projectile_movement.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

namespace {
constexpr int32_t kInOneGo = 3;
CFXComponent* effects_of(const CEntity& entity) { return dynamic_cast<CFXComponent*>(entity.way(Way::kFX)); }
void tell(const CEntity& entity, const char* function) { if (CScriptComponent* const script = script_of(entity)) script->call_own(function); }
}  // namespace

const List<String>& CBaseAlphaAIComponent::mine_paths() const {
    static const List<String> kNone;
    return m_preset >= 0 && uint32_t(m_preset) < m_mine_paths.size() ? m_mine_paths.begin()[m_preset] : kNone;
}

void CBaseAlphaAIComponent::start_mines(int32_t first) {
    if (!m_leaves_mines) {
        m_mine_at = entity->place.place();
        m_mines_left = 0;
        m_since_mine = settings().m_mines_most_pause;
        m_mine_first = first;
    }
    m_leaves_mines = true;
}

void CBaseAlphaAIComponent::stop_mines() {
    m_leaves_mines = false;
    m_mines_left = 0;
    if (CFXComponent* const effects = effects_of(*entity)) effects->activate(settings().m_mines_effect, false, true);
}

// The first of the three is 1 or 2 at first, and never the same twice in a row; so one to three of them come.
void CBaseAlphaAIComponent::plan_mine(float seconds, bool the_first) {
    const auto draw = [] { return crt::random() & 0x7FFF; };
    if (the_first) {
        if (CFXComponent* const effects = effects_of(*entity)) effects->activate(settings().m_mines_effect, true, false);
        if (m_mine_first < 0) {
            const int32_t either = draw() % 2;
            if (m_mine_first_before == 0 || (m_mine_first_before == 1 && either)) m_mine = either + 1;
            else if (m_mine_first_before == 1 || m_mine_first_before == 2) m_mine = either;
        } else {
            m_mine = m_mine_first;
            m_mine_first = -1;
        }
        m_mine_first_before = m_mine;
        m_mines_left = 0;
    }
    tell(*entity, "OnScheduledBombFire");
    m_mine_in = seconds;
    m_since_mine = 0;
    const float least = settings().m_mines_least_distance, most = settings().m_mines_most_distance;
    m_mine_distance = canonical(least + canonical(canonical(float(draw()) * 0x1.0002p-15f) * canonical(most - least)));
}

CEntity* CBaseAlphaAIComponent::make_mine(const StringId& actor) {
    constexpr uint8_t kFlags = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, set by 0x0062D000
    return make_entity(game_entities(), actor.c_str(), g_actor_classes ? g_actor_classes->find(actor) : nullptr, kFlags);   // 0x001C8540
}

std::optional<float> CBaseAlphaAIComponent::camera_floor() const {
    const std::optional<float> floor = CBossAIComponent::camera_floor();
    return m_shows_mine ? floor ? std::min(*floor, m_mine_low) : m_mine_low : floor;
}

// The place where the giant mine is, and once that is gone it goes back up to the Alpha; the camera shows as much below.
void CBaseAlphaAIComponent::follow_giant_mine(float delta) {
    constexpr float kUp = 800.0f;                    // in a second
    if (m_shows_mine) {
        const float here = entity->place.place().y;
        if (m_mine_low < here) m_mine_low = canonical(m_mine_low + canonical(delta * kUp));
        if (!(m_mine_low < here)) m_shows_mine = false;
    }
    const CEntity* const mine = m_giant_mine.get();
    if (!mine) return;
    const float at = mine->place.place().y;
    if (!m_shows_mine || !(m_mine_low <= at)) m_mine_low = at;
    m_shows_mine = true;
}

void CBaseAlphaAIComponent::leave_mine() {
    if (CFXComponent* const effects = effects_of(*entity)) effects->activate(settings().m_mines_effect, false, true);
    CEntity* const mine = make_mine(settings().m_mine);
    if (!mine) return;
    mine->drift_factor = entity->drift_factor;
    const Vector3 &here = entity->place.place(), &off = settings().m_mine_offset;
    m_mine_at = {canonical(here.x + off.x), canonical(here.y + off.y), canonical(here.z + off.z)};
    mine->put_at(m_mine_at);
    if (auto* const falls = dynamic_cast<CWeaponMovement*>(mine->part(StringId("MOVEMENT")))) {
        falls->way = {0, -1, 0};
        falls->how_much = 0;
        falls->set_shooter(entity);
    }
    if (m_mines_left < m_mines.size()) m_mines[m_mines_left++] = EntityHandle(mine);   // FIX (A): the original writes past its three
    tell(*entity, "OnBombFire");
}

void CBaseAlphaAIComponent::step_mines(float delta) {
    if (!m_leaves_mines) return;
    if (!(0 < m_mine_in)) {
        m_since_mine = canonical(m_since_mine + delta);
        const float away = std::fabs(canonical(m_mine_at.x - entity->place.place().x));
        if (m_mine_distance < away || settings().m_mines_most_pause <= m_since_mine) plan_mine(m_mines_charge_for, true);
        return;
    }
    m_mine_in = canonical(m_mine_in - delta);
    if (0 < m_mine_in) return;
    // It waits while it is too near to one of those that it just left.
    for (uint32_t i = 0; i < m_mines_left; ++i) {
        const CEntity* const mine = m_mines[i].get();
        if (!mine || !(std::fabs(canonical(mine->place.place().x - entity->place.place().x)) <= settings().m_mines_apart)) continue;
        m_mine_in = canonical(m_mine_in + delta);
        return;
    }
    m_mine_in = 0;
    leave_mine();
    if (++m_mine < kInOneGo) plan_mine(0.15f, false);
}

}  // namespace msr::game
