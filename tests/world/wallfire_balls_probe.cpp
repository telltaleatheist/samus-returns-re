// The wallfires that spit balls of fire, on the requests of tests/world/wallfire_balls.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <cstdlib>
#include <iostream>

#include "crt/arm_float.h"
#include "game/behavior/wallfire_behaviors.h"
#include "game/engine/game_object.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/lua/script_garbage.h"
#include "game/resource/model_file.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/model_component.h"
#include "game/world/wallfire_ball_ai.h"
#include "spit_stand_ins.h"

extern "C" {
#include "lauxlib.h"
}

namespace {

struct Creature {                                    // the settings belong to it
    CCharClassWallfireAIComponent settings;
    CWallfireAIComponent ai;
};

}  // namespace

bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    CTunableCharClassAttackComponent::s_tunable.set_defaults();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();                  // making an entity collects the scripts' garbage
    Actor file("wallfirefireballprojectile", "CWallfireFireBall");
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    ActorClasses& classes = *new ActorClasses(files);
    classes.load(StringId("wallfirefireballprojectile"), "memory:wallfirefireballprojectile");
    CEntity entity;
    CWallfireBlackAIComponent black;
    black.entity = &entity;

    ModelObject& looks = *new ModelObject;
    auto* const bones = static_cast<Skeleton*>(::operator new(sizeof(Skeleton)));   // it can only be made of a model's file
    std::construct_at(&bones->m_joints, 1);
    bones->m_settled = true;
    looks.m_skeleton.reset(bones);
    HeldModel& held = *new HeldModel;
    held.m_object.m_item->m_drawn = &looks;
    CModelUpdaterComponent& model = *new CModelUpdaterComponent;
    model.entity = &entity, model.m_held = &held;

    CAnimationComponent animation;
    ActionGroup group(StringId("Default"));
    group.sets.add(StringId("FullBody"), nullptr);
    animation.m_actions = &group;
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const auto text = [&words] { std::string its; return words.line >> its, its == "-" ? "" : its; };
        const std::string what = text();
        const auto say_left = [&now] { std::printf("left %x\n", bits(now->ai.m_ball.m_prepares_for)); };
        if (what == "new") {
            now = std::make_unique<Creature>();
            CCharClassWallfireAIComponent& s = now->settings;
            s.set_defaults();
            s.m_between = words.real(), s.m_prepares_for = words.real(), s.m_farthest = words.real(), s.m_speed = words.real();
            s.m_damage = String(text().c_str());
            s.add_attacks();
            now->ai.take_settings(&s, false);
            now->ai.entity = &entity, now->ai.m_ball.m_entity = &entity;
            entity.ways = {};
            entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAnimation)] = &animation, entity.ways[size_t(Way::kModelUpdater)] = &model;
            const CCharClassWallfireFireBallAttack& its = s.m_ball;
            std::printf("'%s' '%s' %d %d %d %d %d\nnumbers", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is));
            for (const float each : {its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height,
                                     its.m_least_distance, its.m_most_distance, its.m_prepares_for, its.m_speed})
                std::printf(" %x", bits(each));
            std::printf(" '%s'\npreset", its.m_damage.c_str());
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            for (const float each : {preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far})
                std::printf(" %x", bits(each));
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            const CWallfireFireBallAttack& ball = now->ai.m_ball;
            std::printf("%u %u %d %d %d pause %x\n", its.m_presets.size(), now->ai.m_attacks.size(), now->ai.m_attacks.begin()[0] == &ball, ball.m_its == &its, ball.m_its_ball == &its, bits(ball.m_pause));
            std::printf("%x\n", bits(attack_damage("fDamageWallFireBall")));
        } else if (what == "begins") {
            now->ai.m_ball.begins(), say_left();
        } else if (what == "step") {
            started.clear();
            now->ai.m_ball.step(words.real());
            if (!started.empty()) std::printf("plays %s\n", started.c_str());
            say_left();
        } else if (what == "spits") {                // whether a wall is in its way, and where
            bones->m_joints[0].m_name = StringId(words.next() ? "DC_Shot" : "another");
            const bool is_wall = words.next();
            entity.place.put_at(words.vector()), entity.place.take_angles(words.vector());
            Matrix joint = scale_matrix(1, 1, 1);
            for (int row = 0; row < 3; ++row)
                for (float& each : joint.rows[row]) each = words.real();
            bones->m_joints[0].m_in_model = joint;
            const float x = words.real(), y = words.real();
            Walled level(is_wall, x, y);
            level.wall.m_whose = Whose::kBlocks;     // it goes through walls at first, but not through blocks
            if (const CProjectileMovement* const ball = show_shot(now->ai.m_ball, entity, &CWallfireFireBallAttack::event_142))
                std::printf("ball %x %x %x\n", bits(ball->how_much), bits(ball->m_falls_by), bits(ball->m_hit.m_damage));
        } else if (what == "frequency") {
            CSetWallfireFrequency node;
            node.m_entity = words.next() ? &entity : nullptr;
            node.m_attack = String(text().c_str());
            node.m_seconds = words.real(), now->ai.m_ball.m_pause = words.real(), now->settings.m_ball.m_prepares_for = words.real();
            node.m_seconds_name = StringId(text().c_str());
            now->ai.m_values.set(CAIComponent::section(), StringId("fAttackFrequency"), words.real());
            auto* const own = new ActionSet(StringId("FullBody"), 8, &group);
            group.sets.find(StringId("FullBody"))->value = own;
            if (const uint32_t length = words.next(); length != 0xFFFFFFFF) {
                auto* const action = new Action(1);
                action->name = StringId("attackshot"), action->seconds = std::bit_cast<float>(length);
                own->actions.add(action->name, action);
            }
            node.begin();
            const int status = int(node.run(0));
            std::printf("status %d %x\n", status, bits(now->ai.m_ball.m_pause));
        } else if (what == "met") {
            entity.sleeps = words.next(), black.m_may_sleep = words.next();
            Hit hit;
            const int answer = int(black.met_hit(hit));
            std::printf("answer %d sleeps %d %d\n", answer, entity.sleeps, black.m_may_sleep);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
