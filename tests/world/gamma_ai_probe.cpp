// A Gamma's AI and movement, on the requests of tests/world/gamma_ai.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/mover.h"
#include "game/collision/shape.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_movement.h"
#include "game/world/grab_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its; }
};

constexpr const char* kTags[] = {"Flying", "Gamma Ignore Damage", "Gamma FX Mouth", "Fall", "Fall Init"};
uint32_t tags = 0;

struct Creature {
    CCharClassGammaAIComponent settings;
    CGammaAIComponent ai;
    CCharClassGammaMovement moves_settings;
    CGammaMovement moves;
    CGammaAttackComponent attack;
    std::vector<std::unique_ptr<Collider>> floors;
};

void show_settings(CCharClassGammaAIComponent& its, Words& words) {
    std::printf("words");
    for (const float each : {its.m_frozen_for, its.m_frozen_unreached_for, its.m_least_until_landing, its.m_most_until_landing, its.m_least_until_takeoff, its.m_most_until_takeoff, its.m_least_more_until_takeoff,
                             its.m_most_more_until_takeoff, its.m_least_until_flight, its.m_most_until_flight, its.m_flees_of_damage, its.m_flees_most, std::bit_cast<float>(its.m_flees_least_climbs),
                             std::bit_cast<float>(its.m_flees_most_climbs), its.m_thaws_for, its.m_thaws_for_fleeing, its.m_thaws_for_held, its.m_thaws_on_ground_chance, its.m_thaws_at_once_chance, its.m_least_pause_flying,
                             its.m_most_pause_flying, its.m_least_pause, its.m_most_pause, its.m_discharges_flying_for, its.m_discharges_for, its.m_electrifies_for, its.m_ram_speed, its.m_ram_speeds_up, its.m_ram_crazy_for,
                             its.m_ram_crazy_of_wall_for, its.m_climbs_up_from, its.m_climbs_down_from, its.m_stagger, its.m_death_impulse, its.m_valve_distance, its.m_valve_waits_for, its.m_fight_box.x, its.m_fight_box.y,
                             its.m_fight_box.z, its.m_core_protected_on_ground, its.m_core_protected_flying, its.m_hit_speed_chance, its.m_hit_speed, its.m_hit_speed_for, its.m_discharge_cone, its.m_stagger_damage, its.m_stagger_pause})
        std::printf(" %x", bits(each));
    std::printf(" %d\ntexts", its.m_is_evolved);
    for (const StringId* const each : {&its.m_death_camera, &its.m_air_death_camera, &its.m_death_close_camera, &its.m_hit_speed_curve, &its.m_pulse_damage, &its.m_pulse, &its.m_plasma_effect, &its.m_missile_plasma_effect})
        std::printf(" '%s'", each->c_str());
    its.m_camera_from = int32_t(words.next()), its.m_camera_comes_for = words.real(), its.m_camera_goes_for = words.real();
    its.after_reading();
    std::printf("\nread %d %d %x\n", its.m_chooses_ahead, its.m_leaves_path, bits(its.m_past_path));
    for (const DeathCameras* const each : {&its.m_death_cameras, &its.m_air_death_cameras}) {
        std::printf("cameras %d %d %d %x", each->m_is_named, each->m_other_way, each->m_other_side, bits(each->m_goes_for));
        for (const DeathCameras::Camera* const one : {&each->m_from_afar, &each->m_close}) std::printf(" %x %d %x %x %s", uint32_t(one->m_frame), one->m_comes, bits(one->m_factor), bits(one->m_comes_for), one->m_file.c_str());
        std::puts("");
    }
}

// It hears of its front's contacts.
struct Heard : MoveListener {
    bool stops = false;
    bool touched(const Touch&, const MoveRound&) override { return std::puts("met"), stops; }
};

