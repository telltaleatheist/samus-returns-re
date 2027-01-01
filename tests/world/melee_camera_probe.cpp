// Our side of tests/world/melee_camera.py. stdin: "regions" and a .bmscc file, then steps; stdout: a line for each step.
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
#include "game/camera/melee_camera.h"
#include "game/collision/collider.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "no_actions.h"
#include "game/world/ai_component.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/level_shapes.h"
#include "game/world/queen_ai.h"
#include "game/world/sub_areas.h"

using namespace msr;
using namespace msr::game;

namespace {

unsigned tags = 0;
int next_begins = 0;
bool next_is_over = false;
std::string said;

template <class... Ts> void say(Ts... numbers) {
    char text[16];
    ((std::snprintf(text, sizeof text, "%08x ", std::bit_cast<uint32_t>(numbers)), said += text), ...);
}
void say(const Vector3& v) { say(v.x, v.y, v.z); }
void say(const CameraStand& s) { say(s.position), say(s.direction), say(s.field, s.roll, s.depth); }

// The gun she has in hand, which may be changed.
struct InHand : CPrimaryGun {
    bool fire(const FireKind&) override { return false; }
    float damage() const override { return 0; }
    uint32_t kinds() const override { return 0; }
    bool may_change() const override { return true; }
};

// The controller behind it.
struct Next : CCameraCtrl {
    void begin(CameraObject&) override { ++next_begins; }
    void end() override {}
    bool is_over() const override { return next_is_over; }
};

}  // namespace

// What her action says of itself, as the test gives it, in place of src/game/world/action_tags.cpp.
bool msr::game::action_has(const CEntity& entity, const char* tag) {
    if (!entity.way(Way::kAnimation)) return false;
    if (std::string_view(tag) == "Force Camera Detph Entity Position Zero") return tags >> 4 & 1;
    if (std::string_view(tag) == "Melee Camera Allowed") return tags >> 6 & 1;
    std::abort();
}

