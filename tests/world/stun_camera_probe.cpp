// Our side of tests/world/stun_camera.py. stdin: "new", then steps of the camera; stdout: a line for each step.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/diggernaut_camera.h"
#include "game/collision/collider.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/world/ball_movement.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "no_actions.h"

using namespace msr;
using namespace msr::game;

namespace {

bool at_zero = false, stunned = false;

void say(std::initializer_list<float> numbers) {
    for (const float each : numbers) std::printf("%08x ", std::bit_cast<uint32_t>(each));
}
void say(const Vector3& v) { say({v.x, v.y, v.z}); }
void say(const CameraStand& s) { say(s.position), say(s.direction), say({s.field, s.roll, s.depth}); }

// One that comes after it.
struct Other : CCameraCtrl {
    bool over = false, ends = false;
    CameraStand wants;
    void aim(float, bool) override { over |= ends, m_wanted = wants; }
    bool is_over() const override { return over; }
};

}  // namespace

// What the actions say, as the test gives it, in place of src/game/world/action_tags.cpp.
bool msr::game::action_has(const CEntity&, const char* tag) { return std::string_view(tag) == "Stunned" ? stunned : std::string_view(tag) == "Force Camera Detph Entity Position Zero" && at_zero; }

int main() {
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    g_game->m_first_fade.m_rectangle = static_cast<FadeRectangle*>(std::calloc(1, sizeof(FadeRectangle)));
    g_clock = new GameClock;

    CEntity player, machine;
    CManicMinerBotAIComponent ai;
    CMorphBallMovement ball;
    Collider under;
    ai.entity = &machine, machine.ways[size_t(Way::kAI)] = &ai;
    ball.entity = &player, player.ways[size_t(Way::kMorphBallMovement)] = &ball;
    ball.kept_touch.m_collider = Handle<Collider>(&under);
    game_entities().m_player = &player;
    game_entities().m_first_player = &player;
    CameraObject camera;
    if (!camera.m_object.m_view) camera.m_object.m_view = new CameraView;

    CCameraComponent* part = nullptr;                // these stay to the end
    CManicMinerBotStunCameraCtrl* one = nullptr;
    Other others[2];
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto whole = [&] { uint32_t value = 0; return words >> value, value; };
        const auto number = [&] { return std::bit_cast<float>(whole()); };
        const auto vector = [&] {
            const float x = number(), y = number(), z = number();
            return Vector3{x, y, z};
        };
        if (what == "new") {
            part = new CCameraComponent, part->m_camera = &camera;
            one = new CManicMinerBotStunCameraCtrl;
            one->m_part = part, one->m_yields = true, one->m_pace = CCameraCtrl::kByTime, one->m_round = 0;   // which the part gives it as it is made
            one->m_interp = one->m_own_interp = 20.0f;
            continue;
        }
        player.place.put_at(vector()), machine.place.put_at(vector());
        const float delta = number();
        g_clock->m_delta = number();
        part->m_field = number(), part->m_roll = number();
        camera.m_object.set_place(vector());
        camera.m_object.m_view->m_ahead = vector();
        camera.m_object.m_view->m_field = 45, camera.m_object.m_view->m_roll = 0, camera.m_object.m_view->m44 = 1;
        at_zero = whole();
        ai.m_state = CManicMinerBotAIComponent::State(whole());
        stunned = whole(), ai.m_lost_left = whole(), ai.m_lost_right = whole(), ball.in_air = whole(), under.m_layers = uint16_t(whole());
        const uint32_t does = whole();
        part->m_at_play.clear();
        part->m_at_play.append(one);
        for (uint32_t i = 0, count = whole(); i < count; ++i) {
            Other& its = others[i];
            its.over = whole(), its.ends = whole();
            its.wants.position = vector(), its.wants.direction = vector(), its.wants.field = number(), its.wants.roll = number(), its.wants.depth = number();
            its.m_wanted = {};
            part->m_at_play.append(&its);
        }
        switch (does) {
            case 1: one->begin(camera); break;
            case 2: one->end(); break;
            case 3: one->watch(&machine); break;
            case 4: one->watch(nullptr); break;
            default: break;
        }
        if (one->m_camera) one->step(delta);
        say({one->m_time, one->m_seen_field}), say(one->m_now), say(one->m_wanted), say({one->m_next_share, one->m_for, one->m_share}), say(one->m_goes_to), say(one->m_looks_to);
        say({part->m_current_interp, part->m_other_interp, part->m_other_interp_for});
        std::printf("%d %d %d\n", one->is_over(), one->m_lost_right, one->m_lost_left);
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);   // what is made up here isn't owned as in play
}
