// Our side of tests/world/dna.py. stdin: "regions" and a .bmscc file, then steps of the camera; "dna", then steps of its flight; "hand". stdout: a line for each step.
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
#include "game/camera/dna_camera.h"
#include "game/collision/collider.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/world/dna_movement.h"
#include "game/world/dna_taking.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/level_shapes.h"
#include "game/world/sub_areas.h"
#include "no_actions.h"
#include "platform/clock/system_tick.h"

using namespace msr;
using namespace msr::game;

namespace {

bool at_zero = false;
std::string said;

template <class... Ts> void say(Ts... numbers) {
    char text[16];
    ((std::snprintf(text, sizeof text, "%08x ", std::bit_cast<uint32_t>(numbers)), said += text), ...);
}
void say(const Vector3& v) { say(v.x, v.y, v.z); }
void say(const CameraStand& s) { say(s.position), say(s.direction), say(s.field, s.roll, s.depth); }

struct Dna : CADNMovementComponent {
    void air_changed() override { ++told; }
    int told = 0;
};

std::vector<uint8_t> bytes_of(const std::string& text) {
    std::vector<uint8_t> bytes;
    for (size_t i = 0; i < text.size(); i += 2) bytes.push_back(uint8_t(std::stoul(text.substr(i, 2), nullptr, 16)));
    return bytes;
}

}  // namespace

// What Samus's action says of itself, as the test gives it, in place of src/game/world/action_tags.cpp.
bool msr::game::action_has(const CEntity&, const char* tag) { return std::string_view(tag) == "Force Camera Detph Entity Position Zero" && at_zero; }

int main() {
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));   // its fade and its lists
    g_game->m_first_fade.m_rectangle = static_cast<FadeRectangle*>(std::calloc(1, sizeof(FadeRectangle)));
    set_system_tick(0);
    g_clock = new GameClock;
    g_clock->m_start = 0;

    CEntity player, dna;
    CCharClassComponent named;
    named.name = StringId("ADNSCANNERUSER");
    CADNScannerUserComponent takes;
    takes.take_settings(&named, false);              // which forgets the entity
    takes.entity = &player;
    player.parts.append(&takes);
    CameraObject camera;
    if (!camera.m_object.m_view) camera.m_object.m_view = new CameraView;
    game_entities().m_player = &player;
    game_entities().m_first_player = &player;
    camera.m_object.m_view->m_ahead = {0, 0, -1};

    std::unique_ptr<LevelShapes> shapes;
    std::unique_ptr<SubAreas> areas;
    std::unique_ptr<CCameraComponent> part;
    std::unique_ptr<CADNCameraCtrl> one;
    std::unique_ptr<Dna> flies;
    CCharClassMovementComponent its;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what;
        const auto number = [&] { return words >> text, std::bit_cast<float>(uint32_t(std::stoul(text, nullptr, 16))); };
        const auto whole = [&] { int64_t value = 0; return words >> value, value; };
        const auto vector = [&] {
            const float x = number(), y = number(), z = number();
            return Vector3{x, y, z};
        };
        said.clear();
        if (what == "regions") {
            words >> text;
            one = std::make_unique<CADNCameraCtrl>();
            one->m_yields = true, one->m_pace = CCameraCtrl::kInRounds;
            one->m_round = 0;                          // which the part gives it as it is made
            one->m_interp = one->m_own_interp = 1000.0f;
            if (part) part->m_camera = nullptr;        // it isn't its own here
            part = std::make_unique<CCameraComponent>();
            part->m_camera = &camera;
            shapes = std::make_unique<LevelShapes>();
            areas = std::make_unique<SubAreas>();
            g_level_shapes = shapes.get(), g_sub_areas = areas.get();
            if (!read_colliders(bytes_of(text), true, shapes->m_cameras)) return 1;
            one->m_part = part.get();
            for (const ColliderRow& row : shapes->m_cameras) shapes->use_camera(row.m_collider->m_name);
            continue;
        }
        if (what == "dna") {
            flies = std::make_unique<Dna>();
            flies->take_settings(&its, false);
            flies->entity = &dna;
            flies->pre_begin_play();
            dna.place.put_at(vector()), dna.place.take_angles(vector());
            continue;
        }
        if (what == "hand") {
            const Vector2 way{number(), number()};
            const Vector3 angles = vector();
            const float ahead = number();
            say(seconds_toward(way, angles, ahead, number()));
        } else if (what == "flight") {
            player.place.put_at(vector());
            its.friction = number();
            const float delta = number();
            takes.m_state = CADNScannerUserComponent::State::kHoldsOut;
            flies->told = 0;
            switch (whole()) {
                case 1: flies->go(); break;
                case 2: flies->find_way(); break;
                case 3: flies->renew(); break;
                default: break;
            }
            flies->take_step(delta);
            say(dna.place.place()), say(dna.place.angles()), say(flies->speed), say(flies->m_way), say(flies->m_far);
            said += std::to_string(int(flies->m_state)) + " " + std::to_string(takes.m_state == CADNScannerUserComponent::State::kTakesIn) + " " + std::to_string(flies->in_air) + " " + std::to_string(flies->told);
        } else {
            const auto stands = [&](CEntity& each) {
                each.place.put_at(vector());
                each.mCC.x = number(), each.mCC.y = number(), each.mD8 = number();
            };
            stands(player), stands(dna);
            player.place.take_angles({0, number(), 0});
            const float delta = number();
            part->m_field = number();
            camera.m_object.set_place(vector());
            camera.m_object.m_view->m_field = number(), camera.m_object.m_view->m_roll = 0, camera.m_object.m_view->m44 = 1;
            at_zero = whole();
            set_system_tick(uint64_t(whole()));
            switch (whole()) {
                case 1: one->begin(camera); break;
                case 2: one->end(); break;
                case 3: one->follow(&dna); break;
                case 4: one->go_back(); break;
                case 5: one->came(); break;
                case 6: one->start_over(); break;
                case 7: one->m_is_over = true; break;
                case 8: one->follow(nullptr); break;
                default: break;
            }
            if (one->m_camera) one->step(delta);
            say(one->m_time, one->m_seen_field), say(one->m_now), say(one->m_wanted);
            say(one->m_followed), say(one->m_wants_to_follow), say(one->m_distance_before, one->m_distance, one->m_wants_distance);
            say(one->m_last_wanted), say(one->m_last_push.x, one->m_last_push.y, one->m_push.x, one->m_push.y);
            say(one->m_follows_since), say(one->m_goes_back_since, one->m_from_distance), say(one->m_from), say(one->m_from_field), say(part->m_current_interp);
            said += std::to_string(one->is_over()) + " " + std::to_string(one->m_goes_back);
        }
        std::puts(said.c_str());
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);   // what is made up here isn't owned as in play
}
