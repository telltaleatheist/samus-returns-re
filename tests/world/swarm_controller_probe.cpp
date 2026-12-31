// A swarm on the requests of tests/world/swarm_controller.py or, with the argument "bees", of tests/world/bee_swarm.py and blob_thrower.py, which have the original's side. stdin: a request to a line, numbers as their bits in hexadecimal; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/combat/hit.h"
#include "game/data/file_reader.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/picture_pool.h"
#include "game/graphics/scene.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/class_table.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/enemy_tunables.h"
#include "game/graphics/screen_point.h"
#include "game/world/bee_swarm.h"
#include "game/world/billboard_component.h"
#include "game/world/billboard_group.h"
#include "game/world/billboard_parts.h"
#include "game/world/blob_thrower_ai.h"
#include "game/world/bomb_movement.h"
#include "game/world/drop_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_drops.h"
#include "game/world/scenario.h"
#include "game/world/spawn_point.h"
#include "game/world/swarm_attack.h"
#include "game/world/swarm_controller.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(crt::canonical(value)); }
void say(float value) { std::printf(" %x", bits(value)); }
void say(const Vector3& of) { say(of.x), say(of.y), say(of.z); }
void say(const Vector2& of) { say(of.x), say(of.y); }
template <typename... T> void whole(T... each) { ((std::printf(" %x", static_cast<uint32_t>(each))), ...); }

bool heard = false, of_bees = false;
float seen_from = 0;                                 // that far to the right the screen begins

struct Life : CBillboardLifeComponent {
    void die(bool with_action, bool by_player) override { std::printf("dies %d %d\n", with_action, by_player); }
};
struct Hurts : CLifeComponent {
    HitResult hit(Hit& hit) override { return std::printf("hurts"), say(hit.m_damage), std::puts(""), HitResult::kCannotBeHurt; }
};
struct Controller : CFlockingSwarmControllerComponent {
    using CSwarmControllerComponent::its;
    float speed_of(int32_t which) const override { return flocks ? CFlockingSwarmControllerComponent::speed_of(which) : speed; }   // one that does not flock has the way of going that other kinds give the base
    Vector3 target_of(int32_t which) override { return flocks || speed == 0 ? CFlockingSwarmControllerComponent::target_of(which) : target; }
    HitResult hit(BillboardGroup& group, Hit& hit) override { return flocks ? CFlockingSwarmControllerComponent::hit(group, hit) : CSwarmControllerComponent::hit(group, hit); }
    void lead(float delta) override { if (flocks) CFlockingSwarmControllerComponent::lead(delta); }
    void turn_creatures(float delta, int32_t which) override { if (flocks) CFlockingSwarmControllerComponent::turn_creatures(delta, which); }
    void arrived(int32_t which) override { std::printf("arrived %d\n", which); }
    void group_died(int32_t which) override { std::printf("group %d died\n", which); }
    bool flocks = false;
    float speed = 0;
    Vector3 target{0, 0, 0};
};
struct Bees : CBeeSwarmControllerComponent {
    using CSwarmControllerComponent::its;
};
struct Thrower : CBlobThrowerAIComponent {
    using CBehaviorTreeAIComponent::m_own;
};
struct Bomb : CBombMovement {};
struct Other : CMovementComponent {
    const CClass* get_class() const override { return &CMovementComponent::s_class; }
};

struct World {
    CCharClassBillboardComponent of_pictures;
    CCharClassFlockingSwarmControllerComponent of_flock;
    CCharClassBeeSwarmControllerComponent of_swarm_of_bees;
    CCharClassSwarmControllerComponent& of_controller = of_bees ? static_cast<CCharClassSwarmControllerComponent&>(of_swarm_of_bees) : of_flock;
    CCharClassComponent of_rest[3];
    CEntity swarm, samus, by, maker;
    CBillboardComponent* pictures = new CBillboardComponent;
    Controller* flock = of_bees ? nullptr : new Controller;
    Bees* bees = of_bees ? new Bees : nullptr;
    CSwarmControllerComponent* controller = of_bees ? static_cast<CSwarmControllerComponent*>(bees) : flock;
    CCharClassComponent of_point;
    CSpawnPointComponent* point = new CSpawnPointComponent;
    CBillboardCollisionComponent* colliders = new CBillboardCollisionComponent;
    Life* life = new Life;
    CDropComponent* drops = new CDropComponent;
    CCharClassSwarmAttackComponent of_attack;
    CSwarmAttackComponent* attack = new CSwarmAttackComponent;
    Hurts of_samus;
    Collider hers;
    Bomb bomb;
    Other other;
    CEntity plant;
    CCharClassBlobThrowerAIComponent of_thrower;
    Hurts of_plant;
    Thrower* thrower = nullptr;

