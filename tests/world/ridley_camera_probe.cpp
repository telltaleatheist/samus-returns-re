// Our side of tests/world/ridley_camera.py. stdin: "regions" and a .bmscc file, then steps of the camera; stdout: a line for each step.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/ridley_camera.h"
#include "game/collision/collider.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/world/actor_class.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_drops.h"
#include "game/world/level_shapes.h"
#include "game/world/ridley_ai.h"
#include "game/world/special_energy_component.h"
#include "game/world/sub_areas.h"
#include "no_actions.h"

using namespace msr;
using namespace msr::game;

namespace {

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

bool msr::game::action_has(const CEntity&, const char*) { return false; }

int main() {
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    g_game->m_first_fade.m_rectangle = static_cast<FadeRectangle*>(std::calloc(1, sizeof(FadeRectangle)));
    g_clock = new GameClock;

    CEntity player, ridley;
    CSpecialEnergyComponent aeion;
    CCharClassComponent aeion_settings;
    aeion_settings.name = StringId("SPECIALENERGY");
    aeion.settings = &aeion_settings, aeion.entity = &player;
    CAnimationComponent animation;
    ridley.ways[size_t(Way::kAnimation)] = &animation;
    game_entities().m_player = &player;
    game_entities().m_first_player = &player;
    CameraObject camera;
    if (!camera.m_object.m_view) camera.m_object.m_view = new CameraView;

    std::unique_ptr<LevelShapes> shapes;
    std::unique_ptr<SubAreas> areas;
    std::unique_ptr<CCameraComponent> part;
    CRidleyPresetChangeCameraCtrl* one = nullptr;    // these stay to the end
    CRidleyAIComponent* ai = nullptr;
    CComponent other_ai;
    Other others[2];
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what;
        if (what == "regions") {
            words >> text;
            std::vector<uint8_t> bytes;
            for (size_t i = 0; i < text.size(); i += 2) bytes.push_back(uint8_t(std::stoul(text.substr(i, 2), nullptr, 16)));
            one = new CRidleyPresetChangeCameraCtrl;
            part = std::make_unique<CCameraComponent>();
            shapes = std::make_unique<LevelShapes>();
            areas = std::make_unique<SubAreas>();
            g_level_shapes = shapes.get(), g_sub_areas = areas.get();
            if (!read_colliders(bytes, true, shapes->m_cameras)) return 1;
            for (const ColliderRow& row : shapes->m_cameras) shapes->use_camera(row.m_collider->m_name);
            one->m_part = part.get(), one->m_yields = true, one->m_pace = CCameraCtrl::kInRounds, one->m_round = 0;   // which the part gives it as it is made
            one->m_interp = one->m_own_interp = 1.0f;
            ai = new CRidleyAIComponent;
            g_game->ease_speed(1.0f, 0), g_game->m_ai_is_on = false;
            flying_drops().m_keeps_to_slow_motion = true;
            continue;
        }
        words >> std::hex;
        const auto whole = [&] { uint32_t value = 0; return words >> value, value; };
        const auto number = [&] { return std::bit_cast<float>(whole()); };
        const auto vector = [&] {
            const float x = number(), y = number(), z = number();
            return Vector3{x, y, z};
        };
        player.place.put_at(vector());
        const float delta = number();
        g_clock->m_delta = number();
        part->m_field = number(), part->m_roll = number();
        camera.m_object.set_place(vector());
        camera.m_object.m_view->m_ahead = vector();
        camera.m_object.m_view->m_field = 45, camera.m_object.m_view->m_roll = 0, camera.m_object.m_view->m44 = 1;
        aeion.m_most = number(), aeion.m_amount = number();
        player.parts.clear();
        if (whole()) player.parts.append(&aeion);
        const uint32_t who = whole();
        ridley.ways[size_t(Way::kAI)] = who == 1 ? static_cast<CComponent*>(ai) : &other_ai;
        one->watch(who ? &ridley : nullptr);
        const uint32_t does = whole(), count = whole();
        for (uint32_t i = 0; i < flying_drops().m_drops.size(); ++i) {
            FlyingDrop& its = flying_drops().m_drops[i];
            if ((its.m_used = i < count)) its.m_at = vector();
        }
        part->m_at_play.clear();
        part->m_at_play.append(one);
        for (uint32_t i = 0, all = whole(); i < all; ++i) {
            Other& its = others[i];
            its.over = whole(), its.ends = whole();
            its.wants.position = vector(), its.wants.direction = vector(), its.wants.field = number(), its.wants.roll = number(), its.wants.depth = number();
            its.m_wanted = {};
            part->m_at_play.append(&its);
        }
        switch (does) {
            case 1: one->begin(camera); break;
            case 2: one->end(); break;
            case 3: one->start_over(); break;
            default: break;
        }
        if (one->m_camera) one->step(delta);
        say({one->m_time, one->m_seen_field}), say(one->m_now), say(one->m_wanted), say(one->m_followed), say(one->m_wants_to_follow), say({one->m_distance_before, one->m_distance, one->m_wants_distance});
        say(one->m_last_wanted), say({one->m_last_push.x, one->m_last_push.y, one->m_push.x, one->m_push.y}), say(one->m_to_middle), say(one->m_drops.least), say(one->m_drops.most), say(one->m_from);
        say({one->m_aeion_before, one->m_share, part->m_current_interp, aeion.m_amount, game_speed()});
        std::printf("%d %d %d %d %d %d %d %d\n", one->m_saw_drops, one->m_goes_back, one->m_aeion_is_full, one->m_was_shown, one->is_over(), flying_drops().m_keeps_to_slow_motion, ai->m_stage_was_seen, g_game->m_ai_is_on);
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);   // what is made up here isn't owned as in play
}
