// What Arachnus does on his feet, on the requests of tests/world/arachnus_attacks.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

#include "arachnus_parts.h"
#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/held_model.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/skeleton.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/resource/resource_manager.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/arachnus.h"
#include "game/world/arachnus_shots.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/item_life.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/samus_movement.h"

extern "C" {
#include "lauxlib.h"
}

namespace {

constexpr const char* kActions[] = {"walk", "walkinit", "walkend", "relax", "turn", "attackfiresplashend"};

// The file of a shot, with its movement alone.
struct Actors : file::Storage {
    static std::vector<uint8_t> made(const std::string& path) {
        const bool is_fire = path.find("fire") != std::string::npos;
        std::vector<uint8_t> data;
        MemoryStream to;
        const auto put = [&to](auto value) { to.write(&value, sizeof value); };
        const auto text = [&to](const char* what) { to.write(what, static_cast<uint32_t>(std::string(what).size() + 1)); };
        text("MSAD123"), text(is_fire ? "arachnusfiresplash" : "arachnusenergywave"), text("");
        put(uint8_t{0});
        for (int i = 0; i < 9; ++i) put(0.0f);
        put(uint8_t{0}), put(int32_t{1}), put(int32_t{0});
        for (const uint8_t each : {1, 0, 0}) put(each);
        text("Enemies"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{1});
        text("MOVEMENT"), text(is_fire ? "CArachnusFireSplash" : "CArachnusEnergyWaveMovement");
        put(int32_t{0}), put(0.0f), put(int32_t{1});
        text("SetCollisionParams"), put(uint8_t{0}), put(uint8_t{0}), put(int32_t{1}), put(uint32_t{0xEF4FD486}), put('s'), text("GENERIC");
        put(int32_t{0});
        put(int32_t{0});                             // no actions
        data.resize(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override { return *out = made(path), file::Status::Ok; }
    file::Status size(const std::string& path, uint64_t* out) override { return *out = made(path).size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

const char* does = "relax";

struct Life : CLifeComponent {
    const char* m_who = "";
    HitResult hit(Hit& hit) override {
        if (!m_who) {                                // of the wave
            const Contact& at = hit.m_contact;
            std::printf("a hit at"), say(at.m_at), std::printf(" toward"), say(at.m_toward), std::printf(" says %x\n", at.m_says);
        } else {
            std::printf("hurts %s\n", m_who);
        }
        return HitResult::kNothing;
    }
};
struct Fire : CArachnusFireSplash {
    void show_hit(const Vector3& at, const Vector3& angles, const Vector3& scale, const StringId& name) override {
        std::printf("shows '%s' at", name.c_str()), say(at), std::printf(" turned"), say(angles), std::printf(" by"), say(scale), std::puts("");
    }
};

struct Particles : EffectInPass {
    ParticleSystem its;
    Particles() { its.m_emits = true; }
    ParticleSystem* particles() override { return &its; }
};

// A level with one wall across the plane at a place, or with a box around one.
struct Walled {
    Collider wall;
    LevelShapes level;
    Walled(bool there, Vector2 least, Vector2 most) {
        g_level_shapes = &level;
        auto box = std::make_unique<BoxShape>();
        box->m_least = least, box->m_most = most;
        wall.m_shape = std::move(box), wall.set_layers(0xFFFF), wall.m8A = wall.m_in_tree = true, wall.m_whose = Whose::kLevels;
        if (there) level.m_space.add(wall), level.m_space.sort();
    }
    ~Walled() { g_level_shapes = nullptr; }
};

void show(const CCharClassAttack& its) {
    const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
    std::printf("'%s' '%s' %d %x %u of", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), bits(its.m_after_fight_began), its.m_presets.size());
    for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far}) std::printf(" %x", bits(each));
    std::printf(" %d\n", preset.m_enabled);
}
void show_choices(const CCharClassInitSelectorAttack& its) {
    show(its);
    std::printf("from %x %x looks for %x\n", bits(its.m_least), bits(its.m_most), bits(its.m_looks_for));
    for (const auto& each : its.m_choices) std::printf("  '%s' %x %x %x\n", each.m_action.c_str(), bits(each.m_ahead), bits(each.m_behind), bits(each.m_target_spins));
}

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity&, const char*) { return false; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    new (&g_game->m_volatile_board) Blackboard;
    lua::g_state = luaL_newstate();
    Actors storage;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &storage))->open();
    static const auto kResources = resource::start_resources(&files);
    static SharedAnimations shared(*kResources);
    g_shared_animations = &shared;
    auto& classes = *new ActorClasses(files);
    classes.load(StringId("arachnusenergywave"), "memory:wave"), classes.load(StringId("arachnusfiresplash"), "memory:fire");
    auto& actions = *new ActionGroup(StringId("Default"));   // these stay to the end
    fill(actions, kActions);
    CEntity &entity = *new CEntity, &hers = *new CEntity;
    Player& plays = *new Player(entity, "he", actions);

    auto& settings = *new CCharClassArachnusAIComponent;
    settings.set_defaults(), settings.add_attacks();
    settings.m_follows = CCharClassAIComponent::Follows::kGround;
    auto& ai = *new CArachnusAIComponent;
    ai.entity = &entity;
    ai.take_settings(&settings, false);
    CAttack* const attacks[] = {&ai.m_wave, &ai.m_fire, &ai.m_stomp};
    for (CAttack* const each : attacks) each->m_entity = &entity;
    entity.ways[size_t(Way::kAI)] = &ai;
    ai.m1A0 = true, ai.m_on_screen_for = 9, ai.m2C4 = ai.m2C8 = ai.m2CC = ai.m_electrified_for = 9, ai.m_fights_for = 9, ai.m_reached = true;
    auto& paused = *new CAIAttackComponent;          // while it pauses no attack may begin
    paused.entity = &entity, paused.mD8 = 1;
    auto& moves = *new CSideEnemyMovement;
    auto& names = *new CCharClassEnemyMovement;
    names.set_defaults();
    names.walking_front = StringId("walk"), names.walking_front_begins = StringId("walkinit"), names.walking_front_ends = StringId("walkend");
    moves.entity = &entity, moves.its = &names;
    entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = &moves;
    auto& navigation = *new CAINavigationComponent;
    navigation.entity = &entity, navigation.pre_begin_play();
    entity.ways[size_t(Way::kAINavigation)] = &navigation;
    entity.name = StringId("he");

    auto& her_moves = *new CSamusMovement;
    her_moves.entity = &hers, her_moves.settings = new CCharClassMovementComponent, her_moves.settings->name = StringId("MOVEMENT");
    auto& her_life = *new Life;
    her_life.entity = &hers, her_life.m_who = "her", her_life.m_state = CLifeComponent::State::kAlive;
    hers.ways[size_t(Way::kLife)] = &her_life;

    auto& model = *new CModelUpdaterComponent;
    model.entity = &entity, model.m_held = new HeldModel;
    DrawnModel& drawn = *model.m_held->m_object.m_item;
    auto* const object = new ModelObject;
    auto* const skeleton = static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton)));   // it is made from a file otherwise
    new (&skeleton->m_joints) std::vector<Joint>(1);
    skeleton->m_settled = true;
    Joint& mouth = skeleton->m_joints[0];
    mouth.m_name = StringId("DC_Shot");
    object->m_skeleton.reset(skeleton);
    drawn.m_drawn = object;

    // The shots by themselves, and two who may stand near.
    auto& shot = *new CEntity;
    auto& wave = *new CArachnusEnergyWaveMovement;
    wave.entity = &shot;
    auto& fire = *new Fire;
    auto& its = *new CCharClassArachnusFireSplash;
    its.set_defaults();
    fire.entity = &shot, fire.settings = &its, fire.m_layers = 0xFFFF, fire.m_floor_effect = StringId("floor");
    auto& effects = *new CFXComponent;
    effects.entity = &shot;
    auto& colliders = *new CCollisionComponent;
    colliders.entity = &shot;
    struct Near {
        CEntity entity;
        Life life;
        CCollisionComponent part;
        Collider collider;
        CircleShape* shape = nullptr;
    };
    auto* const near = new Near[2];
    for (int i = 0; i < 2; ++i) {
        Near& one = near[i];
        one.life.m_who = i ? "two" : "one", one.life.entity = one.part.entity = &one.entity, one.life.m_state = CLifeComponent::State::kAlive;
        one.entity.ways[size_t(Way::kLife)] = &one.life;
        auto circle = std::make_unique<CircleShape>();
        circle->m_radius = 5, one.shape = circle.get();
        one.collider.m_shape = std::move(circle), one.collider.set_layers(0xFFFF), one.collider.m8A = one.collider.m_in_tree = true;
        one.collider.m_whose = Whose::kEntitys, one.collider.m_part = &one.part;
    }

    bool has_wall = false;
    float wall_x = 0;
    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        if (what == "made") {
            show_choices(settings.m_wave);
            std::printf("'%s'", settings.m_wave.m_actor.c_str()), say(settings.m_wave.m_offset), std::puts("");
            show_choices(settings.m_fire);
            const auto& throws = settings.m_fire;
            std::printf("%x '%s'", bits(throws.m_falls_by), throws.m_actor.c_str()), say(throws.m_offset), std::printf(" '%s' %x\n", throws.m_end.c_str(), bits(throws.m_least_speed));
            const auto& stomp = settings.m_stomp;
            show(stomp);
            std::printf("'%s' '%s' '%s' %x %x\n", stomp.m_near.c_str(), stomp.m_running.c_str(), stomp.m_running_near.c_str(), bits(stomp.m_least), bits(stomp.m_most));
            const CCharClassArachnusFireSplash fresh;
            std::printf("fire %x %d %x %x %x\n", bits(fresh.m_blast_radius), fresh.m_spreads, bits(fresh.m_spreads_to), bits(fresh.m_spreads_for), bits(fresh.m_burns_for));
        } else if (what == "scene") {
            const uint32_t how = in.next();
            does = kActions[in.next()];
            plays.now(does, false);
            ai.m_attacks_made = int32_t(in.next());
            const float turn = in.real();
            hers.mC0 = in.real(), her_moves.spin_seconds = in.real();
            moves.look = {in.real(), 0, 0};
            entity.place = hers.place = {};
            entity.place.put_at(in.vector()), entity.place.take_angles({0, turn, 0}), hers.place.put_at(in.vector());
            wall_x = in.real(), has_wall = how & 4;
            const float left = in.real(), right = in.real(), arena_left = in.real(), arena_right = in.real();
            ai.m_path.clear();
            if (how & 8) ai.m_path.add({left, 0}, GroundPath::Of::kWall), ai.m_path.add({right, 0}, GroundPath::Of::kWall);
            ai.m_arena_left.reset(), ai.m_arena_right.reset();
            if (how & 16) ai.m_arena_left = Vector3{arena_left, 0, 0};
            if (how & 32) ai.m_arena_right = Vector3{arena_right, 0, 0};
            const Vector3 joint = in.vector();
            entity.ways[size_t(Way::kModelUpdater)] = how & 64 ? &model : nullptr;
            drawn.m_place = {}, drawn.m_place.take_matrix(Matrix{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}});
            mouth.m_in_model = Matrix{{{1, 0, 0, joint.x}, {0, 1, 0, joint.y}, {0, 0, 1, joint.z}, {0, 0, 0, 1}}};
            entity.ways[size_t(Way::kAIAttack)] = how & 128 ? nullptr : &paused;
            hers.parts.clear();
            if (how & 2) hers.parts.append(&her_moves);
            hers.ways[size_t(Way::kMovement)] = nullptr;
            game_entities().m_player = how & 1 ? EntityHandle(&hers) : EntityHandle();
        } else if (what == "may" || what == "action") {
            const Walled walls(has_wall, {wall_x, -5000}, {wall_x + 0.001f, 5000});
            if (what == "may") {
                AttackAsked asked{.m_own = &entity, .m_done = &ai.m_done};
                asked.m_far = in.real(), asked.m_near = in.real();
                for (const CAttack* const each : attacks) std::printf("may %d\n", each->may_be_chosen(asked, 0));
            } else {
                for (CAttack* const each : attacks) std::printf("'%s'\n", each->action(entity).c_str());
                float least = 0, most = 0;
                ai.m_stomp.distances(0, &least, &most);
                std::printf("from %x %x\n", bits(least), bits(most));
            }
        } else if (what == "begins") {
            ai.m_fire.m_thrown = 2;
            const uint32_t which = in.next();
            navigation.m_look = {9, 9, 9};
            attacks[which]->begins();
            const auto* const mode = dynamic_cast<const StandingMode*>(navigation.mode());
            const NavigationOrder &order = mode->m_order, &to_stand = mode->m_to_stand;
            std::printf("order %d look", int(mode->m_kind)), say(order.look.value_or(Vector3{9, 9, 9})), std::printf(" how %x place", bits(order.how_much.value_or(9))), say(to_stand.place.value_or(Vector3{7, 7, 7}));
            std::printf(" when %d\nthrown %d\n", order.when_there ? 1 : 0, ai.m_fire.m_thrown);
        } else if (what == "ends") {
            ai.m_fire.m_thrown = int32_t(in.next());
            plays.now(does, false);
            ai.m_fire.event_142();
            plays.now(does, false);
        } else if (what == "shoots") {
            const bool is_fire = in.next(), is_wall = in.next();
            const float x = in.real(), y = in.real();
            const Walled walls(is_wall, {x - 5, y - 5}, {x + 5, y + 5});
            auto &waiting = game_entities().m_waiting, &going = game_entities().m_going;
            waiting.clear(), going.clear();          // those of before are left as they are
            attacks[is_fire]->event_148();
            const CEntity* const made = !going.empty() ? going[0] : !waiting.empty() ? waiting[0] : nullptr;
            if (!made) std::puts("nothing");
            else {
                const auto& flies = dynamic_cast<const CProjectileMovement&>(*made->part(StringId("MOVEMENT")));
                std::printf("%s at", is_fire ? "arachnusfiresplash" : "arachnusenergywave"), say(made->place.place()), std::printf(" turned"), say(ObjectPlace(made->place).angles());
                std::printf(" his %d gone %d\nway", flies.m_shooter.get() == &entity, made->is_going), say(flies.way);
                std::printf(" speed %x falls %x ends ", bits(flies.how_much), bits(flies.m_falls_by));
                if (const auto* const ends = dynamic_cast<const CArachnusEnergyWaveMovement*>(&flies)) std::printf("%x %x\n", bits(ends->m_fades_at), bits(ends->m_ends_at));
                else std::puts("-");
            }
            waiting.clear(), going.clear();
        } else if (what == "wave") {
            shot.is_going = false, shot.place = {}, shot.place.put_at({in.real(), 0, 0});
            wave.m_fades_at = in.real(), wave.m_ends_at = in.real();
            const float before = shot.seconds_left = in.real();
            auto* const seen = new Particles;
            effects.m_kept.push_back({.m_effect = new HeldEffect(std::unique_ptr<EffectInPass>(seen), HeldEffect::kOfParticles), .m_name = StringId("wave")});
            shot.ways[size_t(Way::kFX)] = &effects, shot.ways[size_t(Way::kCollision)] = &colliders;
            colliders.is_enabled = true;
            wave.step(0);
            if (!seen->its.m_emits) std::puts("'wave' 0");
            if (shot.seconds_left != before) std::printf("goes in %x\n", bits(shot.seconds_left));
            if (!colliders.is_enabled) std::puts("colliders 0");
            effects.m_kept.clear();
        } else if (what == "met") {
            wave.way = in.vector();
            Touch touch;
            touch.m_contact.m_at = in.vector();
            her_life.m_who = nullptr;
            std::printf("goes on %d\n", !wave.hit_entity(touch, hers));
            her_life.m_who = "her";
        } else if (what == "burns") {
            const float delta = in.real();
            fire.m_burnt_for = in.real();
            its.m_spreads_to = in.real(), its.m_spreads_for = in.real(), its.m_burns_for = in.real();
            her_moves.in_air = in.next();
            game_entities().m_player = in.next() ? EntityHandle(&hers) : EntityHandle();
            fire.m_burns_at = in.vector();
            hers.place.put_at(in.vector());
            hers.ways[size_t(Way::kMovement)] = &her_moves;
            shot.is_going = false, fire.m_burns = true;
            fire.take_step(delta);
            if (shot.is_going) std::puts("goes");
            std::printf("burnt %x at", bits(fire.m_burnt_for)), say(shot.place.place()), std::puts("");
            game_entities().m_going.clear(), shot.is_going = false;
        } else if (what == "lands") {
            const uint32_t how = in.next();          // a wall, her, or blocks
            her_life.m_cannot_be_hurt = in.next();
            its.m_spreads = in.next(), its.m_blast_radius = in.real();
            shot.place = {}, shot.place.put_at(in.vector());
            Touch touch;
            touch.m_contact.m_at = in.vector(), touch.m_contact.m_normal = in.vector();
            fire.m_velocity = in.vector();
            fire.m_burns = false, fire.m_burns_at = {0, 0, 0}, fire.m_met.clear();
            LevelShapes level;
            g_level_shapes = &level;
            for (Near& one : {std::ref(near[0]), std::ref(near[1])}) {
                const float x = in.real(), y = in.real();
                one.shape->m_middle = {x, y}, one.collider.m_bounds_are_old = true;
                level.m_space.add(one.collider);
            }
            level.m_space.sort();
            const bool over = how == 1 ? fire.hit_entity(touch, hers) : how == 2 ? fire.hit_blocks(touch) : fire.hit_wall(touch);
            std::printf("over %d burns at", over), say(fire.m_burns_at), std::puts("");
            for (Near& one : {std::ref(near[0]), std::ref(near[1])}) level.m_space.remove(one.collider);
            g_level_shapes = nullptr;
        } else if (what == "again") {
            wave.m_follows_shooter = true, wave.m_fades_at = 5, wave.m_ends_at = 6, fire.m_burnt_for = 5, fire.m_burns = true;
            wave.start(), wave.renew(), fire.renew();
            std::printf("follows him %d ends %x %x burnt %x burns %d\n", wave.m_follows_shooter, bits(wave.m_fades_at), bits(wave.m_ends_at), bits(fire.m_burnt_for), fire.m_burns);
        } else if (what == "hit") {
            CItemLifeComponent life;
            life.entity = &shot, life.m_most = 100;
            shot.is_going = in.next();
            shot.ways[size_t(Way::kLife)] = in.next() ? &life : nullptr;
            life.m_life = in.real();
            Hit hit;
            hit.m_damage = in.real(), hit.m_contact.m_says = in.next(), hit.m_contact.m_at = in.vector(), hit.m_contact.m_toward = in.vector();
            fire.pre_begin_play();
            std::printf("it decides %d\n", life.m_rule != nullptr);
            const bool breaks = fire.breaks(hit);
            std::printf("breaks %d left %x\n", breaks, bits(life.m_life));
            shot.is_going = false, shot.ways[size_t(Way::kLife)] = nullptr;
        }
        std::puts("."), std::fflush(stdout);
    }
    std::_Exit(0);
}