    World() {
        of_pictures.name = StringId("BILLBOARD"), of_controller.name = StringId("CONTROLLER");
        const char* const names[] = {"COLLISION", "LIFE", "DROP"};
        for (int i = 0; i < 3; ++i) of_rest[i].name = StringId(names[i]);
        CComponent* const parts[] = {pictures, controller, colliders, life, drops};
        CCharClassComponent* const settings[] = {&of_pictures, &of_controller, &of_rest[0], &of_rest[1], &of_rest[2]};
        of_attack.name = StringId("ATTACK"), attack->take_settings(&of_attack, false), swarm.add(std::unique_ptr<CComponent>(attack));
        samus.ways[size_t(Way::kLife)] = &of_samus;
        for (int i = 0; i < 5; ++i) {
            parts[i]->settings = settings[i];
            swarm.add(std::unique_ptr<CComponent>(parts[i]));
        }
        swarm.ways[size_t(Way::kCollision)] = colliders, swarm.ways[size_t(Way::kLife)] = life, swarm.ways[size_t(Way::kBillboard)] = pictures;
        for (CEntity* const each : {&swarm, &samus, &by}) each->on = true, each->waits_for_group = false;
        drops->is_enabled = true;
        drops->m_usual.m_count = 0, drops->m_usual.m_aeion = 2, drops->m_usual.m_aeion_without_abilities = true;
        drops->m_usual.m_least_aeion = drops->m_usual.m_most_aeion = 1, drops->m_usual.m_least_big_aeion = drops->m_usual.m_most_big_aeion = 0;
        colliders->m_in_space = true;
        of_point.name = StringId("SPAWNPOINT"), point->settings = &of_point, maker.name = StringId("its point"), maker.add(std::unique_ptr<CComponent>(point));
    }

