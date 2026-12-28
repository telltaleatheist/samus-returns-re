// The game itself, without a window: the arrival, which a new game begins with. All its four takes are seen from the first frame to the last: the planet, the ship on its way down, its landing, and Samus on top of it. While they play the lights
// of space and the looks of the sky are there that the first two ask for, and nobody is seen twice. Then she stands on the ship and can be moved. Seen once, it can be skipped with START, and that leaves the same.
#define FIRST_STEP_OF_PARTS 61
#include "used_in_play.h"

#include "game/camera/camera_component.h"
#include "game/graphics/light_in_pass.h"
#include "game/graphics/surroundings.h"
#include "game/math/matrix.h"
#include "game/world/cutscene.h"
#include "game/world/sub_areas.h"

namespace { uint64_t now_ns = 0; }                   // one step after another, without a wait
extern "C" uint64_t msr_test_ticks() { return now_ns; }
extern "C" void msr_test_delay(uint64_t ns) { now_ns += ns; }

namespace {

// Of the takes' files: how long each is, how many lights of space it has, and whether its actors stand for the ship and for her.
struct Part4 { uint32_t frames, lights; bool ship, samus; };
constexpr Part4 kTakes[] = {{730, 4, false, false}, {200, 0, false, false}, {295, 0, true, false}, {235, 0, false, true}};
constexpr float kEndX = -9344.6f, kEndY = 2488.0f;   // of her middle joint, worked out from the last one's files

bool is_seen(const CEntity& one) { return static_cast<const CModelUpdaterComponent*>(one.way(Way::kModelUpdater))->m_visible; }
CEntity* ship() { return one_called("LE_SamusShip"); }
uint32_t lights() {
    uint32_t count = 0, on = 0;
    PassObject* const* const all = g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects->all(&count);
    for (uint32_t i = 0; i < count; ++i) on += dynamic_cast<const LightInPass*>(all[i]) != nullptr;
    return on;
}
bool has_own_look() { return !(g_surroundings->m_name == look_of_sub_area()); }
bool level_camera() { const auto* const first = game_camera(game_entities())->first(); return first && !(first->m_name == StringId("ANIMATED")); }
bool stands_at_end() {
    const CAnimationComponent* const plays = animation_of(who());
    const Action* const does = plays->action_in("FullBody");
    Matrix joint = scale_matrix(1, 1, 1);
    if (!does || !plays->joint_in(0, does, StringId("C01_Master_SKN"), &joint)) return false;
    std::printf("  she does %s, her middle is at %.1f %.1f\n", actions_of(who()).c_str(), double(joint.rows[0][3]), double(joint.rows[1][3]));
    return std::fabs(joint.rows[0][3] - kEndX) < 1 && std::fabs(joint.rows[1][3] - kEndY) < 20;
}

bool arrives(uint32_t since) {
    static uint32_t take = 0, began = 0, over = 0, seen_wrong = 0, look_wrong = 0, dark_between = 0, lit[4]{};
    static std::string name;
    static float from = 0;
    static bool lasts = true;
    if (!since) check(g_cutscenes.plays() && g_cutscenes.take().has_cast() && g_cutscenes.take().is_played(), "it begins by itself as the level is there");
    if (g_cutscenes.plays()) {
        const std::string now_name = g_cutscenes.take().m_name.c_str();
        if (now_name != name) {
            if (!name.empty()) {
                lasts &= since - began + 2 >= kTakes[take].frames && since - began <= kTakes[take].frames + 2;
                std::printf("  take %u: %u steps, %u lights\n", take, since - began, lit[take]);
                dark_between += g_game->m_first_fade.m_is_out;
                if (++take > 3) return check(false, "there are four takes"), true;
            }
            name = now_name, began = since;
        }
        const uint32_t now = since - began;
        const Part4& its = kTakes[take];
        if (now == 40) lit[take] = lights();
        if (now >= 2 && now + 3 < its.frames) {
            // The level's start (0x0012FEEC) shows her once more after the first take has begun; there the camera is far from her.
            seen_wrong += (take && is_seen(who())) || (its.ship && is_seen(*ship())) || !is_seen(*g_cutscenes.take().m_actors.front().m_plays->m_entity);
            look_wrong += has_own_look() != (take == 0 || (take == 1 && now < 30)) && !(take == 1 && now >= 28 && now <= 32);
        }
        return false;
    }
    if (!over) {
        over = since;
        lasts &= since - began + 2 >= kTakes[take].frames && since - began <= kTakes[take].frames + 2;
        std::printf("  take %u: %u steps, %u lights; over after %u; %u steps with someone wrongly seen or not, %u with the wrong look, dark between %u\n", take, since - began, lit[take], since, seen_wrong, look_wrong, dark_between);
        check(take == 3 && lasts, "its four takes last as long as their files say");
        check(!seen_wrong, "all the while its actors are seen, and from the second take on she isn't, nor the ship as one stands for it");
        check(!look_wrong, "the first take and the second's beginning have looks of their own, then the level's is back");
        check(lit[0] == lit[1] + kTakes[0].lights && lit[1] >= lights(), "the four lights of space are there in the first one alone");
        check(dark_between == 2, "the picture is dark as the second and the third begin");
        check(is_seen(who()) && is_seen(*ship()) && stands_at_end(), "she stands on the ship, where it ends");
        return false;
    }
    if (since < over + 70) return false;
    if (since == over + 70) {
        check(level_camera() && !g_drawer->m_in_cutscene && !g_game->m_first_fade.m_is_out && menu().m_state == CIngameMenu::kPlay, "the level's camera has her, and the health and the map are there");
        from = at().x;
    }
    push(1, 0);
    if (since < over + 90) return false;
    return check(at().x > from + 100, "and she can be moved"), true;
}

bool skips(uint32_t since) {
    static uint32_t began = 0, over = 0, before = 0;
    const auto start = [](bool on) { SDL_SetJoystickVirtualButton(pad, SDL_GAMEPAD_BUTTON_START, on), SDL_UpdateJoysticks(); };
    if (since < 30) return false;
    if (since == 30) {
        before = lights();
        return !script::call("CurrentScenario.LaunchPlanetArrival");
    }
    if (!began) began = g_cutscenes.plays() ? since : 0;
    if (!began) return since > 60 ? (check(false, "it begins again"), true) : false;
    const uint32_t now = since - began;
    if (!over && g_cutscenes.plays()) {
        start(now == 60 || now == 61 || now == 80 || now == 81);
        if (now == 50) check(has_own_look() && lights() > before, "seen again it has its look and its lights once more");
        return false;
    }
    if (!over) {
        over = since;
        start(false);
        std::printf("  skipped after %u steps\n", now);
        check(now > 80 && now < 110, "START pressed twice skips all of it");
        check(!has_own_look() && lights() == before, "the look is the level's again at once, and the lights of space are gone");
        check(is_seen(who()) && is_seen(*ship()) && stands_at_end(), "she stands where the whole scene ends");
        return false;
    }
    return since > over + 5;
}

const std::vector<Part> kParts = {{"arrives", 1700, arrives}, {"skips", 300, skips}};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("arrival-in-play", 2000, 1 + 9 + 4); }
