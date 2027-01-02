// A glowfly's AI, on the requests of tests/world/glowfly.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/behavior/behaviors.h"
#include "game/behavior/glowfly_behaviors.h"
#include "game/behavior/path_behaviors.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/screen_point.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/shared_effects.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/resource/resource_manager.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/attack_component.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/glowfly_ai.h"
#include "game/world/glowfly_parts.h"
#include "game/world/level_shapes.h"
#include "game/world/model_joint.h"
#include "game/world/player_movement.h"
#include "game/world/shock_wave.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
std::set<std::string> tags;
std::string playing;
bool on_screen_now = false;

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
};
struct Hers : CPlayerMovement {
    Vector3 drop_from(const Vector3& from, float, bool*, Touch*) override { return from; }
    void let_run(bool) override {}
    void landed() override {}
};
struct Moves : CGlowflyMovementComponent {
    using CGlowflyMovementComponent::walking_action;
    bool turn_round(bool only_after) override { return std::printf("turns round %d\n", only_after), true; }
};
struct Life : CEnemyLifeComponent {
    void die(bool with_action, bool by_player) override { std::printf("dies %d %d\n", with_action, by_player); }
};
struct Creature {                                    // the settings belong to it
    CCharClassGlowflyAIComponent settings;
    CCharClassGlowflyMovementComponent moves_so;
    CGlowflyPuzzleAIComponent ai;
    Moves moves;
    CGlowflyFrozenComponent frozen;
    Life life;
};

// What the light of its burst is told.
struct Light : EffectObject {
    Light() { m_on = m_shown = false; }
    void set_angles(const Vector3&) override {}
    void set_scale(const Vector3& scale) override { size = scale; }
    void show_file(resource::Resource*) override {}
    DrawnItem* item() override { return nullptr; }
    bool is_model() const override { return true; }
    Vector3 size{1, 1, 1};
};

