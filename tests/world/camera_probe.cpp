// Our side of tests/world/camera.py and, after "fresh files", of camera_files.py, after "fresh around" of camera_around.py, after "fresh shakes" of camera_shakes.py. stdin: a command to a line; stdout: the entity of the game's own camera, its part, its controllers and the camera.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_around.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/camera/camera_presets.h"
#include "game/collision/collider.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/camera_animation.h"
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shader_list.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/resource/graphics_resource.h"
#include "game/script/arguments.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario.h"
#include "game/world/shared_animations.h"

using namespace msr;
using namespace msr::game;

namespace {

void say(const void* from, size_t numbers) {
    for (size_t i = 0; i < numbers; ++i) {
        uint32_t word;
        std::memcpy(&word, static_cast<const uint8_t*>(from) + 4 * i, 4);
        std::printf(" %08x", word);
    }
}

void show(CEntity& e, const CCameraComponent* p) {
    std::printf("entity %s %d %d %d", e.name.c_str(), e.steps_with_enemies, e.waits_for_group, e.on);
    if (p)
        for (const CComponent* const part : e.parts) {
            std::printf(" %s/%s:%d:%08x:%d", part->settings->name.c_str(), part->settings->component.c_str(), part->settings->m14, std::bit_cast<uint32_t>(part->interval),
                        part->is_enabled);
        }
    std::printf(" seen_through %d\n", (*g_frame_drawing->m_scene->m_passes.begin())->m_camera != nullptr);
    if (!p) return;
    std::printf("part");
    say(&p->m_depth, 1), say(&p->m_first_field, 7), say(&p->m_default_interp, 6);
    std::printf(" %d %d", p->m_is_free, p->m_ignores_slow_motion);
    say(&p->m_on_for, 1), say(&p->m_wait, 1);
    std::printf(" %s\nplay", p->m_waits_for ? p->m_waits_for->m_name.c_str() : "-");
    for (const CCameraCtrl* const each : p->m_at_play) std::printf(" %s", each->m_name.c_str());
    std::puts("");
    for (const CCameraCtrl* const c : p->m_controllers) {
        std::printf("%s %d %d %d", c->m_name.c_str(), c->m_enabled, c->m_camera != nullptr, c->m_rank);
        say(&c->m_time, 2);
        std::printf(" %d %d", c->m_has_camera, c->m_yields);
        say(&c->m_now, 9), say(&c->m_wanted, 9);
        std::printf(" %d %d", c->m_eases, c->m_pace);
        say(&c->m_since_round, 2);
        c->m_time != 0 ? say(&c->m_share, 1) : void(std::printf(" -"));
        std::printf(" %d", c->m_level_camera.get() != nullptr);
        say(&c->m_own_interp, 2);
        std::puts("");
    }
    std::printf("camera %d ", pass_of(p->m_camera->m_marks));
    say(&p->m_camera->m_object.m_view->m44, 25);
    std::puts("");
}

void show_file(const CAnimatedCameraCtrl& c) {
    std::printf("file");
    say(&c.m_file_time, 2), say(&c.m_exit_time, 1), say(&c.m_enter_time, 1);
    std::printf(" %d %d %d", c.m_enter_curve, c.m_exit_curve, c.m_goes_there);
    say(&c.m_enter_factor, 2), say(&c.m_offset, 3);
    std::printf(" %d", c.m_state);
    say(&c.m_from, 9);
    std::printf(" %d", c.m_has_exit);
    if (c.m_has_exit) say(&c.m_exit_from, 9);
    std::printf(" %d", c.m_has_next);
    if (c.m_has_next) say(&c.m_next, 9);
    std::printf(" %d%d%d", c.m_next_moves, c.m_loops, c.m_time_of_other);
    c.m_animation ? say(&c.m_animation->m_seconds, 1) : void(std::printf(" -"));
    std::puts("");
}

void show_around(const CAnimatedCameraCtrl& c) {
    std::printf("around %d %u", c.m_around.get() != nullptr, c.m_which);
    say(&c.m_turn, 3);
    std::printf(" %s %d", c.m_action.c_str(), c.m_stays);
    say(&c.m_ground, 3);
    std::printf(" %d", c.m_keeps_to_region);
    say(&c.m_followed, 3), say(&c.m_wants_to_follow, 3), say(&c.m_last_wanted, 3);
    std::puts("");
}

struct ModelPart : CComponent {
    DrawnModel* drawn_model() override { return &thing; }
    DrawnModel thing;
};

// Whom a file is played around: as in actions_probe.cpp.
struct Creature {
    AnimationTreeFiles trees;
    ActorClasses actors;
    ModelPart model;
    CEntity entity;
    CAnimationComponent part;
    CCharClassComponent settings;

