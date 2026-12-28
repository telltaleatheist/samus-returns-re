// The game itself, without a window: the cutscenes of the Teleport Station of Area 1 and of the first Gamma. Each plays from its beginning to its end, with its actors seen when the scene's files say; then the
// level's camera has Samus where the scene ends. A light of the level comes on for the Gamma, and is as strong as the material of an actor says. The Gamma's is seen twice: the second time START skips it while that light is on.
#include "watched_scene.h"

#include "game/graphics/light_in_pass.h"
#include "game/graphics/surroundings.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"
#include "game/world/teleporter_component.h"

namespace { uint64_t now_ns = 0; }                   // one step after another, without a wait
extern "C" uint64_t msr_test_ticks() { return now_ns; }
extern "C" void msr_test_delay(uint64_t ns) { now_ns += ns; }

namespace {

bool goes_to(const char* level, uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(level), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    return since > 60 && std::string(level) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading;
}

const CTeleporterUsableComponent& station() { return dynamic_cast<const CTeleporterUsableComponent&>(*one_called("LE_Teleporter_01_01")->part(StringId("USABLE"))); }

bool teleporter(uint32_t since) {
    static Watch watch;
    static bool begun = false, other_look = true, found_first = false;
    if (!since) {
        const Vector3 trigger = one_called("TG_Intro_TeleporterArea01")->place.place();
        put({trigger.x - 500, trigger.y, 0});
    }
    if (since < 60) return false;
    if (!begun) {
        if (since == 60) found_first = station().was_found();
        push(1, 0);
        if (!g_cutscenes.plays()) return false;
        push(0, 0), begun = true;
    }
    if (!watch.over && g_cutscenes.plays()) {
        watch.look(since);
        if (since > watch.take_began + 1) other_look &= (watch.take == "02") == !(g_surroundings->m_name == look_of_sub_area());
        return false;
    }
    if (!watch.over) {
        watch.over = since, watch.take_ends(since);
        check(watch.is("the Teleport Station", {265, 135, 70}, {"01 samus 0-265", "02 platform 0-135", "02 samus 0-135", "02 teleporter 0-135", "03 samus 0-70"}), "the Teleport Station: its three takes are 265, 135 and 70 frames, with Samus, another station and her again");
        check(other_look, "the Teleport Station: the other one has surroundings of its own, and hers come back");
        check(!found_first && station().was_found(), "the Teleport Station: she knows it from then on");
        check(stands_at(6236.2f, 6109.8f), "the Teleport Station: she stands where it ends");
        return false;
    }
    if (since - watch.over < 75) return false;
    return check(!camera_plays() && !g_drawer->m_in_cutscene && !g_game->m_first_fade.m_is_out, "the Teleport Station: the level's camera has her again"), true;
}

// The level's light that is as strong as a material of an actor's; null: none.
const DrawnLight* light_that_follows() {
    uint32_t count = 0;
    PassObject* const* const all = g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects->all(&count);
    for (uint32_t i = 0; i < count; ++i)
        if (const auto* const its = dynamic_cast<const LightInPass*>(all[i]); its && its->m_item->m_strength_too) return its->m_item;
    return nullptr;
}

CEntity* made_by(const char* point) {
    const CEntity* const its = one_called(point);
    return its ? static_cast<const CSpawnPointComponent*>(its->part(StringId("SPAWNPOINT")))->m_last.get() : nullptr;
}

template <bool kSkips> bool gamma(uint32_t since) {
    static const std::string name = kSkips ? "the first Gamma, skipped" : "the first Gamma";
    static Watch watch;
    static bool begun = false;
    static uint32_t lit_from = 0, lit_until = 0;
    static float least = 9, most = 0;
    if (!since) put({-6027, -4240, 0});              // before its door
    if (since == 60) put({-5300, -4300, 0});         // and behind it, which begins the scene
    if (since < 60) return false;
    if (kSkips && since == 110) script::call("CurrentScenario.LaunchFirstTimeGammaPresentation");   // which the level does only once
    if (!begun && !g_cutscenes.plays()) return false;
    begun = true;
    life().m_cannot_be_hurt = true;
    if (!watch.over && g_cutscenes.plays()) {
        watch.look(since);
        const uint32_t now = since - watch.take_began;
        if (const DrawnLight* const its = light_that_follows()) {
            if (!lit_from) lit_from = now;
            lit_until = now, least = std::min(least, its->light()->m_strength_too), most = std::max(most, its->light()->m_strength_too);
        }
        if (kSkips) press(SDL_GAMEPAD_BUTTON_START, (now >= 350 && now < 353) || (now >= 385 && now < 388));
        return false;
    }
    if (!watch.over) {
        watch.over = since, watch.take_ends(since);
        std::printf("  a light follows from %u to %u, between %.2f and %.2f\n", lit_from, lit_until, double(least), double(most));
        if (kSkips) {
            check(watch.frames[0] > 385 && watch.frames[0] < 420 && lit_from, name + ": it ends early, with the light on");
        } else {
            check(watch.is(name, {544}, {"01 alphacocoon 0-399", "01 gamma 0-544", "01 gammalight 0-544", "01 samus 0-543"}), name + ": it takes its 544 steps; the shell is seen until its frame 400, the others all the while");
            check(lit_from == 372 && lit_until == 438 && least < 0.2f && most > 0.8f, name + ": from its frame 373 to 440 a light of the level goes by an actor's material");
        }
        check(!light_that_follows(), name + ": no light goes by an actor that is gone");
        check(stands_at(-4916.7f, -4893.0f), name + ": she stands where it ends");
        CEntity* const its = made_by("SP_Gamma_001");
        check(its && is_seen(*its), name + ": and the creature is there");
        return false;
    }
    if (since - watch.over < 45) return false;
    return check(!camera_plays() && !g_drawer->m_in_cutscene && !g_game->m_first_fade.m_is_out, name + ": the level's camera has her again"), true;
}

const std::vector<Part> kParts = {{"to Area 1", 900, [](uint32_t since) { return goes_to("s010_area1", since); }}, {"the station", 900, teleporter},
                                  {"to Area 2", 900, [](uint32_t since) { return goes_to("s025_area2b", since); }}, {"the Gamma", 800, gamma<false>},
                                  {"away", 900, [](uint32_t since) { return goes_to("s010_area1", since); }}, {"and back", 900, [](uint32_t since) { return goes_to("s025_area2b", since); }}, {"the Gamma, skipped", 800, gamma<true>}};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("area-scenes-in-play", 4200, 1 + 5 + 6 + 5); }
