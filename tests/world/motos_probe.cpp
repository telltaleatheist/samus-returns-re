// The moto and the rock icicle, on the requests of tests/world/motos.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/target_conditions.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/boss_ai.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/level_shapes.h"
#include "game/world/moto_ai.h"
#include "game/world/rock_icicle.h"
#include "game/world/scenario_entities.h"
#include "game/world/spawn_point.h"
#include "sounds_noted.h"
#include "seen_near.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
std::set<std::string> tags, playing, startable;
bool touches = false;
const Shape* front = nullptr;
Vector3 touched_at{0, 0, 0};

bool has(const std::set<std::string>& all, std::string name) {
    std::ranges::replace(name, ' ', '_');
    return all.contains(name);
}

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
    std::set<std::string> texts() {
        std::string all;
        line >> all;
        std::istringstream each_of(all);
        std::set<std::string> its;
        for (std::string each; std::getline(each_of, each, ',');) its.insert(each);
        return its;
    }
};
template <class Movement> struct Moves : Movement {
    bool turn_round(bool only_after) override { return std::printf("turns %d\n", only_after), true; }
};
struct Life : CEnemyLifeComponent {};
struct Creature {                                    // the settings belong to it
    CCharClassMotoAIComponent settings;
    CCharClassRockIcicleAIComponent icicle_settings;
    CMotoAIComponent moto;
    CCharClassMotoStrongerAIComponent stronger_settings;
    CMotoStrongerAIComponent stronger;
    CRockIcicleAIComponent icicle;
    CBossAIComponent boss;
    CCharClassEnemyMovement move_settings;
    Moves<CRockIcicleMovement> moves;
    CFrozenComponent frozen;
    Life life;
    CAIAttackComponent part;
    Collider usual;
};

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity& entity, const char* tag) { return entity.way(Way::kAnimation) && has(tags, tag); }
bool msr::game::start_action(const CEntity& entity, const char* name, uint32_t flags, int32_t frame) {
    return entity.way(Way::kAnimation) && (std::printf("starts '%s' bf800000 %x %d\n", name, flags, frame), has(startable, name));
}
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity& entity, const char* name) { return entity.way(Way::kAnimation) && has(playing, name); }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

