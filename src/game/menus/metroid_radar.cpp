#include "game/menus/metroid_radar.h"

#include <algorithm>
#include <bit>
#include <cfloat>
#include <optional>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/camera/animated_camera.h"
#include "game/camera/boss_camera.h"
#include "game/camera/camera_component.h"
#include "game/camera/melee_camera.h"
#include "game/combat/shots.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_looks.h"
#include "game/minimap/minimap.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/world_tunables.h"
#include "game/world/actor_class.h"
#include "game/world/boss_ai.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading.h"
#include "game/world/scenario.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr Color kClear{1, 1, 1, 0};
constexpr float kRestOfPulse = 0.2f;                 // the next one begins at that

// The original compares the bits, as whole numbers.
bool is_below(float a, float b) { return std::bit_cast<int32_t>(a) < std::bit_cast<int32_t>(b); }
float mixed(float a, float b, float c) { return canonical(a + canonical(b * c)); }

bool kept(const StringId& name) {
    bool its = false;
    g_game->m_board.get(section_of_level(), name, &its);
    return its;
}

int32_t deaths_in(const CSpawnGroupComponent& group) {               // @ 0x0020A3AC
    int32_t its = 0;
    g_game->m_board.get(section_of_level(), group.m_deaths, &its);
    return its;
}

// Of a fight that goes from cave to cave, whether it is on and in this one; nothing for a group of no such fight.
std::optional<bool> is_where_it_is(Scenario& level, const CSpawnGroupComponent& group) {
    if (!*group.arena()) return std::nullopt;
    const Arena* const its = level.m_arenas.find(StringId(group.arena()));
    return its && !its->m_all_dead && its->m_selected.get() == &group;
}

bool makes(const CSpawnGroupComponent& group, const StringId& what) {
    return std::ranges::any_of(group.m_points, [&what](const CSpawnPointComponent* each) { return each->makes == what; });
}

// Areas 7 and 10 have some that it says nothing of until a script of the level has noted that she knows of their kind.
bool is_still_secret(const Scenario& level, const CSpawnGroupComponent& group) {
    static const StringId kArea7("s070_area7"), kArea10("s100_area10"), kOmega("omega"), kQueen("queen"), kMetroid("metroid");
    static const StringId kKnowsOmega("OmegaDiscovered"), kKnowsQueen("QueenDiscovered"), kKnowsMetroid("MetroidDiscovered");
    if (level.m_name == kArea10) return (!kept(kKnowsQueen) && makes(group, kQueen)) || (!kept(kKnowsMetroid) && makes(group, kMetroid));
    return level.m_name == kArea7 && !kept(kKnowsOmega) && makes(group, kOmega);
}

// Whose fight the camera shows: any one's, or that boss's alone.
struct Watched {
    bool m_any = false;
    const CBossCameraCtrl* m_boss = nullptr;
};
// Left out: the camera of the Queen's grapple (0x00791B28), which isn't ported and is one of any.
Watched watched() {
    const CCameraComponent* const camera = game_camera(game_entities());
    const CCameraCtrl* const first = camera ? camera->first() : nullptr;
    return {dynamic_cast<const CAnimatedCameraCtrl*>(first) || dynamic_cast<const CSynchronizedBlockCameraCtrl*>(first), dynamic_cast<const CBossCameraCtrl*>(first)};
}

bool fights_here(const CSpawnGroupComponent& group, const Watched& camera) {
    if ((!camera.m_any && !camera.m_boss) || !group.m_player_inside) return false;
    return std::ranges::any_of(group.m_made, [&camera](const EntityHandle& each) {
        const CEntity* const its = each.get();
        const auto* const ai = its ? dynamic_cast<const CBossAIComponent*>(its->way(Way::kAI)) : nullptr;
        return ai && ai->m_target_inside && (camera.m_any || camera.m_boss->boss() == its);
    });
}

