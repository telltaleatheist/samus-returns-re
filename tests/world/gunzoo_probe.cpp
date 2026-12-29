// The gunzoos, on the requests of tests/world/gunzoo.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "effects_noted.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/screen_point.h"
#include "game/graphics/skeleton.h"
#include "game/lua/script_garbage.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_path_following.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/gunzoo.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/player_movement.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"

extern "C" {
#include "lauxlib.h"
#include "lua.h"
}

using namespace msr;
using namespace msr::game;

// A player of sounds with one that is heard or not, without a file.
struct msr::sound::SoundPlayerLook {
    static void hears(SoundPlayer& in, SoundId id, bool yes) {
        SoundPlayer::Handle& handle = in.m_handles[0];
        handle.used = yes, handle.sound = &in.m_pool[0], handle.id = id;
        in.m_pool[0].used = yes, in.m_pool[0].pitch = -1;
    }
};

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(std::initializer_list<float> numbers) { for (const float each : numbers) std::printf(" %x", bits(each)); }
void say(const Vector3& at) { say({at.x, at.y, at.z}); }
sound::SoundPlayer* player = nullptr;
Vector2 corner{0, 0};
bool goes_on = false, jumps = false;

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
};

struct Sounds : EntitySounds {
    uint32_t play(const SoundAsked& a) override {
        std::printf("sound %s %x %x %x %x %x %d %d\n", a.sound.c_str(), bits(a.volume), bits(a.nearest), bits(a.farthest), bits(a.pitch), bits(a.fade_in), a.loops, a.stops_with_action);
        return sound::SoundPlayerLook::hears(*player, 7, true), 7;
    }
    void stop(const StringId& file, float, float) override { std::printf("stops all %s\n", file.c_str()); }
    void stop_later(uint32_t, float fade_out, float seconds) override {
        std::printf("stops %x %x\n", bits(fade_out), bits(seconds));
        sound::SoundPlayerLook::hears(*player, 0, false);
    }
};
struct Life : CLifeComponent {
    HitResult hit(Hit& hit) override {
        const Contact& at = hit.m_contact;
        std::printf("hurts %s %d %d '%s' %x %x %d %x", name, hit.m_by == by, hit.m_touched == box, hit.m_damage_name.c_str(), hit.m_kinds, hit.m_edge, hit.m_whatever, bits(hit.m_damage));
        say(at.m_at), say(at.m_toward), say(at.m_normal), say({at.m_share});
        std::printf(" %x\n", unsigned(at.m_says));
        return HitResult::kNothing;
    }
    const char* name = "";
    const CEntity* by = nullptr;
    const Collider* box = nullptr;
};
struct Hers : CPlayerMovement {
    Vector3 drop_from(const Vector3& from, float, bool*, Touch*) override { return from; }
    void let_run(bool) override {}
    void landed() override {}
    bool is_jumping() const override { return jumps; }
};

int says_name(lua_State* L) { return std::printf("hears %s\n", lua_tostring(L, lua_upvalueindex(1))), 0; }
void make_script() {
    lua_State* const L = lua::g_state;
    lua_newtable(L);
    lua_pushstring(L, "OnDirectionChanged"), lua_pushcclosure(L, says_name, 1), lua_setfield(L, -2, "OnDirectionChanged");
    lua_setglobal(L, "Gunzoo");
}

// The settings belong to it.
struct Creature {
    CCharClassGunzooAIComponent settings;
    CGunzooAIComponent ai;
    CGunzooMovement moves;
    CAINavigationComponent navigation;
};

}  // namespace

// In place of the game's, which would need the actions of a file, and a camera.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity& who, const char* name, uint32_t flags, int32_t frame) { return who.way(Way::kAnimation) && std::printf("plays %s %x %d\n", name, flags, frame); }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity& who, const char* name) { return who.way(Way::kAnimation) && goes_on && std::string(name) == "attackopen"; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }
bool msr::game::is_on_screen(const Vector3& at) {
    const int32_t x = crt::to_s32(at.x - corner.x), y = crt::to_s32(at.y - corner.y);
    return x >= 0 && x <= 400 && y >= 0 && y <= 240;
}

