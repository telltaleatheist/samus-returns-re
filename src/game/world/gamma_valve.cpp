#include "game/world/gamma_valve.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/camera/boss_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/arenas.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gamma_ai.h"
#include "game/world/level_loading.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"
#include "game/world/projectile_movement.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

static constexpr const char *kIntoValve = "usevalve", *kFrozenIntoValve = "frozenusevalve";

constinit CClass CCharClassGammaValveComponent::s_class = a_class<CCharClassGammaValveComponent, CCharClassComponent>("CCharClassGammaValveComponent");
constinit CClass CGammaValveComponent::s_class = a_class<CGammaValveComponent, CComponent>("CGammaValveComponent");

void CGammaValveComponent::declare(Declare<CGammaValveComponent>& d) { d.field<&CGammaValveComponent::m_intro_name>("m_sUseIntroProp", ""); }

void CGammaValveComponent::begin_play() {
    if (CAnimationComponent* const animation = animation_of(*entity)) animation->listen(*this);
}

void CGammaValveComponent::play_delay(uint32_t flags) {
    if (entity->way(Way::kModelUpdater) && is_partly_on_screen(*entity) && start_action(*entity, "delay", flags)) m_intro_name = StringId("");
}

void CGammaValveComponent::step(float delta) {
    CComponent::step(delta);
    if (m_intro_name.empty()) return;
    bool comes_out = true;
    if (g_game) g_game->m_board.get(section_of_level(), m_intro_name, &comes_out);
    if (comes_out) m_was_on = true;
    if (comes_out || !m_was_on) play_delay(0);
}

bool CGammaValveComponent::action_ended(const Action& ended) {
    static const StringId kUse("use");
    if (!(ended.name == kUse)) return true;
    if (!m_intro_name.empty()) play_delay(kOnlyAfter);
    return false;
}

// --- how a Gamma goes there ---

namespace {

float of_tree(CGammaAIComponent& ai, const char* name, float other) {
    ai.m_values.get(CAIComponent::section(), StringId(name), &other);
    return other;
}

float far_apart(const CEntity& one, const CEntity& other) { return std::fabs(canonical(one.place.place().x - other.place.place().x)); }

}  // namespace

const char* CGammaAIComponent::arena() const {
    const CSpawnPointComponent* const point = entity->way(Way::kLife) ? point_of(*entity) : nullptr;
    const CSpawnGroupComponent* const group = point ? point->spawn_group() : nullptr;
    return group ? group->arena() : "";
}

void CGammaAIComponent::set_arena_life(float life) {
    m_arena_life = life;
    if (!(life > 0)) return;
    if (CLifeComponent* const its = life_of(*entity)) its->set_life(life, true);
}

float CGammaAIComponent::most_life() const {
    const float most = CBaseAlphaAIComponent::most_life();
    return m_arena_life > 0 && m_arena_life <= most ? m_arena_life : most;
}

void CGammaAIComponent::add_valve(const char* name) {
    constexpr size_t kRoom = 16;                     // FIX (A): the original writes past its list
    if (CEntity* const its = game_entities().find(StringId(name), EntityLists::kAsScripts); its && m_valves.size() < kRoom) m_valves.emplace_back(its);
}

bool CGammaAIComponent::reaches(const CEntity* valve) const {
    if (!valve) return false;
    const CEntity* const target = target_of(*entity);
    if (!target) return true;
    const float here = entity->place.place().x, there = valve->place.place().x, hers = target->place.place().x;
    return !(here > there && here > hers && hers > there) && !(there > here && hers > here && there > hers);
}

void CGammaAIComponent::choose_valve(bool one) {
    if (!one) {
        m_valve = {};
        m_ground_attacks = 0;
        m_no_valve_for = of_tree(*this, "fGotoValveRepeatTime", 0);
        return;
    }
    if (m_valve) return;
    for (const EntityHandle& each : m_valves)
        if (reaches(each.get()) && (!m_valve || far_apart(*entity, *each.get()) < far_apart(*entity, *m_valve.get()))) m_valve = each;
}