    void say_moves(const MovementPlayer& m) {
        std::printf(" %s %s", m.m_next ? m.m_next->m_name.c_str() : "-", m.m_movement ? m.m_movement->m_name.c_str() : "-");
        say(m.m_usual_factor), whole(m.m_flags), say(m.m_time), say(m.m_factor), say(m.m_shift), say(m.m_size), whole(m.m_turn), say(m.m_alpha);
    }
    void say_bees() {
        for (const auto& each : bees->m_links) std::printf("link"), whole(each.m_next, each.m_leads, each.m_count), say(each.m_wanted), say(each.m_now), say(each.m_speed), std::puts("");
        const auto& a = bees->m_attack;
        std::printf("bees"), whole(bees->m_attacks), say(bees->m_since_attack), whole(a.m_state, a.m_group), say(a.m_place), whole(a.m_node), say(a.m_left), whole(static_cast<uint8_t>(a.m_way)), say(a.m_to), whole(bees->m_rest);
        say(bees->m_rest_place), whole(bees->m_chosen), say(bees->m_until_attack), say(bees->m_offset), whole(bees->m_she_is_out, bees->m_rows), std::puts("");
        const auto name = [](const LevelPath* path) { return path ? path->name.c_str() : "-"; };
        using Flight = CBeeSwarmControllerComponent::Flight;
        const auto &c = bees->m_coming;
        const auto &d = bees->m_change;
        std::printf("goes %s %s", name(bees->m_logic_path), name(bees->m_attack_path)), whole(bees->m_flight);
        if (bees->m_flight == Flight::kComesOut || bees->m_flight == Flight::kSpreads) say(c.m_place), say(c.m_way), say(c.m_scale), say(c.m_grows), say(c.m_apart), say(c.m_spreads), say(c.m_speed), say(c.m_speeds_up), say(c.m_left);
        if (bees->m_flight == Flight::kChangesPath)
            std::printf(" %s %s %s", name(d.m_logic), name(d.m_attack), name(d.m_along)), whole(d.m_leaves, d.m_enters, d.m_ends, d.m_goes_on), say(d.m_place), whole(d.m_node, d.m_way, d.m_phase, d.m_group);
        std::puts("");
        if (!thrower) return;
        std::printf("thrower"), whole(thrower->m_swarm.get() == &swarm), say(thrower->m_without), say(thrower->m_side);
        for (const auto& meets : {thrower->m_left_meets, thrower->m_right_meets}) whole(meets.m_own, meets.m_change);
        for (const auto& side : {thrower->m_left, thrower->m_right, thrower->m_dead}) std::printf(" %s %s", name(side.m_path), name(side.m_attack));
        std::printf(" %s", name(thrower->m_change)), say(swarm.place.place()), std::puts("");
    }
    void say_state() {
        CBillboardComponent& b = *pictures;
        PictureGroup* const all = picture_pool().group(b.m_pool_group);
        std::printf("swarm %d %zu", all != nullptr, b.m_groups.size());
        if (all) whole(all->m_held->m_object.m_on);
        whole(b.m_shown_before, sound_is_heard(b.m_loop)), say(b.m_least), say(b.m_most), say(b.m_bounds.m_center), say(b.m_bounds.m_radius), whole(swarm.is_going), std::puts("");
        for (const BillboardGroup& g : b.m_groups) {
            std::printf("group");
            whole(g.m_shown, g.m_index, g.m_entity == &swarm, g.m_turn), say(g.m_scale), say(g.m_place), say(g.m_shift), say_moves(g.m_moves);
            for (const PooledPicture* const each : g.m_pictures) whole(each - all->m_pictures.data());
            std::puts("");
        }
        if (all)
            for (const PooledPicture& p : all->m_pictures) {
                std::printf("picture");
                whole(p.m_carrier ? static_cast<const BillboardGroup*>(p.m_carrier) - b.m_groups.data() + 1 : 0, p.m_shown, p.m_turn, p.m_place_is_own), say(p.m_place);
                std::printf(" %s %s", p.m_next_strip ? p.m_next_strip->m_name.c_str() : "-", p.m_strip ? p.m_strip->m_name.c_str() : "-");
                say(p.m_strip_time), say(p.m_size), say_moves(p.m_moves);
                for (const float each : p.m_color_now) say(each);
                say(p.m_drawn->m_at);
                whole(p.m_drawn->m_column, p.m_drawn->m_row, uint8_t(p.m_drawn->m_across), uint8_t(p.m_drawn->m_up), p.m_drawn->m_turn);
                std::puts("");
            }
        for (const ColliderRow& row : colliders->m_rows) {
            std::printf("collider %d", row.m_collider->m8A), say(Vector3{row.m_collider->m_place.rows[0][3], row.m_collider->m_place.rows[1][3], row.m_collider->m_place.rows[2][3]});
            const auto& circle = static_cast<const CircleShape&>(*row.m_collider->m_shape);
            say(circle.m_middle), say(circle.m_radius), std::puts("");
        }
        const CSwarmControllerComponent& c = *controller;
        for (size_t i = 0; i < c.m_groups.size(); ++i) {
            const auto& g = c.m_groups[i];
            std::printf("lives"), whole(g.m_waits, g.m_stays, g.m_left), say(g.m_speed);
            for (const float each : g.m_lives) say(each);
            if (flock && i < flock->m_ways.size()) say(flock->m_ways[i]);
            std::puts("");
        }
        std::printf("controller"), whole(c.m_groups_left), say(c.m_creatures_per_drop), say(c.m_until_drop), whole(c.m_last_kinds);
        if (flock) {
            const Controller& f = *flock;
            say(f.m_home), say(f.m_target), say(f.m_seconds), whole(f.m_next), say(f.m_until_next), say(f.m_target_way), whole(f.m_goes), std::printf(" %s", f.m_attack_along ? f.m_attack_along->name.c_str() : "-");
        }
        std::puts("");
        if (bees) say_bees();
        std::printf("drew %x\n", static_cast<uint32_t>(crt::random()));
    }
};

}  // namespace

