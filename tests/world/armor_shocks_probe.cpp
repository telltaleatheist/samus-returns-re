// What the Lightning Armor does to a creature, on the requests of tests/world/armor_shocks.py, which has the original's side. stdin: a request to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/reflection/class_table.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/level_shapes.h"
#include "game/world/movement.h"

using namespace msr;
using namespace msr::game;

namespace {

enum How : uint32_t { kNoActions = 8, kNoMovement = 16, kNoLife = 32, kNoSpeed = 64, kElectrified = 128, kInAir = 256 };
uint32_t how = 0;
Collider touched;
CEntity* her = nullptr;

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); }

struct Life : CEnemyLifeComponent {
    HitResult hit(Hit& hit) override {
        const Contact& at = hit.m_contact;
        std::printf("hit %x %d %d %d %d %d %d %d %x", bits(hit.m_damage), hit.m_by == her, hit.m_always_reacts, hit.m_whatever, hit.m_without_reaction, hit.m_without_turn, hit.m_without_action,
                    hit.m_touched == &touched, hit.m_edge);
        say(at.m_at), say(at.m_toward), say(at.m_normal);
        std::printf(" %x %x %x\n", bits(at.m_share), uint32_t(at.m_says), hit.m_kinds);
        return HitResult::kHurt;
    }
};
struct Moves : CMovementComponent {
    void air_changed() override { std::puts("leaves the ground"); }
};
struct Creature {
    CEntity entity;
    CAIComponent ai;
    CCharClassAIComponent settings;
    CAnimationComponent animation;
    Life life;
    Moves moves;
};

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity& who, const char* tag) {
    const std::string its = tag;
    return who.way(Way::kAnimation) && (its == "Ignore Push" || (its == "Electrified" && how & kElectrified));
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
bool msr::game::start_action(const CEntity& who, const char* name, uint32_t flags, int32_t) {
    if (!who.way(Way::kAnimation)) return false;
    const std::string its = name;
    std::printf("plays %s %x\n", name, flags);
    return how & (its == "leftimpact" ? 1 : its == "rightimpact" ? 2 : its == "impact" ? 4 : 0);
}
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    CEntity samus;
    CMovementComponent hers;
    her = &samus, hers.entity = &samus;
    std::unique_ptr<Creature> one;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto three = [&real] { const float x = real(), y = real(), z = real(); return Vector3{x, y, z}; };
        if (what == "new") {
            one = std::make_unique<Creature>();
            one->settings.m_electrified_end_action = StringId("over");
            one->ai.take_settings(&one->settings, false);
            for (CComponent* const each : std::initializer_list<CComponent*>{&one->ai, &one->animation, &one->life, &one->moves}) each->entity = &one->entity;
            one->entity.ways[size_t(Way::kEnemyLife)] = &one->life, one->entity.ways[size_t(Way::kAI)] = &one->ai;
            one->life.m_died_of = 0, one->moves.speed = {0, 0, 0}, one->moves.m80 = one->moves.has_gravity = false;
            std::puts("."), std::fflush(stdout);
            continue;
        }
        CEntity& it = one->entity;
        how = next();
        const uint32_t floor = next();
        const float seconds = real(), damage = real();
        it.ways[size_t(Way::kAnimation)] = how & kNoActions ? nullptr : &one->animation;
        if (what == "for") {
            one->ai.electrify(seconds);
        } else {
            it.ways[size_t(Way::kMovement)] = how & kNoMovement ? nullptr : &one->moves;
            it.ways[size_t(Way::kLife)] = how & kNoLife ? nullptr : &one->life;
            samus.ways[size_t(Way::kMovement)] = how & kNoSpeed ? nullptr : &hers;
            const float x = real(), y = real();
            it.mCC.y = real();
            it.place.put_at({x, y, 0}), it.place.take_angles({0, 0, 0});
            const float her_x = real(), her_y = real();
            samus.place.put_at({her_x, her_y, 0});
            hers.real_speed.x = real(), hers.real_speed.y = real();
            Moves& moves = one->moves;
            moves.m80 = moves.has_gravity = true, moves.in_air = how & kInAir, moves.speed = {7, 8, 9};
            one->life.m_died_of = 0;
            Touch touch;
            touch.m_collider = Handle<Collider>(&touched), touch.m_edge = next();
            touch.m_contact.m_at = three(), touch.m_contact.m_toward = three(), touch.m_contact.m_normal = three();
            touch.m_contact.m_share = real(), touch.m_contact.m_says = decltype(touch.m_contact.m_says)(next());
            LevelShapes level;                       // with a floor, if there is one
            Collider ground;
            if (floor) {
                auto box = std::make_unique<BoxShape>();
                const float top = std::bit_cast<float>(floor);
                box->m_least = {x - 90, top - 40}, box->m_most = {x + 90, top};
                ground.m_shape = std::move(box), ground.m_layers = 1, ground.m8A = true;
                level.m_space.add(ground);
            }
            g_level_shapes = &level;
            if (what == "throws") one->ai.armor_throws(samus);
            else if (what == "strikes") one->ai.m2CC = -1, one->ai.struck(samus), std::printf("blow %x\n", bits(one->ai.m2CC));
            else if (what == "pushes") one->ai.armor_pushes(samus, seconds, damage, touch);
            else one->ai.shocked(samus, seconds, damage, touch);
            g_level_shapes = nullptr;
        }
        std::printf("times %x %x moves %d %d %d", bits(one->ai.m_since_electrified), bits(one->ai.m_electrified_for), one->moves.m80, one->moves.in_air, one->moves.has_gravity);
        say(one->moves.speed), std::printf(" turned"), say(it.place.angles());
        std::printf(" died of %x\n.\n", one->life.m_died_of);
        std::fflush(stdout);
    }
    std::_Exit(0);
}