    Creature(file::Registry& devices, resource::ResourceManager& resources) : trees(devices), actors(devices) {
        g_animation_tree_files = &trees;
        model.thing.show(resources.load(StringId("one.bcmdl"), resource::Group::Graphics, resource::kPlain));
        entity.actor_class = actors.use(StringId("creature"), "creature.bmsad");
        entity.ways[static_cast<size_t>(Way::kModelUpdater)] = &model;
        part.entity = model.entity = &entity;
        part.start();
        part.settings = &settings;
        part.m_tree = trees.make(StringId("t.bmsat")).release();
        entity.place.take_angles({0.3f, 0, 0});   // as tree_steps.py makes the original's
        model.thing.move(entity.place);
        part.m_tree->belong_to(entity);
        acts(true);
    }
    ~Creature() {
        delete std::exchange(part.m_tree, nullptr);
        entity.ways = {};
        entity.actor_class = nullptr;
        g_animation_tree_files = nullptr;
    }
    bool acts() const { return entity.way(Way::kAnimation); }
    void acts(bool on) { entity.ways[static_cast<size_t>(Way::kAnimation)] = on ? &part : nullptr; }
};

// Which shake it, what each preset keeps, and the next random number.
void show_shakes(const CCameraComponent& part) {
    std::printf("shakes");
    for (const CCameraFX* const each : part.m_shakes) std::printf(" %s", each->id.c_str());
    std::printf("; region %d\n", part.m_region.get() != nullptr);
    for (const CCameraFX* const each : g_camera_presets) {
        std::printf("%s %d", each->id.c_str(), each->over());
        say(&each->direction, 3);
        if (const auto* const its = dynamic_cast<const CCameraFX_Shake*>(each)) say(&its->time_passed, 1);
        if (const auto* const its = dynamic_cast<const CCameraFX_RandShake*>(each)) say(&its->drawn, 4);
        std::puts("");
    }
    std::printf("random %d\n", crt::random());
}

struct Kept : file::Storage {
    std::map<std::string, std::vector<uint8_t>> files;
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override {
        const auto found = files.find(path);
        if (found == files.end()) return file::Status::NotFound;
        *out = found->second;
        return file::Status::Ok;
    }
    file::Status size(const std::string& path, uint64_t* out) override {
        const auto found = files.find(path);
        if (found == files.end()) return file::Status::NotFound;
        *out = found->second.size();
        return file::Status::Ok;
    }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

// A script's table with functions that say that they are called.
void add_calls(lua_State* L, const char* table, std::initializer_list<const char*> functions) {
    lua_newtable(L);
    for (const char* const function : functions) {
        lua_pushfstring(L, "%s.%s", table, function);
        lua_pushcclosure(L, [](lua_State* state) {
            std::printf("call %s", lua_tostring(state, lua_upvalueindex(1)));
            lua_gettop(state) ? std::printf(" %s\n", lua_tostring(state, 1)) : std::printf("\n");
            return 0;
        }, 1);
        lua_setfield(L, -2, function);
    }
    lua_setglobal(L, table);
}

script::Properties options_of(std::istringstream& words) {
    script::Properties options;
    for (std::string word; words >> word;) {
        const size_t kind = word.find(':');
        const StringId name(word.substr(0, kind).c_str());
        const std::string value = word.substr(kind + 3);
        switch (word[kind + 1]) {
            case 'f': options.set(name, std::bit_cast<float>(uint32_t(std::stoul(value, nullptr, 16)))); break;
            case 'i': options.set(name, int32_t(std::stoi(value))); break;
            case 'b': options.set(name, value == "1"); break;
            default: options.set(name, value);
        }
    }
    return options;
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    build_classes();
    auto* const drawing = static_cast<FrameDrawing*>(std::calloc(1, sizeof(FrameDrawing)));
    drawing->m_scene = new Scene;
    g_frame_drawing = drawing;
    g_drawer = static_cast<Drawer*>(std::calloc(1, sizeof(Drawer)));
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));   // only its speed
    GameClock clock;
    clock.m_delta = 1.0f / 30;
    g_clock = &clock;
    bool with_files = false;
    Kept rom, save;
    auto files = file::start_files(&rom, &save);
    std::unique_ptr<resource::ResourceManager> resources;
    std::unique_ptr<SharedAnimations> shared;
    const auto start_resources = [&] {
        resources = resource::start_resources(&files->devices);
        resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
        shared = std::make_unique<SharedAnimations>(*resources);
        g_shared_animations = shared.get();
    };
    start_resources();
    lua::g_state = lua::new_state();
    add_calls(lua::g_state, "cutscene", {"OnAnimatedCameraStarted", "OnAnimatedCameraFinished"});
    add_calls(lua::g_state, "Cut", {"Begins", "Ends"});
    const float game_time = 0;
    std::unique_ptr<EntityLists> lists;
    std::deque<CLogicCamera> cameras;
    CEntity player;
    Collider region;
    bool with_shakes = false, with_around = false;
    std::unique_ptr<Creature> creature;
    CEntity* entity = nullptr;
    CCameraComponent* part = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        for (char& each : line)
            if (each == ',') each = ' ';
        std::istringstream words(line);
        std::string what, name;
        words >> what;
        const auto text = [&] { return words >> name, StringId(name.c_str()); };
        const auto flag = [&] { int on = 0; return words >> on, on; };
        const auto number = [&] { return words >> name, std::bit_cast<float>(uint32_t(std::stoul(name, nullptr, 16))); };
        const auto vector = [&] {
            const float x = number(), y = number(), z = number();
            return Vector3{x, y, z};
        };
        if (what == "fresh") {
            lists = std::make_unique<EntityLists>(game_time);
            entity = nullptr, part = nullptr;
            cameras.clear();
            rom.files.clear();
            creature.reset();
            what.clear();
            words >> what;
            with_around = what == "around";
            with_files = what == "files" || with_around, with_shakes = what == "shakes";
            drop_camera_presets();
            g_game->m_entities = with_shakes || with_around ? lists.get() : nullptr;
            crt::seed_random(1);
            g_game->m_speed = 1.0f;
            continue;
        } else if (what == "store") {
            words >> what >> name;
            std::vector<uint8_t>& bytes = rom.files[what];
            bytes.clear();
            for (size_t i = 0; i < name.size(); i += 2) bytes.push_back(uint8_t(std::stoul(name.substr(i, 2), nullptr, 16)));
            continue;
        } else if (what == "creature") {
            // Nothing of the last one's files is kept.
            delete std::exchange(g_shader_list, nullptr);
            shared.reset();
            resources.reset();
            files.reset();
            files = file::start_files(&rom, &save);
            start_resources();
            g_shader_list = new ShaderList(files->devices, *resources);
            creature = std::make_unique<Creature>(files->devices, *resources);
            continue;
        } else if (what == "looks") {
            Matrix place = scale_matrix(1, 1, 1);
            for (int i = 0; i < 12; ++i) place.rows[i / 4][i % 4] = number();
            creature->entity.place.take_matrix(place);
            creature->model.thing.move(creature->entity.place);
        } else if (what == "gone") {
            creature->entity.m_link.renew();
        } else if (what == "acts") {
            creature->acts(flag());
        } else if (what == "around") {
            words >> name;
            part->play_file(options_of(words), StringId(name.c_str()), &creature->entity);
        } else if (what == "seal") {
            game::CameraAround how{.file = text()};
            how.camera = text(), how.exit_seconds = number(), how.other_side = flag(), how.loops = flag();
            play_camera_around(&creature->entity, how);
        } else if (what == "starts") {
            words >> name;
            if (creature->acts()) {
                std::printf("may %d\n", creature->part.may_play(StringId(name.c_str()), kAgain));
                const bool started = creature->part.play(StringId(name.c_str()), 0.0f, kAgain, 0);
                std::printf("started %d\n", started);
            }
        } else if (what == "advance") {
            double seconds = 0;
            words >> seconds;
            if (creature->acts()) {
                creature->part.step(float(seconds));
                ++g_step_count;
                creature->model.thing.step_at_once(float(seconds), true);
            }
        } else if (what == "backward") {
            creature->part.m_back = flag();
        } else if (what == "make") {
            words >> name;
            make_camera_entity(*lists, name.c_str());
            entity = lists->m_waiting.back();
            part = static_cast<CCameraComponent*>(entity->way(Way::kCamera));
            for (CCameraCtrl*& each : part->m_controllers)   // as the test has the original's: only what all share
                if (each->m_name == StringId("RIDLEYPRESETCHANGE")) {
                    auto* const plain = new CCameraCtrl;
                    *plain = *each;
                    delete std::exchange(each, plain);
                }
            std::printf("waiting %zu\n", lists->m_waiting.size());
        } else if (what == "play") {
            const StringId one = text();
            part->play(one, flag());
        } else if (what == "show") {
            CLogicCamera& camera = cameras.emplace_back();
            camera.controller = text();
            camera.is_static = flag();
            camera.position = vector(), camera.direction = vector();
            camera.fov_x = number(), camera.default_interpolation = number();
            const bool at_once = flag(), takes_interp = flag(), plays = flag();
            part->show(camera, at_once, takes_interp, plays);
        } else if (what == "drop") {
            for (CComponent*& way : entity->ways) way = nullptr;
            entity->parts.remove(part);
            delete part;
            part = nullptr;
        } else if (what == "leave") {
            part->drop_all();
        } else if (what == "region") {
            part->m_region = &region;
        } else if (what == "forget") {
            part->forget_level();
        } else if (what == "put") {
            part->put_at(vector());
        } else if (what == "turn") {
            part->turn_to(vector());
        } else if (what == "want") {
            CCameraCtrl* const one = part->controller(text());
            one->want_position(vector()), one->want_direction(vector());
        } else if (what == "step") {
            part->step(number());
        } else if (what == "first") {
            part->look_as_at_first();
        } else if (what == "enable") {
            part->enable(flag());
        } else if (what == "number") {
            words >> what;
            float& one = what == "default_interp" ? part->m_default_interp : what == "interp_change" ? part->m_interp_change : what == "other_interp" ? part->m_other_interp
                       : what == "other_for" ? part->m_other_interp_for : what == "on_for" ? part->m_on_for : what == "field" ? part->m_field : what == "roll" ? part->m_roll
                       : what == "depth" ? part->m_depth : what == "farthest" ? part->m_farthest : part->m_wait;
            one = number();
        } else if (what == "flag") {
            words >> what;
            (what == "free" ? part->m_is_free : part->m_ignores_slow_motion) = flag();
        } else if (what == "speed") {
            g_game->m_speed = number();
        } else if (what == "allow") {
            CCameraCtrl* const one = part->controller(text());
            one->m_enabled = flag();
        } else if (what == "pace") {
            CCameraCtrl* const one = part->controller(text());
            one->m_pace = uint8_t(flag());
            one->m_round = number();
        } else if (what == "cut") {
            words >> what >> name;
            std::vector<uint8_t>& bytes = rom.files[what];
            bytes.clear();
            for (size_t i = 0; i < name.size(); i += 2) bytes.push_back(uint8_t(std::stoul(name.substr(i, 2), nullptr, 16)));
        } else if (what == "animate") {
            words >> name;
            part->play_file(options_of(words), StringId(name == "-" ? "" : name.c_str()));
        } else if (what == "stop") {
            part->stop_file();
        } else if (what == "which") {
            static_cast<CAnimatedCameraCtrl*>(part->controller(StringId("ANIMATED")))->m_which = uint32_t(flag());
        } else if (what == "preset") {
            words >> what;
            CCameraFX* made = nullptr;
            const StringId id = text();
            if (what == "still") made = new CCameraFX;
            const auto timed = [&](auto* one) { return one->time = number(), made = one; };
            const auto curve = [&] { return words >> name, name == "-" ? "" : name.c_str(); };
            if (what == "plain") timed(new CCameraFX_Shake);
            if (what == "cross") {
                auto* const one = new CCameraFX_CrossShake;
                timed(one), one->distance = number(), one->iterations = std::bit_cast<int32_t>(number());
            } else if (what == "motion") {
                auto* const one = new CCameraFX_MotionShake;
                timed(one), one->distance = number(), one->function = StringId(curve());
            } else if (what == "random") {
                auto* const one = new CCameraFX_RandShake;
                timed(one), one->function = StringId(curve()), one->distance = number(), one->twist = number();
            } else if (what == "turning") {
                auto* const one = new CCameraFX_RotationShake;
                timed(one), one->amplitude = number(), one->function = String(curve()), one->centered = flag();
            }
            made->id = id;
            g_camera_presets.push_back(made);
        } else if (what == "shake") {
            const StringId id = text();
            shake_camera(id, vector());
        } else if (what == "end_shake") {
            stop_shaking_camera(text());
        } else if (what == "end_shakes") {
            part->stop_shaking();
        } else if (what == "player") {
            player.place.put_at(vector());
            if (with_shakes) player.mC8 = number();
            lists->m_player = with_around || flag() ? &player : nullptr;
        } else if (what == "carrier") {
            part->m_camera->m_object.m_view->m_carrier = vector(), part->m_camera->m_object.m_view->m_carrier_angles = vector();
        }
        show(*entity, part);
        if (with_shakes && part) show_shakes(*part);
        const auto* const animated = with_files && part ? static_cast<const CAnimatedCameraCtrl*>(part->controller(StringId("ANIMATED"))) : nullptr;
        if (animated) show_file(*animated);
        if (Vector3 its[2]; animated) {
            const bool has_ear = part->ear(&its[0], &its[1]);
            std::printf("ear %d %d", int(animated->m_ear), has_ear);
            if (has_ear) say(its, 6);
            std::puts("");
        }
        if (animated && with_around) show_around(*animated);
    }
}
