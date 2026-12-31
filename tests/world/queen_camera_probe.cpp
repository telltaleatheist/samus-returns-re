// Our side of tests/world/queen_camera.py. stdin: "new", then steps of the camera; stdout: a line for each step.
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
#include "game/camera/queen_camera.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/camera_animation.h"
#include "game/graphics/scene_layers.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
#include "game/world/queen_ai.h"
#include "no_actions.h"

using namespace msr;
using namespace msr::game;

namespace {

bool at_zero = false, keeps_floor = false;
Vector3 joint, file_place, file_target;
float file_field = 0, file_roll = 0;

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

// What the test gives, in place of src/game/world/action_tags.cpp, model_joint.cpp and src/game/graphics/camera_animation.cpp.
bool msr::game::action_has(const CEntity&, const char* tag) {
    const std::string_view its(tag);
    return its == "Camera Ignore DC_Floor Offset Update" ? keeps_floor : its == "Force Camera Detph Entity Position Zero" && at_zero;
}
bool msr::game::place_of_joint(const CEntity&, const StringId&, Vector3* out) { return *out = joint, true; }
const StringId* msr::game::second_joint(const CEntity&) { return nullptr; }
std::unique_ptr<KeptCameraAnimation> KeptCameraAnimation::load(resource::ResourceManager&, const StringId&) { return nullptr; }
KeptCameraAnimation::~KeptCameraAnimation() = default;
void KeptCameraAnimation::at(float, uint32_t, Vector3& place, Vector3& target, float& field, float& roll) const { place = file_place, target = file_target, field = file_field, roll = file_roll; }
void KeptCameraAnimation::up_at(float, uint32_t, Vector3&) const {}   // only the credits ask for it

int main() {
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    g_game->m_first_fade.m_rectangle = static_cast<FadeRectangle*>(std::calloc(1, sizeof(FadeRectangle)));
    g_clock = new GameClock;
    lua::g_state = lua::new_state();                 // without any script

    CEntity player, queen;
    CQueenAIComponent ai;
    CCharClassQueenAIComponent settings;
    ai.take_settings(&settings, false);
    CMorphBallMovement ball;
    ai.entity = &queen, queen.ways[size_t(Way::kAI)] = &ai;
    ball.entity = &player;
    CAnimationComponent animation;
    const AnimationTreeFile no_file{StringId("made up")};
    AnimationTree tree(no_file);
    CAnimatedNode node;
    node.m_tree = &tree;
    tree.m_animated.push_back(&node);
    auto whole_body = std::make_unique<AnimationTree::Named>();
    whole_body->nodes.push_back(&node), whole_body->name = StringId("FullBody");
    tree.m_named.push_back(std::move(whole_body));
    animation.m_tree = &tree;
    player.ways[size_t(Way::kAnimation)] = &animation, player.ways[size_t(Way::kModelUpdater)] = new CModelUpdaterComponent;
    game_entities().m_player = &player;
    game_entities().m_first_player = &player;
    CameraObject camera;
    if (!camera.m_object.m_view) camera.m_object.m_view = new CameraView;

    CCameraComponent* part = nullptr;                // these stay to the end
    CQueenGrappleCameraCtrl* one = nullptr;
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
            one = new CQueenGrappleCameraCtrl;
            one->m_part = part, one->m_yields = true, one->m_pace = CCameraCtrl::kByTime, one->m_round = 0;   // which the part gives it as it is made
            one->m_interp = one->m_own_interp = 20.0f;
            continue;
        }
        player.place.put_at(vector()), queen.place.put_at(vector());
        const float delta = number();
        g_clock->m_delta = number();
        part->m_field = number(), part->m_roll = number();
        camera.m_object.set_place(vector());
        camera.m_object.m_view->m_ahead = vector();
        camera.m_object.m_view->m_field = 45, camera.m_object.m_view->m_roll = 0, camera.m_object.m_view->m44 = 1;
        node.m_playing.m10 = number();
        joint = vector(), file_place = vector(), file_target = vector(), file_field = number(), file_roll = number();
        at_zero = whole(), keeps_floor = whole();
        const bool has_file = whole();
        ai.m_ahead = int32_t(whole());
        ai.m_states.ask(ai, whole());
        player.ways[size_t(Way::kMorphBallMovement)] = whole() ? &ball : nullptr;
        ball.m_inside = whole() ? EntityHandle(&queen) : EntityHandle();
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
            case 3: one->watch(&queen); break;
            case 4: one->watch(nullptr); break;
            default: break;
        }
        one->m_file = has_file ? std::make_unique<KeptCameraAnimation>() : nullptr;
        if (one->m_camera) one->step(delta);
        say({one->m_time, one->m_seen_field}), say(one->m_now), say(one->m_wanted), say(one->m_from), say(one->m_floor);
        say({part->m_current_interp, part->m_other_interp, part->m_other_interp_for});
        std::printf("%d\n", one->is_over());
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);   // what is made up here isn't owned as in play
}
