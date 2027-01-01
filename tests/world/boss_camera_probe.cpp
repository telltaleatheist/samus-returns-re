// Our side of tests/world/boss_camera.py. stdin: "regions" and a .bmscc file, then steps; stdout: a line for each step.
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
#include "game/camera/boss_camera.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/camera/camera_presets.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "no_actions.h"
#include "game/world/alpha_ai.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gamma_ai.h"
#include "game/world/level_shapes.h"
#include "game/world/samus_movement.h"
#include "game/world/actor_class.h"
#include "game/world/scenario.h"
#include "../audio/asked_music.h"
#include "game/world/sub_areas.h"

using namespace msr;
using namespace msr::game;

namespace {

bool has_tag = false;
std::string said, asked;

void put(std::string& to, float number) {
    char text[16];
    std::snprintf(text, sizeof text, "%08x ", std::bit_cast<uint32_t>(number)), to += text;
}
template <class... Ts> void say(Ts... numbers) { (put(said, numbers), ...); }
void say(const Vector3& v) { say(v.x, v.y, v.z); }
void say(const CameraStand& s) { say(s.position), say(s.direction), say(s.field, s.roll, s.depth); }

// What shakes the game's camera, which says what it is asked.
struct Shake : CCameraFX {
    CCameraComponent* at = nullptr;
    void start() override {
        at->m_shakes.clear();                          // or the next shake would have it stop first
        asked += " shakes ";
        put(asked, direction.x), put(asked, direction.y), put(asked, direction.z);
    }
    void forget_direction() override { asked += " stops"; }
};

}  // namespace