// In place of the game's: one without a texture, in no pass; the effects' pool; the player of sounds; how drops fly.
HeldBillboards::~HeldBillboards() = default;
HeldBillboards* msr::game::hold_billboards(const StringId& texture, int32_t pass) {
    std::printf("holds %s %d\n", texture.c_str(), pass == kPassWorld);
    auto* const held = new HeldBillboards;
    held->m_object.m_item->make_material();
    return held;
}

bool msr::game::is_on_screen(const Vector3& at) { return at.x >= seen_from; }

namespace msr::game {

EffectPool::~EffectPool() = default;
SharedEffects::~SharedEffects() = default;
void SharedEffects::make_ahead(const StringId&, uint32_t, bool) {}
void SharedEffects::drop(const StringId&) {}
void SharedEffects::step() {}
void SharedEffects::end_all() {}
HeldEffect* SharedEffects::fire(const StringId& name, const Vector3& at, const Vector3& angles, float speed, const Vector3& scale) {
    std::printf("effect %s", name.c_str()), say(at), say(angles), say(speed), say(scale), std::puts("");
    return nullptr;
}
HeldEffect* SharedEffects::take(const StringId&, bool, EffectKind) { return nullptr; }
HeldEffect* SharedEffects::make_cover(const StringId&, bool) { return nullptr; }
HeldEffect* SharedEffects::hurt_cover() { return nullptr; }
HeldEffect* SharedEffects::struck_cover() { return nullptr; }
HeldEffect* SharedEffects::loss_cover(bool) { return nullptr; }
void SharedEffects::let_fly(HeldEffect*) {}
void SharedEffects::give_back(HeldEffect*) {}
void SharedEffects::begin(HeldEffect*) {}
void tint(HeldEffect*, const float (&)[4]) {}
SharedEffects& shared_effects() {
    static SharedEffects effects;
    return effects;
}
void end_shared_effects() {}

sound::SoundPlayer* g_sounds = nullptr;
void (*on_sound_asked)(const sound::Effect&, const Vector3*, float, float) = nullptr;
sound::SoundId begin_sound(const sound::Effect& a) {
    static uint32_t last = 0;
    std::printf("begins %s %s %d %d", a.file.c_str(), a.limited_as.c_str(), int(a.group), a.repeats), say(a.volume), say(a.pitch), say(a.fade_in), std::puts("");
    heard = true;
    return ++last;
}
sound::SoundId begin_sound_at(const sound::Effect& a, const Vector3& at, float near, float far) {
    std::printf("once %s %s %d %d", a.file.c_str(), a.limited_as.c_str(), int(a.group), a.repeats), say(a.volume), say(near), say(far), say(a.pitch), say(a.fade_in), say(at), std::puts("");
    return 0;
}
bool sound_is_heard(sound::SoundId sound) { return sound != 0 && heard; }
const sound::SoundPlayer::Sound* look_at_sound(sound::SoundId) { return nullptr; }
uint32_t sounds_heard_of(const StringId&) { return 0; }
void stop_sound(sound::SoundId) { std::puts("stops"), heard = false; }
void fade_sound_out(sound::SoundId, float seconds, float after) { std::printf("fades"), say(seconds), say(after), std::puts(""), heard = false; }
void set_sound_pitch(sound::SoundId, float) {}
void set_pitch_of_sounds(float) {}
void keep_sound_pitch(sound::SoundId) {}
void set_sound_loudness(sound::SoundId, float volume) { std::printf("loudness"), say(volume), std::puts(""); }
void place_sound(sound::SoundId, const Vector3&) {}
void silence_effects() {}
void end_muffling() {}
Vector3 sound_ear() { return {0, 0, 0}; }
void place_sound_ear(const Vector3&, const Vector3&) {}
void load_sound(const StringId&) {}
void unload_sound(const StringId&) {}

void fly_out(const DropAsked&) {}
void fly_out_from(const DropAsked&, const Vector3& place, const Vector3&) {
    std::printf("falls"), say(place), std::puts("");
    crt::seed_random(7);                             // what the drops draw isn't of this test
}
void leave_dna(const CEntity&, const StringId&, const Vector3&) {}

}  // namespace msr::game

