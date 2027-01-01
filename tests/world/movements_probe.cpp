// Our characters on the move, told what to do by tests/world/movements.py: a letter and three numbers for each step, then what the step needs.
// Each step but the first gets a length and a text back, numbers as their bits.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../collision/say_shapes.h"
#include "effects_noted.h"
#include "crt/arm_float.h"
#include "game/combat/shots.h"
#include "game/engine/game_clock.h"
#include "game/engine/blackboard.h"
#include "game/file/pack_manager.h"
#include "game/file/storage.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/drawer.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/screen_point.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/skeleton.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "game/tunables/samus_tunables.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/actor_class_parts.h"
#include "game/world/actor_classes.h"
#include "game/world/ai_component.h"
#define private public
#include "game/world/aim_component.h"
#undef private
#include "game/world/animation_component.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "crt/random.h"
#include "game/world/entity.h"
#include "sounds_noted.h"
#include "game/world/frozen_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fire_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/fx_component.h"
#include "game/world/grapple_point.h"
#include "game/world/gun_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/inventory_component.h"
#include "game/world/player_in_water.h"
#include "game/world/player_info.h"
#include "game/world/player_life.h"
#include "game/world/player_movement.h"
#include "game/world/samus_movement.h"
#include "game/world/script_component.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/world/ball_movement.h"
#include "game/world/input_component.h"
#include "game/world/scenario_entities.h"
#include "game/world/players.h"
#define private public
#include "game/world/sub_areas.h"
#undef private
#include "game/world/shared_animations.h"
#include "game/world/start_point.h"

using namespace said_shapes;

// What an entity's part for effects is asked for as she lands.
std::string dust;

namespace msr::game {

void CFXComponent::set_off_on_floor(const StringId& path, const char* joint, const Vector3& at) {
    dust += std::string("dust ") + path.c_str() + " " + joint;
    for (const float value : {at.x, at.y, at.z, 0.0f, 0.0f, 0.0f}) add_number(dust, value);
    dust += " flies\n";
}

}  // namespace msr::game

namespace {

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

template <class T> T read_one() {
    T value{};
    if (std::fread(&value, sizeof value, 1, stdin) != 1) std::exit(1);
    return value;
}
std::vector<uint8_t> bytes(uint32_t size) {
    std::vector<uint8_t> all(size);
    if (std::fread(all.data(), 1, size, stdin) != size) std::exit(1);
    return all;
}

// The original's classes that derive from the two have a step of their own; the test takes that apart, so these add only what must be there.
uint32_t times_landed = 0;
struct Character : CCharacterMovement {
    void round_done(const MoveRound& round) override { keep_smart_object(round); }
};
struct Player : CPlayerMovement {
    Vector3 drop_from(const Vector3& from, float, bool*, Touch*) override { return from; }
    void round_done(const MoveRound& round) override { keep_smart_object(round); }
    void let_run(bool) override {}
    void landed() override { ++times_landed; }
};

struct TestStick : PlayerStick {
    StickNow now;
    StickNow stick() const override { return now; }
};

// The same as her input part, for what asks for that.
struct TestInput : CInputComponent {
    const TestStick* of = nullptr;
    StickNow stick() const override { return of->now; }
};

// What she is locked on. It plays what she plays, and its joints are hers.
struct Locked {
    CEntity entity;
    struct Life : CLifeComponent { HitResult hit(Hit&) override { return HitResult::kNothing; } } life;
    CAIComponent ai;
    CCharClassAIComponent own;
};

// What is near her aim: colliders in the level's space, and whose they are.
struct NearOne {
    struct View : CComponent {
        bool away = false;
        bool is_out_of_view() const override { return away; }
    };
    CEntity entity;
    CAIComponent ai;
    View view;
    CCollisionComponent part;
    Collider collider;
    CCharClassGrapplePointComponent its_point;
    CGrapplePointComponent point;
    NearOne() { its_point.name = StringId("GRAPPLEPOINT"), point.entity = &entity, point.settings = &its_point; }
    ~NearOne() { while (entity.parts.size()) entity.parts.remove_at(0); }   // it isn't the entity's to delete
};
bool all_on_screen = false;
const Vector2* screen_from = nullptr;                // for her laser: the place at the picture's corner, a point for each unit from there

// An effect that keeps what it is told.
struct ToldEffect : EffectObject {
    explicit ToldEffect(bool model) : is_a_model(model) {}
    void set_angles(const Vector3&) override {}
    void set_scale(const Vector3& scale) override { size = scale; }
    void show_file(resource::Resource*) override {}
    DrawnItem* item() override { return nullptr; }
    bool is_model() const override { return is_a_model; }
    void set_mix_color(uint32_t which, const float (&color)[4]) override { std::copy_n(color, 4, colors[which]); }
    bool is_a_model;
    Vector3 size{0, 0, 0};
    float colors[3][4]{};
};

// One of the ball's effects: what it is told is kept.
struct BallsEffect : EffectObject {
    BallsEffect() { m_on = false; }
    void set_angles(const Vector3& to) override { angles = to; }
    void set_scale(const Vector3&) override {}
    void show_file(resource::Resource*) override {}
    void set_on(bool on) override { m_on = on, ends = false; }
    DrawnItem* item() override { return nullptr; }
    ParticleSystem* particles() override { return &system; }
    void restart() override { ++restarts; }
    void end_after_last() override { ends = ends || m_on; }
    ParticleSystem system;
    Vector3 angles{0, 0, 0};
    uint32_t restarts = 0;
    bool ends = false;
};

// The ball's effects by their names.
struct BallsLook {
    explicit BallsLook(CEntity& of, const CMorphBallMovement& ball) {
        effects.entity = &of;
        for (const StringId* const name : {&ball.moving_effect, &ball.oil_effect, &ball.sliding_effect, &ball.change_material, &ball.change_effect, &ball.impulse_effect}) {
            held.push_back(std::make_unique<HeldEffect>(std::make_unique<BallsEffect>(), HeldEffect::kOfParticles | kNoPass));
            effects.m_kept.push_back({.m_effect = held.back().get(), .m_name = *name});
        }
        of.ways[static_cast<size_t>(Way::kFX)] = &effects;
    }
    ~BallsLook() { effects.m_kept.clear(); }
    CFXComponent effects;
    std::vector<std::unique_ptr<HeldEffect>> held;
};
std::unique_ptr<BallsLook> balls_look;
std::string hits;                                    // that the ball's boost gave to creatures

// What is asked of her laser, a step of it. has: 1, it was found before, 2, it is on, 4, 8, 16, there is one, one for what she is locked on, and what shows that it goes to one, 32, 64, 128, those are models; 256, no part
// for effects, 512, she is locked. then: 1, it goes, 2, 3, she begins or ends to be locked.
struct LaserAsked {
    uint32_t has, then, steps, finds;
    float waits, delta;
    Matrix muzzle;
    Vector3 first[2], third[2];
    float alpha[2], wide[2];
    Vector2 corner;
    Vector3 size;
    uint32_t lock_on;
    float found_for, since_found;
    // The Grapple Beam. guns: 1, there is its gun, 2, it is hers, 4, in use, 8, the line ended at such a point before, 16, the gun waits. kind: of the points, 0, none; a number for the colliders' names.
    uint32_t guns, kind, names;
    float most, turned;
    Vector3 its_first[2], its_third[2];
};

struct ModelPart : CComponent {
    DrawnModel* drawn_model() override { return &thing; }
    DrawnModel thing;
};

// What she needs to play the actions of a file: her model, her tree, her class and the part that plays them.
struct Acting {
    std::unique_ptr<resource::ResourceManager> resources;
    std::unique_ptr<SharedAnimations> animations;
    std::unique_ptr<AnimationTreeFiles> trees;
    std::unique_ptr<ActorClasses> actors;
    ModelPart model;
    CAnimationComponent part;
    CEntity* entity = nullptr;

