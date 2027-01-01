// Our side of tests/world/metroid_camera.py. stdin: "regions" and a .bmscc file, then steps; stdout: a line for each step.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/metroid_camera.h"
#include "game/collision/collider.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/scene_layers.h"
#include "no_actions.h"
#include "game/world/aim_component.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/level_shapes.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/sub_areas.h"
#include "platform/clock/system_tick.h"

using namespace msr;
using namespace msr::game;

namespace {

unsigned tags = 0;
std::string said;

template <class... Ts> void say(Ts... numbers) {
    char text[16];
    ((std::snprintf(text, sizeof text, "%08x ", std::bit_cast<uint32_t>(numbers)), said += text), ...);
}
void say(const Vector3& v) { say(v.x, v.y, v.z); }
void say(const CameraStand& s) { say(s.position), say(s.direction), say(s.field, s.roll, s.depth); }

}  // namespace

// What her action says of itself, as the test gives it, in place of src/game/world/action_tags.cpp.
bool msr::game::action_has(const CEntity&, const char* tag) {
    static constexpr std::string_view kTags[] = {"Ignore Metroid Camera Offsets", "Spin Jump", "Hang", "Hang Shot", "Force Camera Detph Entity Position Zero", "Analog Aim"};
    for (size_t i = 0; i < std::size(kTags); ++i)
        if (kTags[i] == tag) return tags >> i & 1;
    std::abort();
}

int main() {
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));   // its fade and its lists
    g_game->m_first_fade.m_rectangle = static_cast<FadeRectangle*>(std::calloc(1, sizeof(FadeRectangle)));
    g_clock = new GameClock;

    CEntity player;
    CSamusMovement movement;
    movement.entity = &player;
    CMorphBallMovement ball;
    ball.entity = &player;
    CCharClassComponent aim_settings;
    aim_settings.name = StringId("AIM");
    const AnimationTreeFile file{StringId("made up")};
    AnimationTree tree(file);
    CSamusBaseAnimationNode top;
    tree.m_by_name.add(StringId("Top"), &top);
    CSamusBaseAnimationNode climbing;
    Action climb(1);
    climb.name = StringId("hangclimbup");
    climbing.m_playing.m28 = &climb;
    tree.m_animated.push_back(&climbing);
    CAnimationComponent animation;
    animation.entity = &player;
    animation.m_tree = &tree;
    player.ways[size_t(Way::kMovement)] = &movement;
    player.ways[size_t(Way::kAnimation)] = &animation;
    CLogicCamera shown;
    CameraObject camera;
    if (!camera.m_object.m_view) camera.m_object.m_view = new CameraView;

    std::unique_ptr<LevelShapes> shapes;
    std::unique_ptr<SubAreas> areas;
    std::unique_ptr<CCameraComponent> part;
    std::unique_ptr<CMetroidCameraCtrl> one;
    CAimComponent aim;
    game_entities().m_player = &player;
    aim.settings = &aim_settings;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what;
        const auto number = [&] { return words >> text, std::bit_cast<float>(uint32_t(std::stoul(text, nullptr, 16))); };
        const auto whole = [&] { uint64_t value = 0; return words >> value, value; };
        const auto vector = [&] {
            const float x = number(), y = number(), z = number();
            return Vector3{x, y, z};
        };
        if (what == "regions") {
            words >> text;
            std::vector<uint8_t> bytes;
            for (size_t i = 0; i < text.size(); i += 2) bytes.push_back(uint8_t(std::stoul(text.substr(i, 2), nullptr, 16)));
            one = std::make_unique<CMetroidCameraCtrl>();
            part = std::make_unique<CCameraComponent>();
            shapes = std::make_unique<LevelShapes>();
            areas = std::make_unique<SubAreas>();
            g_level_shapes = shapes.get(), g_sub_areas = areas.get();
            if (!read_colliders(bytes, true, shapes->m_cameras)) return 1;
            one->m_part = part.get();
            one->m_round = 0;                          // which the part gives it as it is made
            for (const ColliderRow& row : shapes->m_cameras) shapes->use_camera(row.m_collider->m_name);
            continue;
        }
        player.place.put_at(vector());
        player.mCC.y = 150;
        player.place.take_angles({0, number(), 0});
        movement.real_speed.x = number(), movement.real_speed.y = number();
        const float delta = number();
        shown.min_extra_z_distance = number();
        camera.m_object.set_place(vector());
        aim.m_free_angle = number();
        camera.m_object.m_view->m_ahead = {0, 0, -1};
        camera.m_object.m_view->m_field = 45, camera.m_object.m_view->m_roll = 0, camera.m_object.m_view->m44 = 1;
        tags = unsigned(whole());
        movement.space_jumps = int32_t(whole());
        movement.in_air = whole();
        top.m_aims = uint8_t(whole());
        climbing.m_runs = whole();
        player.parts.clear();
        if (whole()) player.parts.append(&aim);
        aim.m_state = static_cast<AimState>(whole());
        one->m_level_camera = whole() ? ObjectRef(&shown) : ObjectRef();
        set_system_tick(whole());
        const auto way = whole();
        ball.real_speed = movement.real_speed, ball.in_air = movement.in_air, ball.moves_as = BallWay(way);
        player.ways[size_t(Way::kMovement)] = way ? static_cast<CComponent*>(&ball) : &movement;
        switch (whole()) {
            case 1: one->begin(camera); break;
            case 2: one->end(); break;
            case 3: one->follow_at_once(); break;
            case 4: one->m_jumps_next = true; break;   // 0x00337338
            case 5: one->start_over(); break;
            default: break;
        }
        if (one->m_camera) one->step(delta);

        said.clear();
        say(one->m_time, one->m_seen_field), say(one->m_now), say(one->m_wanted);
        say(one->m_followed), say(one->m_wants_to_follow), say(one->m_distance_before, one->m_distance, one->m_wants_distance);
        say(one->m_last_wanted), say(one->m_last_push.x, one->m_last_push.y, one->m_push.x, one->m_push.y);
        say(one->m_ahead.x, one->m_ahead.lift, one->m_ahead.y, one->m_wants_ahead.x, one->m_wants_ahead.lift, one->m_wants_ahead.y);
        say(one->m_lift_room, one->m_across_speed, one->m_wants_across_speed, one->m_up_speed, one->m_wants_up_speed, one->m_height_speed, one->m_wants_height_speed);
        say(one->m_last_at_once), say(part->m_current_interp);
        int region = -1;
        for (size_t i = 0; i < shapes->m_cameras.size(); ++i)
            if (shapes->m_cameras[i].m_collider.get() == part->m_region.get()) region = int(i);
        std::printf("%s%d %d %d %d %d %d %d %d %d %d %d\n", said.c_str(), one->m_followed_flight, one->m_followed_ball, one->m_was_held, one->m_region_changed, one->m_change_waits, one->m_holds_x, one->m_holds_y, one->m_steps_to_jump,
                    one->m_jumps_next, one->m_steps_at_once, region);
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);   // what is made up here isn't owned as in play
}