int main() {
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));   // its fade, its lists and its speed
    g_game->m_first_fade.m_rectangle = static_cast<FadeRectangle*>(std::calloc(1, sizeof(FadeRectangle)));
    std::construct_at(&g_game->m_speed_easing);
    std::construct_at(&g_game->m_slow_end_function);
    std::construct_at(&g_game->m_slow_end_kinds);
    g_clock = new GameClock;

    CEntity player, other, holder;
    CAimComponent aim;
    CGunComponent gun;
    CAnimationComponent animation;
    CAIComponent ai;
    CCharClassAIComponent its;
    aim.entity = gun.entity = animation.entity = &player;
    ai.entity = &other;
    ai.take_settings(&its, false);
    CQueenAIComponent queen;
    queen.entity = &other;
    queen.CAIComponent::take_settings(&its, false);
    InHand in_hand;
    gun.m_gun = &in_hand;
    CameraObject camera;
    if (!camera.m_object.m_view) camera.m_object.m_view = new CameraView;
    game_entities().m_player = &player;
    game_entities().m_stepped.m_entities.append(&holder);

    std::unique_ptr<LevelShapes> shapes;
    std::unique_ptr<SubAreas> areas;
    std::unique_ptr<CCameraComponent> part;
    std::unique_ptr<CMeleeCameraCtrl> one;
    Next next;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what;
        const auto number = [&] { return words >> text, std::bit_cast<float>(uint32_t(std::stoul(text, nullptr, 16))); };
        const auto whole = [&] { int value = 0; return words >> value, value; };
        const auto vector = [&] {
            const float x = number(), y = number(), z = number();
            return Vector3{x, y, z};
        };
        if (what == "regions") {
            words >> text;
            std::vector<uint8_t> bytes;
            for (size_t i = 0; i < text.size(); i += 2) bytes.push_back(uint8_t(std::stoul(text.substr(i, 2), nullptr, 16)));
            one = std::make_unique<CMeleeCameraCtrl>();
            one->m_name = StringId("MELEE");
            one->m_rank = 3, one->m_yields = true, one->m_pace = CCameraCtrl::kInRounds;
            one->m_round = 0;                          // which the part gives it as it is made
            one->m_interp = one->m_own_interp = 1000.0f;
            if (part) part->m_at_play.clear(), part->m_controllers.clear(), part->m_camera = nullptr;   // which aren't its own here
            part = std::make_unique<CCameraComponent>();
            part->m_camera = &camera;
            part->m_controllers.append(one.get());
            holder.ways[size_t(Way::kCamera)] = part.get();
            game_entities().camera();
            shapes = std::make_unique<LevelShapes>();
            areas = std::make_unique<SubAreas>();
            g_level_shapes = shapes.get(), g_sub_areas = areas.get();
            if (!read_colliders(bytes, true, shapes->m_cameras)) return 1;
            one->m_part = part.get();
            for (const ColliderRow& row : shapes->m_cameras) shapes->use_camera(row.m_collider->m_name);
            continue;
        }
        player.place.put_at(vector());
        player.place.take_angles({0, number(), 0});
        player.mCC.x = number(), player.mCC.y = number(), player.mD8 = number();
        other.place.put_at(vector());
        other.mCC.x = number(), other.mCC.y = number(), other.mD8 = number();
        const float delta = number();
        its.m_melee_camera_for = number(), its.m_melee_camera_z = number();
        camera.m_object.set_place(vector());
        part->m_field = number();
        camera.m_object.m_view->m_ahead = {0, 0, -1};
        camera.m_object.m_view->m_field = 45, camera.m_object.m_view->m_roll = 0, camera.m_object.m_view->m44 = 1;
        tags = unsigned(whole());
        aim.m_state = whole() ? AimState::kLocked : AimState(1);
        player.ways[size_t(Way::kAim)] = whole() ? &aim : nullptr;
        player.ways[size_t(Way::kGun)] = whole() ? &gun : nullptr;
        player.ways[size_t(Way::kAnimation)] = whole() ? &animation : nullptr;
        gun.m_charge_stays = whole();
        if (whole()) one->m_no_shot = false;
        const int whom = whole();
        other.ways[size_t(Way::kAI)] = whom == 1 ? &ai : whom == 3 ? &queen : nullptr;
        its.m_melee_camera = whole();
        next_is_over = whole();
        one->m_enabled = !whole();
        whole();                                       // the player, always there
        gun.mDA = whole();
        gun.m_charge = whole() ? 1.0f : 0.0f;
        gun.m_chosen_by = GunChosenBy::kNobody, gun.m_gun_waits = StringId();
        g_game->m_ai_is_on = false, g_game->m_speed = 0.5f, g_game->m_speed_easing.m_to = -7.0f;
        next_begins = 0;
        part->m_at_play.clear();
        if (one->m_camera) part->m_at_play.append(one.get());
        part->m_at_play.append(&next);
        switch (whole()) {
            case 1: aim.lock_on(whom ? &other : nullptr, true); break;
            case 2: if (one->m_camera) one->end(); break;
            default: break;
        }
        if (one->m_camera) one->step(delta);
        const bool over = one->is_over();

        said.clear();
        say(one->m_time, one->m_seen_field), say(one->m_now), say(one->m_wanted);
        say(one->m_followed), say(one->m_wants_to_follow), say(one->m_distance_before, one->m_distance, one->m_wants_distance);
        say(one->m_last_wanted), say(one->m_last_push.x, one->m_last_push.y, one->m_push.x, one->m_push.y);
        say(one->m_looks_along), say(one->m_slow_for, one->m_slow_speed), say(one->m_ahead.across, one->m_ahead.up, one->m_behind.across, one->m_behind.up);
        say(one->m_time_left, one->m_least_distance, one->m_began_at), say(one->m_faced), say(one->m_offset), say(part->m_current_interp, part->m_wait), say(one->m_shakes_along);
        int region = -1;
        for (size_t i = 0; i < shapes->m_cameras.size(); ++i)
            if (shapes->m_cameras[i].m_collider.get() == part->m_region.get()) region = int(i);
        std::printf("%s%d %d %d %d %d %d %d %d %d %d %d %d", said.c_str(), one->m_was_held, one->m_region_changed, one->m_change_waits, one->m_holds_x, one->m_holds_y, over,
                    one->m_no_shot, one->m_other.get() != nullptr, region, g_game->m_ai_is_on, next_begins, g_game->m_speed != 0.5f);
        if (const Easing& speed = g_game->m_speed_easing; speed.m_to != -7.0f)
            std::printf(" %08x %08x %s", std::bit_cast<uint32_t>(speed.m_to), std::bit_cast<uint32_t>(speed.m_length), speed.m_curve.c_str());
        std::printf(" gun %d '%s'\n", int(gun.m_chosen_by), gun.m_gun_waits.c_str());
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);   // what is made up here isn't owned as in play
}