    Acting(file::Files& files, CEntity& of, float scale) : entity(&of) {
        g_texture_pool.restart();
        resources = resource::start_resources(&files.devices);
        resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
        g_shader_list = new ShaderList(files.devices, *resources);
        animations = std::make_unique<SharedAnimations>(*resources);
        g_shared_animations = animations.get();
        trees = std::make_unique<AnimationTreeFiles>(files.devices);
        g_animation_tree_files = trees.get();
        actors = std::make_unique<ActorClasses>(files.devices);
        model.thing.show(resources->load(StringId("one.bcmdl"), resource::Group::Graphics, resource::kPlain));
        of.actor_class = actors->use(StringId("creature"), "creature.bmsad");
        of.actor_class->scale = scale;
        of.ways[static_cast<size_t>(Way::kModelUpdater)] = &model;
        of.ways[static_cast<size_t>(Way::kAnimation)] = &part;
        part.entity = model.entity = &of;
        part.start();
        part.m_tree = trees->make(StringId("t.bmsat")).release();
        part.m_tree->belong_to(of);
    }
    ~Acting() {
        delete std::exchange(part.m_tree, nullptr);
        entity->ways[static_cast<size_t>(Way::kModelUpdater)] = entity->ways[static_cast<size_t>(Way::kAnimation)] = nullptr;
        entity->actor_class = nullptr;
        actors.reset();   // its actions give their animations back
        g_animation_tree_files = nullptr, g_shared_animations = nullptr;
        delete std::exchange(g_shader_list, nullptr);
    }
};

// Her gun part for a question: the power beam's gun and, if she has it, the Grapple Beam's. She charges, so that a change of guns only waits; guns.py has the change.
struct GunsForLaser {
    CGunComponent& part;
    decltype(CGunComponent::m_groups) groups;
    CPrimaryGun* gun;
    float charge;
    GunsForLaser(CGunComponent& its, CEntity& her, const LaserAsked& asked) : part(its), groups(std::move(its.m_groups)), gun(its.m_gun), charge(its.m_charge) {
        part.m_groups.clear(), part.m_groups.resize(1);
        const auto add = [&](std::unique_ptr<CPrimaryGun> its_gun, const char* name) { its_gun->m_entity = &her, its_gun->m_name = StringId(name), part.m_groups[0].push_back(std::move(its_gun)); };
        add(std::make_unique<CPowerBeamGun>(), "PowerBeam");
        if (asked.guns & 1) add(std::make_unique<CGrappleBeamGun>(), "grapplebeam");
        if (asked.guns & 1 && !(asked.guns & 2)) part.m_groups[0][1]->m_item = StringId("one that she lacks");
        part.m_gun = part.m_groups[0][asked.guns & 1 && asked.guns & 4 ? 1 : 0].get();
        part.m_charge = 1, part.m_chosen_by = GunChosenBy::kNobody, part.m_gun_before = StringId(), part.m_gun_waits = asked.guns & 16 ? StringId("grapplebeam") : StringId();
    }
    ~GunsForLaser() { part.m_groups = std::move(groups), part.m_gun = gun, part.m_charge = charge, part.m_gun_waits = StringId(), part.m_chosen_by = GunChosenBy::kNobody; }
};

void step_laser(CAimComponent& aim, Acting& acting, const LaserAsked& asked) {
    static const StringId kNames[] = {StringId("lasertarget"), StringId("lasertargeautoaim"), StringId("lockon")};
    CTunableAim& looks = CTunableAim::s_tunable;
    looks.locked_color_0 = asked.first[0], looks.unlocked_color_0 = asked.first[1], looks.locked_color_2 = asked.third[0], looks.unlocked_color_2 = asked.third[1];
    looks.grapple_locked_color_0 = asked.its_first[0], looks.grapple_unlocked_color_0 = asked.its_first[1], looks.grapple_locked_color_2 = asked.its_third[0], looks.grapple_unlocked_color_2 = asked.its_third[1];
    CTunableGrappleBeamComponent::s_tunable.max_length = asked.most, aim.m_takes_hold = asked.guns & 8;
    looks.locked_alpha_0 = asked.alpha[0], looks.unlocked_alpha_0 = asked.alpha[1], looks.locked_scale = asked.wide[0], looks.unlocked_scale = asked.wide[1];
    static CFXComponent effects;
    static std::unique_ptr<HeldEffect> held[3];
    effects.m_kept.clear(), effects.entity = aim.entity;
    for (int i = 0; i < 3; ++i) {
        const bool model = asked.has & 32u << i;
        held[i] = std::make_unique<HeldEffect>(std::make_unique<ToldEffect>(model), model ? HeldEffect::kModel | kNoPass : HeldEffect::kOfParticles | kNoPass);
        held[i]->m_object.m_on = i == 0 && asked.has & 2;
        if (asked.has & 4u << i) effects.m_kept.push_back({.m_effect = held[i].get(), .m_name = kNames[i]});
    }
    aim.entity->ways[static_cast<size_t>(Way::kFX)] = asked.has & 256 ? nullptr : &effects;
    aim.m_laser_effect = kNames[0], aim.m_auto_aim_effect = kNames[1];
    aim.m_laser = asked.has & 1 ? kNames[0] : StringId();
    aim.m_laser_waits = asked.waits, aim.m_laser_steps = asked.steps, aim.m_laser_finds = asked.finds;
    aim.m_state = asked.has & 512 ? AimState::kLocked : AimState::kFree;
    ModelObject& model = *acting.model.thing.model();
    Joint* const joint = model.m_skeleton->find(StringId("DC_Shot").hash());
    const Matrix in_model = joint ? std::exchange(joint->m_in_model, asked.muzzle) : Matrix();
    const bool settled = std::exchange(model.m_skeleton->m_settled, true);
    const ObjectPlace place = std::exchange(acting.model.thing.m_place, ObjectPlace());
    screen_from = &asked.corner;
    aim.m_lock_on_sound = asked.lock_on, aim.m_found_for = asked.found_for, aim.m_since_found = asked.since_found;
    static SoundsNoted sounds;
    CComponent* const own_sounds = std::exchange(aim.entity->ways[static_cast<size_t>(Way::kAudio)], &sounds);
    CGunComponent& part = *dynamic_cast<CGunComponent*>(aim.entity->way(Way::kGun));
    auto guns = std::make_unique<GunsForLaser>(part, *aim.entity, asked);
    static uint32_t told = 0;
    static CScriptComponent script;
    if (!lua::g_state) {
        lua_State* const L = lua::g_state = luaL_newstate();
        lua_createtable(L, 0, 0);
        lua_pushcclosure(L, [](lua_State*) { return (++told, 0); }, 0);
        lua_setfield(L, -2, "OnAnalogAimingLaserCreated");
        lua_setfield(L, LUA_GLOBALSINDEX, "Her");
        script.m_name = String("Her");
    }
    told = 0, script.entity = aim.entity;
    CComponent* const own_script = std::exchange(aim.entity->ways[static_cast<size_t>(Way::kScript)], asked.guns & 32 ? nullptr : &script);
    aim.step_laser(asked.delta);
    aim.entity->ways[static_cast<size_t>(Way::kScript)] = own_script;
    aim.entity->ways[static_cast<size_t>(Way::kAudio)] = own_sounds;
    if (asked.then == 1) aim.hide_laser();
    if (asked.then == 2) aim.begin_locked(AimState::kFree);
    if (asked.then == 3) aim.end_locked(AimState::kFree);
    const std::string its_guns = std::string(" takes ") + (aim.m_takes_hold ? "1" : "0") + " waits for " + (part.m_gun_waits.empty() ? "-" : part.m_gun_waits.c_str()) + " by " + std::to_string(int(part.m_chosen_by));
    guns.reset();
    screen_from = nullptr;
    effects.m_kept.clear();                          // they are the test's own
    if (joint) joint->m_in_model = in_model;
    model.m_skeleton->m_settled = settled, acting.model.thing.m_place = place;
    aim.entity->ways[static_cast<size_t>(Way::kFX)] = nullptr;
    say(aim.m_laser_waits, aim.m_laser_steps, uint32_t(aim.m_laser_finds), uint32_t(aim.m_laser.empty() ? 0 : aim.m_laser == kNames[0] ? 1 : 2));
    for (const auto& each : held) {
        const auto& its = static_cast<const ToldEffect&>(each->m_object);
        say(uint32_t(its.m_on), its.size.x, its.size.y, its.size.z);
        for (const int which : {0, 2}) say(its.colors[which][0], its.colors[which][1], its.colors[which][2], its.colors[which][3]);
    }
    say(aim.m_found_for, aim.m_since_found, told);
    said += its_guns, aim.m_takes_hold = false;
    if (!sounds_asked.empty()) sounds_asked.pop_back(), said += " " + sounds_asked, sounds_asked.clear();
}

void say_actions(const CAnimationComponent& part) {
    const AnimationTree& tree = *part.m_tree;
    said += std::string("actions ") + part.m_default.c_str(), say(part.mA8, part.mAC), said += "\n";
    for (const CAnimatedNode* const node : tree.m_animated) {
        const auto& p = node->m_playing;
        said += std::string("plays ") + (p.m28 ? p.m28->name.c_str() : "-") + (node == tree.m144 ? " and moves her" : ""), say(p.m04, p.m10, p.m14), said += "\n";
    }
}

// Where she aims, and the animation that each half of her has for it.
void say_aim(const CAimComponent& aim, const CAnimationComponent& part) {
    said += "aim", say(aim.m_x, aim.m_y, aim.m_length, aim.m_angle, aim.m_free_x, aim.m_free_y, aim.m_smooth_x, aim.m_smooth_y, aim.m_last_x, aim.m_last_y);
    say(aim.m_direction, aim.m_let_go_at, aim.m_holds, aim.m_since_shot, aim.m_front_seconds, aim.m_lets_front_go, aim.m_laser_waits);
    say(static_cast<uint32_t>(aim.m_state), aim.m_free_angle, aim.m_side, aim.m_closed[0].from, aim.m_closed[0].to, aim.m_closed[1].from, aim.m_closed[1].to, aim.m_closed_speed,
        aim.m_free_speed, aim.m_near.asked);
    say(aim.m_near.off, aim.m_locked_for, aim.m_shots, bool(aim.m_locked_on));
    if (aim.m_state == AimState::kLocked) say(aim.m_near.target_at.x, aim.m_near.target_at.y, aim.m_near.target_at.z);
    said += "\n";
    for (const CAnimatedNode* const node : part.m_tree->m_animated) {
        const auto& its = dynamic_cast<const CSamusBaseAnimationNode&>(*node);
        std::string file = "none";
        if (const Action* const now = node->m_playing.m28)
            for (const auto* each = now->animations.first(); each; each = each->next)
                if (its.mA0 && each->value.animation == its.mA0) file = each->value.file.c_str();
        said += "shows " + file, say(its.m_aims), said += "\n";
    }
}

// All shots that fly and one more, which may have ended at once.
void say_shots() {
    uint32_t count = 1;
    for (uint32_t i = 0; i < Shots::kMost; ++i)
        if (g_shots.m_shots[i].m_flies) count = i + 2;
    for (uint32_t i = 0; i < std::min(count, Shots::kMost); ++i) {
        const Shot& shot = g_shots.m_shots[i];
        if (!shot.m_shooter) continue;                    // it was never fired
        const auto say_all = [](std::initializer_list<Vector3> all) { for (const Vector3& v : all) say(v.x, v.y, v.z); };
        said += "shot " + std::to_string(i);
        say(uint32_t(shot.m_beam), uint32_t(shot.m_look), shot.m_charged_factor, shot.m_metroid_factor, shot.m_damage, shot.m14, shot.m18, shot.m_bits, shot.m_hit_edge);
        say_all({shot.m_hit.m_at, shot.m_hit.m_toward, shot.m_hit.m_normal}), say(shot.m_hit.m_share, shot.m_hit.m_says, shot.m_quickness);
        say_all({shot.m_speed, shot.m_added_speed, shot.m_shooter_was_at, shot.m_direction, shot.m_at});
        say(uint32_t(shot.m_goes_through_blocks), uint32_t(shot.mB9), uint32_t(shot.m_flies), shot.m_seconds, shot.m_angle), said += "\n";
    }
}

void say_gun(const CGunComponent& gun, const CFireComponent& fires) {
    said += "gun", say(gun.mA6, gun.mA8, gun.mAC, uint32_t(gun.mB0), gun.mC8, gun.mDA, gun.in_use()->m_fired_at), said += "\n";
    said += "charge", say(gun.m_charge_waits, gun.m_charge_fires_at, gun.m_charge_full_at, gun.m_charge, gun.m_charge_stays, gun.m_charge_given, gun.m_charge_shows), said += "\n";
    said += "fires", say(fires.waits(), fires.m_second, uint32_t(fires.m_how.m_kind), fires.m_how.m_charged, fires.m_how.m5), said += "\n";
}

struct Made {
    uint32_t player, follows, in_tree;
    float friction, motion, interval, scale, greatest;
};

void say_all(std::initializer_list<Vector3> all) {
    for (const Vector3& v : all) say(v.x, v.y, v.z);
}
const char* name_of(const Collider* c) { return c ? c->m_name.c_str() : "none"; }

void say_touch(const char* what, const Touch& touch) {
    said += std::string(what) + " " + name_of(touch.m_collider.get()), say(touch.m_contact.m_says);
    if (touch.m_collider) say_all({touch.m_contact.m_at, touch.m_contact.m_toward, touch.m_contact.m_normal}), say(touch.m_contact.m_share);
    said += "\n";
}


void say_shared_effects() {
    said += dust, dust.clear();
    for (Noted& each : noted) {
        const Vector3 scale = each.held->m_object.m_place.scale();
        for (const float value : {scale.x, scale.y, scale.z}) add_number(each.line, value);
        const size_t from = each.line.rfind('/') + 1, dot = each.line.find(".bcptl");   // the file without its folder
        const std::string name = each.line.substr(from, dot - from);
        if (name != "fall" && name != "oilimpact" && name != "oilcontact") continue;   // a block's that breaks
        said += name + each.line.substr(dot + 6) + "\n";
    }
    noted.clear();
}

void say_look(const CMorphBallMovement& ball) {
    said += "look", say(ball.shows_dust, ball.shows_oil), said += "\n";
    if (balls_look) {
        for (const auto& each : balls_look->held) {
            auto& its = static_cast<BallsEffect&>(each->m_object);
            said += "effect", say(its.m_on, its.system.m_emits, its.ends, its.restarts), say_all({its.m_place.place(), its.angles});
            if (its.m_fade_seconds > 0) say(its.m_fade_seconds, its.m_fade_from, its.m_fade_to);
            said += "\n";
        }
    }
    say_shared_effects();
    said += std::exchange(hits, {});
}

// What her movement or the ball's asked for since the last answer.
uint32_t wants(PlayerChange change) {
    if (!g_game || g_game->m_change != change) return 0;
    g_game->m_change = PlayerChange::kNone;
    const uint32_t how = change == PlayerChange::kToSamus ? uint32_t(g_game->m_change_how) << 3 | g_game->m_change_tries_both << 5 : 0;
    return 1 | g_game->m_change_to_place << 1 | std::exchange(g_game->m_change_is_forced, false) << 2 | how;
}

bool g_looks_for_edges_alone = false;                // only ours looks for edges to hold on to, and what it asks brings bounds up to date

void say_movement(CEntity& entity, CCharacterMovement& m, const CCollisionComponent& c) {
    said += "asked", say_all({m.way, m.last_way, m.look, m.last_look}), say(m.how_much, m.last_how_much), said += "\n";
    said += "was", say_all({m.origin, m.origin_angles, m.real_speed}), say(m.real_speed_length, m.farthest, m.gravity), said += "\n";
    said += "speed", say_all({m.speed, m.more_speed, m.added}), say(m.seconds_in_air, m.seconds_on_ground), said += "\n";
    said += "is", say(m.m80, m.in_air, m.was_in_air, m.has_gravity, m.on_ground, m.was_on_ground, m.fall_has_no_end, m.m1B4, m.stopping, m.stopping_too, m.m1C8), said += "\n";
    said += std::string("uses ") + name_of(m.m_usual) + " " + name_of(m.m_by_action), said += "\n";
    if (const auto* p = dynamic_cast<const CPlayerMovement*>(&m))
        said += std::string("player ") + name_of(p->m_hittable), say(p->m_stick_is_forced, p->m_stick.x, p->m_stick.y, p->m220, times_landed, p->m_ground_turns, p->m_ground_angle, p->m_ground_radius), said += "\n";
    if (const auto* s = dynamic_cast<const CSamusMovement*>(&m)) {
        said += "samus", say(s->rise, s->other_rise, s->other_rise_seconds, s->to_other_rise, s->to_usual_rise, s->through_creatures_seconds, s->through_creatures, s->m_stick_x, s->m_stick_y, s->m_turns_back), said += "\n";
        said += "jump", say(s->holds_jump, s->since_spin, s->spin_seconds, s->space_jump_seconds, s->grapple_seconds, s->falling_seconds, s->not_rising_seconds, s->spin_held_seconds, s->kept_side);
        say(s->kept_side_seconds, s->relaxed_seconds, uint32_t(s->space_jumps), s->lets_go_seconds, s->jumped_at_y, s->highest, s->jumped_at_x, s->farthest_aside), said += "\n";
        said += "wall", say(s->jumps_off_wall, s->turned_by_wall, s->finds_oil, s->at_wall, s->at_wall_seconds, s->at_wall_angles.x, s->at_wall_angles.y, s->at_wall_angles.z), said += "\n";
        said += "crouch", say(s->pushed_to_crouch, s->down_is_used, s->stands_up, s->up_is_used, s->standing_up_seconds, s->pushes_down, s->stick_let_go, s->pushes_within, s->push_seconds, s->asks_for_ball, s->since_ball_seconds, wants(PlayerChange::kToBall)), said += "\n";
        said += "holds", say(s->pushes_down_anew, s->held_side_seconds, s->keeps_look), said += "\n";
        said += "low edge", say(s->m_at_low_edge), say_all({s->m_low_edge_from, s->m_low_edge_look}), said += "\n";
        say_touch("beside", s->m_wall);
    }
    if (const auto* b = dynamic_cast<const CMorphBallMovement*>(&m)) {
        said += "ball", say_all({b->m_way}), say(b->m_way_much, b->m_stick_x, b->m_stick_y, b->stick_taken.x, b->stick_taken.y, b->stick_last.x, b->stick_last.y);
        say(b->since_x, b->since_y, b->takes_stick, b->pushed_y, b->slides_seconds, b->no_stick_seconds, uint32_t(b->asks_for_samus), b->before_samus_seconds, b->rises_off_wall, b->jumps, b->holds_jump);
        say(b->falling_seconds, b->loses_speed, b->loses_on_ground, b->loses_once_turned, b->through_creatures_seconds, b->through_creatures, wants(PlayerChange::kToSamus));
        if (const auto* const its = dynamic_cast<const CInputComponent*>(entity.way(Way::kInput)))
            say(its->m_ignored_seconds, uint32_t(its->m_ignored.actions), its->m_ignored.to_right, its->m_ignored.to_left, uint32_t(its->m_hearers.size()));
        said += "\nspider", say(uint32_t(b->moves_as), b->jumped_off, b->stops_once_it_holds, b->takes_button, b->pushed_x), say_all({b->m_goes, b->m_way_before});
        say(b->stick_followed.x, b->stick_followed.y, b->since_turned, b->m_has_met, b->no_hold_seconds, b->holds_what_is_new, b->m_holds_on, b->m_asks_to_hold, b->m_is_spider, b->spider_seconds);
        say(b->m_lost_it, b->m_at_corner, b->in_oil_seconds, b->slides_back, b->was_thrown_now, b->m_ground_angle), said += "\n";
        const auto* const life = dynamic_cast<const CPlayerLifeComponent*>(entity.way(Way::kLife));
        said += "boost", say(b->m_boost_sound != 0, b->keeps_look_seconds, life && life->m_hurts_in_flight), say_all({b->m_boost_up}), said += "\n";
        said += "edges", say(b->m_polygons != nullptr, b->m_polygon != nullptr, b->m_edge, b->m_next_edge, b->m_on.from.x, b->m_on.from.y, b->m_on.to.x, b->m_on.to.y);
        say(b->m_next.from.x, b->m_next.from.y, b->m_next.to.x, b->m_next.to.y), say_all({b->m_next_normal, b->m_normal}), say(b->m_made_of, b->m_next_made_of, b->m_goes_forward), said += "\n";
        say_touch("meets", b->m_meets);
        say_look(*b);
    }
    if (const auto* s = dynamic_cast<const CSamusMovement*>(&m); s && s->m_moves_as == MovesAs::kHangs) {
        const SamusHanging& on = s->m_hanging;
        said += std::string("hangs ") + name_of(on.m_on.get()), say_all({on.m_stand, on.m_edge, on.m_away}), say(on.m_gone, on.m_seconds, on.m_held.x, on.m_held.y, on.m_let_go_x, on.m_let_go_y, on.m_held_then.x, on.m_held_then.y, on.m_let_go_x_then, on.m_let_go_y_then, on.m_aimed_freely), said += "\n";
    }
    say_touch("kept", m.kept_touch), say_touch("ground", m.ground), say_touch("smart", m.smart_object);
    said += "crushed";
    for (const auto& each : m.crushed_by) said += std::string(" ") + name_of(each.by.get()), say(each.seconds);
    said += "\nplace", say(entity.place.m_known);
    if (entity.place.m_known & ObjectPlace::kMatrix) say_place(entity.place.m_matrix); else say_all({entity.place.place()});
    if (entity.place.m_known & ObjectPlace::kAngles) say_all({entity.place.m_angles});
    said += "\n";
    said += "colliders", say(c.m_in_space, c.m_follows), said += "\n";
    for (const ColliderRow& row : c.m_rows) {
        said += std::string("collider ") + name_of(row.m_collider.get()), say_place(row.m_collider->m_place);
        say(row.m_placed_at, row.m_collider->m_layers, row.m_collider->m_space != nullptr, row.m_collider->m_bounds_are_old && !g_looks_for_edges_alone), said += "\n";
    }
}

void say_blocks(const Blocks& blocks) {
    for (const auto& group : blocks.m_groups) {
        said += "blocks " + std::to_string(group->m_id);
        for (const Block& one : group->m_blocks) say(uint32_t(one.m_kind), uint32_t(one.m_state), one.m_back_in, one.m_gives_in, one.m_gives_after);
        said += " walls " + std::to_string(static_cast<const PolygonsShape&>(*group->m_collider.m_shape).m_polygons.size()) + "\n";
    }
}

// The other of two characters, Samus and one that stands in for the ball, with what each was made of.
struct Other {
    std::unique_ptr<file::Files> files;
    std::unique_ptr<ActorClasses> actors;
    std::unique_ptr<CCharClassMovementComponent> its_movement;
    std::unique_ptr<CCharClassCollisionComponent> its_colliders;
    std::unique_ptr<CEntity> entity;
    CCharacterMovement* movement = nullptr;
    CCollisionComponent* colliders = nullptr;
};

// There is a ball that she could be; and it is only kept that she wants to.
void with_ball(std::unique_ptr<GameObject>& game) {
    static CEntity ball;
    ball.ways[static_cast<size_t>(Way::kPlayerMovement)] = nullptr;
    if (!game) game = std::make_unique<GameObject>(), g_game = game.get();
    game->m_waters = game->m_slowed_by = 0, game->m_chest_is_under = false;
    game_entities().m_player = {}, game_entities().m_first_player = {};
    game_entities().m_second_player = &ball, game_entities().m_player_is_stepping = true;
}

// What she has: 1, the High Jump Boots, 2, the Space Jump, 4, the Morph Ball, 8, the Spring Ball, 16, the Gravity Suit.
void fill(CInventoryComponent& bag, uint32_t has) {
    uint32_t bit = 1;
    for (const char* const item : {"ITEM_HIGH_JUMP_BOOTS", "ITEM_SPACE_JUMP", "ITEM_MORPH_BALL", "ITEM_SPRING_BALL", "ITEM_GRAVITY_SUIT", "ITEM_SPIDER_BALL"}) bag.set(StringId(item), (has & bit) != 0), bit <<= 1;
}

}  // namespace

