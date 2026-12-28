// The drops that a drivel lets fall, on the requests of tests/world/drivel_bomb.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/screen_point.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/drivel_ai.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/frozen_component.h"
#include "game/world/level_shapes.h"
#include "game/world/model_joint.h"
#include "game/world/player_movement.h"
#include "game/world/projectile_movement.h"

extern "C" {
#include "lauxlib.h"
}

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
bool flies = false, on_screen_now = false, has_joint = false;
Vector3 joint_now{0, 0, 0};

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
};
// Every actor file: the drop, with its movement alone.
struct Actor : file::Storage {
    static std::vector<uint8_t> made() {
        std::vector<uint8_t> data;
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        const auto text = [&to](const char* what) { to.write(what, static_cast<uint32_t>(std::string(what).size() + 1)); };
        text("MSAD123"), text("drivelacidbomb"), text("");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text("Enemies"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        text("MOVEMENT"), text("CHornoadSpit");
        put(int32_t{0}), put(0.0f), put(int32_t{1});
        text("SetCollisionParams"), put(uint8_t{0}), put(uint8_t{0}), put(int32_t{1}), put(uint32_t{0xEF4FD486}), put('s'), text("GENERIC");
        put(int32_t{0});
        put(int32_t{0});                             // no actions
        data.resize(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    file::Status read(const std::string&, std::vector<uint8_t>* out) override { return *out = made(), file::Status::Ok; }
    file::Status size(const std::string&, uint64_t* out) override { return *out = made().size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

struct Hers : CPlayerMovement {
    Vector3 drop_from(const Vector3& from, float, bool*, Touch*) override { return from; }
    void let_run(bool) override {}
    void landed() override {}
};
struct Creature {                                    // the settings belong to it
    CCharClassDrivelAIComponent settings;
    CDrivelAIComponent ai;
    CSideEnemyMovement moves;
    CFrozenComponent frozen;
};

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char* tag) { return flies && std::string(tag) == "Flying"; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

bool msr::game::place_of_joint(const CEntity&, const StringId&, Vector3* out) { return has_joint && (*out = joint_now, true); }
const msr::StringId* msr::game::second_joint(const CEntity&) { return nullptr; }   // of the same file, so that it isn't linked
msr::game::ScreenPoint msr::game::on_screen(const CameraView&, const PassView&, const Vector3&) { return {}; }
bool msr::game::find_on_screen(const Vector3&, uint32_t, ScreenPoint&) { return on_screen_now; }
bool msr::game::is_on_screen(const Vector3&) { return on_screen_now; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();                  // making an entity collects the scripts' garbage
    Actor file;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    ActorClasses& classes = *new ActorClasses(files);
    classes.load(StringId("drivelacidbomb"), "memory:drivelacidbomb");
    CEntity entity, hers;
    CAnimationComponent animation;
    Hers her_moves;
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "new") {
            entity.ways = {}, hers.ways = {};
            now = std::make_unique<Creature>();
            now->settings.set_defaults();
            now->settings.add_attacks();
            now->ai.take_settings(&now->settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->frozen)}) each->entity = &entity;
            now->ai.m_bomb.m_entity = &entity;
            const CCharClassDrivelAcidBombAttack& its = now->settings.m_bomb;
            std::printf("'%s' '%s' %d %d %d %d %d %d\n", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is), int(its.m_sight));
            std::printf("numbers");
            for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height,
                                     its.m_least_distance, its.m_most_distance})
                std::printf(" %x", bits(each));
            std::printf("\npreset");
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far})
                std::printf(" %x", bits(each));
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            std::printf("%u %u %d %d %d ai %d %d %d\n", its.m_presets.size(), now->ai.m_attacks.size(), now->ai.m_attacks.begin()[0] == &now->ai.m_bomb, now->ai.m_bomb.m_its == &its, now->ai.m_bomb.m_its_bomb == &its, int(now->settings.m_follows),
                        now->settings.m_leaves_path, now->settings.m_same_from_both_sides);
            std::printf("bomb %x '%s' %x %x %x\n", bits(its.m_within), its.m_actor.c_str(), bits(its.m_offset.x), bits(its.m_offset.y), bits(its.m_offset.z));
        } else if (what == "around") {
            const uint32_t how = words.next();
            now->frozen.m_state = CFrozenComponent::State(words.next());
            now->settings.m_struck_frozen = Struck(words.next()), now->settings.m_bomb.m_within = words.real();
            entity.place.put_at(words.vector()), hers.place.put_at(words.vector());
            now->settings.m_bomb.m_offset = words.vector(), joint_now = words.vector();
            on_screen_now = how & 2, has_joint = how & 8;
            flies = how & 1;
            entity.ways = {}, hers.ways = {};
            const auto give = [&entity](Way way, CComponent& part) { entity.ways[size_t(way)] = &part; };
            give(Way::kAI, now->ai), give(Way::kMovement, now->moves), give(Way::kEnemyMovement, now->moves), give(Way::kFrozen, now->frozen), give(Way::kAnimation, animation);
            hers.ways[size_t(Way::kMovement)] = hers.ways[size_t(Way::kPlayerMovement)] = &her_moves, her_moves.entity = &hers;
            game_entities().m_player = EntityHandle(&hers);
            now->ai.m_reached = how & 16, now->ai.m2C8 = how & 32 ? 10.0f : 1.0f, now->ai.m_on_screen_for = 5, now->ai.m198 = 1;
        } else if (what == "may") {
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_far = asked.m_near = words.real();
            std::printf("may %d\n", now->ai.m_bomb.may_be_chosen(asked, 0));
            std::printf("struck %d\n", int(now->settings.struck(entity)));
            std::printf("goes %d\n", now->ai.goes_by_motion_speed());
        } else if (what == "falls") {                // whether a wall is in its way, and where
            Collider wall;
            LevelShapes level;
            g_level_shapes = &level;
            const bool is_wall = words.next();
            const float x = words.real(), y = words.real();
            auto box = std::make_unique<BoxShape>();
            box->m_least = {x - 5, y - 5}, box->m_most = {x + 5, y + 5};
            wall.m_shape = std::move(box), wall.set_layers(0xFFFF), wall.m8A = true, wall.m_whose = Whose::kLevels;
            if (is_wall) level.m_space.add(wall), level.m_space.sort();
            auto &waiting = game_entities().m_waiting, &going = game_entities().m_going;
            waiting.clear(), going.clear();          // those of before are left as they are
            now->ai.m_bomb.event_148();
            const CEntity* const drop = !going.empty() ? going[0] : !waiting.empty() ? waiting[0] : nullptr;
            if (!drop) std::puts("nothing");
            else {
                const auto& moves = dynamic_cast<const CWeaponMovement&>(*drop->part(StringId("MOVEMENT")));
                const auto put = [](const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); };
                std::printf("drop"), put(drop->place.place()), std::printf(" angles"), put(ObjectPlace(drop->place).angles()), std::printf(" way"), put(moves.way);
                std::printf(" its %d gone %d\n", moves.m_shooter.get() == &entity, drop->is_going);
            }
            g_level_shapes = nullptr;
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
