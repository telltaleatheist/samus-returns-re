// The stalactites and the pool of an Omega Metroid, on the requests of tests/world/omega_stalactites.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <cstdlib>
#include <iostream>
#include <optional>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/lua/script_garbage.h"
#include "game/resource/model_file.h"
#include "game/tunables/enemy_tunables.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/model_component.h"
#include "game/world/omega_ai.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"
#include "effects_noted.h"
#include "spit_stand_ins.h"

extern "C" {
#include "lauxlib.h"
}

namespace {

std::vector<int32_t> drawn;                          // what comes next of random numbers

struct Life : CPlayerLifeComponent {
    const CEntity* by = nullptr;
    HitResult hit(Hit& hit) override { return std::printf("hurt %s %x %d\n", hit.m_damage_name.c_str(), bits(hit.m_damage), hit.m_by == by), HitResult{}; }
};

struct Playing : CAnimatedNode {
    void play(float, const Action&, uint32_t) override {}
};

struct Creature {
    CCharClassOmegaAIComponent settings;
    COmegaAIComponent ai;
};

}  // namespace

int32_t msr::crt::random() {
    if (drawn.empty()) return 0;
    const int32_t its = drawn.back();
    return drawn.pop_back(), its;
}
void msr::crt::seed_random(uint32_t) {}