// The file of a wave, which is that part alone.
struct Actors : file::Storage {
    static std::vector<uint8_t> made(const std::string& path) {
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        const auto text = [&to](const std::string& what) { to.write(what.c_str(), uint32_t(what.size() + 1)); };
        text("MSAD123"), text(path), text("");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text("Enemies"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        text("SHOCKWAVE"), text("CShockWaveComponent");
        put(int32_t{0}), put(0.0f), put(int32_t{0});
        put(int32_t{0});
        put(int32_t{0});                             // no actions
        std::vector<uint8_t> data(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override { return *out = made(path), file::Status::Ok; }
    file::Status size(const std::string& path, uint64_t* out) override { return *out = made(path).size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

// The requests of tests/world/glowfly_burst.py.
class Burst {
 public:
    Burst() {
        lua::g_state = lua::new_state();             // what is made collects its garbage
        files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &storage))->open();
        (new ActorClasses(files))->load(StringId("shockwave"), "memory:wave");
        pool.m_effects.push_back(new HeldEffect(std::make_unique<Light>(), HeldEffect::kModel | kNoPass));
        pool.m_effects[0]->m_file = &file;
        entity.on = true, entity.waits_for_group = false;
        life.m_state = CLifeComponent::State::kDead;  // its touch is no matter here
        for (CComponent* const each : {static_cast<CComponent*>(&life), static_cast<CComponent*>(&other)}) each->entity = &entity;
    }
    void run(Words& words) {
        const std::string what = words.text();
        CGlowflyPuzzleAIComponent ai;
        if (what == "settings" || what == "burst") radius = words.real();
        settings.m_burst_radius = radius;
        ai.take_settings(&settings, false);
        ai.entity = &entity, entity.ways = {};
        if (what == "settings") {
            std::printf("grows %x attacks %u %d its %d 1\n", bits(ai.m_light_grows), ai.m_attacks.size(), ai.m_attacks[0] == &ai.m_explode, ai.m_explode.m_its == &settings.m_explode);
        } else if (what == "burst") {
            const uint32_t how = words.next();
            const float damage = words.real();
            entity.drift_factor = words.real();
            entity.place.put_at(words.vector());
            const Vector3 bomb = words.vector();
            CTunableCharClassAttackComponent::s_tunable.ridley_tail_pricks_advanced_shockwave = damage;
            settings.m_damage = String(how & 8 ? kDamage : "");
            bomb_at = how & 2 && how & 4 ? &bomb : nullptr;
            ai.m_light_size = 9, ai.m_light_left = 9;
            draw(how & 1);
            ai.burst();
            for (CEntity* const made : game_entities().m_waiting) {
                const ShockWave& so = static_cast<const CShockWaveComponent&>(*made->part(StringId("SHOCKWAVE"))).m_so;
                std::printf("wave '%s' %x all %d side %x at %x %x %x %d %x %x %x %x %x effect '%s' %x %x %x %x from %d aeion %d off %d\n", so.m_actor.c_str(), bits(so.m_hit.m_damage), so.m_reaches_all, so.m_side, bits(so.m_at.x),
                            bits(so.m_at.y), bits(so.m_at.z), so.m_on_floor, bits(so.m_most), bits(so.m_wide), bits(so.m_tilt), bits(so.m_seconds), bits(so.m_stays), so.m_effect.c_str(), bits(so.m_speed), bits(so.m_goes),
                            bits(so.m_right), bits(so.m_left), so.m_from.get() != nullptr, so.m_aeion.has_value(), so.m_disables_for.has_value());
            }
            game_entities().m_waiting.clear();
            std::printf("bursts %d ", ai.m_bursts);
            if (how & 1) say(ai);
            else std::printf("%d\n", ai.m_light != nullptr);
            bomb_at = nullptr;
        } else if (what == "light") {
            const uint32_t how = words.next();
            ai.m_light_size = words.real(), ai.m_light_grows = words.real(), ai.m_light_left = words.real();
            entity.ways[size_t(Way::kLife)] = &life;
            if (how & 2) entity.ways[size_t(Way::kFX)] = &other;
            draw(how & 1);
            HeldEffect* const light = shared_effects().take(kLight);
            if (light) light->set_place({1000, 1000, 1000}), light->set_on(true), light->set_shown(true), light->m_object.set_scale({1, 1, 1}), light->m_object.m_with_scene = true, light->m_object.m_least_speed = 0;
            ai.m_light = light;
            ai.step(words.real());
            if (light && !(pool.m_taken & 1)) std::puts("given back 1");
            say(ai);
        } else if (what == "away") {
            draw(words.next());
            ai.m_light = shared_effects().take(kLight);
            const bool had = ai.m_light;
            ai.put_away();
            if (had && !(pool.m_taken & 1)) std::puts("given back 1");
            std::printf("light %d\n", ai.m_light != nullptr);
        } else if (what == "begin") {
            const uint32_t how = words.next();
            CEntity holes[2];
            for (int i = 0; i < 2; ++i) {
                const uint32_t hole = how >> 4 * i;
                const StringId name(i ? "sBurrowName_B" : "sBurrowName");
                if (hole & 1 && hole & 2) ai.m_values.set(CAIComponent::section(), name, String(i ? "hole1" : "hole0"));
                else if (hole & 1) ai.m_values.set(CAIComponent::section(), name, 1.0f);
                holes[i].name = StringId(i ? "hole1" : "hole0");
                holes[i].place.put_at(words.vector());
                if (hole & 4) game_entities().m_waiting.push_back(&holes[i]);
            }
            ai.begin_play();
            std::printf("begins %x %x at %x %x %x second %d", bits(ai.m_light_size), bits(ai.m_light_left), bits(ai.m_hole.x), bits(ai.m_hole.y), bits(ai.m_hole.z), ai.m_has_second);
            if (ai.m_has_second) std::printf(" at %x %x %x", bits(ai.m_second_hole.x), bits(ai.m_second_hole.y), bits(ai.m_second_hole.z));
            std::puts("");
            game_entities().m_waiting.clear();
        }
        g_shader_list = nullptr, g_frame_drawing = nullptr;
    }
    static inline const Vector3* bomb_at = nullptr;

 private:
    static constexpr const char* kDamage = "fDamageRidleyTailPricksAdvancedShockwave";
    static inline const StringId kLight{"actors/characters/glowfly/fx/powerarea.bcmdl"};

    void draw(bool light) {                          // without drawing there is none
        static uint64_t room[2][0x200];
        g_shader_list = light ? reinterpret_cast<ShaderList*>(room[0]) : nullptr;
        g_frame_drawing = light ? reinterpret_cast<FrameDrawing*>(room[1]) : nullptr;
        pool.m_taken = ~1u;
    }
    void say(const CGlowflyAIComponent& ai) {
        HeldEffect& held = *pool.m_effects[0];
        const auto& its = static_cast<const Light&>(held.m_object);
        std::printf("light %d %x %x", ai.m_light != nullptr, bits(ai.m_light_size), bits(ai.m_light_left));
        if (!g_shader_list) return void(std::puts(""));
        const Vector3 at = its.m_place.place();
        std::printf(" at %x %x %x size %x %x %x on %d %d by %d %x\n", bits(at.x), bits(at.y), bits(at.z), bits(its.size.x), bits(its.size.y), bits(its.size.z), its.m_on, its.m_shown, its.m_with_scene, bits(its.m_least_speed));
    }

    resource::Resource file{nullptr, kLight};
    Actors storage;
    file::Registry files;
    EffectPool& pool = *(shared_effects().m_pools[kLight.hash()] = std::make_unique<EffectPool>());
    CCharClassGlowflyAIComponent settings;
    float radius = 0;
    CEntity entity;
    Life life;
    CCollisionComponent other;
};

void say_settings(const CCharClassGlowflyExplodeAttack& its) {
    std::printf("'%s' '%s' %d %d %d %d %d\nnumbers", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_sight));
    for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance, its.m_most_distance,
                             its.m_bursts_within, its.m_unseen_most, its.m_unreached_most, its.m_seen_first})
        std::printf(" %x", bits(each));
    const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
    std::printf("\npreset %u", its.m_presets.size());
    for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far}) std::printf(" %x", bits(each));
    std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
}

}  // namespace