int main() {
    build_classes();
    crt::set_game_float_mode();
    CTunableCharClassAttackComponent::s_tunable.set_defaults();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate(), make_script();
    audio::Mixer mixer;
    sound::SoundPlayer heard(mixer);
    player = g_sounds = &heard;
    CEntity &entity = *new CEntity, &hers = *new CEntity, &plain = *new CEntity, &creature = *new CEntity;   // all of these stay to the end
    entity.on = true, entity.waits_for_group = false;
    Sounds& sounds = *new Sounds;
    Life &her_life = *new Life, &another = *new Life;
    her_life.name = "her", another.name = "another";
    Hers& her_moves = *new Hers;
    CAnimationComponent& animation = *new CAnimationComponent;
    CModelUpdaterComponent& model = *new CModelUpdaterComponent;
    CInterpolationComponent& seen = *new CInterpolationComponent;
    CScriptComponent& script = *new CScriptComponent;
    script.m_name = String("Gunzoo");
    CFXComponent& effects = *new CFXComponent;
    CCollisionComponent &own_part = *new CCollisionComponent, &her_part = *new CCollisionComponent, &plain_part = *new CCollisionComponent, &other_part = *new CCollisionComponent;
    CAIComponent& other_ai = *new CBehaviorTreeAIComponent;
    CComponent* const parts[] = {nullptr, nullptr, &own_part, &her_part, &plain_part, &other_part};
    own_part.entity = &entity, her_part.entity = &hers, plain_part.entity = &plain, other_part.entity = &creature;
    own_part.m_rows.emplace_back();
    own_part.m_rows[0].m_collider = std::make_unique<Collider>();
    Collider& box = *own_part.m_rows[0].m_collider;
    box.m8A = true, box.m_layers = 0x80;
    own_part.m_rows[0].m_goes_along = false;
    for (Life* const each : {&her_life, &another}) each->by = &entity, each->box = &box;
    hers.ways[size_t(Way::kLife)] = &her_life, hers.ways[size_t(Way::kPlayerMovement)] = &her_moves;
    plain.ways[size_t(Way::kLife)] = creature.ways[size_t(Way::kLife)] = &another;
    creature.ways[size_t(Way::kAI)] = &other_ai;
    plain.place.put_at({1, 2, 0});

    ModelObject& looks = *new ModelObject;
    auto* const bones = static_cast<Skeleton*>(::operator new(sizeof(Skeleton)));   // it can only be made of a model's file
    std::construct_at(&bones->m_joints, 1);
    bones->m_settled = true;
    looks.m_skeleton.reset(bones);
    HeldModel& held = *new HeldModel;
    held.m_object.m_item->m_drawn = &looks;
    model.m_held = &held;

    constexpr const char* kEffects[] = {"laserrailup", "laserendtop", "laserendbottom", "railcircles", "charge", "maxcharge", "laser"};
    HeldEffect* lights[7];
    for (CComponent* const each : {static_cast<CComponent*>(&sounds), static_cast<CComponent*>(&animation), static_cast<CComponent*>(&model), static_cast<CComponent*>(&effects), static_cast<CComponent*>(&seen),
                                   static_cast<CComponent*>(&script)})
        each->entity = &entity;

    Scenario& scenario = *new Scenario(game_entities(), StringId("a"), StringId("b"));
    std::unique_ptr<Creature> now;
    std::unique_ptr<LevelShapes> level;
    std::unique_ptr<Collider> round;

    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        CGunzooLaserAttack* laser = now ? &now->ai.m_laser : nullptr;
        if (now) now->navigation.m_has_order = false;
        if (what == "new") {
            entity.ways = {};
            entity.steps_always = false;
            now = std::make_unique<Creature>();
            effects.m_kept.clear();
            for (size_t i = 0; i < 7; ++i) {
                lights[i] = new HeldEffect(std::make_unique<EffectInPass>(), HeldEffect::kOfParticles);
                lights[i]->m_object.m_on = false, lights[i]->m_object.m_alpha = 0, lights[i]->m_object.m_fade_seconds = -1;
                effects.m_kept.push_back({.m_effect = lights[i], .m_name = StringId(kEffects[i])});
            }
            scenario.m_paths.clear(), scenario.m_paths.push_back({StringId("PATH"), {}});
            CCharClassGunzooAIComponent& s = now->settings;
            s.set_defaults();
            for (float* const each : {&s.m_prepares, &s.m_cools, &s.m_reach, &s.m_goes, &s.m_shoots, &s.m_until_shot, &s.m_until_turn}) *each = words.real();
            s.add_attacks();
            now->ai.take_settings(&s, false);
            now->ai.entity = now->moves.entity = now->navigation.entity = &entity;
            now->ai.m_preset_paths.append(List<String>()), now->ai.m_preset_paths.begin()[0].append(String("PATH"));
            now->moves.is_limited = false;
            now->navigation.pre_begin_play();
            laser = &now->ai.m_laser;
            laser->m_entity = &entity;
            const CCharClassGunzooLaserAttack& its = s.m_laser;
            std::printf("'%s' '%s' %d %d %d %d %d\nnumbers", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is));
            say({its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance, its.m_most_distance, its.m_hit.m_damage});
            std::printf(" %x", its.m_hit.m_kinds), say({its.m_prepares, its.m_cools, its.m_shoots, its.m_reach, its.m_goes, its.m_until_turn});
            std::printf(" %d\npreset", its.m_hit.m_whatever);
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            say({preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far});
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            std::printf("%u %u %d %d %d %d %d\n", its.m_presets.size(), now->ai.m_attacks.size(), now->ai.m_attacks.begin()[0] == laser, laser->m_its == &its, laser->m_its_own == &its, int(s.m_follows), s.m_sleeps_out_of_view);
        } else if (what == "around") {
            const uint32_t how = words.next(), thing = words.next();
            entity.ways = {};
            entity.ways[size_t(Way::kAI)] = how & 1 ? &now->ai : nullptr, entity.ways[size_t(Way::kAnimation)] = how & 2 ? &animation : nullptr;
            entity.ways[size_t(Way::kAudio)] = &sounds, entity.ways[size_t(Way::kModelUpdater)] = &model, entity.ways[size_t(Way::kFX)] = &effects, entity.ways[size_t(Way::kScript)] = &script;
            entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = &now->moves, entity.ways[size_t(Way::kAINavigation)] = &now->navigation;
            entity.ways[size_t(Way::kCollision)] = &own_part, entity.ways[size_t(Way::kInterpolation)] = &seen;
            bones->m_joints[0].m_name = StringId(how & 4 ? "DC_Shot" : "another");
            goes_on = how & 8, jumps = how & 16, held.m_object.m_unseen = how & 32, now->ai.m_target_inside = how & 64;
            game_entities().m_player = EntityHandle(how & 128 ? nullptr : &hers);
            entity.place.put_at(words.vector()), hers.place.put_at(words.vector());
            entity.place.take_angles(words.vector()), seen.m_angles = words.vector();
            Matrix joint = scale_matrix(1, 1, 1);
            for (size_t row = 0; row < 3; ++row)
                for (float& each : joint.rows[row]) each = words.real();
            bones->m_joints[0].m_in_model = joint;
            now->moves.real_speed = words.vector();
            corner = {words.real(), words.real()};
            entity.mCC.x = words.real(), entity.mCC.y = words.real(), entity.mD8 = words.real();
            level = std::make_unique<LevelShapes>();
            g_level_shapes = level.get();
            round = std::make_unique<Collider>();
            auto shape = std::make_unique<CircleShape>();
            const float x = words.real(), y = words.real();
            shape->m_radius = words.real();
            round->m_layers = 1, round->m_shape = std::move(shape), round->m8A = true, round->m_place.rows[0][3] = x, round->m_place.rows[1][3] = y;
            round->m_part = static_cast<CCollisionComponent*>(parts[thing]);
            if (thing) level->m_space.add(*round);
            entity.drift_factor = words.real();
        } else if (what == "path") {
            LevelPath& path = scenario.m_paths.front();
            const uint32_t count = words.next();
            path.lines.assign(words.next(), {});
            path.lines[0].resize(count);
            for (Vector3& at : path.lines[0]) at.x = words.real(), at.y = words.real();
            game_entities().m_scenario = &scenario;
        } else if (what == "plays") {
            const uint32_t without = words.next();
            for (size_t i = 0; i < 3; ++i)
                if (without >> i & 1) effects.m_kept[i].m_name = StringId("none");
            now->ai.m_path_is_limited = false;
            now->ai.begin_play();
        } else if (what == "ai") {
            NavigationOrder order;
            order.kind = NavigationOrder::Kind(words.next());
            if (!words.next()) now->ai.m_path_is_limited = false;
            order.follow.path = order.within.path = &scenario.m_paths.front();
            CCharClassAINavigationComponent its;
            CAINavigationComponent navigation;
            navigation.entity = &entity, navigation.settings = &its;
            navigation.pre_begin_play();
            navigation.order(order, true);
            entity.ways[size_t(Way::kAINavigation)] = &navigation;
            entity.on = false;                       // what all AIs do isn't done
            now->ai.step(1.0f / 30);
            entity.on = true;
            entity.ways[size_t(Way::kAINavigation)] = &now->navigation;
        } else if (what == "lights") {
            now->ai.light_rail(words.next());
        } else if (what == "state") {
            laser->m_state = CGunzooLaserAttack::State(words.next()), laser->m_is_there = words.next(), laser->m_end = GunzooSide(words.next()), laser->m_shoots = words.real();
        } else if (what == "may") {
            static const CCharClassAttack none;      // that all attacks ask for is asked in vain
            laser->m_its = &none, now->ai.m_on_screen_for = 5;
            std::printf("may %d\n", laser->may_be_chosen({.m_own = &entity, .m_done = &now->ai.m_done}, 0));
            laser->m_its = &now->settings.m_laser;
        } else if (what == "struck") {
            Hit hit;
            hit.m_damage_name = StringId(words.text().c_str());
            now->settings.m_electrified_reaction = ElectrifiedReaction(words.next());
            std::printf("reaction %d\n", int(now->settings.reaction_to_armor(hit)));
        } else if (what == "faces") {
            CGunzooMovement& moves = now->moves;
            entity.ways[size_t(Way::kScript)] = &script;
            moves.m_side = GunzooSide(words.next()), moves.m_told = GunzooSide(words.next()), moves.m_keeps_angles = words.next();
            const bool begins = words.next();
            moves.m_angles = words.vector();
            Vector3 angles{0, 0, 0};
            if (begins) moves.begin_play(), angles = entity.place.angles();
            else moves.set_angles(angles);
            std::printf(begins ? "faces" : "angles"), say(angles);
            std::printf("\nlooks"), say(moves.look), std::printf(" told %d\n", int(moves.m_told)), moves.m_keeps_angles = false;
            now->navigation.m_has_order = false;
        } else if (what == "goes") {
            const Vector3 from = words.vector(), to = words.vector();
            now->navigation.m_place = words.vector();
            entity.ways[size_t(Way::kAINavigation)] = words.next() ? &now->navigation : nullptr;
            Vector3 there{0, 0, 0};
            const bool goes = now->moves.may_go(from, to, &there);
            std::printf("goes %d", goes), say(there), std::puts("");
            entity.ways[size_t(Way::kAINavigation)] = &now->navigation;
        } else if (what == "follows") {
            struct Node : CGunzooFollowPathAction { using CGunzooFollowPathAction::follow; } node;
            CCharClassAINavigationComponent its;
            CAINavigationComponent navigation;
            navigation.entity = &entity, navigation.settings = &its;
            navigation.pre_begin_play();
            entity.ways[size_t(Way::kAINavigation)] = &navigation;
            node.m_entity = &entity, node.m_type = PathOrder::Type(words.next()), node.m_path = &scenario.m_paths.front(), node.m_share = words.real();
            node.follow();
            const auto& mode = dynamic_cast<const FollowingMode&>(*navigation.mode());
            std::printf("order 2 much %x path %d type %d toward", bits(*mode.m_wanted), *mode.m_follow.path == node.m_path, int(*mode.m_follow.type));
            if (mode.m_follow.begins_toward) say(*mode.m_follow.begins_toward); else std::printf(" -");
            std::puts("");
            entity.ways[size_t(Way::kAINavigation)] = &now->navigation;
        } else {
            if (what == "begins") laser->begins();
            else if (what == "ends") laser->ends();
            else if (what == "event") laser->event_148();
            else if (what == "other") laser->m_end = GunzooSide(words.next()), laser->go_to_other_end();
            else if (what == "there") {
                if (const auto& then = now->navigation.mode()->m_order.when_there) { const std::function<void(CEntity&)> its = *then; its(entity); }
            } else laser->step(words.real());
            say_effects();
            std::printf("laser"), say({laser->m_prepares, laser->m_cools, laser->m_shoots, laser->m_wrong_for});
            const auto* const hum = look_at_sound(laser->m_hums);
            std::printf(" %d %d state %d %d %d side %d always %d hums %d", laser->m_is_there, laser->m_fires, int(laser->m_state), int(laser->m_wanted), int(laser->m_end), int(now->moves.m_side), entity.steps_always, hum != nullptr);
            if (hum && hum->pitch != -1) std::printf(" pitch %x", bits(hum->pitch)), const_cast<sound::SoundPlayer::Sound*>(hum)->pitch = -1;
            std::puts("");
        }
        if (what == "plays" || what == "ai") {
            const CGunzooAIComponent& ai = now->ai;
            std::printf("ai %d %d way", ai.m_lies, ai.m_target_inside), say(ai.m_way), std::printf(" path %d %d", ai.m_path_is_limited, ai.m_path.m_closed);
            for (const GroundPath::Point& each : ai.m_path.m_points) say({each.at.x, each.at.y}), std::printf(" %x", unsigned(each.of));
            std::printf("\nside %d\n", int(now->moves.m_side));
        }
        if (now->navigation.m_has_order) {
            const auto& mode = dynamic_cast<const StandingMode&>(*now->navigation.mode());
            std::printf("order 1 much %x place", bits(*mode.m_to_stand.how_much)), say(*mode.m_to_stand.place), std::printf(" hears %d\n", mode.m_order.when_there.has_value());
        }
        if (what == "plays" || what == "ai" || what == "lights" || what == "step" || what == "begins" || what == "ends")
            for (size_t i = 0; i < 7; ++i) {
                EffectObject& its = lights[i]->m_object;
                std::printf("~%s %d %d", kEffects[i], its.m_on, its.m_can_be_unseen), say(its.m_place.place()), say(its.m_place.angles()), say(its.m_place.scale());
                if (its.m_fade_seconds != -1) std::printf(" fade"), say({its.m_fade_seconds, its.m_fade_to, its.m_fade_from}), std::printf(" %d", its.m_off_after_fade), its.m_fade_seconds = -1;
                std::puts("");
            }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
