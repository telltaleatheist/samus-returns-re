// How what flies and burns begins, on the requests of tests/world/shots_begin.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

#include "arachnus_parts.h"
#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/world/actor_class.h"
#include "game/world/actor_classes.h"
#include "game/world/collision_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/diggernaut_lasers.h"
#include "game/world/diggernaut_rock.h"
#include "game/world/electric_mine_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/gamma_electric_pulse.h"
#include "game/world/item_life.h"
#include "game/world/model_component.h"
#include "game/world/projectile_movement.h"
#include "game/world/scenario_entities.h"
#include "sounds_noted.h"

namespace {

// The file of an actor without parts.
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
        text("Enemies"), put(uint8_t{0}), put(int32_t{0}), put(int32_t{0}), put(int32_t{0});
        put(int32_t{0}), put(int32_t{0});
        std::vector<uint8_t> data(to.size());
        to.move_to(0), to.read(data.data(), to.size());
        return data;
    }
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override { return *out = made(path), file::Status::Ok; }
    file::Status size(const std::string& path, uint64_t* out) override { return *out = made(path).size(), file::Status::Ok; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

// The animation part of what is made, which says what begins.
ActionGroup* laser_actions = nullptr;
AnimationTree* laser_tree = nullptr;
struct Animation : CAnimationComponent {
    static CClass s_class;
    static void declare(Declare<Animation>&) {}
    const CClass* get_class() const override { return &s_class; }
    Animation() { m_actions = laser_actions, m_tree = laser_tree; }
};
constinit CClass Animation::s_class = a_class<Animation, CAnimationComponent>("ProbeAnimation");

template <class C> struct Shot : C {
    void show_hit(const Vector3& at, const Vector3& angles, const Vector3& scale, const StringId& name) override {
        std::printf("shows"), say(at), say(angles), say(scale), std::printf(" '%s'\n", name.c_str());
    }
};

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    build_classes();
    Animation::s_class.build(), const_cast<ClassTable&>(class_table()).add(&Animation::s_class);
    crt::set_game_float_mode();
    g_game = new GameObject;
    lua::g_state = lua::new_state();
    Actors storage;
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &storage))->open();
    auto& classes = *new ActorClasses(files);

    CEntity& entity = *new CEntity;                  // all of these stay to the end
    auto& item_life = *new CItemLifeComponent;
    struct Life : CLifeComponent { HitResult hit(Hit&) override { return HitResult::kNothing; } };
    auto& other_life = *new Life;
    item_life.entity = other_life.entity = &entity;
    item_life.m_most = other_life.m_most = 1e9f;
    auto& small = *new Shot<CAlphaElectricMineMovement>;
    auto& giant = *new Shot<CAlphaGiantElectricMineMovement>;
    auto& rock = *new Shot<CManicMinerBotRockMovement>;
    auto& pulse = *new CGammaElectricPulse;
    CComponent* const shots[] = {&small, &giant, &rock, &pulse};
    for (CComponent* const each : shots) each->entity = &entity;

    CMissileMovement missiles[4];
    for (CMissileMovement& each : missiles) each.entity = &entity;
    ScenarioEntities level(game_entities());
    auto& collision = *new CCollisionComponent;
    collision.entity = &entity;
    collision.add(StringId("there"), StringId("damage"), 1, "AABOX2D", true);
    auto& sounds = *new SoundsNoted;

    auto& machine = *new CManicMinerBotAIComponent;
    auto& machine_so = *new CCharClassManicMinerBotAIComponent;
    machine_so.set_defaults(), machine_so.after_reading(), machine.take_settings(&machine_so, false);
    machine.entity = &entity;
    auto& model = *new CModelUpdaterComponent;
    static resource::ModelMaterial materials[2];
    auto& object = *new ModelObject;
    object.m_materials.reserve(2);
    for (resource::ModelMaterial& each : materials) object.m_materials.emplace_back().m_from = &each, object.m_materials.back().take_file_colors();
    model.m_held = new HeldModel;
    model.m_held->m_object.m_item->m_drawn = &object;

    static constexpr const char* kActions[] = {"attackpiercinglaserxinit"};
    auto& actions = *new ActionGroup(StringId("Default"));
    fill(actions, kActions);
    Player& plays = *new Player(*new CEntity, "the laser", actions);
    laser_actions = &actions, laser_tree = &plays.tree;
    CCharClassManicMinerBotMultiplePiercingLaserAttack piercing_so;
    auto& piercing = *new CManicMinerBotMultiplePiercingLaserAttack;
    piercing.m_entity = &entity, piercing.take_settings(&piercing_so);
    auto& tells = *new CManicMinerBotLaserComponent;
    tells.entity = &entity;
    auto& first = *new CAnimationComponent;
    auto& second = *new CAnimationComponent;

    for (std::string line; std::getline(std::cin, line);) {
        Words in{std::istringstream(line)};
        const std::string what = in.text();
        entity.ways = {};
        entity.is_going = false;
        if (what == "effects") {
            CFXComponent effects;
            entity.ways[size_t(Way::kFX)] = &effects;
            static constexpr const char* kNames[] = {"trail", "burstmodel", "ignition", "other"};
            const uint32_t has = in.next();
            for (int i = 0; i < 4; ++i)
                if (has >> i & 1) effects.m_kept.push_back({.m_effect = new HeldEffect, .m_was_on = true, .m_name = StringId(kNames[i])});
            missiles[0].show_effects(false);
            for (const auto& each : effects.m_kept) std::printf("%s %d\n", each.m_name.c_str(), each.m_was_on);
            effects.m_kept.clear();                  // they have no file that it could give back
        } else if (what == "layers") {
            const std::string names = in.text();
            missiles[0].set_collision_params(names == "-" ? "" : names.c_str());
            std::printf("layers %x\n", missiles[0].m_layers);
        } else if (what == "sources") {
            CCharClassWeaponMovement its;
            its.m_kinds = in.next();
            const std::string names = in.text();
            its.add_source(names == "-" ? "" : names.c_str());
            std::printf("kinds %x\n", its.m_kinds);
        } else if (what == "enters" || what == "leaves") {
            CMissileMovement& its = missiles[in.next()];
            if (what == "enters") its.entered(level);
            else its.left(level);
            std::printf("missiles");
            for (const CMissileMovement* const each : level.m_missiles) std::printf(" %d", int(each - missiles));
            std::printf(" in flight");
            for (const CWeaponMovement* const each : level.m_in_flight) std::printf(" %d", int(static_cast<const CMissileMovement*>(each) - missiles));
            std::puts("");
        } else if (what == "finds") {
            CMissileMovement its;
            its.entity = &entity;
            its.m_collider_name = StringId(std::vector<const char*>{"", "there", "another"}[in.next()]);
            if (in.next()) entity.ways[size_t(Way::kCollision)] = &collision;
            its.pre_begin_play();
            std::printf("finds %d\n", its.m_collider.get() == collision.find(StringId("there")));
        } else if (what == "asks" || what == "breaks") {
            const uint32_t which = in.next(), life = in.next();
            CLifeComponent* const its = life == 0 ? nullptr : life == 1 ? static_cast<CLifeComponent*>(&item_life) : &other_life;
            entity.ways[size_t(Way::kLife)] = &item_life, item_life.m_rule = nullptr;
            if (what == "asks") {
                entity.ways[size_t(Way::kLife)] = its;
                shots[which]->pre_begin_play();
                std::printf("asks %d\n", item_life.m_rule != nullptr);
            } else {
                shots[which]->pre_begin_play();
                entity.ways[size_t(Way::kLife)] = its;
                entity.is_going = in.next();
                item_life.m_life = other_life.m_life = in.real();
                Hit hit;
                hit.m_damage = in.real();
                hit.m_contact.m_says = in.next();
                hit.m_contact.m_toward = in.vector(), hit.m_contact.m_at = in.vector();
                std::printf("breaks %d\n", item_life.m_rule->breaks(hit));
                if (its) std::printf("left %x\n", bits(its->m_life));
            }
        } else if (what == "machine") {
            const uint32_t has_model = in.next(), names = in.next();
            materials[0].name = names & 1 ? "MP_ManicMtl00_15" : "one", materials[1].name = names & 2 ? "MP_ManicMtl00_21" : "two";
            for (uint32_t i = 0; i < 2; ++i) {
                float mix[4];
                for (float& each : mix) each = in.real();
                object.set_mix_color(i, 0, mix);
            }
            if (has_model) entity.ways[size_t(Way::kModelUpdater)] = &model;
            std::fill_n(machine.m_own_light, 4, 9.0f), std::fill_n(machine.m_own_ring_light, 4, 9.0f);
            machine.pre_begin_play();
            std::printf("lights");
            for (const float* const each : {machine.m_own_light, machine.m_own_ring_light})
                for (int i = 0; i < 4; ++i) std::printf(" %x", bits(each[i]));
            std::puts("");
        } else if (what == "quiet") {
            entity.ways[size_t(Way::kAudio)] = &sounds;
            machine.m_stunned_sound = in.next() % 2, machine.m_ring.m_sound = in.next() % 2;   // 2: it is over
            machine.put_away();
            std::printf("heard %d %d\n", machine.m_stunned_sound != 0, machine.m_ring.m_sound != 0);
        } else if (what == "listens") {
            const uint32_t now = in.next(), before = in.next(), away = in.next();
            first.m_ends_told.clear(), second.m_ends_told.clear(), tells.m_listened.clear();
            CAnimationComponent* const each[] = {nullptr, &first, &second};
            entity.ways[size_t(Way::kAnimation)] = each[before];
            if (before) tells.begin_play();
            entity.ways[size_t(Way::kAnimation)] = each[now];
            if (away) tells.put_away();
            else tells.begin_play();
            std::printf("told by %d %d\n", !first.m_ends_told.empty(), !second.m_ends_told.empty());
        } else if (what == "piercing") {
            const uint32_t there = in.next(), part = in.next(), animated = in.next();
            delete g_actor_classes, g_actor_classes = nullptr;
            auto& its = *new ActorClasses(files);
            g_actor_classes = &its;
            if (there) {
                its.load(StringId("manicminerbotlaser"), "memory:manicminerbotlaser");
                CCharClass& laser = *its.find(StringId("manicminerbotlaser"));
                const auto add = [&](const char* name, const char* component) {
                    auto one = std::make_unique<CCharClassComponent>();
                    one->name = StringId(name), one->component = StringId(component);
                    laser.parts.push_back(std::move(one));
                };
                if (part) add("LASER", part == 1 ? "CManicMinerBotLaserComponent" : "CGammaElectricPulse");
                if (animated) add("ANIMATION", "ProbeAnimation");
            }
            entity.place = {};
            entity.place.put_at(in.vector()), entity.place.take_angles(in.vector());
            piercing.m_shows = piercing.m_burns = true, piercing.m_laser = {};
            game_entities().m_waiting.clear();       // those of before are left as they are
            piercing.begins();
            std::printf("shows %d burns %d\n", piercing.m_shows, piercing.m_burns);
            if (!game_entities().m_waiting.empty()) {
                CEntity& made = *game_entities().m_waiting[0];
                std::printf("made at"), say(made.place.place()), std::printf(" turned"), say(made.place.angles());
                const auto* const tells = dynamic_cast<const CManicMinerBotLaserComponent*>(made.part(StringId("LASER")));
                std::printf("\nits machine's %d has it %d\n", tells && tells->m_owner.get() == &entity, piercing.m_laser.get() == &made);
            }
        }
        say_sounds();
        std::puts(".");
    }
    std::_Exit(0);
}