// Across and up added: 0 within it.
float way_to(const Bounds2& box, const Vector2& from) {
    const auto away = [](float at, float least, float most) { return at > most ? canonical(at - most) : at < least ? canonical(least - at) : 0.0f; };
    return canonical(away(from.x, box.least.x, box.most.x) + away(from.y, box.least.y, box.most.y));
}

}  // namespace

// --- what is near ---

void MetroidRadar::look(bool again) {
    if (!again && m_looked_in == g_step_count) return;
    m_looked_in = g_step_count;
    auto* const level = g_game ? static_cast<Scenario*>(game_entities().m_scenario) : nullptr;
    if (!level) return;
    if (m_forced >= 0) {
        m_nearness = m_forced_nearness >= 0 ? m_forced_nearness : 1.0f;
        if (!m_waits_for_fight || !looks_only_ahead(*level)) m_finds = m_forced;
        return;
    }
    if (g_game->m_metroids_after_her) {
        m_nearness = 1, m_finds = kMet;
        return;
    }
    const CEntity* const samus = game_entities().m_player.get();
    if (!samus) return;
    const Watched camera = watched();
    const Vector3& at = samus->place.place();
    const std::optional<Vector2> square = g_minimap ? g_minimap->middle_of_her_square() : std::nullopt;
    // The nearest is found by where she is, but how near it is goes by the middle of her square on the map.
    float nearest = FLT_MAX, by_map = FLT_MAX;
    bool any = false, met = false;
    for (const Handle<CSpawnGroupComponent>& each : level->m_metroid_groups) {
        CSpawnGroupComponent* const group = each.get();
        if (!group || !is_where_it_is(*level, *group).value_or(deaths_in(*group) < 1) || is_still_secret(*level, *group)) continue;
        if (fights_here(*group, camera)) {
            met = true;
            if (!m_group) m_group = Handle<CSpawnGroupComponent>(group);
        }
        for (const CSpawnPointComponent* const point : group->m_points) {
            Collider* const area = point->m_area.get();
            if (area && area->m_bounds_are_old) area->find_bounds();
            const float away = area ? way_to(area->m_bounds, {at.x, at.y}) : FLT_MAX;
            if (any && !(away < nearest)) continue;
            any = true, nearest = away;
            by_map = square && area ? way_to(area->m_bounds, *square) : away;   // FIX (A): without a shape the original reads through null
        }
        if (met) break;
    }
    const CTunableMetroidRadar& numbers = CTunableMetroidRadar::s_tunable;
    const float reach = canonical(numbers.detection_distance_in_tiles * numbers.unit_length);
    if (!(by_map <= reach)) {
        m_finds = kNone, m_nearness = 0;
        return;
    }
    m_finds = met ? kMet : kNear;
    const float share = canonical(canonical(1.0f / reach) * by_map);
    m_nearness = !is_below(share, 1.0f) ? 0.0f : share < 0 ? 1.0f : canonical(1.0f - share);
}

// Here one that has only come is a fight already, and none is secret.
bool MetroidRadar::looks_only_ahead(Scenario& level) {
    if (!game_entities().m_player.get()) return true;
    const Watched camera = watched();
    if (!camera.m_any && !camera.m_boss) return true;
    for (const Handle<CSpawnGroupComponent>& its : level.m_metroid_groups) {
        CSpawnGroupComponent* const group = its.get();
        if (!group || !is_where_it_is(level, *group).value_or(deaths_in(*group) < 1) || !group->m_player_inside) continue;
        if (std::ranges::none_of(group->m_made, [&camera](const EntityHandle& each) { return camera.m_any || each.get() == camera.m_boss->boss(); })) continue;
        if (!m_group) m_group = Handle<CSpawnGroupComponent>(group), m_waits_for_fight = false;
        break;
    }
    return m_waits_for_fight;
}