int main(int count, char**) {
    of_bees = count > 1;
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    Scenario level(game_entities(), StringId("a"), StringId("b"));
    game_entities().m_scenario = &level;
    World* now = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto three = [&real] { const float x = real(), y = real(), z = real(); return Vector3{x, y, z}; };
        const auto data = [&words] {
            std::string text;
            words >> text;
            std::vector<uint8_t> out;
            for (size_t i = 0; i + 1 < text.size(); i += 2) out.push_back(uint8_t(std::stoul(text.substr(i, 2), nullptr, 16)));
            return out;
        };
        if (what == "new") {
            now = new World;                         // the last one stays: handles point to it
            heard = false;
            if (of_bees) game_entities().m_player = EntityHandle(&now->samus);
            const uint32_t seed = next();
            CCharClassBillboardComponent& b = now->of_pictures;
            const auto of_pictures = data();
            data::FileReader file({of_pictures.data(), of_pictures.size()});
            b.read_settings(file);
            b.m_groups = int32_t(next()), b.m_group_radius = real(), b.m_least = int32_t(next()), b.m_most = int32_t(next()), b.m_radius = real(), b.m_columns = int32_t(next()), b.m_rows = int32_t(next());
            b.m_color = three(), b.m_any_brightness = real(), b.m_any_color = three(), b.m_alpha = real(), b.m_any_alpha = real();
            b.m_movement_factor = real(), b.m_group_movement_factor = real(), b.m_turned = next(), b.m_many = real(), b.m_loop_near = real(), b.m_loop_far = real(), b.m_impacts = int32_t(next()), b.m_impact_near = real(),
            b.m_impact_far = real();
            for (StringId* const each : {&b.m_texture, &b.m_strip, &b.m_movement, &b.m_group_movement, &b.m_loop_of_many, &b.m_loop_of_few, &b.m_impact}) {
                std::string text;
                words >> text;
                *each = StringId(text == "-" ? "" : text.c_str());
            }
            CCharClassSwarmControllerComponent& c = now->of_controller;
            const auto of_controller = data();
            data::FileReader lists({of_controller.data(), of_controller.size()});
            c.read_settings(lists);
            c.m_life = real(), c.m_drops = int32_t(next()), now->of_flock.m_reach = real();
            CTunableSwarmDamage& numbers = CTunableSwarmDamage::s_tunable;
            for (float* const each : {&numbers.lightning_armor_impact_radius, &numbers.missile_collider_radius, &numbers.missile_splash_damage_radius, &numbers.super_missile_splash_damage_radius, &numbers.charged_impact_extra_radius})
                *each = real();
            const auto mode = CFlockingSwarmControllerComponent::Mode(next());
            if (now->flock) now->flock->m_mode = mode;
            now->swarm.place.put_at(three()), now->swarm.drift_factor = real();
            crt::seed_random(seed);
            std::puts("."), std::fflush(stdout);
            continue;
        }
        World& w = *now;
        CBillboardComponent& b = *w.pictures;
        if (what == "path") {                        // one of the level's, and for what
            std::string name;
            words >> name;
            const uint32_t kind = next();
            LevelPath path;
            path.name = StringId(name.c_str());
            const uint32_t lines = next();
            for (uint32_t i = 0; i < lines; ++i) {
                path.lines.emplace_back();
                const uint32_t count = next();
                for (uint32_t each = 0; each < count; ++each) path.lines.back().push_back(three());
            }
            level.m_paths.push_back(std::move(path));
            if (kind == 0) w.controller->set_idle_path(name.c_str());
            if (kind == 1) w.controller->set_logic_path(name.c_str());
            if (kind == 2) w.controller->set_attack_path(name.c_str());
            if (kind == 3) w.flock->add_shape_path(level.m_shapes.back().name.c_str(), name.c_str());
            std::puts("."), std::fflush(stdout);
            continue;
        } else if (what == "shape") {                // for the next path of an attack
            std::string name;
            words >> name;
            const uint32_t kind = next(), count = next(), closed = next();
            std::unique_ptr<Shape> shape;
            if (kind == 1) shape = std::make_unique<CircleShape>();
            if (kind == 2) {
                auto polygons = std::make_unique<PolygonsShape>();
                for (uint32_t i = 0; i < count; ++i) {
                    Polygon one;
                    one.m_closed = closed;
                    for (uint32_t each = next(); each != 0; --each) one.m_corners.append({{real(), real()}, 1});
                    polygons->m_polygons.append(one);
                }
                shape = std::move(polygons);
            }
            level.m_shapes.push_back({StringId(name.c_str()), std::move(shape)});
            std::puts("."), std::fflush(stdout);
            continue;
        } else if (what == "flocks") {
            CCharClassFlockingSwarmControllerComponent& its = w.of_flock;
            its.m_speed = real(), its.m_turns = CCharClassFlockingSwarmControllerComponent::Turns(next());
            for (float* const each : {&its.m_turn_speed, &its.m_cohesion, &its.m_separation, &its.m_separation_factor, &its.m_to_target, &its.m_containment}) *each = real();
            its.m_sharp_turns = next(), w.flock->flocks = true;
            std::puts("."), std::fflush(stdout);
            continue;
        } else if (what == "bees") {
            CCharClassBeeSwarmControllerComponent& its = w.of_swarm_of_bees;
            its.m_speed = real(), its.m_attack_offset = real();
            for (float* const each : {&its.m_joined_within, &its.m_attack_way, &its.m_attacks_within, &its.m_dives, &its.m_between_attacks, &its.m_apart, &its.m_apart_attacking, &its.m_joins_within, &its.m_rises}) *each = real();
            its.m_most_attacking = int32_t(next()), its.m_prepares_for = real(), its.m_attack_speed = real(), its.m_attack_color = three(), its.m_attack_alpha = real(), its.m_color_comes_in = real(), its.m_color_goes_in = real();
            its.m_first_attack_sound = int32_t(next()), its.m_last_attack_sound = int32_t(next());
            const uint32_t which = next();
            its.m_attack_sound = StringId(which & 1 ? "dives_" : ""), its.m_prepares_sound = StringId(which & 2 ? "rises.wav" : "");
            std::puts("."), std::fflush(stdout);
            continue;
        } else if (what == "point") {                // that made it, and with 1 the last shape is where they fight
            EntityTable& all = game_entities().m_stepped;
            if (all.has(w.maker.name)) all.remove(w.maker.name);
            all.add(w.maker.name, &w.maker);
            const uint32_t fights = next();
            w.swarm.made_by = StringId("its point"), w.maker.place.put_at(three());
            if (fights) w.point->m_area = std::make_unique<Collider>(), w.point->m_area->m_shape = std::move(level.m_shapes.back().shape), level.m_shapes.pop_back();
            std::puts("."), std::fflush(stdout);
            continue;
        } else if (what == "thrower") {              // a plant that is to let the swarm out
            w.thrower = new Thrower;
            CCharClassBlobThrowerAIComponent& its = w.of_thrower;
            w.plant.place.put_at(three()), its.m_between_swarms = real(), its.m_comes_far = real(), its.m_left = three(), its.m_right = three();
            w.thrower->m_its_own = &its, w.thrower->entity = &w.plant, w.plant.ways[size_t(Way::kLife)] = &w.of_plant;
            std::puts("."), std::fflush(stdout);
            continue;
        } else if (what == "tells") {
            std::string side, path, attack;
            words >> side >> path >> attack;
            if (side == "left") w.thrower->add_left_paths(path.c_str(), attack.c_str());
            if (side == "right") w.thrower->add_right_paths(path.c_str(), attack.c_str());
            if (side == "change") w.thrower->add_change_path(path.c_str());
            if (side == "dead") {
                MemoryStream given;
                for (const std::string* const each : {&path, &attack}) given.write(each->c_str(), uint32_t(each->size() + 1));
                given.move_to(0);
                w.thrower->add_dead_paths(given);
            }
        } else if (what == "stands") {               // she
            w.samus.place.put_at(three());
        } else if (what == "lets") {
            const Vector3 place = w.thrower->swarm_place();
            w.swarm.place.put_at(place);
            w.thrower->let_out(w.swarm, place);
        } else if (what == "thinks") {
            w.thrower->step(real());
        } else if (what == "dies") {
            w.thrower->died(Hit());
        } else if (what == "made") {
            b.pre_begin_play();
        } else if (what == "renew") {
            b.renew(), w.controller->renew();
        } else if (what == "on") {
            b.turned_on();
        } else if (what == "off") {
            b.turned_off();
        } else if (what == "away") {
            b.put_away();
        } else if (what == "begins") {
            w.colliders->prepare(), w.life->prepare(), w.attack->prepare(), w.controller->prepare(), w.controller->begin_play();
        } else if (what == "steps") {
            const uint32_t which = next();
            const float delta = real();
            game_entities().m_player = which & 1 ? EntityHandle(&w.samus) : EntityHandle();
            w.samus.place.put_at(three());
            if (which & 2) heard = false;            // it came to its end by itself
            if (w.flock) w.flock->speed = real(), w.flock->target = three();
            else seen_from = real();
            b.step(delta), w.controller->step(delta), w.colliders->step(delta);
        } else if (what == "hit" || what == "armor" || what == "blow") {
            Hit hit;
            hit.m_damage = real(), hit.m_kinds = next();
            const uint32_t group = next(), how = next();
            hit.m_contact.m_at = three(), hit.m_contact.m_toward = three(), hit.m_contact.m_says = next();
            const bool circle = next();
            const Vector2 least{real(), real()}, most{real(), real()};
            const float radius = real();
            if (circle) {
                auto shape = std::make_unique<CircleShape>();
                shape->m_radius = radius, w.hers.m_shape = std::move(shape);
            } else {
                w.hers.m_shape = std::make_unique<BoxShape>();
            }
            w.hers.m_bounds = {least, most}, w.hers.m_bounds_are_old = false;
            w.by.place.put_at(three()), w.by.place.take_angles(three());
            w.bomb.m_farthest = real();
            w.by.ways[size_t(Way::kMovement)] = how & 4 ? static_cast<CComponent*>(&w.bomb) : how & 8 ? &w.other : nullptr;
            hit.m_by = how & 1 ? &w.by : nullptr, hit.m_by_collider = how & 2 ? &w.hers : nullptr;
            Collider* const touched = group < w.colliders->m_rows.size() ? w.colliders->m_rows[group].m_collider.get() : &w.hers;
            if (what == "hit") {
                hit.m_touched = touched;
                const HitResult result = w.life->hit(hit);
                std::printf("answer %d", int(result)), say(hit.m_contact.m_at), whole(hit.m_contact.m_says), std::puts("");
            } else if (what == "armor") {
                hit.m_touched = &w.hers, hit.m_by_collider = touched;
                w.controller->meets_armor(w.by, hit);
            } else {
                Touch touch;
                touch.m_collider = Handle<Collider>(touched), touch.m_contact = hit.m_contact;
                w.controller->struck_by_blow(w.by, &w.hers, touch, how & 16);
            }
        } else if (what == "touches") {
            const uint32_t group = next();
            Hit hit;
            hit.m_damage = real(), w.of_attack.m_most_damage = real();
            if (const auto& rows = w.colliders->m_rows; group != 0xFF) hit.m_by_collider = group < rows.size() ? rows[group].m_collider.get() : &w.hers;
            std::printf("answer %d\n", int(w.attack->hurt(w.samus, hit, nullptr)));
        } else if (what == "through") {
            std::printf("through %d\n", int(w.life->lets_through(next(), nullptr)));
        } else if (what == "numbers") {
            const uint32_t which = next();
            const Collider* const its = which < w.colliders->m_rows.size() ? w.colliders->m_rows[which].m_collider.get() : &w.hers;
            std::printf("number %d left %d\n", number_of(*w.colliders, its), w.controller->left_in(int32_t(which) - 1));
        }
        w.say_state();
        std::puts("."), std::fflush(stdout);
    }
    std::_Exit(0);
}
