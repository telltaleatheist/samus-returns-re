// Our side of tests/world/actions.py: an entity's animation part and its tree at work. stdin: a command to a line; stdout: how they are then.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/file/pack_manager.h"
#include "game/file/storage.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/drawer.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_motion.h"
#include "game/graphics/shader_list.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/entity.h"
#include "game/world/shared_animations.h"

using namespace msr;
using namespace msr::game;

namespace {

void say(const void* from, size_t bytes) {
    for (size_t i = 0; i < bytes; i += 4) {
        uint32_t word;
        std::memcpy(&word, static_cast<const uint8_t*>(from) + i, 4);
        std::printf(" %08x", word);
    }
}

struct Cartridge : file::Storage {
    std::map<std::string, std::vector<uint8_t>> files;
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override {
        const auto it = files.find(path);
        if (it == files.end()) return file::Status::NotFound;
        *out = it->second;
        return file::Status::Ok;
    }
    file::Status size(const std::string& path, uint64_t* out) override {
        const auto it = files.find(path);
        if (it == files.end()) return file::Status::NotFound;
        *out = it->second.size();
        return file::Status::Ok;
    }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

struct ModelPart : CComponent {
    DrawnModel* drawn_model() override { return &thing; }
    DrawnModel thing;
};

CAudioComponent sounds;   // with one that is to end with the action

void tell_if_quiet() {
    if (sounds.m_sounds.empty()) sounds.m_sounds.emplace_back().flags = CAudioComponent::kWithAction;
    if (std::exchange(sounds.m_sounds[0].stopped, false)) std::puts("quiet");
}

// Writes down what it is told, and does something about it once if it was planned.
struct Listener : ActionListener {
    CAnimationComponent* part = nullptr;
    int32_t starts_at = kNever, waits_at = kNever;
    std::string action;
    float seconds = 0;
    static constexpr int32_t kNever = 1 << 20;

    void happened(int16_t kind, NamedValues* arguments, CAnimatedNode& node) override {
        tell_if_quiet();
        std::printf("heard %d %s", kind, node.m_part->name.c_str());
        if (!arguments) std::printf(" -");
        else
            for (const NamedValues::Entry& entry : arguments->entries()) std::printf(" %08x", entry.id);
        std::puts("");
        if (kind == waits_at) {
            waits_at = kNever;
            node.m_playing.m04 = seconds;
        } else if (kind == starts_at) {
            starts_at = kNever;
            part->play(StringId(action.c_str()));
        }
    }
};

struct World {
    Listener listener;
    std::unique_ptr<AnimationTreeFiles> trees;
    std::unique_ptr<SharedAnimations> animations;
    std::unique_ptr<ActorClasses> actors;
    ModelPart model;
    CEntity entity;
    CAnimationComponent part;
    CCharClassComponent settings;

