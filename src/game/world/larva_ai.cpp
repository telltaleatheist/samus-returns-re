#include "game/world/larva_ai.h"

#include <algorithm>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/metroid_radar.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/boss_checkpoints.h"
#include "game/world/component.h"
#include "game/world/door_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/held_player.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassMetroidAIComponent::s_class = a_class<CCharClassMetroidAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassMetroidAIComponent");
constinit CClass CMetroidAIComponent::s_class = a_class<CMetroidAIComponent, CBehaviorTreeAIComponent>("CMetroidAIComponent");
constinit CClass CLarvaMetroidLifeComponent::s_class = a_class<CLarvaMetroidLifeComponent, CEnemyLifeComponent>("CLarvaMetroidLifeComponent");

namespace {

const char* group_of(const CEntity& larva) {
    const CSpawnPointComponent* const point = point_of(larva);
    return point ? point->group() : "";
}

// Once each.
void add_to(std::vector<EntityHandle>& list, CEntity& entity) {
    if (std::ranges::none_of(list, [&entity](const EntityHandle& each) { return each.get() == &entity; })) list.emplace_back(&entity);
}

}  // namespace

void is_found(const CEntity& larva) {
    if (!g_game) return;
    const char* const group = group_of(larva);
    g_game->m_board.set(section_of_level(), StringId((std::string("entity_") + group + "_discovered").c_str()), true);
    if (g_minimap && g_minimap->m_shown) g_minimap->m_shown->find_metroid(StringId(group));
}

Struck CCharClassMetroidAIComponent::struck(const CEntity& own) const { return holds_player() || is_frozen(own) ? Struck::kBlocked : Struck::kPushed; }

void CMetroidAIComponent::declare(Declare<CMetroidAIComponent>& d) {
    using C = CMetroidAIComponent;
    d.function<&C::add_door>("AddDoorToLock");
    d.function<&C::add_point>("AddSpawnPointToUnlock");
}

void CMetroidAIComponent::add_door(const char* name) {
    CEntity* const door = game_entities().find(StringId(name), EntityLists::kAsScripts);
    if (door && dynamic_cast<const CDoorLifeComponent*>(door->way(Way::kLife))) add_to(m_doors, *door);
}

void CMetroidAIComponent::add_point(const char* name) {
    static const StringId kPoint("SPAWNPOINT");
    CEntity* const point = game_entities().find(StringId(name), EntityLists::kAsScripts);
    if (point && dynamic_cast<const CSpawnPointComponent*>(point->part(kPoint))) add_to(m_points, *point);
}

void CMetroidAIComponent::put_away() {
    CBehaviorTreeAIComponent::put_away();
    m_points.clear();
    m_doors.clear();
    m_doors_are_shut = false;
}

bool CMetroidAIComponent::is_alive() const {
    const auto* const life = dynamic_cast<const CLifeComponent*>(entity->way(Way::kLife));
    return !life || !life->is_dead();
}

void CMetroidAIComponent::shut_doors() {
    m_doors_are_shut = true;
    boss_checkpoints().shut_doors(m_doors, m_points);
}

void CMetroidAIComponent::count(bool is_one) {
    m_is_counted = is_one;
    if (g_game) g_game->m_metroids_after_her += is_one ? 1 : -1;
}

// It counts until it is neither after her nor in view, and a frozen one counts for as long as it is frozen.
void CMetroidAIComponent::step(float delta) {
    CBehaviorTreeAIComponent::step(delta);
    if (is_alive()) {
        if (m_is_after_her && !m_is_counted) {
            count(true);
            look_for_metroids(false);
        } else if (m_is_counted && m_on_screen_for <= 0 && !m_is_after_her && !is_frozen(*entity) && !m_ignored && !shown_placeholder()) {
            count(false);
            look_for_metroids(false);
        }
    }
    if (m_own && m_own->m_sleeps_out_of_view && entity->steps_taken > 1 && !entity->sleeps && !m_doors_are_shut && is_alive()) shut_doors();
}

// The Ice Beam freezes it (frozen_component.h); nothing else does anything to it until it is frozen, and then only missiles and the Beam Burst do.
HitResult CMetroidAIComponent::met_hit(Hit& hit) {
    const CTunableCharClassMetroidAIComponent& numbers = CTunableCharClassMetroidAIComponent::s_tunable;
    if (!m_doors_are_shut && is_alive()) shut_doors();
    const uint32_t kinds = hit.m_kinds;
    if (kinds & kWeaponBoost) hit.m_damage = canonical(hit.m_damage * numbers.weapon_boost);
    else if (kinds & kPlasmaBeam) hit.m_damage = canonical(hit.m_damage * numbers.plasma_beam_charge);
    else if (kinds & kMissile) hit.m_damage = canonical(hit.m_damage * numbers.missile);
    else if (kinds & kSuperMissile) hit.m_damage = canonical(hit.m_damage * numbers.super_missile);
    if (const HitResult answer = CBehaviorTreeAIComponent::met_hit(hit); answer != HitResult::kNothing) return answer;
    if ((is_frozen(*entity) && (hit.m_kinds & (kWeaponBoost | kSuperMissile | kMissile))) || (hit.m_kinds & kIceBeam)) return HitResult::kNothing;
    if (hit.m_kinds & kSuperMissile) push_aside();
    return HitResult::kNoHarm;
}

// A short one when a blow pushed it not long before. FIX (A): without a target the original reads through null.
void CMetroidAIComponent::push_aside() const {
    constexpr int32_t kLongAgo = 0x400CCCCD;         // 2.2 seconds
    const CEntity* const target = target_of(*entity);
    if (!target) return;
    const bool is_short = plane::whole(m2C8) != plane::whole(-1.0f) && plane::whole(m2C8) < kLongAgo;
    const bool to_right = target->place.place().x <= entity->place.place().x;
    start_action(*entity, to_right ? (is_short ? "rightpushshort" : "rightpush") : (is_short ? "leftpushshort" : "leftpush"), kAgain);
}

// Left out: that the mark goes which an amiibo has put on the map (0x00204CD4), as ours has none.
void CMetroidAIComponent::died(const Hit& hit) {
    static const StringId kDefeated("DEFEATED_ENEMIES"), kMetroids("ITEM_METROID_COUNT");
    CBehaviorTreeAIComponent::died(hit);
    m_is_after_her = false;
    if (metroid_radar()) {
        if (m_is_counted) count(false);
        look_for_metroids(true);
    }
    if (m_own && !m_own->m_defeated_class.empty()) {
        if (g_game) {
            int32_t before = 0;
            g_game->m_board.get(kDefeated.hash(), m_own->m_defeated_class, &before);
            g_game->m_board.set(kDefeated.hash(), m_own->m_defeated_class, before + 1);
        }
        const CEntity* const player = game_entities().m_player.get();
        if (auto* const items = player ? dynamic_cast<CInventoryComponent*>(player->way(Way::kInventory)) : nullptr) {
            items->add(kMetroids, 1.0f);
            tell_of_metroids();
        }
        script::call("CurrentScenario.OnMetroidDead");
        is_found(*entity);
    }
    boss_checkpoints().open_doors_if_all_died();
}

Passes CLarvaMetroidLifeComponent::lets_through(uint32_t kinds, const Collider*) const {
    if (kinds & (kBomb | kPowerBomb)) m_was_bombed = true;
    else if (entity && action_has(*entity, "Absorb")) return Passes::kUnmet;
    return kinds & kPlasmaBeam ? Passes::kYes : Passes::kNo;
}

}  // namespace msr::game
