// The game itself, without a window, with the storm over the surface as Samus comes back up: at the last save station it is far off, its lightning goes with one light, and it thunders softly. She walks into
// the place where Ridley's scene begins, and after it stands beside her ship below the storm, whose lightning brightens the whole level and thunders loudly. A script turns it off, and the level is as before.
// Its pictures go into the folder MSR_PICTURES, if that is set. The program's argument is the first random number.
#include "with_the_baby.h"

#include <set>

#include "game/graphics/drawer.h"
#include "game/graphics/flat_objects.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/light_in_pass.h"
#include "game/graphics/scene.h"
#include "game/graphics/surroundings.h"
#include "game/world/cutscene.h"
#include "game/world/ridley_ai.h"
#include "game/world/ridley_storm.h"
#include "game/world/sound_there.h"
#include "game/world/sub_areas.h"

namespace {

CRidleyStormComponent& storm_of(const char* name) {
    CEntity* const its = game_entities().find(StringId(name), EntityLists::kAsScripts);
    return dynamic_cast<CRidleyStormComponent&>(*its->part(StringId("CONTROLLER")));
}
CRidleyStormComponent& far_storm() { return storm_of("LE_PreRain"); }
CRidleyStormComponent& storm() { return storm_of("LE_RidleyStorm"); }
bool is_at_ship() { return g_sub_areas->now() && g_sub_areas->now()->m_area->m_name == StringId("collision_camera_021"); }

// He would kill her with one stomp, or knock her away from the ship. His attacks: ridley_strikes_in_play.
void holds_ridley_off() {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (const CEntity* const one = each->m_last.get())
                if (auto* const ai = dynamic_cast<CRidleyAIComponent*>(one->way(Way::kAI))) ai->m_forced_attack = StringId("none of them"), ai->m810 = 0;
}

// How many lights of the level are on, and how many of its things are left out of the picture.
std::pair<int, int> lights_and_hidden() {
    const auto& objects = static_cast<const WorldObjects&>(*g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects);
    std::pair<int, int> found{0, 0};
    for (uint32_t i = 0; i < objects.m_count; ++i) {
        const auto* const light = dynamic_cast<const LightInPass*>(objects.m_all[i]);
        found.first += light && light->m_on, found.second += objects.m_all[i]->m_left_out;
    }
    return found;
}

// Whether a light of the level is as strong as that.
bool some_light_is(float strength) {
    const auto& objects = static_cast<const WorldObjects&>(*g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects);
    for (uint32_t i = 0; i < objects.m_count; ++i)
        if (const auto* const its = dynamic_cast<const LightInPass*>(objects.m_all[i]); its && its->m_on && its->m_item->light() && its->m_item->light()->m_strength == strength) return true;
    return false;
}

// What was seen since a part began.
struct Seen {
    int flashes = 0, steps = 0;
    bool was_bright = false, light_goes_along = true, sky_goes_along = true, sky_stays = true;
    std::multiset<float> thunders;                   // where each was
    std::set<std::string> files;
    uint32_t last = 0;
    float loudest = 0;
} seen;

void look(const char* what, uint32_t since, const CRidleyStormComponent& at) {
    if (since == 0) {
        seen = Seen();
        for (const AreaSoundAsked& each : g_area_sounds) seen.last = std::max(seen.last, each.m_sound.m_handle);
    }
    for (const AreaSoundAsked& each : g_area_sounds)
        if (!each.m_ends && each.m_sound.m_handle > seen.last && std::string(each.m_sound.m_name.c_str()).find("thunder") != std::string::npos)
            seen.thunders.insert(each.m_sound.m_at.x), seen.files.insert(each.m_sound.m_name.c_str()), seen.last = each.m_sound.m_handle, seen.loudest = std::max(seen.loudest, each.m_sound.m_volume);
    const SurroundingsPreset& preset = *look_there_is();
    const float strength = at.m_strength;
    const bool bright = strength > 0.9f;
    ++seen.steps;
    seen.light_goes_along &= some_light_is(strength);
    seen.sky_goes_along &= std::fabs(g_drawer->m_sky.y - (preset.m_sky.y + (0.247f - preset.m_sky.y) * strength)) < 0.001f && std::fabs(g_drawer->m_depth_color[0] - (preset.m_depth_color[0] + (1 - preset.m_depth_color[0]) * strength)) < 0.001f;
    seen.sky_stays &= std::fabs(g_drawer->m_sky.y - preset.m_sky.y) < 0.001f;
    if (bright != seen.was_bright || since % 150 == 0) save(std::string(what) + "_" + std::to_string(1000 + since) + (bright ? "_bright" : ""));
    seen.flashes += bright && !seen.was_bright;
    seen.was_bright = bright;
}

void tells(const char* what, const CRidleyStormComponent& at) {
    std::printf("  %s: %d flashes and %zu thunders in %d steps, %zu files, the loudest at %.1f; on %d, lights %zu, she %.0f %.0f\n", what, seen.flashes, seen.thunders.size(), seen.steps, seen.files.size(),
                double(seen.loudest), at.entity->on, at.m_lights.size(), double(here().x), double(here().y));
}

const Part kParts[] = {
    {"to the surface", 10, [](uint32_t) { return script::call("Game.LoadScenario", {"c10_samus", kNext, "ST_SaveStation_004", "", 1.0f}), true; }},
    {"there", 900, [](uint32_t since) { return since > 100 && is_in(kNext); }},
    {"far off", 700,
     [](uint32_t since) {
         if (since == 0) {
             check(far_storm().m_lightnings.size() == 2 && storm().m_lightnings.size() == 3, "the level's script has told both storms their lightning");
             check(far_storm().m_lights.size() == 1 && far_storm().m_lights[0] == StringId("preray01") && storm().m_lights.empty(), "and the far one its light");
         }
         look("far", since, far_storm());
         if (since < 600) return false;
         tells("far off", far_storm());
         check(seen.flashes >= 6, "it flashes far off");
         check(seen.light_goes_along, "and the light goes along with it in every step");
         check(seen.sky_stays, "while the level is no brighter");
         check(seen.thunders.size() >= 6 && seen.loudest < 0.2f && seen.thunders.count(-21000) >= 3, "it thunders softly there");
         return true;
     }},
    {"to the ship", 900,
     [](uint32_t since) {
         if (since == 0) stands_at(her(), -14700, 11980);
         if (is_at_ship()) return press(kNone), true;
         press({kRight});
         return false;
     }},
    {"the scene ends", 900, [](uint32_t since) { return since > 60 && !g_cutscenes.plays() && !is_ignored(); }},
    {"by the ship", 1300,
     [](uint32_t since) {
         holds_ridley_off();
         look("ship", since, storm());
         if (since < 1200) return false;
         tells("by the ship", storm());
         check(std::fabs(here().x + 8000) < 3500 && std::fabs(here().y - 2027) < 50, "she stands beside her ship");
         check(seen.flashes >= 10 && seen.sky_goes_along, "the lightning brightens the whole level, and that goes along with it in every step");
         check(seen.thunders.size() >= 6 && seen.loudest == 1 && seen.thunders.count(-11500) && seen.thunders.count(-6000) && seen.thunders.count(-9000), "it thunders loudly from three places");
         check(!seen.files.contains("levels/thunder_pos04.wav"), "and never with the fourth file of the place");
         return true;
     }},
    {"the rays", 10,
     [](uint32_t) {
         const auto [lights, hidden] = lights_and_hidden();
         script::call("Game.SetScenarioItemEnabledByName", {"ray01", true}), script::call("s110_surfaceb.HideRays");
         const auto then = lights_and_hidden();
         script::call("Game.SetScenarioItemEnabledByName", {"ray01", false}), script::call("s110_surfaceb.ShowRays");
         check(then == std::pair(lights + 1, hidden + 2) && lights_and_hidden() == std::pair(lights, hidden), "the level's script turns on a light that was off, and hides the storm's two models");
         return true;
     }},
    {"quiet", 1300,
     [](uint32_t since) {
         holds_ridley_off();
         if (since == 0) script::call("s110_surfaceb.SetRidleyStormSoundEnabled", {false});
         look("quiet", since, storm());
         if (since < 700) return false;
         tells("quiet", storm());
         check(seen.flashes >= 5 && seen.thunders.empty(), "told to be quiet it flashes without thunder");
         return true;
     }},
    {"until it flashes", 700, [](uint32_t) { return holds_ridley_off(), storm().m_strength > 0.6f; }},
    {"off", 900,
     [](uint32_t since) {
         holds_ridley_off();
         if (since == 0) script::call("s110_surfaceb.SetRidleyStormEnabled", {false});
         if (since < 150) return false;
         look("off", since - 150, storm());
         if (since < 850) return false;
         tells("off", storm());
         check(!storm().entity->on && seen.sky_stays, "turned off as it flashes, the level goes back to its own look and stays there");
         return true;
     }},
};
const std::span<const Part> parts = kParts;
const int kChecks = 14;
void begins_with(Blackboard& board) { board.set(String("PLAYER_INVENTORY").hash(), StringId("ITEM_BABY_HATCHLING"), 1.0f); }

}  // namespace