// And in place of the level's space, which asks no one here.
void Space::add_group(const StringId&, uint32_t) {}
void Space::add(Collider&) {}
void Space::remove(Collider&) {}
bool Space::has(const Collider&) const { return false; }
void Space::change_layers(Collider&, uint32_t, uint32_t) {}
void Space::sort() {}
bool msr::game::test_colliders(std::span<Collider* const>, uint32_t, Shape&, const Matrix&, TouchListener*) { return false; }
bool Space::test_line(uint32_t layers, const Line& line, TouchListener* listener) {
    std::printf("line %x %x %x %x %x %x %x\n", layers, bits(line.from.x), bits(line.from.y), bits(line.to.x), bits(line.to.y), bits(line.along.x), bits(line.along.y));
    Touch touch;
    touch.m_contact.m_at = touched_at;
    if (touches && listener) listener->touched(touch);
    return touches;
}
bool Space::test_shape(uint32_t layers, Shape& shape, const Matrix&, TouchListener*, uint32_t) {
    std::printf("shape %x", layers);
    if (&shape == front) std::puts(" front");
    else if (const auto* const its = dynamic_cast<const SegmentShape*>(&shape)) std::printf(" %x %x %x %x\n", bits(its->m_from.x), bits(its->m_from.y), bits(its->m_to.x), bits(its->m_to.y));
    return touches;
}
bool Space::test_way(uint32_t layers, Shape&, const Matrix& place, const Vector2& way, TouchListener*) {
    std::printf("way %x %x %x %x %x %x\n", layers, bits(place.rows[0][3]), bits(place.rows[1][3]), bits(place.rows[2][3]), bits(way.x), bits(way.y));
    return touches;
}

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity entity, hers;
    CInterpolationComponent seen;
    CAnimationComponent animation;
    CEnemyMovement her_moves;
    CCollisionComponent collision;
    for (const char* const name : {"bodytop", "bump"}) {
        ColliderRow row;
        row.m_name = StringId(name), row.m_goes_along = false, row.m_collider = std::make_unique<Collider>(), row.m_collider->m_shape = std::make_unique<BoxShape>();
        collision.m_rows.push_back(std::move(row));
    }
    Collider& top = *collision.m_rows[0].m_collider;
    front = collision.m_rows[1].m_collider->m_shape.get();
    CCharClassComponent point_settings;              // the entity "some" is its point
    point_settings.name = StringId("SPAWNPOINT");
    auto* const place = new CEntity;
    place->name = StringId("some");
    auto* const point = new CSpawnPointComponent;
    point->settings = &point_settings;
    place->add(std::unique_ptr<CComponent>(point));
    game_entities().add(place);
    game_entities().settle();
    LevelShapes level;
    ScenarioEntities scenario{game_entities()};
    std::unique_ptr<Creature> now;
    SoundsNoted sounds;
    CAIComponent* ai = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        CCharClassChargeAttack* const its = now ? &now->settings.m_charge : nullptr;
        CChargeAttack* const attack = now ? &now->moto.m_charge : nullptr;
        const auto say_end = [&attack] { std::printf("ends %d\n", attack->m_is_ending); };
        const auto may_choose = [&now, &entity](const CAttack& which, bool minds_look) {
            AttackAsked asked;
            asked.m_own = &entity, asked.m_minds_look = minds_look;
            CComponent* const has = entity.ways[size_t(Way::kAI)];
            CComponent* const goes = std::exchange(entity.ways[size_t(Way::kMovement)], nullptr);
            CComponent* const part = std::exchange(entity.ways[size_t(Way::kAIAttack)], nullptr);
            entity.ways[size_t(Way::kAI)] = &now->moto;   // what all attacks ask is an answer of its own here
            const bool may = which.may_be_chosen(asked, 0);
            entity.ways[size_t(Way::kAI)] = has, entity.ways[size_t(Way::kMovement)] = goes, entity.ways[size_t(Way::kAIAttack)] = part;
            return may;
        };
        if (what == "new") {
            entity.ways = {}, hers.ways = {};
            now = std::make_unique<Creature>();
            now->settings.m_near_after_push = words.real();
            now->settings.add_attacks();
            now->moto.take_settings(&now->settings, false);
            now->stronger_settings.m_near_after_push = now->settings.m_near_after_push;
            now->stronger_settings.add_attacks();
            now->stronger.take_settings(&now->stronger_settings, false);
            now->moves.its = &now->move_settings;
            for (CComponent* const each : {static_cast<CComponent*>(&now->moto), static_cast<CComponent*>(&now->stronger), static_cast<CComponent*>(&now->icicle), static_cast<CComponent*>(&now->boss), static_cast<CComponent*>(&now->moves),
                                           static_cast<CComponent*>(&now->frozen), static_cast<CComponent*>(&now->life), static_cast<CComponent*>(&now->part)})
                each->entity = &entity;
            now->icicle.is_enabled = false;          // so that the step of every AI, which isn't in this, does nothing
            now->moto.m_on_screen_for = 1.0f;
            now->stronger.m_on_screen_for = 1.0f;
            now->moto.m_charge.m_entity = now->stronger.m_charge.m_entity = &entity;
            const CCharClassChargeAttack& it = now->settings.m_charge;
            std::printf("'%s' '%s' '%s' '%s' '%s' '%s' '%s' %d %d %d %d %d %d\nnumbers", it.m_name.c_str(), it.m_action.c_str(), it.m_charge.c_str(), it.m_end.c_str(), it.m_hit.c_str(), it.m_other_hit.c_str(), it.m_wall.c_str(),
                        int(it.m_flying), it.m_on_screen, int(it.m_sight), it.m_after_pause, it.m_reaches_target, it.m_needs_room);
            for (const float each : {it.m_on_screen_for, it.m_after_begin, it.m_after_2C4, it.m_near_enough, it.m_after_2C8, it.m_after_2CC, it.m_least_distance, it.m_most_distance, it.m_near, it.m_room_above, it.m_room_ahead})
                std::printf(" %x", bits(each));
            const auto say_preset = [](const CCharClassAttack& of) {
                const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(of.preset(0));
                std::printf("\npreset %u", of.m_presets.size());
                for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far}) std::printf(" %x", bits(each));
                std::printf(" %d\n", preset.m_looks_to_target);
            };
            say_preset(it);
            const CCharClassTripleChargeAttack& three = now->stronger_settings.m_charge;
            for (const StringId* const each : {&three.m_name, &three.m_action, &three.m_charge, &three.m_end, &three.m_hit, &three.m_other_hit, &three.m_wall, &three.m_turn, &three.m_to_walk}) std::printf("'%s' ", each->c_str());
            std::printf("%d %d", int(three.m_flying), three.m_needs_room);
            for (const float each : {three.m_on_screen_for, three.m_after_begin, three.m_after_2C4, three.m_near_enough, three.m_after_2C8, three.m_after_2CC, three.m_least_distance, three.m_most_distance, three.m_room_above,
                                     three.m_room_ahead, three.m_past})
                std::printf(" %x", bits(each));
            say_preset(three);
        } else if (what == "around") {
            const uint32_t how = words.next();
            now->frozen.m_state = CFrozenComponent::State(words.next());
            const Vector3 here = words.vector(), there = words.vector(), angles = words.vector();
            GroundWalk& walk = now->moves.walk;
            walk.m_normal.x = words.real(), walk.m_normal.y = words.real(), walk.m_angle = words.real();
            its->m_near = words.real(), its->m_room_above = words.real(), its->m_room_ahead = words.real();
            walk.m_line = int32_t(words.next());
            now->icicle.m_ground = words.vector(), now->icicle.m_half_height = words.real();
            place->place.put_at({0, words.real(), 0});
            tags = words.texts(), playing = words.texts(), startable = words.texts();
            entity.place.put_at(here), hers.place.put_at(there), entity.place.take_angles(angles);
            entity.m38 = 0x12345;
            entity.ways = {}, hers.ways = {};
            put_seen_near(entity, seen);
            const auto give = [&entity](Way way, CComponent& part) { entity.ways[size_t(way)] = &part; };
            ai = how >> 25 & 1 ? static_cast<CAIComponent*>(&now->boss) : how >> 24 & 1 ? static_cast<CAIComponent*>(&now->icicle) : &now->moto;
            GroundPath path = std::move(now->moto.m_path);
            for (CAIComponent* const each : {static_cast<CAIComponent*>(&now->moto), static_cast<CAIComponent*>(&now->icicle), static_cast<CAIComponent*>(&now->boss)}) each->m_reached = how & 128, each->m8C0 = how >> 21 & 1;
            now->moto.m_path = std::move(path);
            now->boss.m_target_inside = how >> 21 & 1;
            now->moto.m_no_attacks = !(how & 64);
            give(Way::kAI, *ai), give(Way::kFrozen, now->frozen), give(Way::kCollision, collision), give(Way::kEnemyLife, now->life), give(Way::kAttack, now->part);
            if (how & 4) give(Way::kMovement, now->moves), give(Way::kEnemyMovement, now->moves);
            if (how & 8) give(Way::kAnimation, animation);
            if (how & 256) give(Way::kAIAttack, now->part);
            if (how >> 16 & 1) give(Way::kLife, now->life);
            entity.made_by = StringId("some");
            hers.ways[size_t(Way::kMovement)] = &her_moves, her_moves.entity = &hers, her_moves.in_air = how >> 20 & 1;
            game_entities().m_player = EntityHandle(how & 1 ? &hers : nullptr);
            g_level_shapes = how & 2 ? &level : nullptr;
            now->moves.m_usual = how & 16 ? &now->usual : nullptr;
            now->usual.m_shape = std::make_unique<BoxShape>();
            collision.m_rows[1].m_name = StringId(how & 32 ? "bump" : "none");
            its->m_needs_room = how & 512;
            its->m_wall = StringId(how & 1024 ? "attackchargewall" : "");
            now->move_settings.along_ground = true, now->move_settings.on_two_legs = how & 2048;
            walk.m_on_curve = how & 4096, walk.m_onward = how >> 13 & 1, walk.m_goes_back = how >> 14 & 1;
            now->moves.stopping = 0x23;
            now->moves.is_limited = false;
            attack->m_is_ending = how >> 15 & 1;
            now->icicle.m_landed = how >> 17 & 1;
            touches = how >> 19 & 1;
            now->part.m_attack = attack, now->part.m_attacks = how >> 22 & 1;
            now->life.m_died_specially = false;
            top.m8A = false;
        } else if (what == "triple") {
            const uint32_t how = words.next();
            CTripleChargeAttack& triple = now->stronger.m_charge;
            CCharClassTripleChargeAttack& its_triple = now->stronger_settings.m_charge;
            const auto say = [&triple] { std::printf("triple ends %d %u\n", triple.m_is_ending, triple.m_turned); };
            its_triple.m_needs_room = how & 1, its_triple.m_wall = StringId(how & 2 ? "attackchargewall" : "");
            triple.m_is_ending = how & 4, now->part.m_touched = how & 8;
            triple.m_turned = words.next(), its_triple.m_past = words.real();
            if (ai != &now->moto) ai->m_path = now->moto.m_path;
            triple.step(0);
            say();
            now->part.m_attack = &triple;
            now->part.stepped(how & 16 ? StepListener::How::kStopped : StepListener::How::kStays);
            now->part.m_attack = attack;
            say();
            triple.begins();
            say();
            std::printf("triple may %d\n", may_choose(triple, how & 32));
        } else if (what == "path") {
            GroundPath& path = now->moto.m_path;
            path.clear();
            path.m_closed = words.next();
            for (uint32_t left = words.next(); left--;) {
                const float x = words.real(), y = words.real();
                path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
            for (uint32_t left = path.lines(); left--;) path.m_lengths.append(1.0f);
        } else if (what == "step") {
            // The path is that of whichever AI it has.
            if (ai != &now->moto) ai->m_path = now->moto.m_path;
            attack->step(0);
            say_end();
        } else if (what == "stopped") {
            now->part.stepped(StepListener::How(words.next()));
            say_end();
        } else if (what == "begins") {
            attack->begins();
            say_end();
        } else if (what == "choose") {
            std::printf("may %d\n", may_choose(*attack, words.next()));
        } else if (what == "hit") {
            Hit hit;
            CEntity by;
            hit.m_kinds = words.next(), hit.m_contact.m_says = words.next();
            hit.m_contact.m_at = words.vector(), hit.m_contact.m_normal = words.vector();
            by.place.put_at({words.real(), 0, 0}), hit.m_by = &by;
            std::printf("answer %d\n", int(now->moto.met_hit(hit)));
            std::printf("stronger's answer %d\n", int(now->stronger.met_hit(hit)));
        } else if (what == "struck") {
            const int moto = int(now->settings.struck(entity));
            std::printf("struck %d %d", moto, int(now->icicle_settings.struck(entity)));
            std::printf(" %d\n", now->life.m_died_specially);
        } else if (what == "stands") {
            const Vector2 up = now->moves.stands_up();
            std::printf("stands %x %x\n", bits(up.x), bits(up.y));
        } else if (what == "enters") {
            touched_at = words.vector();
            now->usual.m_bounds.least.y = words.real(), now->usual.m_bounds.most.y = words.real(), now->usual.m_bounds_are_old = false;
            now->icicle.entered(scenario);
            const Vector3& at = now->icicle.m_ground;
            std::printf("ground %x %x %x %x %d\n", bits(at.x), bits(at.y), bits(at.z), bits(now->icicle.m_half_height), now->icicle.m_landed);
        } else if (what == "falls") {
            crt::seed_random(words.next());
            now->icicle.entity->ways[size_t(Way::kAudio)] = &sounds;
            now->icicle.step(0);
            say_sounds();
            std::printf("lands %d %d %x\n", now->icicle.m_landed, top.m8A, uint32_t(crt::random()));
        } else if (what == "meets") {
            now->icicle.met({});
            std::printf("by its speed %d\n", now->icicle.goes_by_motion_speed());
        } else if (what == "goes") {
            const Vector3 from = words.vector(), to = words.vector();
            Vector3 out = to;
            const bool may = now->moves.may_go(from, to, &out);
            std::printf("goes %d %x %x %x\n", may, bits(out.x), bits(out.y), bits(out.z));
        } else if (what == "asks") {
            CDoDamageToTargetRecievedCondition hurt;
            CIsAttacking attacks;
            CIsTargetInsideSpawnPointShapeCondition inside;
            CIsTargetOnAirCondition in_air;
            CTargetDetectedCondition detected;
            std::string answers = "asks";
            for (CBaseCondition* const each : {static_cast<CBaseCondition*>(&hurt), static_cast<CBaseCondition*>(&attacks), static_cast<CBaseCondition*>(&inside), static_cast<CBaseCondition*>(&in_air),
                                               static_cast<CBaseCondition*>(&detected)}) {
                each->m_entity = &entity;
                if (each != &detected || g_level_shapes) answers += each->holds() ? " 1" : " 0";
            }
            std::puts(answers.c_str());
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