// It has lost enough of its life; or Samus was long enough in its cave, if hers is low enough. In the air it can't go there, and frozen only once it has attacked.
// A NaN is never a reason.
void CGammaAIComponent::step_wants_valve(float delta) {
    constexpr int32_t kNothing = 0x34000000;
    if (m_no_valve_for > 0) {
        const float still = canonical(m_no_valve_for - delta);
        m_no_valve_for = still > 0 ? still : 0;
    }
    const float least = of_tree(*this, "fGotoValveLifePct", -1.0f), time = of_tree(*this, "fGotoValveTime", -1.0f), hers = of_tree(*this, "fGotoValveSamusLife", -1.0f);
    m_wants_a_valve = false;
    if (m_valve_reason == ValveReason::kNone) {
        if (m_valves.empty() || m_no_valve_for != 0) return;
        const CLifeComponent* const life = life_of(*entity);
        const float left = life && std::bit_cast<int32_t>(life->most()) > kNothing ? canonical(life->life() / life->most()) : 0;
        if (least >= 0 && life && left <= least) {
            m_valve_reason = ValveReason::kLife;
        } else {
            if (m_ignores_time || !(time >= 0) || !(m_target_inside_ever >= time)) return;
            const CEntity* const target = target_of(*entity);
            const CLifeComponent* const its = target ? life_of(*target) : nullptr;
            if (!(hers <= 0) && !(its && its->life() <= hers)) return;
            m_valve_reason = ValveReason::kTime;
        }
    }
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    if ((moves && moves->is_flying()) || (m_is_frozen && m_ground_attacks < 1)) return;
    m_wants_a_valve = m_valve ? reaches(m_valve.get()) : std::ranges::any_of(m_valves, [this](const EntityHandle& each) { return reaches(each.get()); });
}

// The next one comes with as much life as this has, but no less than what has it flee, nor than three tenths.
CGammaAIComponent::Climb CGammaAIComponent::climb_into_valve(float* off) {
    constexpr float kRight = 5.0f, kLeast = 0.3f;
    static const StringId kValve("VALVE");
    CEntity* const valve = m_valve.get();
    if (!valve || !entity->way(Way::kAnimation)) return Climb::kNothing;
    const float far = far_apart(*valve, *entity);
    *off = std::fabs(canonical(far - settings().m_valve_distance));
    if (0 < canonical(*off - kRight) || canonical(*off + kRight) < 0) return far <= settings().m_valve_distance ? Climb::kTooNear : Climb::kNothing;
    start_action(*entity, m_is_frozen ? kFrozenIntoValve : kIntoValve);
    start_action(*valve, "use");

    auto* const part = dynamic_cast<CGammaValveComponent*>(valve->part(kValve));
    const char* const name = arena();
    if (!part || !*name) return Climb::kClimbs;
    part->m_intro_name = of_arena(name, "_UseIntro");
    part->m_was_on = false;
    const CLifeComponent* const life = life_of(*entity);
    if (!g_game || !life) return Climb::kClimbs;
    const float fled_at = of_tree(*this, "fGotoValveLifePct", -1.0f), most = life->most(), least = canonical(most * kLeast);
    float left = life->life();
    if (fled_at > 0) left = std::max(left, canonical(most * fled_at));
    g_game->m_board.set(section_of_level(), of_arena(name, "_Life"), left < least ? least : left);
    return Climb::kClimbs;
}

bool CGammaAIComponent::action_ended(const Action& ended) {
    if (!(ended.name == StringId(kIntoValve)) && !(ended.name == StringId(kFrozenIntoValve))) return true;
    went_in();
    return false;
}

void CGammaAIComponent::went_in() {
    auto* const level = static_cast<Scenario*>(game_entities().m_scenario);
    if (!level) return;
    if (const StringId name(arena()); *name.c_str() && g_game) {
        Blackboard& board = g_game->m_board;
        const StringId used = of_arena(name.c_str(), "_ValveUsed");
        int32_t times = 0;
        board.get(section_of_level(), used, &times);
        board.set(section_of_level(), used, times + 1);
        board.set(section_of_level(), of_arena(name.c_str(), "_IgnoreTargetLife"), m_valve_reason == ValveReason::kTime);
        level->m_arenas.select_another(name);
        m_is_in_valve = true;
        game_entities().delete_later(*entity);
    }
    const CCameraComponent* const camera = game_camera(game_entities());
    const CCameraCtrl* const shows = camera ? camera->first() : nullptr;
    if (shows && shows->get_class() == &CBossCameraCtrl::s_class) script::call("Scenario.ActivateDefaultCamera", {false});
}

}  // namespace msr::game
