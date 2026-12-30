// The Diggernaut's lasers, on the requests of tests/world/diggernaut_lasers.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/contact.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_effect_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/reflection/class.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/diggernaut_drills.h"
#include "game/world/diggernaut_lasers.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "made_up_actions.h"
#include "no_actions.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
};

void say(const Vector3& v) { std::printf(" %x %x %x", bits(v.x), bits(v.y), bits(v.z)); }

const CEntity* has_tag = nullptr;                    // whose action has the tag that is asked for

std::vector<std::unique_ptr<Collider>> things;
int number_of(const Collider* its) {
    const auto at = std::ranges::find(things, its, [](const auto& each) { return each.get(); });
    return at == things.end() ? -1 : int(at - things.begin());
}
void say(const Contact& contact) {
    say(contact.m_at), say(contact.m_toward), say(contact.m_normal);
    std::printf(" %x %x", bits(contact.m_share), contact.m_says);
}

HitResult comes = HitResult::kNothing;               // of a hit
struct Life : CLifeComponent {
    HitResult hit(Hit& hit) override {
        std::printf("hurts by %d with %x %x %s, %d %d %x", hit.m_by == m_by, bits(hit.m_damage), hit.m_kinds, hit.m_damage_name.c_str(), number_of(hit.m_touched), number_of(hit.m_by_collider), hit.m_edge);
        say(hit.m_contact);
        std::puts("");
        return comes;
    }
    const CEntity* m_by = nullptr;
};

// An entity with an animation, a model that is all joints, and effects of its own.
struct Acts {
    Acts(std::initializer_list<const char*> does, std::vector<std::string> joints, std::initializer_list<std::pair<const char*, int>> shows, const char* who) : actions(*new MadeUpActions(entity, does)) {
        actions.m_node.m_who = who;
        auto* const bones = static_cast<Skeleton*>(::operator new(sizeof(Skeleton)));   // it can only be made of a model's file
        std::construct_at(&bones->m_joints, joints.size());
        bones->m_settled = true;
        for (size_t i = 0; i < joints.size(); ++i) bones->m_joints[i].m_name = StringId(joints[i].c_str());
        skeleton = bones;
        looks.m_skeleton.reset(bones);
        held.m_object.m_item->m_drawn = &looks;
        model.m_held = &held;
        for (const auto& [name, count] : shows)
            for (int i = 0; i < count; ++i) names.push_back(std::string(name) + "0" + std::to_string(i));
        model.entity = effects.entity = &entity;
        entity.on = true, entity.waits_for_group = false;
        entity.ways[size_t(Way::kAnimation)] = &actions.m_part, entity.ways[size_t(Way::kModelUpdater)] = &model, entity.ways[size_t(Way::kFX)] = &effects;
    }
    void renew(size_t models, uint32_t without) {
        effects.m_kept.clear();
        for (size_t i = 0; i < names.size(); ++i) {
            HeldEffect* its;
            if (i < models) {
                its = new HeldEffect(std::make_unique<ModelEffectInPass>(), HeldEffect::kModel);
            } else {
                auto object = std::make_unique<EffectInPass>();
                object->m_item->m_drawn = new ParticleSystem;
                object->particles()->m_emits = false;
                its = new HeldEffect(std::move(object), HeldEffect::kOfParticles);
            }
            its->m_object.m_on = false, its->m_object.m_alpha = 0;
            if (i < models || !(without >> i & 1)) effects.m_kept.push_back({.m_effect = its, .m_name = StringId(names[i].c_str())});
        }
    }
    void shows(size_t models) const {
        for (const std::string& name : names) {
            const auto at = std::ranges::find(effects.m_kept, StringId(name.c_str()), &CFXComponent::Kept::m_name);
            if (at == effects.m_kept.end()) continue;
            EffectObject& its = at->m_effect->m_object;
            std::printf("%s %d", name.c_str(), its.m_on);
            say(its.m_place.place()), say(its.m_place.angles());
            if (size_t(&name - names.data()) < models) std::printf(" %x", bits(its.m_alpha)), say(its.m_place.scale());
            else std::printf(" %d %d", its.particles()->m_emits, dynamic_cast<const EffectInPass&>(its).m_off_at_end);
            std::puts("");
        }
    }
    void place_joints(Words& words) {
        for (size_t i = 0; i < skeleton->m_joints.size(); ++i) {
            Matrix joint = scale_matrix(1, 1, 1);
            for (int row = 0; row < 3; ++row)
                for (float& each : joint.rows[row]) each = words.real();
            skeleton->m_joints[i].m_in_model = joint;
        }
    }