void MetroidRadar::met() {
    const CSpawnGroupComponent* const group = m_group.get();
    if (!group) return;
    const StringId name((std::string("entity_") + group->entity->name.c_str() + "_discovered").c_str());
    if (kept(name)) return;
    g_game->m_board.set(section_of_level(), name, true);
    if (g_minimap && g_minimap->m_shown) g_minimap->m_shown->find_metroid(group->entity->name);
}

// Left out: that the mark goes which a husk's hint has put on the map (0x001F58B0), as ours has none.
void MetroidRadar::leave() {
    const CSpawnGroupComponent* const group = m_group.get();
    if (!group) return;
    if (deaths_in(*group) >= 1) {
        if (g_minimap && g_minimap->m_shown) g_minimap->m_shown->find_metroid(group->entity->name);
    } else if (*group->arena()) {
        forget_place(*group);
    }
    m_group = {};
}

void MetroidRadar::metroid_dies(const CEntity& creature) {
    if (!game_entities().m_scenario || !creature.actor_class || !is_metroid(creature.actor_class->name)) return;
    if (!m_group)
        if (const CSpawnPointComponent* const point = point_of(creature)) m_group = Handle<CSpawnGroupComponent>(point->spawn_group());
    if (g_minimap) leave();
    look(true);
}

void MetroidRadar::force(int32_t finds, float nearness, bool is_heard, bool at_fight) {
    m_forced = finds, m_forced_nearness = nearness, m_forced_is_heard = is_heard, m_waits_for_fight = at_fight;
}

void MetroidRadar::let_go() { force(-1, -1.0f, false, false); }

float MetroidRadar::seconds_to_scream() const {
    static const StringId kArea7("s070_area7"), kArea10("s100_area10"), kOmegas("SG_Omega_001"), kQueens("SG_Queen"), kKnowsOmega("OmegaDiscovered"), kKnowsQueen("QueenDiscovered");
    constexpr float kFar = 3600.0f;
    float seconds = -1.0f;
    auto* const level = static_cast<Scenario*>(game_entities().m_scenario);
    if (!level || !game_entities().m_player.get() || !g_minimap) return seconds;
    const Vector2 middle = g_minimap->middle_of_her_square().value_or(Vector2{0, 0});
    const auto is_near = [](float at, float of) { return at >= canonical(of - kFar) && at <= canonical(of + kFar); };
    for (const Handle<CSpawnGroupComponent>& each : level->m_metroid_groups) {
        const CSpawnGroupComponent* const group = each.get();
        if (!group) continue;
        const std::optional<bool> is_there = is_where_it_is(*level, *group);
        if (!is_there.value_or(deaths_in(*group) != 1)) continue;
        const StringId& name = group->entity->name;
        if (!is_there && ((level->m_name == kArea7 && name == kOmegas && !kept(kKnowsOmega)) || (level->m_name == kArea10 && name == kQueens && !kept(kKnowsQueen)))) continue;
        const bool any = std::ranges::any_of(group->m_points, [&](const CSpawnPointComponent* point) {
            const Vector3& at = point->entity->place.place();
            return is_near(at.x, middle.x) && is_near(at.y, middle.y);
        });
        if (any) seconds = canonical(0.5f + canonical(static_cast<float>(crt::random() % 3) * 0.25f));   // each draws, and the last one counts
    }
    return seconds;
}

// --- what is seen and heard ---

void MetroidRadar::find(const CDisplayObjectContainer* info) {
    keep_part(m_white, info, "MetroidRadarWhite");
    keep_part(m_colored, info, "MetroidRadarColor");
    keep_part(m_base, info, "MetroidRadar");
    keep_part(m_flare, info, "MetroidFlare");
    reset();
}

void MetroidRadar::reset() {
    m_grows = true;
    m_shows = m_finds = kNone;
    m_waits_for_fight = false;
    m_group = {};
    m_forced = -1;
    m_light = -1.0f;
    show(kClear, kClear, 1, kClear);
}

