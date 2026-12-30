// For the probes of what is spat (drivel_bomb_probe.cpp, hornoad_spit_probe.cpp, wallfire_balls_probe.cpp): the file of an actor that only moves, what stands in for the game's actions, joints and screen, and what became of a shot.
// Included by one file of a program alone.
#pragma once
#include <bit>
#include <cstdio>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/screen_point.h"
#include "game/reflection/class_table.h"
#include "game/world/action_tags.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/level_shapes.h"
#include "game/world/model_joint.h"
#include "game/world/player_movement.h"
#include "game/world/projectile_movement.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
std::set<std::string> tags;
std::string started;                                 // the last action
bool on_screen_now = false, has_joint = false, plays_are_said = false, it_starts = false;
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
// Every actor file: one of that name, with that part alone, a movement if no other is said.
struct Actor : file::Storage {
    std::string name, moves, part;
    explicit Actor(const char* name, const char* moves = "CHornoadSpit", const char* part = "MOVEMENT") : name(name), moves(moves), part(part) {}
    std::vector<uint8_t> made() const {
        std::vector<uint8_t> data;
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        const auto text = [&to](const char* what) { to.write(what, static_cast<uint32_t>(std::string(what).size() + 1)); };
        text("MSAD123"), text(name.c_str()), text("");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text("Enemies"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        text(part.c_str()), text(moves.c_str());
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

// The level, with one wall in it or none.
struct Walled {
    Collider wall;
    LevelShapes level;
    Walled(bool is_wall, float x, float y) {
        g_level_shapes = &level;
        auto box = std::make_unique<BoxShape>();
        box->m_least = {x - 5, y - 5}, box->m_most = {x + 5, y + 5};
        wall.m_shape = std::move(box), wall.set_layers(0xFFFF), wall.m8A = true, wall.m_whose = Whose::kLevels;
        if (is_wall) level.m_space.add(wall), level.m_space.sort();
    }
    ~Walled() { g_level_shapes = nullptr; }
};

// What an attack makes when its action says so, by that event; its movement, if it made one.
template <class Attack>
const CProjectileMovement* show_shot(Attack& attack, const CEntity& whose, void (Attack::*event)() = &Attack::event_148) {
    auto &waiting = game_entities().m_waiting, &going = game_entities().m_going;
    waiting.clear(), going.clear();                  // those of before are left as they are
    (attack.*event)();
    const CEntity* const drop = !going.empty() ? going[0] : !waiting.empty() ? waiting[0] : nullptr;
    if (!drop) return std::puts("nothing"), nullptr;
    const auto& moves = dynamic_cast<const CProjectileMovement&>(*drop->part(StringId("MOVEMENT")));
    const auto put = [](const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); };
    std::printf("drop"), put(drop->place.place()), std::printf(" angles"), put(ObjectPlace(drop->place).angles()), std::printf(" way"), put(moves.way);
    std::printf(" its %d gone %d\n", moves.m_shooter.get() == &whose, drop->is_going);
    return &moves;
}

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char* tag) { return tags.contains(tag); }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t when, int32_t speed) {
    if (plays_are_said) std::printf("plays '%s' %x %d\n", name, when, speed);
    return started = name, it_starts;
}
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

bool msr::game::place_of_joint(const CEntity&, const StringId&, Vector3* out) { return has_joint && (*out = joint_now, true); }
const msr::StringId* msr::game::second_joint(const CEntity&) { return nullptr; }   // of the same file, so that it isn't linked
msr::game::ScreenPoint msr::game::on_screen(const CameraView&, const PassView&, const Vector3&) { return {}; }
bool msr::game::find_on_screen(const Vector3&, uint32_t, ScreenPoint&) { return on_screen_now; }
bool msr::game::is_on_screen(const Vector3&) { return on_screen_now; }