int ground_of(const Creature& of) {
    for (size_t i = 0; i < of.floors.size(); ++i)
        if (of.ai.m_ground.m_collider.get() == of.floors[i].get()) return int(i);
    return -1;
}

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity&, const char* tag) {
    for (uint32_t i = 0; i < std::size(kTags); ++i)
        if (std::string(tag) == kTags[i]) return tags >> i & 1;
    return false;
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return std::printf("plays %s %u\n", name, flags), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity entity;
    auto* const player = new CEntity;
    auto* const items = new CInventoryComponent;
    CComponent animation;
    player->ways[size_t(Way::kInventory)] = items;
    game_entities().m_player = EntityHandle(player);
    CCollisionComponent colliders;
    colliders.m_rows.emplace_back().m_collider = std::make_unique<Collider>();
    Collider other;
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            entity.ways = {};
            g_level_shapes = nullptr;
            now = std::make_unique<Creature>();
            now->settings.set_defaults(), now->settings.after_reading();
            now->ai.take_settings(&now->settings, false), now->moves.take_settings(&now->moves_settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->attack)}) each->entity = &entity;
            entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAnimation)] = &animation;
            for (const Way each : {Way::kMovement, Way::kEnemyMovement}) entity.ways[size_t(each)] = &now->moves;
        } else if (what == "settings") {
            CCharClassGammaAIComponent its;          // as its constructor leaves it: what a file has none of is set after that (`registrations` has it)
            show_settings(its, words);
        } else if (what == "around") {
            tags = words.next();
            now->ai.m_is_frozen = words.next(), now->moves.in_air = words.next();
            items->set(StringId("ITEM_HIGH_JUMP_BOOTS"), float(words.next()));
            const float x = words.real(), y = words.real();
            entity.place.put_at({x, y, 0});
            std::printf("turns '%s'\n", now->settings.turn_action(entity).c_str());
            std::printf("in the air %d\n", &now->settings.death_cameras(entity) == &now->settings.m_air_death_cameras);
            std::printf("flies %d\nown ground %d\n", now->ai.goes_by_motion_speed(), now->ai.ground_touch() == &now->ai.m_ground);
        } else if (what == "factors") {
            now->settings.m_is_evolved = words.next();
            g_time_speed = words.real();
            for (MetroidFactors* const all : {static_cast<MetroidFactors*>(&CTunableCharClassGammaAIComponent::s_tunable), static_cast<MetroidFactors*>(&CTunableCharClassGammaEvolvedAIComponent::s_tunable)}) {
                float* const first = &all->core_wave_beam_boost;
                for (uint32_t i = 0; i < 30; ++i) first[i] = words.real();
            }
        } else if (what == "hit") {
            const std::string part = words.text();
            entity.ways[size_t(Way::kCollision)] = part == "-" ? nullptr : &colliders;
            colliders.m_rows[0].m_kind = StringId(part.c_str());
            now->ai.m_fights = words.next(), now->ai.m_core_is_protected = words.next();
            now->ai.m_was_impacted = false;
            Hit hit;
            hit.m_kinds = words.next();
            hit.m_touched = !words.next() ? nullptr : part == "other" ? &other : colliders.m_rows[0].m_collider.get();
            hit.m_damage = words.real();
            CGrabComponent grab;
            const uint32_t held = words.next();
            if (held) entity.ways[size_t(Way::kGrab)] = &grab;
            if (held > 1) (held == 2 ? grab.m_holder : grab.m_target) = EntityHandle(&entity);
            const HitResult answer = now->ai.met_hit(hit);
            entity.ways[size_t(Way::kGrab)] = nullptr;
            std::printf("hit %d %x %d\n", int(answer), bits(hit.m_damage), now->ai.m_was_impacted);
        } else if (what == "hurts") {
            entity.ways[size_t(Way::kCollision)] = &colliders;
            colliders.m_rows[0].m_kind = StringId(words.text().c_str());
            Hit hit;
            hit.m_kinds = words.next();
            hit.m_by_collider = words.next() ? colliders.m_rows[0].m_collider.get() : nullptr;
            now->attack.hurt(*player, hit, nullptr);
            std::printf("kinds %x\n", hit.m_kinds);
        } else if (what == "meets") {
            now->moves.real_speed = {words.real(), 0, 0};
            Touch touch;
            const float x = words.real(), y = words.real(), up = words.real();
            touch.m_contact.m_toward = {x, y, 0}, touch.m_contact.m_normal = {std::sqrt(std::max(0.0f, 1 - up * up)), up, 0};
            Heard heard;
            heard.stops = words.next();
            const MoveOptions options;
            const Motion motion;
            const MoveStep step;
            MoveState state;
            const MoveRound round{{}, options, motion, step, state};
            now->moves.touched(touch, round);
            std::puts("met");                        // as each does, in `enemy_contacts`
            const bool counts = front_touched(heard, touch, round);
            std::printf("front %d\n", counts);
        } else if (what == "floors") {
            delete g_level_shapes;
            g_level_shapes = new LevelShapes;
            now->ai.m_ground.m_collider = {};
            now->floors.clear();
            for (float x; words.line >> std::ws && !words.line.eof();) {
                x = words.real();
                const float y = words.real(), radius = words.real();
                auto made = std::make_unique<Collider>();
                auto shape = std::make_unique<CircleShape>();
                shape->m_middle = {x, y}, shape->m_radius = radius;
                made->m_shape = std::move(shape);
                made->m8A = made->m_in_tree = true;
                g_level_shapes->m_space.add(*made);
                now->floors.push_back(std::move(made));
            }
            g_level_shapes->m_space.sort();
        } else if (what == "falls") {
            now->ai.m_keeps_path = true, now->ai.m_path_is_old = false;      // so that it keeps to being asked for the path
            now->ai.step(words.real());
            const int ground = ground_of(*now);
            std::printf("%s\nground %s\n", now->ai.m_path_is_old ? "path" : "no path", ground < 0 ? "none" : std::to_string(ground).c_str());
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