int main() {
    build_classes();
    crt::set_game_float_mode();
    CTunableCharClassAttackComponent::s_tunable.set_defaults();
    CTunableAbilityPhaseDisplacement::s_tunable.set_defaults();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();                  // making an entity collects the scripts' garbage
    Actor file("omegastalactite", "CStalactiteMovement");
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    ActorClasses& classes = *new ActorClasses(files);
    classes.load(StringId("omegastalactite"), "memory:omegastalactite");
    g_actor_classes = &classes;

    CEntity& entity = *new CEntity;
    CEntity* const player = new CEntity;
    auto& samus = *new CSamusMovement;
    auto& her_life = *new Life;
    samus.entity = her_life.entity = player, her_life.by = &entity;
    player->ways[size_t(Way::kMovement)] = &samus;
    entity.on = player->on = true, entity.m38 = 1;

    ModelObject& looks = *new ModelObject;
    auto* const bones = static_cast<Skeleton*>(::operator new(sizeof(Skeleton)));   // it can only be made of a model's file
    std::construct_at(&bones->m_joints, 1);
    bones->m_settled = true;
    bones->m_joints[0].m_name = StringId("C01_Head_SKN");
    looks.m_skeleton.reset(bones);
    HeldModel& held = *new HeldModel;
    held.m_object.m_item->m_drawn = &looks;
    CModelUpdaterComponent& model = *new CModelUpdaterComponent;
    model.entity = &entity, model.m_held = &held;

    // An animation part that plays one action.
    auto& animation = *new CAnimationComponent;
    const AnimationTreeFile no_file{StringId("made up")};
    auto& tree = *new AnimationTree(no_file);
    auto& node = *new Playing;
    auto& jump = *new Action(1);
    AnimationTreeFile::Part whole_body;
    whole_body.name = StringId("FullBody");
    node.m_part = &whole_body, node.m_tree = &tree, node.m_runs = true, node.m_playing.m28 = &jump;
    tree.m_entity = &entity, tree.m_animated.push_back(&node), tree.m144 = &node;
    animation.entity = &entity, animation.m_tree = &tree;
    plays_are_said = true;

    std::unique_ptr<Creature>& now = *new std::unique_ptr<Creature>;
    std::unique_ptr<OmegaPoolLight> light;
    std::optional<Walled> level;
    COmegaStalactiteWaveAttack* attack = nullptr;
    const auto say = [&] {
        std::printf("state %d %x %d %x %x", attack->m_is_over, bits(attack->m_for), attack->m_they_fall, bits(attack->m_since_last), bits(attack->m_longer));
        if (attack == &now->ai.m_pool) std::printf(" pool %x %x %x %x", bits(now->ai.m_pool.m_far), bits(now->ai.m_pool.m_middle.x), bits(now->ai.m_pool.m_middle.y), bits(now->ai.m_pool.m_middle.z));
        std::puts("");
    };
    const auto put = [](const Vector3& of) { std::printf(" %x %x %x", bits(of.x), bits(of.y), bits(of.z)); };
    // What fell since the last time: where, how it lies, which way and how fast; and what is kept of it.
    const auto say_fallen = [&] {
        auto &waiting = game_entities().m_waiting, &going = game_entities().m_going;
        for (auto* const list : {&going, &waiting}) {
            for (CEntity* const each : *list) {
                if (!each) continue;
                const auto& moves = dynamic_cast<const CStalactiteMovement&>(*each->way(Way::kMovement));
                std::printf("falls omegastalactite"), put(each->place.place()), put(ObjectPlace(each->place).angles()), put(moves.way);
                std::printf(" %x %d %x\n", bits(moves.how_much), moves.m_shooter.get() == &entity, bits(each->drift_factor));
            }
            list->clear();
        }
        std::printf("times");
        for (int32_t i = 0; i < 40; ++i) std::printf(" %x", bits(now->ai.m_fell_at[i]));
        std::puts("");
    };
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        const auto draw = [&] {                      // the rest of the line
            drawn.clear();
            for (uint32_t value; words.line >> std::hex >> value;) drawn.push_back(int32_t(value));
            std::ranges::reverse(drawn);
        };
        if (what == "new") {
            entity.ways = {};
            now = std::make_unique<Creature>();
            now->settings.set_defaults(), now->settings.after_reading(), now->settings.m_stalactite = StringId("omegastalactite");
            now->settings.m_is_evolved = words.next();
            now->ai.take_settings(&now->settings, false), now->ai.entity = &entity;
            entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kModelUpdater)] = &model, entity.ways[size_t(Way::kAnimation)] = &animation;
            for (CAttack* const each : {static_cast<CAttack*>(&now->ai.m_quake), static_cast<CAttack*>(&now->ai.m_pool)}) each->m_entity = &entity;
            now->ai.set_stalactites(int32_t(words.next()));
            now->ai.m_target_there = true;
            for (const char* const each : {"fDamageOmegaPlasmaPool", "fDamageOmegaEvolvedPlasmaPool"}) std::printf("damage %x\n", bits(attack_damage(each)));
            std::printf("slowed %x\n", bits(CTunableAbilityPhaseDisplacement::s_tunable.omega_factor));
        } else if (what == "stands") {               // the arena's ends, the Omega, Samus and how she stands
            const float left = words.real(), right = words.real();
            const uint32_t there = words.next();
            now->ai.m_arena_left.reset(), now->ai.m_arena_right.reset();
            if (there & 1) now->ai.m_arena_left = Vector3{left, 0, 0};
            if (there & 2) now->ai.m_arena_right = Vector3{right, 0, 0};
            entity.place.put_at(words.vector());
            player->place.put_at(words.vector());
            player->place.take_angles({0, words.real(), 0});
            samus.in_air = words.next();
            const uint32_t is_there = words.next();
            game_entities().m_player = EntityHandle(is_there ? player : nullptr);
            player->ways[size_t(Way::kLife)] = &her_life;
        } else if (what == "begins") {
            attack = words.next() ? &now->ai.m_pool : &now->ai.m_quake;
            jump.name = StringId(words.next() ? "attackearthquakejumpback1" : "attackearthquakeinit");
            for (int32_t i = 0; i < 40; ++i) now->ai.m_fell_at[i] = 1;
            attack->begins(), say();
        } else if (what == "fell") {
            for (float& each : now->ai.m_fell_at) each = words.real();
        } else if (what == "drops" || what == "step") {   // a wall or none and where
            const bool is_wall = words.next();
            const float x = words.real(), y = words.real();
            level.reset();
            level.emplace(is_wall, x, y);
            if (what == "step") {
                const float delta = words.real();
                now->ai.m_target_inside = words.next();
                tags.clear();
                if (words.next()) tags.insert("Process Attack");
                it_starts = words.next();
                Matrix joint = scale_matrix(1, 1, 1);
                for (int row = 0; row < 3; ++row)
                    for (float& each : joint.rows[row]) each = words.real();
                bones->m_joints[0].m_in_model = joint;
                model.m_held->m_object.m_place.take_matrix(scale_matrix(1, 1, 1));
                draw(), attack->step(delta);
            } else {
                draw(), attack->event_148();
            }
            say(), say_fallen();
            level.reset();
        } else if (what == "box") {
            now->ai.m_falling.clear();
            const Bounds3 usual = now->settings.fight_box(entity);
            if (words.next()) now->ai.m_falling.push_back(player);
            const Bounds3 box = now->settings.fight_box(entity);
            std::printf("usual"), put(usual.least), put(usual.most), std::printf("\nbox"), put(box.least), put(box.most), std::puts("");
        } else if (what == "light") {
            draw(), light = std::make_unique<OmegaPoolLight>();
            for (uint32_t i = 0; i < OmegaPoolLight::kMost; ++i) {
                const OmegaPoolLight::Place& each = light->m_places[i];
                std::printf("place %x %x %x %u", bits(each.m_size), bits(each.m_depth), bits(each.m_faster), light->m_flames[i].m_row);
                for (const float part : light->m_glows[i].m_color) std::printf(" %x", bits(part));
                std::puts("");
            }
        } else if (what == "spreads") {
            const Vector3 from = words.vector();
            const float x = words.real(), y = words.real();
            light->spread(from, {x, y});
            std::printf("spread %u", light->m_count);
            for (uint32_t i = 0; i < light->m_count; ++i) put(light->m_places[i].m_at);
            std::puts("");
        } else if (what == "burns") {
            const bool on = words.next(), ends = words.next();
            const uint32_t count = light->m_count;
            light->step(on, ends, words.real());
            std::printf("burns %u\n", light->m_count);
            for (uint32_t i = 0; i < count; ++i)
                for (const Billboard* const each : {&light->m_flames[i], &light->m_glows[i]}) {
                    std::printf("%d %d %u %u", each->m_across, each->m_up, each->m_column, each->m_row), put(each->m_at);
                    std::printf(" %x\n", bits(each->m_color[3]));
                }
            say_effects();
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