// What the boss's action says of itself, in place of action_tags.cpp.
bool msr::game::action_has(const CEntity&, const char* tag) { return has_tag && tag == std::string_view("Ignore Boss Camera Finished"); }
int main() {
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));   // its fade and its lists
    g_game->m_first_fade.m_rectangle = static_cast<FadeRectangle*>(std::calloc(1, sizeof(FadeRectangle)));

    new (&g_game->m17F4) StringId, new (&g_game->m17F8) StringId;
    sound::MusicStates& music = music_that_is_asked();
    CCharClass its_class;
    CEntity player, boss;
    boss.actor_class = &its_class;
    LevelPoint ends[2];                                // its arena's floor and ceiling
    CSamusMovement walks;
    CMorphBallMovement rolls;
    walks.entity = rolls.entity = &player;
    CAlphaAIComponent ai;
    CSamusMovement no_boss;                            // any part that isn't a boss's AI
    CCharClassAlphaAIComponent settings;
    ai.entity = &boss, ai.m_own = &settings;
    struct : CAlphaAIComponent {                       // with the Diggernaut's answer
        bool camera_shows_more() const override { return false; }
    } no_more;
    no_more.entity = &boss, no_more.m_own = &settings;
    CGammaAIComponent gamma;
    CCharClassGammaAIComponent gamma_settings;
    gamma.entity = &boss, gamma.m_own = &gamma_settings;
    CBossLifeComponent life;
    life.entity = &boss;
    CAnimationComponent animation;
    boss.ways[size_t(Way::kLife)] = &life;
    boss.ways[size_t(Way::kAnimation)] = &animation;
    CEntity eye;
    CCameraComponent shaken;
    Shake shake;
    shake.at = &shaken;
    shake.id = StringId("METROID_KNOCK_BACK");
    g_camera_presets.push_back(&shake);
    eye.ways[size_t(Way::kCamera)] = &shaken;
    game_entities().m_waiting.push_back(&eye);
    CLogicCamera shown;
    CameraObject camera;
    if (!camera.m_object.m_view) camera.m_object.m_view = new CameraView;

    std::unique_ptr<LevelShapes> shapes;
    std::unique_ptr<SubAreas> areas;
    std::unique_ptr<CCameraComponent> part;
    std::unique_ptr<CBossCameraCtrl> one;
    game_entities().m_player = &player;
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
            g_game->m17F4 = g_game->m17F8 = StringId();
            words >> text;
            std::vector<uint8_t> bytes;
            for (size_t i = 0; i < text.size(); i += 2) bytes.push_back(uint8_t(std::stoul(text.substr(i, 2), nullptr, 16)));
            one = std::make_unique<CBossCameraCtrl>();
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
        if (what == "interp") {
            part->m_current_interp = number();
            continue;
        }
        player.place.put_at(vector());
        const float up = number();
        walks.real_speed.y = rolls.real_speed.y = up;
        player.mCC.x = number(), player.mCC.y = number(), player.mD8 = number();
        boss.place.put_at(vector());
        boss.mCC.x = boss.mCC.z = number(), boss.mCC.y = number(), boss.mD8 = number();
        settings.m_fight_box.x = number(), settings.m_fight_box.y = number();
        gamma_settings.m_fight_box = settings.m_fight_box;
        const float delta = number();
        shown.min_extra_z_distance = number(), shown.max_extra_z_distance = number();
        camera.m_object.set_place(vector());
        const float ax = number(), ay = number();
        camera.m_object.m_view->m_ahead = {ax, ay, -1};
        ends[0].at.y = number(), ends[1].at.y = number();
        camera.m_object.m_view->m_field = 45, camera.m_object.m_view->m_roll = 0, camera.m_object.m_view->m44 = 1;
        const bool ball = whole(), moves = whole();
        player.ways[size_t(Way::kMovement)] = !moves ? nullptr : ball ? static_cast<CComponent*>(&rolls) : &walks;
        life.m_state = static_cast<CLifeComponent::State>(whole());
        const int kind = whole();
        boss.ways[size_t(Way::kAI)] = kind == 2 ? nullptr : kind == 3 ? static_cast<CComponent*>(&gamma) : kind == 4 ? static_cast<CComponent*>(&no_more) : kind == 1 ? static_cast<CComponent*>(&ai) : &no_boss;
        const bool watched = whole();
        has_tag = whole();
        one->m_level_camera = whole() ? ObjectRef(&shown) : ObjectRef();
        one->m_enabled = whole();
        const bool jumps = whole();
        ai.m_floor = whole() ? &ends[0] : nullptr, ai.m_ceiling = whole() ? &ends[1] : nullptr;
        gamma.m_floor = no_more.m_floor = ai.m_floor, gamma.m_ceiling = no_more.m_ceiling = ai.m_ceiling;
        asked.clear();
        one->watch(watched ? &boss : nullptr);
        const int what_now = whole();
        constexpr const char* kKinds[] = {"queen", "gammaevolved", "zeta", "omega"};
        its_class.name = StringId(kKinds[whole()]);
        sound::MusicStatesLook::begin(music, sound::MusicState(whole()));
        switch (what_now) {
            case 1: one->begin(camera); break;
            case 2: one->end(); break;
            case 3: one->start_over(); break;
            case 4: one->went(); break;
            case 5: one->came(); break;
            default: break;
        }
        if (one->m_camera) jumps ? one->aim(delta, true) : one->step(delta);

        said.clear();
        say(one->m_time), say(one->m_now), say(one->m_wanted), say(one->m_followed), say(one->m_wants_to_follow), say(one->m_distance, one->m_wants_distance, one->m_distance_speed);
        say(one->m_last_wanted), say(one->m_last_push.x, one->m_last_push.y, one->m_push.x, one->m_push.y);
        for (const Vector3& corner : one->m_seen) say(corner);
        for (const Vector3* const each : {&one->m_samus_at, &one->m_boss_at, &one->m_samus_size, &one->m_boss_size, &one->m_most, &one->m_least}) say(*each);
        say(one->m_room_left, one->m_room_right, one->m_room_below, one->m_room_above, one->m_nears_by, one->m_nears_less, one->m_goes_by, one->m_goes_less, one->m_share);
        int region = -1;
        for (size_t i = 0; i < shapes->m_cameras.size(); ++i)
            if (shapes->m_cameras[i].m_collider.get() == part->m_region.get()) region = int(i);
        const auto named = [](const StringId& name) { return name.empty() ? "-" : name.c_str(); };
        std::printf("%s%d %d %d %d %d %d %d %d%s asks %s fights %s %s\n", said.c_str(), region, one->m_was_held, one->m_region_changed, one->m_change_waits, one->m_holds_x, one->m_holds_y, one->m_boss_is_dead, one->is_over(), asked.c_str(), sound::MusicStatesLook::asked(music).c_str(), named(g_game->m17F8), named(g_game->m17F4));
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);   // what is made up here isn't owned as in play
}
