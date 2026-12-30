// The Diggernaut's rocks and the laser that goes with them, on the requests of tests/world/diggernaut_rocks.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <cstdlib>
#include <iostream>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/camera/camera_presets.h"
#include "game/collision/space.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/model_effect_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/declare.h"
#include "game/resource/model_file.h"
#include "game/tunables/enemy_tunables.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_classes.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/diggernaut_rock.h"
#include "game/world/diggernaut_rocks.h"
#include "game/world/enemy_life.h"
#include "game/world/fx_component.h"
#include "game/world/item_life.h"
#include "game/world/spawn_point.h"
#include "effects_noted.h"
#include "made_up_actions.h"
#include "made_up_joints.h"
#include "sounds_noted.h"
#include "spit_stand_ins.h"

extern "C" {
#include "lauxlib.h"
}

namespace {

std::vector<int32_t> drawn;                          // what comes next of random numbers, the next one last
void put(const Vector3& v) { std::printf(" %x %x %x", bits(v.x), bits(v.y), bits(v.z)); }

struct Shake : CCameraFX {
    explicit Shake(const char* name) { id = StringId(name); }
    void start() override {
        if (is_told) std::printf("shakes %s", id.c_str()), put(direction), std::puts("");
    }
    bool is_told = false;
};

struct Head : CLookAtPosControl {
    Head() { m_control = std::make_unique<JointControl>(); }
    void started() override { m_control->m04 = 1, std::puts("head turned on"); }
    void stopped() override { m_control->m04 = 0, std::puts("head turned off"); }
};

struct Life : CLifeComponent {
    const CEntity* by = nullptr;
    HitResult hit(Hit& hit) override {
        std::printf("hurts by %d with %x %x %s\n", hit.m_by == by, bits(hit.m_damage), hit.m_kinds, hit.m_damage_name.c_str());
        return HitResult::kHurt;
    }
    void has(float life) { m_life = m_most = life; }
};
struct Whoever : CLifeComponent {
    HitResult hit(Hit&) override { return HitResult::kHurt; }
};
struct RocksLife : CItemLifeComponent {
    void has(float life) { m_life = m_most = life; }
};

struct Part : CManicMinerBotAttackComponent {
    bool may_start(const StringId&, uint32_t) const override { return true; }
    bool start_attack(float seconds, const StringId& action, uint32_t flags, bool, int32_t) override { return std::printf("attacks %s %x %x\n", action.c_str(), bits(seconds), flags), true; }
    void end_attack() override { std::puts("ends"); }
};
struct Other : CAttack {
    bool may_be_chosen(const AttackAsked&, int32_t) const override { return may; }
    bool may = false;
};
struct Rocks : CManicMinerBotRockThrowingAttack {
    bool may_be_chosen(const AttackAsked&, int32_t) const override { return false; }
};

constexpr uint32_t kMaterials = 2;
constexpr const char* kModels[] = {"laser00", "lasertarget", "innertarget"};
constexpr const char* kParticles[] = {"laserblast", "eyecharge"};

resource::ModelMaterial file_of(const char* name) {
    resource::ModelMaterial its{};
    return its.name = name, its;
}
// A model of so many materials without anything to draw.
void add_materials(ModelObject& model, const resource::ModelMaterial& file, uint32_t count) {
    model.m_materials.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        model.m_materials[i].m_from = &file;
        for (int k = 0; k < 3; ++k) model.m_materials[i].m_mix[k] = model.m_mix[i][k];
    }
}

struct Creature {
    CCharClassManicMinerBotAIComponent settings;
    CManicMinerBotAIComponent ai;
    Part attacks;
    CCharClassManicMinerBotRockThrowingAttack its;
    CCharClassAttack others;
    Rocks rocks;
    Other other;
};

struct Rock : CManicMinerBotRockMovement {
    void show_hit(const Vector3& at, const Vector3& angles, const Vector3& scale, const StringId& name) override {
        if (is_told) std::printf("shows '%s'", name.c_str()), put(at), put(angles), put(scale), std::puts("");
    }
    bool is_told = true;
};

}  // namespace

int32_t msr::crt::random() {
    const int32_t its = drawn.empty() ? 0 : drawn.back();
    if (!drawn.empty()) drawn.pop_back();
    return its;
}
void msr::crt::seed_random(uint32_t) {}