    CEntity entity;
    MadeUpActions& actions;
    ModelObject looks;
    HeldModel held;
    CModelUpdaterComponent model;
    CFXComponent effects;
    Skeleton* skeleton = nullptr;
    std::vector<std::string> names;
};

// Said, and it's there again for the next request.
void say_if_gone(CEntity& laser) {
    if (std::exchange(laser.is_going, false)) std::puts("the laser goes");
    std::erase(game_entities().m_going, &laser);
}

struct Listener : TouchListener {
    uint32_t touched(const Touch& touch) override {
        std::printf("%d %x", number_of(touch.m_collider.get()), touch.m_edge);
        say(touch.m_contact);
        std::printf(" %x\n", touch.m_surface);
        return kTouched;
    }
};

struct Creature {
    CCharClassManicMinerBotRotatingLaserAttack turning_settings;
    CCharClassManicMinerBotMultiplePiercingLaserAttack piercing_settings;
    CManicMinerBotRotatingLaserAttack turning;
    CManicMinerBotMultiplePiercingLaserAttack piercing;
    CManicMinerBotLaserComponent tells;
};

}  // namespace

bool msr::game::action_has(const CEntity& who, const char* tag) {
    static const std::string kTags[] = {"Manic Miner Bot Laser", "Modify Collider State"};
    return &who == has_tag && std::ranges::find(kTags, tag) != std::end(kTags);
}

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    constexpr size_t kModels = 8;
    // All of these stay to the end.
    Acts& machine = *new Acts({"relax", "turns", "ends", "piercingends"}, {"C02_HeadRing_SKN"}, {{"laser", 8}, {"particleLaser", 3}, {"Impact", 3}, {"trail", 3}}, "machine ");
    Acts& laser = *new Acts({"relax", "attackpiercinglaserxinit", "attackpiercinglaserx", "attackpiercinglaserxend"},
                            {"C01_Laser_SKN", "C02_Laser_SKN", "C03_Laser_SKN", "C04_Laser_SKN", "C05_Laser_SKN", "C06_Laser_SKN", "C07_Laser_SKN", "C08_Laser_SKN"}, {{"laser", 8}, {"pointer", 8}}, "laser ");
    CEntity &hers = *new CEntity, &other = *new CEntity;
    hers.on = other.on = true;
    Life& her_life = *new Life;
    her_life.m_by = &machine.entity;
    CManicMinerBotAttackComponent& attacks = *new CManicMinerBotAttackComponent;
    CManicMinerBotCrushingDrillsAttack& another = *new CManicMinerBotCrushingDrillsAttack;
    machine.entity.ways[size_t(Way::kAIAttack)] = &attacks;
    CCollisionComponent &her_part = *new CCollisionComponent, &other_part = *new CCollisionComponent, &nobodys_part = *new CCollisionComponent;
    her_part.entity = &hers, other_part.entity = &other;
    LevelShapes& level = *new LevelShapes;
    Creature* now = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        for (Acts* const each : {&machine, &laser}) each->actions.now_plays("relax");
        if (what == "new") {
            now = new Creature;
            now->turning_settings.m_turns = StringId("turns"), now->turning_settings.m_ends = StringId("ends");
            now->piercing_settings.m_ends = StringId("piercingends");
            now->turning.take_settings(&now->turning_settings), now->piercing.take_settings(&now->piercing_settings);
            now->turning.m_entity = now->piercing.m_entity = &machine.entity;
            now->tells.entity = &laser.entity, now->tells.set_owner(&machine.entity);
            now->piercing.m_laser = EntityHandle(&laser.entity);
            machine.renew(kModels, words.next()), laser.renew(0, words.next());
            CTunableCharClassAttackComponent::s_tunable.manic_miner_bot_rotating_laser = words.real();
        } else if (what == "settings") {
            now->turning_settings.m_times = int32_t(words.next()), now->turning_settings.m_way = int32_t(words.next());
        } else if (what == "around") {
            has_tag = words.next() ? &machine.entity : nullptr;
            started_action = words.next() ? "turns" : "relax";
            g_level_shapes = words.next() ? &level : nullptr;
            machine.entity.ways[size_t(Way::kModelUpdater)] = words.next() ? &machine.model : nullptr;
            game_entities().m_player = EntityHandle(words.next() ? &hers : nullptr);
            hers.ways[size_t(Way::kLife)] = words.next() ? &her_life : nullptr;
            her_life.m_state = CLifeComponent::State(words.next());
            hers.is_going = words.next();
            comes = HitResult(words.next());
            machine.place_joints(words);
        } else if (what == "things") {
            for (const auto& each : things) level.m_space.remove(*each);
            things.clear();
            for (uint32_t left = words.next(); left; --left) {
                Collider& its = *things.emplace_back(std::make_unique<Collider>());
                const uint32_t whose = words.next();
                its.m_whose = whose == 0 ? Whose::kNobodys : whose == 1 ? Whose::kLevels : Whose::kEntitys;
                its.m_part = whose < 2 ? nullptr : whose == 2 ? &other_part : whose == 3 ? &her_part : &nobodys_part;
                auto shape = std::make_unique<CircleShape>();
                its.m_place.rows[0][3] = words.real(), its.m_place.rows[1][3] = words.real(), shape->m_radius = words.real();
                its.m_shape = std::move(shape), its.m_layers = 1, its.m8A = true;
                level.m_space.add(its);
            }
        } else if (what == "line") {                 // which the other side asks for, so that both are told of the same
            const uint32_t layers = words.next();
            Line its;
            its.from = {words.real(), words.real()}, its.to = {words.real(), words.real()}, its.along = {words.real(), words.real()};
            Listener tells;
            level.m_space.test_line(layers, its, &tells);
        } else if (what == "begins") {
            now->turning.m_done = 7, now->turning.m_shoots = words.next();
            now->turning.begins();
            std::printf("listens %d, %d %d\n", now->turning.m_listened.get() != nullptr, now->turning.m_done, now->turning.m_shoots);
            machine.shows(kModels);
        } else if (what == "ends") {
            now->turning.m_shoots = words.next();
            now->turning.ends();
            std::printf("listens %d, %d\n", now->turning.m_listened.get() != nullptr, now->turning.m_shoots);
            machine.shows(kModels);
        } else if (what == "ended") {
            Action ended(1);
            ended.name = StringId(words.text().c_str());
            now->turning.m_done = int32_t(words.next());
            const bool stays = now->turning.action_ended(ended);
            std::printf("stays %d, %d\n", stays, now->turning.m_done);
        } else if (what == "step") {
            now->turning.step(1.0f / 30);
            std::printf("shoots %d\n", now->turning.m_shoots);
            machine.shows(kModels);
        } else if (what == "pierces") {
            CManicMinerBotMultiplePiercingLaserAttack& its = now->piercing;
            its.m_shows = words.next(), its.m_burns = words.next();
            has_tag = words.next() ? &laser.entity : nullptr;
            const bool there = words.next();
            its.m_laser = there ? EntityHandle(&laser.entity) : EntityHandle();
            machine.entity.ways[size_t(Way::kModelUpdater)] = &machine.model;
            machine.place_joints(words), laser.place_joints(words);
            its.step(1.0f / 30);
            std::printf("shows %d burns %d\n", its.m_shows, its.m_burns);
            machine.shows(kModels), laser.shows(0);
        } else if (what == "points") {
            now->piercing.m_laser = EntityHandle(&laser.entity);
            now->piercing.m_shows = false;
            now->piercing.event_148();
            std::printf("shows %d\n", now->piercing.m_shows);
            laser.shows(0);
        } else if (what == "tells") {
            Action ended(1);
            ended.name = StringId(words.text().c_str());
            now->piercing.m_laser = words.next() ? EntityHandle(&laser.entity) : EntityHandle();
            const uint32_t with = words.next();
            attacks.m_attack = with == 0 ? nullptr : with == 1 ? static_cast<CAttack*>(&now->piercing) : &another;
            now->tells.set_owner(words.next() ? &machine.entity : nullptr);
            std::printf("stays %d\n", now->tells.action_ended(ended));
            say_if_gone(laser.entity);
        } else if (what == "over") {
            now->piercing.m_laser = words.next() ? EntityHandle(&laser.entity) : EntityHandle();
            now->piercing.ends();
            say_if_gone(laser.entity);
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