// In place of the game's, which would need a model's file.
bool msr::game::place_of_joint(const CEntity&, const StringId& name, Vector3* out) { return Burst::bomb_at && name == StringId("C01_Bomb_Ch") && (*out = *Burst::bomb_at, true); }
const StringId* msr::game::second_joint(const CEntity&) { return nullptr; }
// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity& entity, const char* tag) { return entity.way(Way::kAnimation) && tags.contains(tag); }
bool msr::game::start_action(const CEntity& entity, const char* name, uint32_t flags, int32_t frame) { return entity.way(Way::kAnimation) && (std::printf("plays %s %x %d\n", name, flags, frame), true); }
bool msr::game::has_action(const CEntity&, const char* name) { return tags.contains(std::string("Has_") + name); }
bool msr::game::plays_action(const CEntity& entity, const char* name) { return entity.way(Way::kAnimation) && playing == name; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }
bool msr::game::is_on_screen(const Vector3&) { return on_screen_now; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    CEntity entity, hers;
    CAnimationComponent animation;
    CCollisionComponent colliders;
    colliders.entity = &entity;
    Collider& bomb = *(colliders.m_rows.emplace_back().m_collider = std::make_unique<Collider>());
    Collider hittable;
    for (Collider* const each : {&bomb, &hittable}) {
        auto box = std::make_unique<BoxShape>();
        box->m_least = {-10, -10}, box->m_most = {10, 10};
        each->m_shape = std::move(box);
    }
    Hers her_moves;
    const Handle<Collider> floor(new Collider);
    Collider usual;
    usual.m_shape = std::make_unique<BoxShape>();
    LevelShapes level;                               // nothing in it is in the way
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "of_burst") {
            static Burst burst;
            burst.run(words);
            std::puts("."), std::fflush(stdout);
            continue;
        }
        CGlowflyPuzzleAIComponent* const ai = now ? &now->ai : nullptr;
        if (what == "new") {
            entity.ways = {}, hers.ways = {};
            now = std::make_unique<Creature>();
            CCharClassGlowflyAIComponent& its = now->settings;
            its.m_bursts_within = words.real(), its.m_unseen_most = words.real(), its.m_unreached_most = words.real(), its.m_seen_first = words.real();
            its.add_attacks();
            now->ai.take_settings(&its, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->frozen), static_cast<CComponent*>(&now->life)}) each->entity = &entity;
            now->ai.m_explode.m_entity = &entity;
            now->ai.m_keeps_path = true;             // it is given one, and doesn't look for it
            now->moves_so.walking_front = StringId("walk"), now->moves_so.walking_relax = StringId("relax");
            now->moves.its = &now->moves_so;
            say_settings(its.m_explode);
        } else if (what == "around") {
            const uint32_t how = words.next();
            now->frozen.m_state = CFrozenComponent::State(words.next());
            const Vector3 here = words.vector(), there = words.vector(), angles = words.vector();
            now->moves.kept_touch.m_contact.m_at = words.vector(), her_moves.kept_touch.m_contact.m_at = words.vector();
            now->moves.speed.y = words.real();
            ai->m_on_screen_for = words.real();
            playing = words.text();
            tags.clear();
            std::istringstream each_of(words.text());
            for (std::string tag; std::getline(each_of, tag, ',');) tags.insert(tag);
            entity.place.put_at(here), hers.place.put_at(there), entity.place.take_angles(angles);
            entity.ways = {}, hers.ways = {};
            const auto give = [&entity](Way way, CComponent& part) { entity.ways[size_t(way)] = &part; };
            give(Way::kAI, *ai), give(Way::kFrozen, now->frozen), give(Way::kMovement, now->moves), give(Way::kEnemyMovement, now->moves), give(Way::kLife, now->life), give(Way::kEnemyLife, now->life);
            if (how & 1) give(Way::kAnimation, animation);
            if (how & 2) hers.ways[size_t(Way::kMovement)] = hers.ways[size_t(Way::kPlayerMovement)] = &her_moves, her_moves.entity = &hers;
            game_entities().m_player = EntityHandle(&hers);
            g_level_shapes = how & 4 ? &level : nullptr;
            on_screen_now = how & 8;
            now->moves.kept_touch.m_collider = how & 16 ? floor : Handle<Collider>();
            her_moves.kept_touch.m_collider = how & 32 ? floor : Handle<Collider>();
            ai->m_reached = how & 64;
            now->moves_so.along_ground = true;
            now->moves.m_usual = &usual;
        } else if (what == "path") {
            GroundPath& path = ai->m_path;
            path.clear();
            path.m_closed = words.next();
            for (uint32_t left = words.next(); left--;) {
                const float x = words.real(), y = words.real();
                path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
            for (uint32_t left = path.lines(); left--;) path.m_lengths.append(words.real());
        } else if (what == "goes") {
            GroundWalk& walk = now->moves.walk;
            walk.m_onward = words.next(), walk.m_goes_back = words.next(), walk.m_line = int32_t(words.next());
            walk.m_at.x = words.real(), walk.m_at.y = words.real(), walk.m_gone = words.real();
        } else if (what == "holes") {
            ai->m_has_second = words.next(), ai->m_hole = words.vector(), ai->m_second_hole = words.vector();
            ai->find_path_along_ground();
            std::printf("knows %d", ai->m_knows_hole);
            if (ai->m_knows_hole) std::printf(" line %d along %x", ai->m_hole_line, bits(ai->m_hole_along));
            std::puts("");
        } else if (what == "touch") {                // where "around" had it stand
            const uint32_t how = words.next();
            const float delta = words.real();
            ai->m_light_left = words.real(), ai->m_light_grows = 3, ai->m_light_size = 0, ai->m_light = nullptr;
            now->life.m_state = CLifeComponent::State(words.next());
            const std::set<std::string> others = std::exchange(tags, {});
            std::string tag;
            words.line >> tag;
            std::ranges::replace(tag, '_', ' ');
            tags.insert(tag);
            CComponent* const its_actions = std::exchange(entity.ways[size_t(Way::kAnimation)], how & 16 ? &animation : nullptr);
            entity.ways[size_t(Way::kCollision)] = &colliders;
            entity.ways[size_t(Way::kLife)] = how & 4 ? &now->life : nullptr;
            colliders.m_rows[0].m_name = StringId(how & 2 ? "ExplodeContact" : "other");
            her_moves.entity = &hers, hers.ways[size_t(Way::kPlayerMovement)] = &her_moves;
            her_moves.m_hittable = how & 1 ? &hittable : nullptr;
            const Vector3 here = entity.place.place();
            hittable.m_place.rows[0][3] = here.x + (how & 8 ? 0 : 1000.0f), hittable.m_place.rows[1][3] = here.y;
            entity.seconds_left = -1, ai->m_ignored = false, ai->m_ignored_for_time = true;
            ai->step(delta);
            std::printf("light %x left %x ignored %d %d\n", bits(ai->m_light_left), bits(entity.seconds_left), ai->m_ignored, ai->m_ignored_for_time);
            tags = others, entity.ways[size_t(Way::kAnimation)] = its_actions;
            ai->m_light_left = -1, ai->m_ignored = ai->m_ignored_for_time = false, her_moves.m_hittable = nullptr;
            now->life.m_state = CLifeComponent::State::kNew, entity.ways[size_t(Way::kLife)] = &now->life;
        } else if (what == "past") {
            CGlowflyShouldEnterBurrowCondition asks;
            asks.m_entity = &entity;
            std::printf("past %d\n", asks.holds());
        } else if (what == "begins" || what == "step" || what == "stepped" || what == "ends") {
            CGlowflyExplodeAttack& its = ai->m_explode;
            if (what == "begins") its.begins();
            if (what == "step") {
                const float delta = words.real();
                now->moves_so.along_ground = words.next();
                its.step(delta);
                now->moves_so.along_ground = true;
            }
            if (what == "stepped") its.stepped(StepListener::How(words.next()));
            if (what == "ends") its.ends();
            std::printf("turns %d for %x %x listens %d\n", its.m_turns, bits(its.m_unseen_for), bits(its.m_unreached_for), its.m_moves.get() != nullptr);
        } else if (what == "may") {
            CCharClassGlowflyExplodeAttack none;
            none.m_seen_first = now->settings.m_seen_first;
            CGlowflyExplodeAttack& its = ai->m_explode;
            its.m_its = its.m_its_own = &none;
            std::printf("may %d\n", its.may_be_chosen({.m_own = &entity, .m_done = &ai->m_done}, 0));
            its.m_its = its.m_its_own = &now->settings.m_explode;
        } else if (what == "event") {
            NamedValues none;
            ai->m_was_bursting = words.next(), ai->m_burst_frame = int32_t(words.next());
            ai->happened(int16_t(words.next()), &none);
            std::printf("was bursting %d\n", ai->m_was_bursting);
        } else if (what == "pushed") {
            ai->m_was_bursting = false;
            ai->push_begins(hers);
            std::printf("was bursting %d\n", ai->m_was_bursting);
        } else if (what == "ground") {
            now->moves.was_in_air = words.next();
            now->life.m_state = words.next() ? CLifeComponent::State::kDead : CLifeComponent::State::kNew;
            ai->m_keeps_path = ai->m49 = ai->m_path_is_old = false;
            ai->on_ground_again();
            std::printf("keeps %d %d %d\n", ai->m_keeps_path, ai->m49, ai->m_path_is_old);
            ai->m_keeps_path = true;
        } else if (what == "struck") {
            now->life.m_died_specially = false;
            const int how = int(now->settings.struck(entity));
            std::printf("struck %d %d\n", how, now->life.m_died_specially);
        } else if (what == "freezes") {
            ai->m_bursts = words.next();
            Hit hit;
            std::printf("hit %d\n", now->frozen.hit(hit) == HitResult::kCannotBeHurt);
        } else if (what == "walks") {
            ai->m_values.set(CAIComponent::section(), StringId("bPlatform"), words.next() != 0);
            now->moves.how_much = words.next() ? 1.0f : 0.0f;
            now->moves.way = now->moves.look = {1, 0, 0};
            std::printf("walks '%s'\n", now->moves.walking_action().name.c_str());
        } else if (what == "in_path") {
            const StringId name("vPlace");
            CDistanceInPathCondition asks;
            asks.m_entity = &entity, asks.m_place = name;
            ai->m_values.set(CAIComponent::section(), name, words.vector());
            asks.m_within = words.real(), asks.m_with_rest = words.next();
            std::printf("in path %d\n", asks.holds());
        } else if (what == "sees") {
            CIsTargetInLOSCondition asks;
            asks.m_entity = &entity, asks.m_sight = Sight::kPosition;
            std::printf("sees %d\n", asks.holds());
        } else if (what == "impact") {
            CSetAnimationForImpact does;
            does.m_entity = &entity, does.m_front = StringId("front"), does.m_back = StringId("back");
            now->life.m_hit_toward = words.vector(), now->moves.look = words.vector();
            does.begin();
            std::printf("impact %d\n", int(does.run(0)));
        }
        if (ai && ai->m_bursts) std::puts("bursts");
        if (ai) ai->m_bursts = false;
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