int main() {
    build_classes();
    crt::set_game_float_mode();
    CTunableCharClassAttackComponent::s_tunable.set_defaults();
    CTunableAbilityPhaseDisplacement::s_tunable.set_defaults();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();                  // making an entity collects the scripts' garbage
    // All of these stay to the end.
    Actor file("manicminerbotrock", "CManicMinerBotRockMovement");
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    ActorClasses& classes = *new ActorClasses(files);
    classes.load(StringId("manicminerbotrock"), "memory:manicminerbotrock");
    g_actor_classes = &classes;

    CEntity &entity = *new CEntity, &hers = *new CEntity, &camera = *new CEntity, &point = *new CEntity;
    entity.on = hers.on = true, entity.waits_for_group = false;
    MadeUpActions& actions = *new MadeUpActions(entity, {"relax", "throws", "throwsleft", "throwsright", "ends", "endsleft", "endsright"});
    actions.m_node.m_who = "";
    static const AnimationTreeFile::Part named{.name = StringId("head")};
    Head& head = *new Head;
    head.m_part = &named;
    actions.m_tree.m_controls.push_back(std::unique_ptr<CBoneControl>(&head));
    MadeUpJoints& body = *new MadeUpJoints({"C02_HeadRing_SKN"});
    body.m_part.entity = &entity;

    CFXComponent& effects = *new CFXComponent;
    effects.entity = &entity;
    const resource::ModelMaterial of_effects = file_of("its material"), of_rock = file_of("mp_hazbubblemtl00");
    SoundsNoted& sounds = *new SoundsNoted;
    sounds.entity = &entity;

    camera.ways[size_t(Way::kCamera)] = new CCameraComponent;
    game_entities().m_waiting.push_back(&camera);
    Shake *const first = new Shake("MANIC_MINER_BOT_ROCK_THROWING_INIT"), *const lasting = new Shake("MANIC_MINER_BOT_ROCK_THROWING");
    g_camera_presets.push_back(first), g_camera_presets.push_back(lasting);

    auto& spawns = *new CSpawnPointComponent;
    auto& name = *new CCharClassComponent;
    name.name = StringId("SPAWNPOINT");
    spawns.settings = &name, spawns.entity = &point, point.name = entity.made_by = StringId("a point"), point.parts.append(&spawns);
    game_entities().m_waiting.push_back(&point);
    const std::vector<CEntity*> usual(game_entities().m_waiting.begin(), game_entities().m_waiting.end());
    Collider arena[2];

    Hers& her_moves = *new Hers;
    Life &her_life = *new Life, &its_life = *new Life;
    her_life.by = &entity, her_life.entity = her_moves.entity = &hers, its_life.entity = &entity;
    hers.ways[size_t(Way::kMovement)] = &her_moves, hers.ways[size_t(Way::kLife)] = &her_life;

    Creature* now = nullptr;
    std::optional<Walled> level;
    const auto say = [&] {
        Rocks& its = now->rocks;
        std::printf("is %x %d %d %x %x", bits(its.m_until_wave), its.m_waves, its.m_from_left, bits(its.m_laser_for), bits(its.m_shaken_for));
        put(its.m_aim), put(its.m_aim_speed);
        std::printf(" %x %x %d %x %x %d %d %d %d\n", bits(its.m_burns), bits(its.m_prepares), its.m_ends_after_laser, bits(its.m_fades_in), bits(its.m_blinks_for), its.m_laser_is_over, its.m_aims_sound != 0, its.m_is_shaken_long,
                    its.m_listened.get() != nullptr);
        std::printf("head %x", bits(head.m_control->m04));
        for (const float each : {head.m28, head.m2C, head.m40[0], head.m40[1], head.m40[2], head.m40[3], head.m40[4], head.m40[5]}) std::printf(" %x", bits(each));
        std::printf(" %x\n", uint32_t(head.m58) | uint32_t(head.m5A) << 16);
        for (CFXComponent::Kept& each : effects.m_kept) {
            EffectObject& it = each.m_effect->m_object;
            std::printf("%s %d", each.m_name.c_str(), it.m_on), put(it.m_place.place()), put(it.m_place.angles()), put(it.m_place.scale());
            if (it.is_model()) {
                std::printf(" %x", bits(it.m_alpha));
                if (!(each.m_name == StringId(kModels[0])))
                    for (const Material& material : static_cast<ModelEffectInPass&>(it).m_item->model()->m_materials)
                        for (int which = 0; which < 2; ++which)
                            for (int k = 0; k < 4; ++k) std::printf(" %x", bits(material.m_mix[which][k]));
            } else {
                auto& those = dynamic_cast<EffectInPass&>(it);
                std::printf(" %d %d %d", it.particles()->m_emits, those.m_off_at_end, those.m_seen);
                those.m_seen = false;
            }
            std::puts("");
        }
        std::printf("random left %zu, shaken %d %d\n", drawn.size(), camera_is_shaken(first->id), camera_is_shaken(lasting->id));
    };
    const auto say_rocks = [&] {
        auto &waiting = game_entities().m_waiting, &going = game_entities().m_going;
        std::vector<CEntity*> made;
        for (auto* const list : {&going, &waiting})
            for (CEntity* const each : *list)
                if (each && std::ranges::find(usual, each) == usual.end() && std::ranges::find(made, each) == made.end()) made.push_back(each);
        for (CEntity* const each : made) {           // in the order that they were made in: from one side to the other
            const auto& its = dynamic_cast<const CManicMinerBotRockMovement&>(*each->way(Way::kMovement));
            const Vector3 at = each->place.place();
            each->is_going ? void(std::printf("rock %x stands there", bits(at.x))) : (std::printf("rock"), put(at));   // where what stopped it is
            put(ObjectPlace(each->place).angles()), put(its.way);
            std::printf(" %x %x %d %x %d %x %d\n", bits(its.how_much), bits(its.m_falls_by), its.m_can_break, bits(its.m_floor), its.m_shooter.get() == &entity, bits(each->drift_factor), each->is_going);
        }
        going.clear(), waiting.clear();
        for (CEntity* const each : usual) waiting.push_back(each);
    };

    // One rock by itself.
    CEntity& flying = *new CEntity;
    flying.on = true;
    MadeUpJoints& looks = *new MadeUpJoints({"a joint"});
    looks.m_part.entity = &flying;
    add_materials(looks.m_looks, of_rock, 1);
    CCharClassManicMinerBotRockMovement& settings = *new CCharClassManicMinerBotRockMovement;
    CCharClassEnemyLifeComponent& flash = *new CCharClassEnemyLifeComponent;
    CEnemyLifeComponent& enemy = *new CEnemyLifeComponent;
    enemy.settings = &flash, enemy.entity = &flying;
    RocksLife& rocks_life = *new RocksLife;
    rocks_life.entity = &flying;
    Rock* rock = nullptr;
    const auto say_rock = [&] {
        std::printf("rock %d %x %x %x %d color", rock->m_can_break, bits(rock->m_floor), bits(rock->m_flashes), bits(rock->m_flashed_for), std::exchange(flying.is_going, false));
        for (const float each : looks.m_looks.m_mix[0][1]) std::printf(" %x", bits(each));
        std::puts("");
        std::erase(game_entities().m_going, &flying);
    };

    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        const auto text = [&] { std::string its; return words.line >> its, StringId(its == "-" ? "" : its.c_str()); };
        const auto draw = [&] {                      // the rest of the line
            drawn.clear();
            for (uint32_t value; words.line >> std::hex >> value;) drawn.insert(drawn.begin(), int32_t(value));
        };
        if (what == "new") {
            entity.ways = {};
            now = new Creature;
            auto& its = now->its;
            its.m_throws = StringId("throws"), its.m_throws_left = StringId("throwsleft"), its.m_throws_right = StringId("throwsright");
            its.m_ends = StringId("ends"), its.m_ends_left = StringId("endsleft"), its.m_ends_right = StringId("endsright");
            fill_attack(its, "ROCK", "begins", {true, true, true}), fill_attack(now->others, "OTHER", "another", {true, true, true});
            now->settings.set_defaults();
            now->ai.take_settings(&now->settings, false), now->ai.entity = &entity, now->attacks.entity = &entity;
            now->rocks.take_settings(&its), now->other.take_settings(&now->others);
            now->rocks.m_entity = now->other.m_entity = &entity;
            now->ai.m_attacks.clear(), now->ai.m_attacks.append(&now->rocks), now->ai.m_attacks.append(&now->other);
            entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAnimation)] = &actions.m_part, entity.ways[size_t(Way::kAudio)] = &sounds, entity.ways[size_t(Way::kLife)] = &its_life;
            for (const Way each : {Way::kAttack, Way::kAIAttack}) entity.ways[size_t(each)] = &now->attacks;
            CTunableCharClassAttackComponent::s_tunable.manic_miner_bot_rock = words.real();
            CTunableAbilityPhaseDisplacement::s_tunable.manic_miner_bot_factor = words.real();
            const uint32_t without = words.next();
            effects.m_kept.clear();
            for (const char* const each : kModels) {
                auto object = std::make_unique<ModelEffectInPass>();
                auto* const model = new ModelObject;
                add_materials(*model, of_effects, kMaterials);
                object->m_item->m_drawn = model;
                auto* const held = new HeldEffect(std::move(object), HeldEffect::kModel);
                held->m_object.m_on = false, held->m_object.m_alpha = 0;
                effects.m_kept.push_back({.m_effect = held, .m_name = StringId(each)});
            }
            for (uint32_t i = 0; i < std::size(kParticles); ++i) {
                if (without >> i & 1) continue;
                auto object = std::make_unique<EffectInPass>();
                object->m_item->m_drawn = new ParticleSystem;
                object->particles()->m_emits = false, object->m_seen = false;
                auto* const held = new HeldEffect(std::move(object), HeldEffect::kOfParticles);
                held->m_object.m_on = false;
                effects.m_kept.push_back({.m_effect = held, .m_name = StringId(kParticles[i])});
            }
            head.m_control->m04 = head.m28 = head.m2C = 0, head.m58 = head.m5A = 0;
            std::ranges::fill(head.m40, 0.0f);
        } else if (what == "settings") {
            auto& its = now->its;
            its.m_waves = int32_t(words.next()), its.m_has_laser = words.next();
            for (float* const each : {&its.m_wave_every, &its.m_apart, &its.m_speed, &its.m_laser_speed, &its.m_laser_prepares, &its.m_laser_hurts}) *each = words.real();
        } else if (what == "around") {
            tags.clear();
            const uint32_t does = words.next();
            for (int i = 0; i < 2; ++i)
                if (does >> i & 1) tags.insert(std::array{"Manic Miner Bot Laser", "Manic Miner Bot Shake"}[i]);
            game_entities().m_player = EntityHandle(words.next() ? &hers : nullptr);
            entity.ways[size_t(Way::kModelUpdater)] = words.next() ? &body.m_part : nullptr;
            entity.ways[size_t(Way::kFX)] = words.next() ? &effects : nullptr;
            now->ai.m_lost_left = words.next(), now->ai.m_lost_right = words.next();
            now->other.may = words.next();
            entity.place.put_at(words.vector()), entity.drift_factor = words.real();
            hers.place.put_at(words.vector()), her_moves.real_speed_length = words.real();
            body.place([&] { return words.real(); });
        } else if (what == "arena") {
            const uint32_t count = words.next();
            spawns.m_within = std::make_unique<Space>(StringId("within"));
            arena[0].m_bounds = {{words.real(), words.real()}, {words.real(), words.real()}};
            arena[0].m_bounds_are_old = false;
            for (uint32_t i = 0; i < count; ++i) spawns.m_within->m_colliders.push_back(&arena[i]);
        } else if (what == "is") {                   // in the middle of it
            Rocks& its = now->rocks;
            its.m_until_wave = words.real(), its.m_waves = int32_t(words.next()), its.m_from_left = words.next(), its.m_laser_for = words.real(), its.m_shaken_for = words.real();
            its.m_burns = words.real(), its.m_prepares = words.real(), its.m_ends_after_laser = words.next(), its.m_fades_in = words.real(), its.m_blinks_for = words.real();
            its.m_laser_is_over = words.next(), its.m_is_shaken_long = words.next();
            its.m_aim = words.vector(), its.m_aim_speed = words.vector();
        } else if (what == "shaken") {               // by which of the two
            const uint32_t which = words.next();
            stop_shaking_camera(first->id), stop_shaking_camera(lasting->id);
            first->is_told = lasting->is_told = false;
            if (which & 1) shake_camera(first->id, {0, 0, 0});
            if (which & 2) shake_camera(lasting->id, {0, 0, 0});
            first->is_told = lasting->is_told = true;
        } else if (what == "begins" || what == "ends" || what == "throws" || what == "step" || what == "ended") {
            const float delta = what == "step" ? words.real() : 0;
            Action ended(1);
            if (what == "ended") ended.name = text();
            level.reset();
            const bool is_wall = words.next();
            const float x = words.real(), y = words.real();
            level.emplace(false, 0, 0);
            if (is_wall) {                           // as high as y, and deep
                auto box = std::make_unique<BoxShape>();
                box->m_least = {x - 60, y - 5000}, box->m_most = {x + 60, y};
                level->wall.m_shape = std::move(box);
                level->level.m_space.add(level->wall), level->level.m_space.sort();
            }
            draw();
            actions.now_plays("relax");
            if (what == "begins") now->rocks.begins();
            else if (what == "ends") now->rocks.ends();
            else if (what == "throws") now->rocks.event_148();
            else if (what == "step") now->rocks.step(delta);
            else std::printf("stays %d\n", now->rocks.action_ended(ended));
            level.reset();
            say_rocks(), say_sounds(), say_effects(), say();
        } else if (what == "rock") {                 // a new one: its settings, its life
            flying.ways = {};
            rock = new Rock;
            rock->entity = &flying, rock->settings = &settings;
            settings.m_burst_effect = words.next() ? StringId("bursts") : StringId(""), settings.m_bursts_above = words.real();
            flash.m_flash_for = words.real();
            const uint32_t has = words.next();
            flying.ways[size_t(Way::kMovement)] = rock;
            if (has & 1) flying.ways[size_t(Way::kLife)] = &rocks_life;
            if (has & 2) flying.ways[size_t(Way::kEnemyLife)] = &enemy;
            if (has & 4) flying.ways[size_t(Way::kModelUpdater)] = &looks.m_part;
            for (float& each : looks.m_looks.m_mix[0][1]) each = words.real();
            flying.drift_factor = words.real();
            rocks_life.has(words.real());
            rock->m_can_break = words.next(), rock->m_floor = words.real(), rock->m_flashes = words.real(), rock->m_flashed_for = words.real();
            tags = {"Ignore Movement"};              // so that it stays where it is
        } else if (what == "breaks") {
            flying.is_going = words.next();
            flying.place.put_at(words.vector());
            Hit hit;
            hit.m_damage = words.real(), hit.m_contact.m_says = words.next(), hit.m_contact.m_at = words.vector(), hit.m_contact.m_toward = words.vector();
            const bool is_over = rock->breaks(hit);
            std::printf("breaks %d, %x\n", is_over, bits(rocks_life.life()));
            say_effects(), say_rock();
        } else if (what == "goes") {                 // a step on its way
            flying.is_going = words.next();
            flying.place.put_at(words.vector());
            rock->take_step(1.0f / 30);
            say_effects(), say_rock();
        } else if (what == "flashes") {
            flying.is_going = false;
            flying.place.put_at({0, 1e6f, 0});
            rock->step(words.real());
            say_effects(), say_rock();
        } else if (what == "hits") {                 // someone, or the same once more
            CEntity whom;
            Whoever life;
            life.entity = &whom;
            rock->is_told = false;                   // what any shot does there isn't asked for
            const bool again = words.next();
            whom.on = true, whom.ways[size_t(Way::kLife)] = &life;
            Touch touch;
            touch.m_contact.m_at = words.vector();
            flying.place.put_at(words.vector());
            if (again) std::printf("ends %d\n", rock->hit_entity(touch, whom)), noted.clear();
            std::printf("ends %d\n", rock->hit_entity(touch, whom));
            say_effects(), say_rock();
            whom.ways = {}, rock->is_told = true;
        } else if (what == "renewed") {
            rock->renew();
            say_rock();
        } else if (what == "made") {                 // what it is without a file, as it starts and begins
            CManicMinerBotRockMovement its;
            CEntity whose;
            its.entity = &whose, its.settings = &settings;
            whose.ways[size_t(Way::kMovement)] = &its;
            its.start();
            std::printf("starts %d ", its.m_faces_way);
            its.begin_play();
            std::printf("begins %x\n", its.m_begins_on);
            whose.ways = {};
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