    ~World() {
        delete std::exchange(part.m_tree, nullptr);
        if (model.thing.m_motion && model.thing.m_motion->m_player) std::puts("the model keeps the player of a tree that is gone");
        entity.ways = {};
        entity.actor_class = nullptr;
        actors.reset();   // its actions give their animations back
        g_animation_tree_files = nullptr;
        g_shared_animations = nullptr;
    }
};

std::vector<uint8_t> bytes_of(const std::string& hex) {
    std::vector<uint8_t> bytes;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) bytes.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return bytes;
}

void asks(CAnimationComponent& part, const std::string& function, bool from_file, const std::string& hex) {
    FunctionCall given;
    given.function = StringId(function.c_str());
    given.m30 = from_file;
    const std::vector<uint8_t> values = bytes_of(hex);
    if (!values.empty()) given.arguments.write(values.data(), static_cast<uint32_t>(values.size()));
    given.arguments.move_to(0);
    const int32_t answer = part.call(given);
    std::printf("asked %d ", answer);
    for (uint32_t i = 0; i < given.arguments.size(); ++i) std::printf("%02x", given.arguments.data()[i]);
    std::puts(given.arguments.size() ? "" : "-");
}

void show(const World& world) {
    tell_if_quiet();
    const CAnimationComponent& part = world.part;
    const AnimationTree& tree = *part.m_tree;
    const auto name = [](const Action* action) { return action ? action->name.c_str() : "-"; };
    std::printf("part %s %d%d %08x", part.m_default.c_str(), part.steps_joints_at_once(), part.steps_hidden(), part.mA0);
    say(&part.mA4, 12);
    say(&part.m_motion, sizeof(Matrix));
    std::printf("\ntree %s %d%d%d\n", tree.m144 ? tree.m144->m_part->name.c_str() : "-", tree.m148, tree.m149, tree.m14A);
    for (const char* const each : {"relax", "walk", "run"}) std::printf("goes on %d%d\n", action_goes_on(*part.entity, StringId(each)), action_is_not_over(*part.entity, StringId(each)));
    for (const CAnimatedNode* const node : tree.m_animated) {
        const CAnimatedNode::Playing& p = node->m_playing;
        std::printf("node %s %d %d%d%d%d%d %s", node->m_part->name.c_str(), node->m_runs, node->m54, node->m55, node->m56, node->m57, node->m58, node->m94.c_str());
        say(&node->m_animation->m_frame, 8);
        std::printf(" %s %s %d", name(p.m28), name(p.m2C), p.m0C);
        say(&p.m04, 8);
        say(&p.m10, 24);
        if (const auto* const mixed = dynamic_cast<const MixedAnimation*>(node->m_animation)) say(&mixed->m_mixed, 12);
        std::puts("");
    }
}

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    Cartridge rom, save;
    std::unique_ptr<file::Files> files;
    std::unique_ptr<resource::ResourceManager> resources;
    std::unique_ptr<World> world;
    GameClock clock;
    g_clock = &clock;
    g_drawer = static_cast<Drawer*>(std::calloc(1, sizeof(Drawer)));
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, name, more;
        words >> what;
        const auto number = [&words] {
            double value = 0;
            words >> value;
            return static_cast<float>(value);
        };
        const auto whole = [&words] {
            int64_t value = 0;
            words >> value;
            return static_cast<int32_t>(value);
        };
        if (what == "new") {
            world.reset();
            delete std::exchange(g_shader_list, nullptr);
            resources.reset();
            files.reset();
            rom.files.clear();
            continue;
        }
        if (what == "file") {
            std::string where, kind, hex;
            words >> where >> name >> kind >> hex;
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            rom.files[name] = std::move(data);
            continue;
        }
        if (what == "name") continue;
        if (what == "boot") {
            files = file::start_files(&rom, &save);
            std::printf("table %d\n", files->table_read);
            continue;
        }
        if (what == "creature") {
            std::string actor;
            words >> name >> more >> actor;
            g_texture_pool.restart();
            resources = resource::start_resources(&files->devices);
            resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
            g_shader_list = new ShaderList(files->devices, *resources);
            clock.m_delta = 1.0f / 30;
            world = std::make_unique<World>();
            world->animations = std::make_unique<SharedAnimations>(*resources);
            g_shared_animations = world->animations.get();
            world->trees = std::make_unique<AnimationTreeFiles>(files->devices);
            g_animation_tree_files = world->trees.get();
            world->actors = std::make_unique<ActorClasses>(files->devices);
            world->model.thing.show(resources->load(StringId(name.c_str()), resource::Group::Graphics, resource::kPlain));
            CEntity& entity = world->entity;
            entity.actor_class = world->actors->use(StringId("creature"), actor.c_str());
            entity.ways[static_cast<size_t>(Way::kModelUpdater)] = &world->model;
            entity.ways[static_cast<size_t>(Way::kAnimation)] = &world->part;
            entity.ways[static_cast<size_t>(Way::kAudio)] = &sounds;
            world->part.entity = world->model.entity = &entity;
            world->part.start();
            world->part.settings = &world->settings;
            world->listener.part = &world->part;
            world->part.m_listener = &world->listener;
            world->part.m_tree = world->trees->make(StringId(more.c_str())).release();
            world->part.m_tree->belong_to(entity);
            show(*world);
            continue;
        }
        if (!world) return 1;
        CAnimationComponent& part = world->part;
        if (what == "without_tree") {
            delete std::exchange(part.m_tree, nullptr);
            const bool by_level = whole() != 0;
            for (int i = 0; i < 2; ++i) {
                if (by_level) std::printf("has one %d\n", part.use_tree(StringId("t.bmsat")));
                else asks(part, "LoadAnimTree", true, "742e626d73617400");   // the same
            }
            show(*world);
            continue;
        }
        AnimationTree& tree = *part.m_tree;
        if (what == "start") {
            words >> name;
            const float seconds = number();
            const auto flags = static_cast<uint32_t>(whole());
            const int32_t frame = whole(), from = whole();
            std::printf("may %d\n", part.may_play(StringId(name.c_str()), flags));
            const bool started = part.play(StringId(name.c_str()), seconds, flags, frame, from < 0 ? nullptr : tree.m_animated[static_cast<size_t>(from)]);
            tell_if_quiet();
            std::printf("started %d\n", started);
        } else if (what == "advance") {
            part.step(number());
        } else if (what == "plan") {
            Listener& to = world->listener;
            to.starts_at = whole();
            words >> to.action;
            to.waits_at = whole();
            to.seconds = number();
        } else if (what == "goes_on") {
            for (CAnimatedNode* const node : tree.m_animated) node->m_playing.m04 = 0;
        } else if (what == "told") {
            tree.m100 = static_cast<uint32_t>(whole());
        } else if (what == "backward") {
            part.m_back = whole() != 0;
        } else if (what == "default") {
            words >> name;
            part.set_default(StringId(name.c_str()));
        } else if (what == "renew") {
            words >> name >> more;
            part.m_first = StringId(name == "-" ? "" : name.c_str());
            part.m_first_default = StringId(more == "-" ? "" : more.c_str());
            part.renew();
            tell_if_quiet();
            std::printf("renewed %u", part.m_place);
            say(&part.mB4, 4);
            std::puts("");
        } else if (what == "again") {
            const float seconds = number();
            const bool again = tree.play_again(seconds, static_cast<uint32_t>(whole()));
            tell_if_quiet();
            std::printf("again %d\n", again);
        } else if (what == "time") {
            const float seconds = number();
            part.set_time(seconds, whole() != 0);
        } else if (what == "where") {
            part.m_place = static_cast<uint32_t>(whole());
        } else if (what == "share") {
            const auto of = static_cast<uint32_t>(whole());
            tree.m_nodes[0]->set_share(number(), of);
        } else if (what == "keeps") {
            part.mA4 = static_cast<uint32_t>(whole());
            part.mAC = number();
        } else if (what == "forget") {
            part.forget_motion();
        } else if (what == "moves") {
            const float seconds = number();
            const bool own = whole() != 0, tweaked = whole() != 0;
            const Matrix moved = part.motion_ahead(seconds, own, tweaked, static_cast<uint32_t>(whole()));
            std::printf("moves");
            say(&moved, sizeof moved);
            std::puts("");
        } else if (what == "moves_from") {
            const float since = number(), seconds = number();
            const bool own = whole() != 0, tweaked = whole() != 0;
            const Matrix moved = part.motion_from(since, seconds, own, tweaked, static_cast<uint32_t>(whole()));
            std::printf("moves from");
            say(&moved, sizeof moved);
            std::puts("");
        } else if (what == "moved") {
            const Matrix moved = part.motion_so_far(static_cast<uint32_t>(whole()));
            std::printf("moved");
            say(&moved, sizeof moved);
            std::puts("");
        } else if (what == "asks") {
            words >> name;
            const bool from_file = whole() != 0;
            words >> more;
            asks(part, name, from_file, more);
        } else if (what == "script") {
            words >> name >> more;
            const std::vector<uint8_t> values = bytes_of(more);
            MemoryStream given;
            given.write(values.data(), static_cast<uint32_t>(values.size()));
            given.move_to(0);
            if (name == "has") {
                char text[MemoryStream::kText + 1] = {};
                given.read_text(text);
                std::printf("has 1 %d\n", part.has_track(text));
            } else if (name == "action") part.set_action(given);
            else part.set_default_loop(given);
        } else if (what == "begins") {
            part.pre_begin_play();
        } else if (what == "whole") {
            const float x = number(), y = number(), z = number();
            const Vector3 moved = part.whole_way({x, y, z});
            std::printf("whole");
            say(&moved, sizeof moved);
            std::puts("");
        } else if (what == "tags") {
            while (words >> name) {
                CAnimatedNode* in = nullptr;
                const ActionCall::Span* const span = tree.tag(StringId(name.c_str()), &in);
                float value = 0;
                const bool found = part.tag_number(StringId(name.c_str()), StringId("Factor"), &value);
                std::printf("tag %s %d %s %d", name.c_str(), action_has(world->entity, name.c_str()), span ? in->m_part->name.c_str() : "-", span ? span->first : -1);
                say(&value, 4);
                std::printf(" %d plays %d %d\n", found, tree.plays(name.c_str(), false), tree.plays(name.c_str(), true));
            }
        }
        show(*world);
    }
    return 0;
}
