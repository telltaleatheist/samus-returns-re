// The game itself, without a window: the cutscene of the Teleport Station of Area 1. It plays from its beginning to its end, with its actors seen when the scene's files say; then the level's camera has Samus where the scene ends.
#include "watched_scene.h"

#include "game/graphics/surroundings.h"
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

const std::vector<Part> kParts = {{"to Area 1", 900, [](uint32_t since) { return goes_to("s010_area1", since); }}, {"the station", 900, teleporter}};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("area-scenes-in-play", 1400, 1 + 5); }