// In place of the library's: nothing here is drawn on a screen, and only what is near her aim asks for it.
bool msr::game::find_on_screen(const Vector3& at, uint32_t, ScreenPoint& point) {
    if (screen_from) point = {crt::to_s32(crt::canonical(at.x - screen_from->x)), crt::to_s32(crt::canonical(at.y - screen_from->y))};
    return screen_from || all_on_screen;
}

int main() {
    crt::set_game_float_mode();
    build_classes();
    CTunableSamusGrappleMovementState::s_tunable.gravity_multiplier = 0.75f;
    listen_to_sounds();
    Cartridge rom, save;
    std::unique_ptr<file::Files> files;
    std::unique_ptr<ActorClasses> actors;
    std::unique_ptr<LevelShapes> level;
    std::unique_ptr<Blocks> blocks;
    std::unique_ptr<CCharClassMovementComponent> its_movement;
    std::unique_ptr<CCharClassCollisionComponent> its_colliders;
    CCharClass actor_class;
    GameClock clock;
    g_clock = &clock;
    std::unique_ptr<CEntity> entity;
    std::unique_ptr<Acting> acting;
    TestStick test_stick;
    static TestInput test_input;
    static Locked locked;
    static CInputComponent balls_input;
    struct BallsLife : CPlayerLifeComponent { HitResult hit(Hit&) override { return HitResult::kNothing; } } balls_life;
    CInventoryComponent bag;
    std::unique_ptr<CCharClassAimComponent> its_aim;
    CCharClassComponent its_gun;
    CAimComponent* aim = nullptr;
    CSamusGunComponent* gun = nullptr;
    CFireComponent* fires = nullptr;
    CCharClassComponent its_fire;
    std::unique_ptr<GameObject> game;
    Other other;
    float scale_now = 1;
    bool edges_hold = false;
    CCharClass boss_class;
    CEntity boss;
    g_drawer = static_cast<Drawer*>(std::calloc(1, sizeof(Drawer)));
    CCharacterMovement* movement = nullptr;
    CCollisionComponent* colliders = nullptr;
    struct Step {
        uint32_t what, a, b;
    } step;
    while (std::fread(&step, sizeof step, 1, stdin) == 1) {
        said.clear();
        std::string answer;
        switch (step.what) {
            case 'N': rom.files.clear(); continue;
            case 'F': {                                           // a file, a: its name's length
                const auto name = bytes(step.a);
                rom.files[std::string(name.begin(), name.end())] = bytes(step.b);
                continue;
            }
            case 'E': edges_hold = step.a != 0; continue;         // before she has an aim
            case 'l': {                                           // a level's walls
                acting.reset(), entity.reset(), other = {};
                g_level_blocks = nullptr, blocks.reset(), g_time_speed = 1;
                level = std::make_unique<LevelShapes>();
                g_level_shapes = level.get();
                if (!level->read_walls(bytes(step.a))) return 1;
                if (step.b) level->use_walls(StringId("collision"));
                else for (ColliderRow& row : level->m_walls) level->m_space.add(*row.m_collider);
                level->m_space.sort();
                continue;
            }
            case 'c': {                                           // a character
                const auto made = read_one<Made>();
                acting.reset(), entity.reset(), aim = nullptr, fires = nullptr;
                crt::seed_random(step.b);
                with_ball(game), g_looks_for_edges_alone = false;
                scale_now = made.scale;
                times_landed = 0, g_step_count = 1;
                rom.files["its.bmscd"] = bytes(step.a);
                actors.reset();
                files = file::start_files(&rom, &save);
                actors = std::make_unique<ActorClasses>(files->devices);
                its_movement = std::make_unique<CCharClassMovementComponent>();
                its_movement->name = StringId("MOVEMENT");
                its_movement->interval = made.interval;
                its_movement->friction = made.friction, its_movement->motion_speed = made.motion;
                its_colliders = std::make_unique<CCharClassCollisionComponent>();
                its_colliders->name = StringId("COLLISION");
                its_colliders->shapes.set("its.bmscd");
                its_colliders->m44 = made.follows != 0, its_colliders->m45 = made.in_tree != 0;
                entity = std::make_unique<CEntity>();
                entity->on = true, entity->waits_for_group = false;
                entity->mC0 = made.greatest;
                entity->place.take_scale({made.scale, made.scale, made.scale});
                auto its = std::make_unique<CCollisionComponent>();
                std::unique_ptr<CCharacterMovement> moves;
                if (made.player == 3) moves = std::make_unique<CMorphBallMovement>(), entity->actor_class = &actor_class, actor_class.users = 2, actor_class.scale = made.scale;
                else if (made.player == 2) moves = std::make_unique<CSamusMovement>(), entity->actor_class = &actor_class, actor_class.users = 2, actor_class.scale = made.scale;   // one is the test's, which keeps it
                else if (made.player) moves = std::make_unique<Player>(); else moves = std::make_unique<Character>();
                colliders = its.get(), movement = moves.get();
                its->take_settings(its_colliders.get(), false), moves->take_settings(its_movement.get(), false);
                entity->add(std::move(its)), entity->add(std::move(moves));
                colliders->start(), movement->start();
                test_stick.now = {}, fill(bag, 0);
                static SoundsNoted sounds;
                entity->ways[static_cast<size_t>(Way::kAudio)] = &sounds;
                if (made.player == 2) {
                    static CFXComponent& effects = *new CFXComponent;   // it stays to the end
                    entity->ways[static_cast<size_t>(Way::kInput)] = &test_stick, entity->ways[static_cast<size_t>(Way::kFX)] = &effects;
                    effects.entity = entity.get();
                }
                if (made.player == 3) entity->ways[static_cast<size_t>(Way::kInput)] = &balls_input, balls_life.m_hurts_in_flight = false, balls_input.m_is_deaf = false, balls_input.ignore_nothing(), balls_input.m_hearers.clear(), movement->prepare(), balls_look = std::make_unique<BallsLook>(*entity, dynamic_cast<CMorphBallMovement&>(*movement));
                if (entity->way(Way::kMovement) != movement || entity->way(Way::kCollision) != colliders) return 1;
                break;
            }
            case '=': {                                           // it is put on the ground there; how deep its model's middle is above that
                const auto place = read_one<Vector3>();
                CModelUpdaterComponent model;
                model.m_floor = read_one<float>();
                entity->ways[static_cast<size_t>(Way::kModelUpdater)] = &model;
                movement->stand_at(place);
                entity->ways[static_cast<size_t>(Way::kModelUpdater)] = nullptr;
                break;
            }
            case 'A': acting = std::make_unique<Acting>(*files, *entity, scale_now); break;
            case 'P': {                                           // an action by its name, a: flags
                const auto name = bytes(step.b);
                acting->part.play(StringId(reinterpret_cast<const char*>(name.data())), -1.0f, step.a);
                break;
            }
            case 'D': acting->part.step(read_one<float>()); break;
            case 'K': acting->part.mA4 = step.a; break;
            case 'M': {                                           // her model's step, a: 1, it is shown, 2, or steps unshown; b: it goes where she is first
                DrawnModel& model = acting->model.thing;
                g_drawer->m_speed = 1;
                model.m_shown = step.a & 1;
                if (step.b) model.move(entity->place);
                model.m_with_scene = true;
                model.step(read_one<float>(), step.a & 2);
                break;
            }
            case '1':                                             // what the ball hears, a: how many
                for (uint32_t left = step.a; left; --left) {
                    const auto action = read_one<uint32_t>(), event = read_one<uint32_t>();
                    dynamic_cast<CMorphBallMovement&>(*movement).m_hears.m_messages.push_back({.action = static_cast<PlayerAction>(action), .event = static_cast<InputEvent>(event), .value = read_one<float>()});
                }
                break;
            case '2': {                                           // its stick is forced, or no longer
                auto& ball = dynamic_cast<CMorphBallMovement&>(*movement);
                const auto x = read_one<float>(), y = read_one<float>();
                step.a ? ball.force_stick(x, y) : ball.free_stick();
                break;
            }
            case '3': {                                           // what only the test sets, a: 1, it rises off a wall, 2, nothing stops it, 4, its input is deaf
                auto& ball = dynamic_cast<CMorphBallMovement&>(*movement);
                ball.rises_off_wall = step.a & 1, ball.through_all = step.a & 2, balls_input.m_is_deaf = step.a & 4;
                ball.slides_seconds = read_one<float>(), ball.no_stick_seconds = read_one<float>(), ball.through_creatures_seconds = read_one<float>();
                ball.m220 = read_one<float>(), ball.before_samus_seconds = read_one<float>();
                break;
            }
            case '4': {                                           // its input ends or begins
                auto& ball = dynamic_cast<CMorphBallMovement&>(*movement);
                step.a ? ball.input_begins() : ball.input_ends();
                break;
            }
            case '5': {                                           // a hit throws it, a: the Diggernaut's
                static CEntity digger;
                static CManicMinerBotAIComponent its_ai;
                digger.ways[static_cast<size_t>(Way::kAI)] = &its_ai;
                dynamic_cast<CMorphBallMovement&>(*movement).thrown(read_one<Vector3>(), step.a ? &digger : nullptr);
                break;
            }
            case '8': {
                const Vector3 off = read_one<Vector3>(), toward = read_one<Vector3>(), at = entity->place.place();
                if (step.a && movement->kept_touch.m_collider) movement->kept_touch.m_contact.m_toward = toward;
                if (g_game) player_info().m_free_for = 1.0f;       // as the original's has it here
                Collider* const held = step.b && dynamic_cast<CMorphBallMovement&>(*movement).moves_as == BallWay::kHolds ? movement->kept_touch.m_collider.get() : nullptr;   // b: it is the Diggernaut's stunned head
                CCollisionComponent digger;
                CCollisionComponent* const whose = held ? std::exchange(held->m_part, &digger) : nullptr;
                if (held) digger.m_rows.emplace_back().m_collider.reset(held), digger.m_rows.back().m_kind = StringId("manicminerbotstunnedhead");
                dynamic_cast<CMorphBallMovement&>(*movement).thrown_by_bomb({crt::canonical(at.x + off.x), crt::canonical(at.y + off.y), crt::canonical(at.z + off.z)});
                if (held) held->m_part = whose, static_cast<void>(digger.m_rows.back().m_collider.release()), digger.m_rows.clear();
                break;
            }
            case '0': dynamic_cast<CMorphBallMovement&>(*movement).begin_boost(); break;
            case '$': {                                           // a wall is of a creature, whom a hit hurts, b: or not
                struct Life : CLifeComponent {
                    HitResult hit(Hit& by) override {
                        hits += "hit";
                        for (const float value : {by.m_damage, by.m_contact.m_at.x, by.m_contact.m_at.y, by.m_contact.m_at.z, by.m_contact.m_toward.x, by.m_contact.m_toward.y, by.m_contact.m_toward.z}) add_number(hits, value);
                        hits += " " + std::to_string(by.m_kinds) + " " + std::to_string(by.m_strength) + " " + std::to_string(by.m_contact.m_says) + " " + name_of(by.m_touched) + "\n";
                        return hurts ? HitResult::kHurt : HitResult::kNothing;
                    }
                    bool hurts = false;
                };
                static std::map<uint32_t, std::unique_ptr<CEntity>> creatures;
                auto its = std::make_unique<CEntity>();
                auto life = std::make_unique<Life>();
                auto part = std::make_unique<CCollisionComponent>();
                life->hurts = step.b != 0;
                Collider& wall = *level->m_walls[step.a].m_collider;
                wall.m_part = part.get();
                its->ways[static_cast<size_t>(Way::kLife)] = life.get();
                its->add(std::move(part)), its->add(std::move(life));
                creatures[step.a] = std::move(its);
                CTunablePlayerLifeComponent::s_tunable.morph_impulse_default_damage = read_one<float>();
                break;
            }
            case '6': dynamic_cast<CMorphBallMovement&>(*movement).dies(); break;
            case '7': movement->prepare(); break;
            case 'S': test_stick.now = {read_one<float>(), read_one<float>(), 0}, test_stick.now.length = read_one<float>(), test_input.m_x = test_stick.now.x, test_input.m_y = test_stick.now.y; break;
            case 'B':                                             // the jump button's messages, a: a digit of base 4 for each; b: the event of the stick's up and down after them, or 0
                for (uint32_t left = step.a; left; left /= 4)
                    dynamic_cast<CSamusMovement&>(*movement).m_hears.m_messages.push_back({.action = PlayerAction::kJump, .event = static_cast<InputEvent>(left % 4), .value = 1});
                if (step.b) dynamic_cast<CSamusMovement&>(*movement).m_hears.m_messages.push_back({.action = PlayerAction::kLook, .event = static_cast<InputEvent>(step.b), .value = read_one<float>()});
                break;
            case 'I':
                fill(bag, step.a), entity->ways[static_cast<size_t>(Way::kInventory)] = &bag;   // a: 1, the High Jump Boots, 2, the Space Jump, 4, the Morph Ball, 8, the Spring Ball, 32, the Spider Ball
                balls_life.m_cannot_be_hurt = step.b != 0;
                if (dynamic_cast<CMorphBallMovement*>(movement)) entity->ways[static_cast<size_t>(Way::kLife)] = &balls_life;
                break;
            case 'Y': {                                           // she has an aim and a gun, with five of the aim's settings
                its_aim = std::make_unique<CCharClassAimComponent>();
                its_aim->name = StringId("AIM"), its_gun.name = StringId("GUN");
                its_aim->laser_goes_after = read_one<float>(), its_aim->front_after_shot = read_one<float>();
                its_aim->front_after_slant = read_one<float>(), its_aim->front_after_second_gun = read_one<float>(), its_aim->analog_interp = read_one<float>();
                if (!game) game = std::make_unique<GameObject>(), g_game = game.get();
                game->m_game_time = 1;
                game->m_edges_hold = edges_hold, g_looks_for_edges_alone = !edges_hold;
                auto aims = std::make_unique<CAimComponent>();
                auto holds = std::make_unique<CSamusGunComponent>();
                aim = aims.get(), gun = holds.get();
                aims->take_settings(its_aim.get(), false), holds->take_settings(&its_gun, false);
                entity->add(std::move(aims)), entity->add(std::move(holds));
                aim->renew();
                break;
            }
            case 'G': {                                           // her gun part has a gun, the power beam's, and there is the part that fires
                CTunablePowerBeam& numbers = CTunablePowerBeam::s_tunable;
                numbers.damage = read_one<float>(), numbers.charge_damage_factor = read_one<float>(), numbers.boost_metroid_damage_factor = read_one<float>();
                numbers.source.kinds = read_one<uint32_t>(), numbers.heat = read_one<float>();
                auto beam = std::make_unique<CPowerBeamGun>();
                beam->m_entity = entity.get(), beam->m_between = read_one<float>();
                CTunableGun& back = CTunableGun::s_tunable;
                back.check_back_default_distance = read_one<float>(), back.check_back_analog_distance = read_one<float>();
                back.check_back_analog_fall_distance = read_one<float>(), back.check_back_hang_distance = read_one<float>();
                its_fire.name = StringId("FIRE");
                auto part = std::make_unique<CFireComponent>();
                fires = part.get();
                part->take_settings(&its_fire, false), entity->add(std::move(part));
                gun->m_gun = beam.get();
                gun->m_groups.resize(1), gun->m_groups[0].push_back(std::move(beam));
                g_shots = Shots();
                gun->m_gun->m_charges = step.a != 0, bag.set(StringId("ITEM_WEAPON_CHARGE_BEAM"), step.b != 0);
                entity->ways[static_cast<size_t>(Way::kInventory)] = &bag;
                gun->prepare();
                break;
            }
            case '9': {                                           // her charge, a: 1, it is full at once, 2, it is another number of seconds
                const auto seconds = read_one<float>();
                if (step.a & 2) gun->m_charge = seconds;
                if (step.a & 1) gun->fill_charge();
                break;
            }
            case 'g':                                             // what her gun hears, digits of base 4 for each event: a of the fire button, b of the jump's
                gun->m_hears.m_messages.clear();
                for (uint32_t left = step.a; left; left /= 4) gun->m_hears.m_messages.push_back({.action = PlayerAction::kFire, .event = static_cast<InputEvent>(left % 4), .value = 1});
                for (uint32_t left = step.b; left; left /= 4) gun->m_hears.m_messages.push_back({.action = PlayerAction::kJump, .event = static_cast<InputEvent>(left % 4), .value = 1});
                break;
            case 'Z': gun->CGunComponent::step(read_one<float>()); break;   // what all guns do, as the original's here; her own on top of it is in spin_attack
            case 'q': {                                           // what waits is fired, and all shots fly
                const auto delta = read_one<float>();
                const float speed = movement->real_speed.y;
                if (step.a) movement->real_speed.y = std::numeric_limits<float>::quiet_NaN();   // a: she is said to move with a speed that is no number
                fires->step(delta);
                movement->real_speed.y = speed;
                g_shots.step(delta);
                break;
            }
            case 'H': {                                           // what her aim hears, a: 1, 2, the free aim's stick, 4, its button; b: the event
                const auto x = read_one<float>(), y = read_one<float>();
                const auto hears = [&](PlayerAction action, float value) { aim->m_hears.m_messages.push_back({.action = action, .event = static_cast<InputEvent>(step.b), .value = value}); };
                if (step.a & 1) hears(PlayerAction::kAimX, x);
                if (step.a & 2) hears(PlayerAction::kAimY, y);
                if (step.a & 4) hears(PlayerAction::kAim, 1);
                break;
            }
            case '*': {                                           // whom she may be locked on, a: 1, it has life, 2, actions, 4, a joint to aim at, 8, a model, 16, she is from now on, 32, no longer, 64, it is gone, 128, an action of hers says so; b: its state
                test_input.of = &test_stick, entity->ways[static_cast<size_t>(Way::kInput)] = &test_input;
                const float x = read_one<float>(), y = read_one<float>(), z = read_one<float>();
                locked.entity.place.put_at({x, y, z}), locked.entity.place.take_angles({0, read_one<float>(), 0});
                locked.life.m_dead_for = read_one<float>(), locked.life.m_state = static_cast<CLifeComponent::State>(step.b & 3);
                static CFrozenComponent ice;
                ice.m_state = static_cast<CFrozenComponent::State>(step.b >> 2), locked.entity.ways[static_cast<size_t>(Way::kFrozen)] = &ice;
                its_aim->lock_on_interp = read_one<float>(), its_aim->lock_on_prediction = read_one<float>(), its_aim->lock_after_dead = read_one<float>();
                locked.own.m_lock_node = StringId(step.a & 4 ? "joint1" : ""), locked.ai.m_own = &locked.own;
                const auto part = [&](Way way, uint32_t bit, CComponent* its) { locked.entity.ways[static_cast<size_t>(way)] = step.a & bit ? its : nullptr; };
                part(Way::kLife, 1, &locked.life), part(Way::kAnimation, 2, &acting->part), part(Way::kModelUpdater, 8, &acting->model), part(Way::kAI, ~0u, &locked.ai);
                if (auto& names = acting->part.m_tree->m_named; names.size() == 2)      // the upper half goes by "FullBody" too, which that one is asked for
                    names.push_back(std::make_unique<AnimationTree::Named>(names[0]->nodes, StringId("FullBody")));
                if (step.a & 16) aim->lock_on(&locked.entity);
                if (step.a & 32) aim->let_go_when_hurt();
                if (step.a & 64) locked.entity.m_link.renew();
                if (step.a & 128) aim->happened(111, nullptr);
                break;
            }
            case '&': {                                           // near_aims.py: what is near her aim, a: how many; b: 1, she fires, 2, it goes there by itself, 4, by the whole of what she does as she fires, 8, her laser
                its_aim->auto_aim_length = read_one<float>();
                aim->m_auto_aim_width = read_one<float>(), aim->m_auto_aim_cone_length = read_one<float>();
                aim->m_side = read_one<float>(), aim->m_closed[0].from = read_one<float>(), aim->m_closed[0].to = read_one<float>();
                aim->m_free_x = read_one<float>(), aim->m_free_y = read_one<float>(), aim->m_smooth_x = read_one<float>(), aim->m_smooth_y = read_one<float>();
                AutoAim& near = aim->m_near;
                near.off = read_one<float>(), near.off_to = read_one<float>(), near.asked = read_one<float>();
                read_one<Vector3>(), near.who = {};
                aim->m_auto_aim = step.b & 2;
                std::vector<std::unique_ptr<NearOne>> ones;
                std::vector<CEntity*> creatures;
                for (uint32_t i = 0; i < step.a; ++i) {
                    NearOne& one = *ones.emplace_back(std::make_unique<NearOne>());
                    const auto kind = read_one<uint32_t>(), layers = read_one<uint32_t>(), bits = read_one<uint32_t>();
                    const auto at = read_one<Vector3>();
                    const auto numbers = read_one<std::array<float, 4>>();
                    if (!(bits & 16) || creatures.empty()) {
                        creatures.push_back(&one.entity);
                        one.view.away = !(bits & 4);
                        one.entity.ways[static_cast<size_t>(Way::kModelUpdater)] = &one.view;
                        if (bits & 2) one.entity.ways[static_cast<size_t>(Way::kAI)] = &one.ai;
                    }
                    one.part.entity = creatures.back();
                    if (kind == 0) {
                        auto box = std::make_unique<BoxShape>();
                        box->m_least = {numbers[0], numbers[1]}, box->m_most = {numbers[2], numbers[3]}, one.collider.m_shape = std::move(box);
                    } else if (kind == 1) {
                        auto circle = std::make_unique<CircleShape>();
                        circle->m_middle = {numbers[0], numbers[1]}, circle->m_radius = numbers[2], one.collider.m_shape = std::move(circle);
                    } else {
                        auto capsule = std::make_unique<CapsuleShape>();
                        capsule->m_middle = {numbers[0], numbers[1]}, capsule->m_half_length = numbers[2], capsule->m_radius = numbers[3], one.collider.m_shape = std::move(capsule);
                    }
                    one.collider.m_layers = static_cast<uint16_t>(layers), one.collider.m_place = place_and_scale(at, {1, 1, 1});
                    one.collider.m_in_tree = bits & 8, one.collider.m8A = bits & 32, one.collider.m_part = &one.part;
                    one.collider.m_whose = bits & 1 ? Whose::kEntitys : Whose::kNobodys;
                    level->m_space.add(one.collider);
                }
                level->m_space.sort();
                const AimState now = aim->m_state;
                if (step.b & 8) {
                    const auto asked = read_one<LaserAsked>();
                    for (const auto& one : ones) one->entity.place.put_at({one->collider.m_place.rows[0][3], one->collider.m_place.rows[1][3], 0}), one->entity.mCC = {asked.size.x, asked.size.y, 0}, one->entity.mD8 = asked.size.z;
                    static const StringId kNames[] = {StringId("Hit"), StringId("GrapplePoint"), StringId("CollisionHitLeft"), StringId("CollisionHitRight"), StringId()};
                    for (size_t i = 0; i < ones.size(); ++i) {
                        NearOne& one = *ones[i];
                        one.collider.m_name = kNames[(i + asked.names) % 5], one.its_point.m_kind = static_cast<GrappleKind>(asked.kind);
                        one.entity.place.take_angles({0, asked.turned, 0});
                        if (asked.kind) one.entity.parts.append(&one.point);
                    }
                    said.clear(), step_laser(*aim, *acting, asked), answer = "laser" + said + "\n", said.clear();
                    aim->m_state = now;
                    for (const auto& one : ones) level->m_space.remove(one->collider);
                    level->m_space.sort();
                    break;
                }
                all_on_screen = true;
                if (step.b & 4) aim->m_state = AimState::kFree, aim->about_to_fire(CPowerBeamGun());
                else aim->asked_angle(near, step.b & 1);
                all_on_screen = false, aim->m_state = now;
                const auto whom = std::find(creatures.begin(), creatures.end(), near.who.get());
                answer = "near", said.clear();
                say(near.off, near.off_to, near.asked, near.way.x, near.way.y, near.way.z, near.target_at.x, near.target_at.y, near.target_at.z);
                say(static_cast<uint32_t>(whom == creatures.end() ? 0 : whom - creatures.begin() + 1), near.from.x, near.from.y, near.from.z);
                for (const Vector3& edge : near.edges) say(edge.x, edge.y, edge.z);
                say(aim->m_free_angle), answer += said + "\n", said.clear();
                for (const auto& one : ones) level->m_space.remove(one->collider);
                level->m_space.sort();
                break;
            }
            case 'V': {
                const auto delta = read_one<float>();
                aim->step(delta), game->m_game_time += delta;
                break;
            }
            case 'W': {                                           // her gun, b: 1, the first, 2, 4, 32, three of its fields; an event of an action, a: its kind
                if (step.a == 19) {                               // the Space Jumps of this spin; whether she has effects
                    auto& samus = dynamic_cast<CSamusMovement&>(*movement);
                    const auto jumps = std::exchange(samus.space_jumps, read_one<int32_t>());
                    CFXComponent effects;
                    HeldEffect held(std::make_unique<BallsEffect>(), HeldEffect::kOfParticles | kNoPass);
                    effects.entity = entity.get(), effects.m_kept.push_back({.m_effect = &held, .m_name = StringId("highjump")});
                    CComponent*& way = entity->ways[static_cast<size_t>(Way::kFX)];
                    CComponent* const before = std::exchange(way, read_one<int32_t>() ? &effects : nullptr);
                    read_one<int32_t>();
                    samus.happened(19);
                    way = before, samus.space_jumps = jumps;
                    said += "high jump", say(uint32_t((effects.m_kept[0].m_was_on || held.m_object.m_on) && static_cast<BallsEffect&>(held.m_object).restarts == 1)), said += "\n";
                    effects.m_kept.clear();
                    break;
                }
                if (step.a == 76) {                               // b: 1, it says how long, 2, as a whole number, 4, whether she keeps her look, 8, that she does
                    NamedValues says;
                    const auto seconds = read_one<float>();
                    if (step.b & 2) says.set(StringId("Time"), static_cast<int32_t>(seconds));
                    else if (step.b & 1) says.set(StringId("Time"), seconds);
                    if (step.b & 4) says.set(StringId("LockViewDirChange"), (step.b & 8) != 0);
                    dynamic_cast<CSamusMovement&>(*movement).hold_side(says);
                    break;
                }
                const auto since = read_one<float>(), front = read_one<float>();
                gun->mA8 = read_one<float>();
                gun->m_uses_first = step.b & 1, gun->mA6 = (step.b & 2) != 0, gun->mC8 = (step.b & 4) != 0, gun->mAC = (step.b & 32) != 0;
                gun->mB0 = step.b & 64 ? 2 : 0, gun->mDA = (step.b & 128) != 0;
                if (step.b & 8) aim->m_since_shot = since;
                if (step.b & 16) aim->m_front_seconds = front;
                NamedValues none;
                if (step.a == 182) dynamic_cast<CSamusMovement&>(*movement).lower_gun();
                else if (step.a == 4 || step.a == 161 || step.a == 169) dynamic_cast<CSamusMovement&>(*movement).happened(static_cast<int16_t>(step.a));
                else if (step.a) aim->happened(static_cast<int16_t>(step.a), &none);
                break;
            }
            case 'L': level->m_walls[step.a].m_collider->set_layers(uint16_t(step.b)); break;       // a wall is on other layers
            case '%': level->m_walls[step.a].m_collider->m_place = read_one<Matrix>(); break;       // a wall is turned
            case 'U': level->m_walls[step.a].m_collider->m_whose = Whose::kEntitys; break;          // a wall is someone's
            case ',': {                                           // the ball that she could be goes about in one of her own colliders
                static CMorphBallMovement balls;
                balls.m_usual = colliders->find(StringId("Ball"));
                game_entities().m_second_player->ways[static_cast<size_t>(Way::kPlayerMovement)] = &balls;
                balls.entity = game_entities().m_second_player.get();
                break;
            }
            case 'b': colliders->begin_play(), movement->begin_play(); break;
            case 'o':
                step.a ? colliders->turned_on() : colliders->turned_off();
                if (step.a) movement->turned_on();
                else if (dynamic_cast<CMorphBallMovement*>(movement)) movement->turned_off();
                break;
            case 'p': entity->put_at(read_one<Vector3>()); break;
            case 'f': entity->face(read_one<Vector3>()); break;
            case 's': movement->stop(true); break;
            case '^': movement->stops_playing(entity.get()); break;   // the ball takes her place
            case 'j': case 'J': {                                 // at a start point: while the level is loaded, or after it
                if (!game) game = std::make_unique<GameObject>(), g_game = game.get();
                CEntity start;
                CCharClassComponent its;
                its.name = StringId("STARTPOINT");
                auto part = std::make_unique<CStartPointComponent>();
                CStartPointComponent& point = *part;
                part->take_settings(&its, false);
                start.add(std::move(part));
                start.place.put_at(read_one<Vector3>());
                start.place.take_angles(read_one<Vector3>());
                CModelUpdaterComponent model;
                model.m_floor = read_one<float>();
                entity->m38 = step.b;
                FunctionCall call;
                const auto given = bytes(step.a);
                call.arguments.write(given.data(), step.a);
                point.set_scenario_params(call.arguments);
                const String camera = point.camera;
                point.camera.clear();                             // there is no game here that has cameras
                if (step.what == 'J') {
                    if (model.m_floor != 0) entity->ways[static_cast<size_t>(Way::kModelUpdater)] = &model;
                    start_at(*entity, start);
                    entity->ways[static_cast<size_t>(Way::kModelUpdater)] = nullptr;
                } else {
                    Space none(StringId("none"));
                    if (put_at_start(*entity, start, none)) return 1;
                }
                call.function = StringId("OnTeleport");
                call.m30 = true;
                answer = std::string("point ") + point.on_teleport.c_str() + "|" + camera.c_str();
                const int32_t answered = point.call(call);
                say(point.camera_at_once, point.to_ground, point.m5A, answered);
                answer += said + "|" + point.on_teleport.c_str() + "\n", said.clear();
                break;
            }
            case 'k': {
                Blackboard none;
                step.a == 0 ? movement->renew() : step.a == 1 ? movement->player_is_reset(none) : movement->level_changed();
                break;
            }
            case 'x': {                                           // out of its scenario
                const float now = 0;
                EntityLists lists(now);
                ScenarioEntities scenario(lists);
                movement->left(scenario);
                break;
            }
            case 'v': movement->set_speed(read_one<Vector3>()); break;
            case 'w': {                                           // the way asked for, and what only the test sets
                const auto to = read_one<Vector3>(), look = read_one<Vector3>();
                const auto much = read_one<float>();
                movement->ask_for(&to, &look, &much);
                movement->more_speed = read_one<Vector3>();
                movement->m1B4 = read_one<float>();
                if (auto* p = dynamic_cast<CPlayerMovement*>(movement)) p->m220 = movement->m1B4;
                movement->has_gravity = step.a != 0;
                break;
            }
            case 'n': {                                           // a call by name, a: it is told something
                FunctionCall call;
                const auto name = bytes(step.b);
                const auto values = read_one<std::array<uint32_t, 4>>();
                call.function = StringId(reinterpret_cast<const char*>(name.data()));
                call.m30 = step.a != 0;
                if (call.m30) call.arguments.write(&values, sizeof values);
                const int32_t answered = movement->call(call);
                std::array<uint32_t, 4> left{};
                const uint32_t size = call.arguments.size();
                call.arguments.move_to(0), call.arguments.read(&left, sizeof left);
                say(answered, size, left[0], left[1], left[2], left[3]);
                answer = "answered" + said + "\n", said.clear();
                break;
            }
            case 'a': {                                           // a collider more, from a call's bytes
                FunctionCall call;
                const auto given = bytes(step.a);
                call.arguments.write(given.data(), step.a);
                call.arguments.move_to(0);
                if (!call_function(*colliders, StringId("CreateCollider"), call.arguments)) return 1;
                const ColliderRow& row = colliders->m_rows.back();
                std::vector<uint8_t> after(step.a);
                const uint32_t rest = call.arguments.read(after.data(), step.a);
                say(rest, row.m_layers, row.m_collider->m8A, row.m_collider->m_in_tree), said += "\n";
                say_shape(row.m_collider->m_shape.get());
                answer = "created " + std::string(row.m_name.c_str()) + "|" + row.m_kind.c_str() + "|" + row.m_bone.c_str() + said, said.clear();
                break;
            }
            case 'O': {                                           // a place with room for it, a: the layers
                Vector3 at = read_one<Vector3>();
                CTunableCharacterMovement::s_tunable.fix_position_default_tolerance = 42;
                const bool found = movement->find_room(at, uint16_t(step.a));
                say(found, at.x, at.y, at.z);
                answer = "room" + said + "\n", said.clear();
                break;
            }
            case 'd': {                                           // down to the ground
                const auto from = read_one<Vector3>();
                const auto below = read_one<float>();
                bool touches = false;
                Touch touch;
                const Vector3 at = dynamic_cast<CPlayerMovement&>(*movement).drop_from(from, below, &touches, &touch);
                say(touches, at.x, at.y, at.z), say_touch("dropped", touch);
                answer = said, said.clear();
                break;
            }
            case 'C':                                             // the other one of two
                std::swap(files, other.files), std::swap(actors, other.actors), std::swap(its_movement, other.its_movement), std::swap(its_colliders, other.its_colliders);
                std::swap(entity, other.entity), std::swap(movement, other.movement), std::swap(colliders, other.colliders);
                if (step.a) continue;                             // which isn't made yet
                break;
            case 'z': {                                           // Samus is the character now, the ball the other. a: 1, to Samus, 2, to the ball; b: bits
                if (!game) game = std::make_unique<GameObject>(), g_game = game.get();
                EntityLists& lists = game_entities();
                for (CEntity* const each : {entity.get(), other.entity.get()})
                    each->mC0 = read_one<float>(), each->mC8 = read_one<float>(), each->mCC.y = read_one<float>(), each->mD8 = read_one<float>();
                lists.m_first_player = entity.get(), lists.m_second_player = other.entity.get();
                lists.m_player = step.b & 1 ? other.entity.get() : entity.get();
                lists.m_player_is_stepping = step.b & 128;
                static SubAreas areas;
                g_sub_areas = &areas, areas.m_crossing = step.b & 2 ? SubAreas::Crossing::kFaded : SubAreas::Crossing::kNone;
                if (balls_look && step.b & 1) balls_look->held[3]->set_on(true), balls_look->held[4]->set_on(true);
                const bool to_place = step.b & 4, forced = step.b & 8;
                const auto how = static_cast<StandsUp>(step.b >> 8);
                const StringId action = step.b & 32 ? StringId("mb2climb") : StringId();
                if (step.a & 4) game->m_change = PlayerChange(step.a & 3), game->m_change_is_forced = true;      // as if it had been asked for before
                RoomForSamus room;
                const bool found = find_room_for_samus(lists, room, step.b & 16);
                const Vector3 apart[] = {from_samus_to_ball(lists, dynamic_cast<CPlayerMovement&>(*movement)), from_ball_to_samus(lists, dynamic_cast<CPlayerMovement&>(*other.movement), false),
                                         from_ball_to_samus(lists, dynamic_cast<CPlayerMovement&>(*other.movement), true)};
                (step.a & 3) == 1 ? ask_for_samus(*game, to_place, forced, how, action, step.b & 16) : ask_for_ball(*game, to_place, forced);
                if (lists.m_player_is_stepping) {
                    say(uint32_t(game->m_change), uint32_t(game->m_change_how), game->m_change_to_place, game->m_change_is_forced, game->m_change_tries_both);
                    change_player(*game, lists);
                }
                say(found), say_all({room.place}), say(room.near_ground, room.on_ground);
                say_all({apart[0], apart[1], apart[2]});
                say(lists.m_player.get() == other.entity.get(), entity->on, other.entity->on, uint32_t(game->m_change), dynamic_cast<CSamusMovement&>(*movement).since_ball_seconds);
                const bool stood_up = step.b & 1 && lists.m_player.get() == entity.get();
                answer = "change" + said + " begins " + (stood_up ? stands_up_with(how, to_place && room.on_ground, action).c_str() : "") + "\n";
                said.clear();
                g_sub_areas = nullptr;
                lists.m_player = lists.m_first_player = lists.m_second_player = nullptr;
                break;
            }
            case 'Q':                                             // the level's blocks, all of them on
                blocks = std::make_unique<Blocks>(level->m_space);
                g_level_blocks = blocks.get();
                if (!blocks->read(bytes(step.a))) return 1;
                while (!blocks->turn_group(StringId("bg_all"), true)) {}
                break;
            case 'X': g_time_speed = read_one<float>(); break;
            case 'T': blocks->step(read_one<float>()); break;     // the blocks' time
            case 'R':                                             // the broken ones are back
                for (const auto& group : blocks->m_groups)
                    for (Block& one : group->m_blocks)
                        if (one.m_state == BlockState::kBroken) blocks->set_state(one, BlockState::kStanding, false);
                break;
            case '}':                                             // her gun part has the Screw Attack on, or not
                if (!entity->ways[static_cast<size_t>(Way::kGun)]) {
                    auto holds = std::make_unique<CSamusGunComponent>();
                    gun = holds.get();
                    entity->add(std::move(holds));
                    entity->ways[static_cast<size_t>(Way::kGun)] = gun;
                }
                gun->m_screw = step.a != 0;
                break;
            case 't': ++g_step_count, colliders->step(read_one<float>()); break;
            case 'e': level->m_space.sort(); break;
            case 'u': clock.m_delta = read_one<float>(), movement->step(clock.m_delta); break;   // a whole step of Samus's
            case '~': {                                           // what slows whoever plays, a: how many places; b: 1, the chest is under, 2, in water, 4, this one plays, 8, 16, into one more water, out of one
                game->m_waters = step.b >> 1 & 1, game->m_slowed_by = int32_t(step.a), game->m_chest_is_under = step.b & 1;
                game_entities().m_first_player = entity.get(), game_entities().m_player = step.b & 4 ? entity.get() : nullptr;
                set_slowed_time(read_one<float>()), CTunablePlayerMovement::s_tunable.slow_down_impulse_factor = read_one<float>();
                CTunableMorphBallMovement& its = CTunableMorphBallMovement::s_tunable;
                for (float* const each : {&its.water_bomb_first_impact_factor, &its.water_bomb_second_impact_factor, &its.water_bomb_third_impact_factor, &its.water_bomb_fourth_impact_factor,
                                          &its.water_bomb_fifth_impact_factor}) *each = read_one<float>();
                if (step.b & 8) go_into_water(nullptr);
                if (step.b & 16) come_out_of_water(nullptr);
                break;
            }
            case '!':                                             // the roar of the Metroid Queen blows, a: or no longer; for how long already
                if (!game) game = std::make_unique<GameObject>(), g_game = game.get(), game->m_game_time = 1;
                game->m_wind = step.a, game->m_wind_for = read_one<float>();
                break;
            case 'r': {                                           // what else she has, that only the test sets
                auto& samus = dynamic_cast<CSamusMovement&>(*movement);
                samus.rise = read_one<float>(), samus.other_rise = read_one<float>(), samus.other_rise_seconds = read_one<float>();
                samus.to_other_rise = read_one<float>(), samus.to_usual_rise = read_one<float>(), samus.through_creatures_seconds = read_one<float>();
                break;
            }
            case 'y': {                                     // the boss who came out of the store, a: there is one; its class
                const auto name = bytes(step.b);
                boss_class.name = StringId(reinterpret_cast<const char*>(name.data())), boss_class.users = 2;
                boss.actor_class = &boss_class;
                game_entities().m_boss = step.a ? &boss : nullptr;
                break;
            }
            case 'h': case 'i': {                                 // an edge that she touches, a: 1 and which wall, b: 1, one was found before, 2, the wall is someone's, 4, a block's; or the step up from it
                auto& samus = dynamic_cast<CSamusMovement&>(*movement);
                const Vector3 way = samus.way, look = samus.look;
                const float how_much = samus.how_much;
                StepFrame frame;
                samus.m_at_low_edge = step.b & 1;
                if (step.what == 'i') {
                    samus.m_low_edge_from = read_one<Vector3>(), samus.m_low_edge_look = read_one<Vector3>(), samus.look = read_one<Vector3>();
                    frame.from = frame.to = entity->place;
                    frame.m60 = frame.carried = {1, 2, 3}, frame.turn = scale_matrix(2, 2, 2);
                    said += "steps up", say(samus.step_up(frame)), say_place(frame.from.matrix()), say_place(frame.to.matrix()), say_place(frame.turn), say_all({frame.m60, frame.carried}), said += "\n";
                } else {
                    MoveState state;
                    Collider* const on = step.a ? level->m_walls[step.a - 1].m_collider.get() : nullptr;
                    const Whose whose = on ? on->m_whose : Whose::kNobodys;
                    if (on && step.b & 6) on->m_whose = step.b & 2 ? Whose::kEntitys : Whose::kBlocks;
                    state.m_ground.m_collider = on;
                    state.m_place = read_one<Vector3>();
                    auto& at = state.m_ground.m_contact;
                    at.m_at = read_one<Vector3>(), at.m_toward = read_one<Vector3>(), at.m_normal = read_one<Vector3>();
                    samus.look = read_one<Vector3>(), samus.way = read_one<Vector3>(), samus.how_much = read_one<float>();
                    state.m_carried_speed.x = read_one<float>(), state.m_way_speed.x = read_one<float>();
                    said += "low edge found", say(samus.find_low_edge(state)), said += "\n";
                    if (on) on->m_whose = whose;
                }
                samus.way = way, samus.look = look, samus.how_much = how_much;
                break;
            }
            case 'm': {                                           // a step, a: option m0C, b: rounds
                const auto delta = read_one<float>();
                const auto scale = read_one<float>();
                const auto carried = read_one<Vector3>();
                const auto turn = read_one<Matrix>();
                movement->step(delta);
                movement->start_over_from_here();
                movement->add_gravity();
                StepFrame frame;
                frame.seconds = delta, frame.carried = carried, frame.turn = turn;
                frame.from = frame.to = entity->place;
                frame.go(scale, movement->speed, movement->added);
                Collider* const its = movement->collider();
                MoveState state;
                if (its) {
                    MoveOptions options;
                    options.m_rounds = step.b, options.m_leaves_ground = true, options.m0C = step.a, options.m_thing = its;
                    options.m_layers = options.m_pushing = movement->stopping_too, options.m_pushing_last = movement->stopping;
                    Motion motion;
                    motion.m_seconds = delta, motion.m_place = frame.from.place(), motion.m_more_speed = movement->more_speed;
                    motion.m_speed = movement->speed, motion.m_added = movement->added, motion.m_carried = frame.carried;
                    const Moved moved = move(options, motion, &state, movement);
                    frame.to.put_at(moved.m_place);
                    movement->speed = moved.m_speed, movement->added = moved.m_added;
                    if (!movement->on_ground) movement->find_crushing(state);
                }
                frame.put(*entity);
                movement->find_real_speed(delta);
                if (state.m_ground.m_collider && movement->speed.y <= 0.001f) {
                    movement->on_ground = true;
                    movement->ground_changed();
                    movement->keep_touch(state.m_ground);
                } else {
                    movement->leave_ground();
                }
                movement->end_fall();
                break;
            }
            default: return 1;
        }
        say_movement(*entity, *movement, *colliders);
        if (blocks) say_blocks(*blocks);
        if (dynamic_cast<const CSamusMovement*>(movement)) say_shared_effects();
        if (acting) say_actions(acting->part);
        if (acting && aim) say_aim(*aim, acting->part);
        if (fires) say_gun(*gun, *fires), say_shots();
        said += answer, said += sounds_asked, sounds_asked.clear();
        const uint32_t size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
}