void MetroidRadar::show(const Color& colored, const Color& white, float base, const Color& flare) {
    paint(m_colored.get(), colored);
    paint(m_white.get(), white);
    paint(m_base.get(), {1, 1, 1, base});
    paint(m_flare.get(), flare);
}

// From yellow, far off, to orange.
void MetroidRadar::show_near() {
    const float red = mixed(1.0f, m_nearness, 0.15f), green = canonical(red - canonical(m_nearness * 1.15f)), light = canonical(m_light - kRestOfPulse), share = mixed(0.5f, m_nearness, 0.5f);
    const float alpha = mixed(kRestOfPulse, light, share), strong = mixed(1.0f, canonical(red - green), 3.0f);
    show({red, green, 0, alpha}, {1, 1, 1, mixed(0.1f, light, share)}, 0.4f,
         {canonical(red * strong), canonical(mixed(green, strong, 0.025f) - 0.025f), canonical(canonical(strong * 0.025f) - 0.025f), mixed(alpha, canonical(alpha * green), 0.25f)});
}

void MetroidRadar::beep(const char* file, const char* limited_as, float volume, float pitch) const {
    if ((m_forced < 0 || m_forced_is_heard) && !m_is_silent) begin_sound({.file = StringId(file), .limited_as = StringId(limited_as), .volume = volume, .pitch = pitch});
}

void MetroidRadar::step(float seconds, bool a_window_is_open) {
    const float falls_by = canonical(canonical(seconds * 3.0f) * mixed(0x1.999998p-3f, m_nearness, 0.8f));
    if (m_shows == kNone) {
        if (m_light > 0) {                                           // it goes out
            const float light = canonical(m_light - falls_by);
            m_light = light > 0 ? light : 0.0f;
            show({1, 1, 0, m_light}, {1, 1, 1, m_light}, canonical(1.0f - canonical(m_light * 2.5f)), {1, 1, 0, m_light});
            if (m_light == 0) m_light = -1.0f;
            return;
        }
        show(kClear, kClear, 1, kClear);
        if (m_finds > kNone) m_light = -1.0f, ++m_shows;
    } else if (m_shows == kNear) {
        if (m_finds == kMet) {
            if (!a_window_is_open) beep("generic/metroid_alarm_end.wav", "BOSS_DISCOVER", 1, 1);
            m_shows = kMet;
            m_light = -1.0f;
            return met();
        }
        if (is_below(m_light, kRestOfPulse)) {
            if (m_finds == kNone) {
                m_shows = kNone;
                return;
            }
            m_light = 1;
            const float volume = mixed(0.1f, m_nearness, 0.9f);
            if (!a_window_is_open) beep("generic/metroid_alarm.wav", "DEFAULT", volume > 0.1f ? std::min(volume, 1.0f) : 0.1f, mixed(1.0f, m_nearness, 0.05f));
        } else {
            m_light = canonical(m_light - falls_by);
        }
        show_near();
    } else if (m_shows == kMet) {                                    // red, up and down
        if (m_light < 0) {
            m_grows = false;
            m_light = 1;
            show({1, 0, 0, 1}, {1, 1, 1, 1}, 0.4f, {3, 0.15f, 0.15f, 1});
        } else {
            m_light = canonical(m_grows ? m_light + seconds : m_light - seconds);
            if (m_grows ? is_below(1.0f, m_light) : is_below(m_light, 0.7f)) m_grows = !m_grows;
            const float light = m_light > 0 ? std::min(m_light, 1.0f) : 0.0f, dim = canonical(light * 0.15f);
            show({1, 0.1f, 0.1f, light}, {1, 1, 1, canonical(light * 0.95f)}, 0.4f, {mixed(1.0f, light, 2.0f), dim, dim, light});
        }
        if (m_finds >= kMet) return;
        m_light = -1.0f;
        --m_shows;
        leave();
    }
}

}  // namespace msr::game
